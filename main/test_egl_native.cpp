#include <lib/gdi/accel.h>
#include <lib/gdi/egl/gegl_dc.h>
#include <lib/gdi/grc.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef NDEBUG
#error "EGL native window tests require assertions"
#endif

namespace
{
class X11TestWindow : public INativeWindowProvider
{
	Display *m_display = nullptr;
	Window m_window = 0;

public:
	bool failInit = false;
	bool failSuspend = false;
	int initCalls = 0;
	int suspendCalls = 0;

	bool init(int width, int height) override
	{
		++initCalls;
		assert(!m_display && !m_window);
		m_display = XOpenDisplay(nullptr);
		assert(m_display);
		if (failInit)
			return false;
		m_window = XCreateSimpleWindow(m_display, DefaultRootWindow(m_display),
			0, 0, width, height, 0, 0, 0);
		assert(m_window);
		XMapWindow(m_display, m_window);
		XSync(m_display, False);
		return true;
	}

	EGLNativeDisplayType getNativeDisplay() override
	{
		return static_cast<EGLNativeDisplayType>(m_display);
	}

	EGLNativeWindowType getNativeWindow() override
	{
		return static_cast<EGLNativeWindowType>(m_window);
	}

	bool suspend() override
	{
		++suspendCalls;
		assert(eglGetCurrentContext() == EGL_NO_CONTEXT);
		if (failSuspend) {
			failSuspend = false;
			return false;
		}
		if (m_window)
			XDestroyWindow(m_display, m_window);
		m_window = 0;
		if (m_display)
			XCloseDisplay(m_display);
		m_display = nullptr;
		return true;
	}

	void checkRedPixel()
	{
		assert(m_display && m_window);
		XSync(m_display, False);
		XWindowAttributes attributes;
		assert(XGetWindowAttributes(m_display, m_window, &attributes));
		XImage *image = XGetImage(m_display, m_window, 0, 0, 16, 16, AllPlanes, ZPixmap);
		assert(image);
		const unsigned long red = XGetPixel(image, 1, 1);
		const unsigned long black = XGetPixel(image, 12, 12);
		assert((red & attributes.visual->red_mask) == attributes.visual->red_mask);
		assert((red & attributes.visual->green_mask) == 0 && (red & attributes.visual->blue_mask) == 0);
		assert((black & (attributes.visual->red_mask | attributes.visual->green_mask | attributes.visual->blue_mask)) == 0);
		XDestroyImage(image);
	}
};
}

