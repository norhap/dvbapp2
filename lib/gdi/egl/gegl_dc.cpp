#include <lib/gdi/egl/gegl_dc.h>
#include <lib/base/eerror.h>
#include <lib/gdi/egl/gles_version.h>
#include <lib/gdi/egl/gtexture_upload.h>

#include <utility>

gEGLPresenter::gEGLPresenter(gPixmap *pixmap) : m_pixmap(pixmap)
{
}

gEGLPresenter::~gEGLPresenter()
{
	if (m_contextOpen || m_provider || m_fallbackPresent)
		eWarning("[gEGLDC] destroyed without suspending on the render thread");
}

bool gEGLPresenter::startPbuffer(EGLNativeDisplayType display)
{
	if (m_fallbackPresent) {
		eWarning("[gEGLDC] suspend fallback presentation before starting EGL");
		return false;
	}
	return start(display, EGLNativeWindowType(), true);
}

bool gEGLPresenter::startWindow(INativeWindowProvider &provider)
{
	if (m_contextOpen || m_provider || m_fallbackPresent || !validSurface()) {
		eWarning("[gEGLDC] cannot start native window with active resources or invalid surface");
		return false;
	}
	m_owner = std::this_thread::get_id();
	m_provider = &provider;
	if (!provider.init(m_pixmap->surface->x, m_pixmap->surface->y)) {
		eWarning("[gEGLDC] native window initialization failed");
		if (!suspend())
			eWarning("[gEGLDC] native window cleanup requires a retry");
		return false;
	}
	if (!start(provider.getNativeDisplay(), provider.getNativeWindow(), false)) {
		if (!suspend())
			eWarning("[gEGLDC] native window cleanup requires a retry");
		return false;
	}
	return true;
}

bool gEGLPresenter::startWindowWithFallback(INativeWindowProvider &provider, std::function<bool(gPixmap &)> fallbackPresent)
{
	if (!fallbackPresent || m_contextOpen || m_provider || m_fallbackPresent || !validSurface()) {
		eWarning("[gEGLDC] cannot start fallback with active resources or invalid inputs");
		return false;
	}
	const bool started = startWindow(provider);
	m_fallbackPresent = std::move(fallbackPresent);
	m_fallbackOwner = std::this_thread::get_id();
	if (started)
		return true;
	m_lastPresentSucceeded.store(false);
	eWarning("[gEGLDC] EGL startup failed; attempting fallback presentation");
	return retryFallback();
}

bool gEGLPresenter::retryFallback()
{
	if (!m_fallbackPresent || !m_suspended.load()) {
		eWarning("[gEGLDC] fallback retry requires a suspended DC and a presenter");
		return false;
	}
	if (m_fallbackOwner != std::this_thread::get_id()) {
		eWarning("[gEGLDC] fallback retry called outside the render thread");
		return false;
	}
	if (!closeEgl()) {
		eWarning("[gEGLDC] EGL cleanup failed; fallback must wait for a retry");
		return false;
	}
	if (!validSurface() || !m_fallbackPresent(*m_pixmap)) {
		eWarning("[gEGLDC] fallback presentation failed; drawing remains suspended");
		return false;
	}
	m_usingFallback.store(true);
	m_lastPresentSucceeded.store(true);
	m_suspended.store(false);
	return true;
}

bool gEGLPresenter::validSurface() const
{
	return m_pixmap && m_pixmap->surface && m_pixmap->surface->bpp == 32 &&
		m_pixmap->surface->bypp == 4 && m_pixmap->surface->data &&
		m_pixmap->surface->x > 0 && m_pixmap->surface->y > 0 &&
		m_pixmap->surface->stride > 0 && m_pixmap->surface->x <= m_pixmap->surface->stride / 4;
}