void testEglNative(gRC &rc)
{
	// Keep Xvfb from resetting between the provider's close and reopen.
	Display *keepAlive = XOpenDisplay(nullptr);
	assert(keepAlive);
	gAccel accel;
	ePtr<gPixmap> pixmap = new gPixmap(eSize(16, 16), 32, gPixmap::accelNever);
	std::memset(pixmap->surface->data, 0, pixmap->surface->stride * pixmap->surface->y);
	ePtr<gEGLDC> dc = new gEGLDC(pixmap);
	X11TestWindow window;

	rc.invoke([&]() {
		window.failInit = true;
		window.failSuspend = true;
		assert(!dc->startWindow(window));
		assert(dc->islocked() && window.initCalls == 1 && window.suspendCalls == 1);
		assert(!dc->startPbuffer(EGL_DEFAULT_DISPLAY));
		assert(!dc->startWindow(window));
		assert(dc->suspend() && window.suspendCalls == 2);
		window.failInit = false;
		assert(dc->startWindow(window));
	});

	{
		gPainter painter(dc);
		painter.resetClip(gRegion(eRect(0, 0, 16, 16)));
		painter.setForegroundColor(gRGB(255, 0, 0));
		painter.fill(eRect(0, 0, 4, 4));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		window.checkRedPixel();
		window.failSuspend = true;
		assert(!dc->suspend());
		assert(dc->islocked() && !dc->startWindow(window));
		assert(dc->suspend());
		assert(dc->startWindow(window));
	});
	{
		gPainter painter(dc);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		window.checkRedPixel();
		assert(dc->suspend());
		assert(window.initCalls == 3 && window.suspendCalls == 5);
	});
	dc = nullptr;
	pixmap = nullptr;

	ePtr<gPixmap> fallbackPixmap = new gPixmap(eSize(16, 16), 32, gPixmap::accelNever);
	std::memset(fallbackPixmap->surface->data, 0, fallbackPixmap->surface->stride * 16);
	ePtr<gEGLDC> fallbackDC = new gEGLDC(fallbackPixmap);
	X11TestWindow fallbackWindow;
	std::vector<uint8_t> visible;
	bool failPresent = false;
	int fallbackCalls = 0;
	auto fallbackPresent = [&](gPixmap &source) {
		assert(eglGetCurrentContext() == EGL_NO_CONTEXT);
		++fallbackCalls;
		if (failPresent)
			return false;
		const uint8_t *data = static_cast<const uint8_t *>(source.surface->data);
		visible.assign(data, data + source.surface->stride * source.surface->y);
		return true;
	};

	rc.invoke([&]() {
		assert(!fallbackDC->startWindowWithFallback(fallbackWindow, {}));
		fallbackWindow.failInit = true;
		failPresent = true;
		assert(!fallbackDC->startWindowWithFallback(fallbackWindow, fallbackPresent));
		assert(fallbackDC->islocked() && !fallbackDC->usingFallback());
		assert(!fallbackDC->lastPresentSucceeded());
		assert(fallbackCalls == 1 && fallbackWindow.suspendCalls == 1);
	});
	assert(!fallbackDC->retryFallback());
	assert(!fallbackDC->suspend());
	rc.invoke([&]() {
		failPresent = false;
		assert(fallbackDC->retryFallback());
		assert(!fallbackDC->islocked() && fallbackDC->usingFallback());
		assert(fallbackDC->lastPresentSucceeded() && fallbackCalls == 2);
		assert(!fallbackDC->startWindow(fallbackWindow));
		assert(!fallbackDC->startPbuffer(EGL_DEFAULT_DISPLAY));
	});
	{
		gPainter painter(fallbackDC);
		painter.resetClip(gRegion(eRect(0, 0, 4, 4)));
		painter.setForegroundColor(gRGB(255, 0, 0));
		painter.fill(eRect(0, 0, 4, 4));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(fallbackDC->lastPresentSucceeded() && fallbackCalls == 3);
		assert(visible[2] == 255);
		assert(fallbackDC->suspend());
		fallbackWindow.failInit = false;
		std::memset(fallbackPixmap->surface->data, 0, fallbackPixmap->surface->stride * 16);
		assert(fallbackDC->startWindowWithFallback(fallbackWindow, fallbackPresent));
		assert(!fallbackDC->usingFallback());
	});
	{
		gPainter painter(fallbackDC);
		painter.resetClip(gRegion(eRect(0, 0, 4, 4)));
		painter.setForegroundColor(gRGB(255, 0, 0));
		painter.fill(eRect(0, 0, 2, 2));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(fallbackDC->lastPresentSucceeded() && fallbackCalls == 3);
		fallbackWindow.checkRedPixel();
		fallbackPixmap->surface->x = 15;
		fallbackWindow.failSuspend = true;
	});
	{
		gPainter painter(fallbackDC);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(fallbackDC->islocked() && !fallbackDC->usingFallback());
		assert(!fallbackDC->lastPresentSucceeded() && fallbackCalls == 3);
		fallbackPixmap->surface->x = 16;
		assert(fallbackDC->retryFallback());
		assert(fallbackDC->usingFallback() && fallbackCalls == 4);
		assert(visible[2] == 255);
	}, fallbackDC);
	{
		gPainter painter(fallbackDC);
		painter.fill(eRect(0, 0, 8, 8));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(fallbackDC->lastPresentSucceeded() && fallbackCalls == 5);
		const int stride = fallbackPixmap->surface->stride;
		assert(visible[3 * stride + 3 * 4 + 2] == 255);
		assert(visible[6 * stride + 6 * 4 + 2] == 0);
		failPresent = true;
	});
	{
		gPainter painter(fallbackDC);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(fallbackDC->islocked() && fallbackDC->usingFallback());
		assert(!fallbackDC->lastPresentSucceeded() && fallbackCalls == 6);
		failPresent = false;
		assert(fallbackDC->retryFallback());
		assert(fallbackDC->lastPresentSucceeded() && fallbackCalls == 7);
		assert(fallbackDC->suspend());
	});
	fallbackDC = nullptr;
	fallbackPixmap = nullptr;

	ePtr<gPixmap> sharedPixmap = new gPixmap(eSize(16, 16), 32, gPixmap::accelNever);
	std::memset(sharedPixmap->surface->data, 0, sharedPixmap->surface->stride * 16);
	ePtr<gDC> sharedDC = new gDC(sharedPixmap);
	gEGLPresenter presenter(sharedPixmap);
	X11TestWindow sharedWindow;
	std::vector<uint8_t> sharedVisible;
	bool rejectFallback = false;
	rc.invoke([&]() {
		assert(presenter.startWindowWithFallback(sharedWindow, [&](gPixmap &source) {
			assert(eglGetCurrentContext() == EGL_NO_CONTEXT);
			if (rejectFallback)
				return false;
			const uint8_t *data = static_cast<const uint8_t *>(source.surface->data);
			sharedVisible.assign(data, data + source.surface->stride * source.surface->y);
			return true;
		}));
	});
	{
		gPainter painter(sharedDC);
		painter.resetClip(gRegion(eRect(0, 0, 4, 4)));
		painter.setForegroundColor(gRGB(255, 0, 0));
		painter.fill(eRect(0, 0, 2, 2));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(presenter.presentFrame());
		sharedWindow.checkRedPixel();
		sharedPixmap->surface->x = 15;
		rejectFallback = true;
		assert(!presenter.presentFrame() && presenter.isSuspended());
		sharedPixmap->surface->x = 16;
		rejectFallback = false;
		assert(presenter.retryFallback() && presenter.usingFallback());
		assert(sharedVisible[2] == 255);
	});
	{
		gPainter painter(sharedDC);
		painter.fill(eRect(0, 0, 8, 8));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(presenter.presentFrame());
		const int stride = sharedPixmap->surface->stride;
		assert(sharedVisible[3 * stride + 3 * 4 + 2] == 255);
		assert(sharedVisible[6 * stride + 6 * 4 + 2] == 0);
		assert(presenter.suspend());
	});
	sharedDC = nullptr;
	sharedPixmap = nullptr;
	XCloseDisplay(keepAlive);
}