bool gEGLPresenter::start(EGLNativeDisplayType display, EGLNativeWindowType window, bool pbuffer)
{
	if (m_contextOpen || (pbuffer && m_provider) || !validSurface()) {
		eWarning("[gEGLDC] already started or invalid 32-bit surface");
		return false;
	}
	const int width = m_pixmap->surface->x;
	const int height = m_pixmap->surface->y;
	m_owner = std::this_thread::get_id();
	const bool opened = pbuffer ? m_context.initPbuffer(display, width, height) :
		m_context.initWindow(display, window, width, height);
	if (!opened) {
		m_contextOpen = !m_context.close();
		if (!m_contextOpen && !m_provider)
			m_owner = std::thread::id();
		return false;
	}
	m_contextOpen = true;
	m_previousGlesVersion = gles::version;
	gles::version = 2;
	if (!m_shader.init()) {
		eWarning("[gEGLDC] texture shader initialization failed");
		gles::version = m_previousGlesVersion;
		m_contextOpen = !m_context.close();
		if (!m_contextOpen && !m_provider)
			m_owner = std::thread::id();
		return false;
	}
	m_shaderReady = true;
	m_width = width;
	m_height = height;
	m_lastPresentSucceeded.store(false);
	m_suspended.store(false);
	return true;
}

bool gEGLPresenter::present()
{
	if (!m_shaderReady || !m_context.makeCurrent())
		return false;
	gUnmanagedSurface *surface = m_pixmap->surface;
	if (!surface || surface->x != m_width || surface->y != m_height || surface->bpp != 32) {
		eWarning("[gEGLDC] surface changed while the EGL context was active");
		return false;
	}
	const GLuint texture = uploadSurfaceTexture(*surface);
	if (!texture)
		return false;
	glViewport(0, 0, surface->x, surface->y);
	glDisable(GL_BLEND);
	glDisable(GL_SCISSOR_TEST);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	m_shader.setResolution(surface->x, surface->y);
	const bool drawn = m_shader.drawTexture(0, 0, surface->x, surface->y, texture);
	glDeleteTextures(1, &texture);
	const GLenum error = glGetError();
	if (!drawn || error != GL_NO_ERROR) {
		eWarning("[gEGLDC] presentation failed: GL error 0x%x", error);
		return false;
	}
	return m_context.swapBuffers();
}

bool gEGLPresenter::presentFrame()
{
	if (m_suspended.load()) {
		eWarning("[gEGLDC] cannot present while suspended");
		return false;
	}
	if (m_owner != std::thread::id() && m_owner != std::this_thread::get_id()) {
		eWarning("[gEGLDC] present called outside the render thread");
		return false;
	}
	if (m_fallbackPresent && m_fallbackOwner != std::this_thread::get_id()) {
		eWarning("[gEGLDC] present called outside the fallback render thread");
		return false;
	}
	const bool success = m_usingFallback.load() ?
		validSurface() && m_fallbackPresent && m_fallbackPresent(*m_pixmap) : present();
	m_lastPresentSucceeded.store(success);
	if (success)
		return true;
	eWarning("[gEGLDC] suspending drawing after failed presentation");
	m_suspended.store(true);
	if (m_fallbackPresent && !m_usingFallback.load() && !retryFallback())
		eWarning("[gEGLDC] fallback requires an explicit retry");
	return m_lastPresentSucceeded.load();
}

bool gEGLPresenter::closeEgl()
{
	if ((m_contextOpen || m_provider) && m_owner != std::this_thread::get_id()) {
		eWarning("[gEGLDC] suspend called outside the render thread");
		return false;
	}
	m_suspended.store(true);
	if (m_contextOpen && m_shaderReady) {
		if (!m_context.makeCurrent())
			return false;
		m_shader.release();
		m_shaderReady = false;
		gles::version = m_previousGlesVersion;
	}
	if (m_contextOpen) {
		if (!m_context.close())
			return false;
		m_contextOpen = false;
	}
	if (m_provider) {
		if (!m_provider->suspend()) {
			eWarning("[gEGLDC] native window suspension failed");
			return false;
		}
		m_provider = nullptr;
	}
	m_owner = std::thread::id();
	return true;
}

bool gEGLPresenter::suspend()
{
	if (m_fallbackPresent && m_fallbackOwner != std::this_thread::get_id()) {
		eWarning("[gEGLDC] suspend called outside the fallback render thread");
		return false;
	}
	if (!closeEgl())
		return false;
	m_usingFallback.store(false);
	m_fallbackPresent = {};
	m_fallbackOwner = std::thread::id();
	return true;
}

gEGLDC::gEGLDC(gPixmap *pixmap) : gDC(pixmap), gEGLPresenter(pixmap)
{
}

void gEGLDC::exec(const gOpcode *opcode)
{
	if (isSuspended()) {
		discardOpcode(opcode);
		return;
	}
	const bool flush = opcode->opcode == gOpcode::flush;
	gDC::exec(opcode);
	if (flush)
		presentFrame();
}
