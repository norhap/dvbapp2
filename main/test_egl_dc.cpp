#include <lib/gdi/accel.h>
#include <lib/gdi/egl/gegl_dc.h>
#include <lib/gdi/font.h>
#include <lib/gdi/grc.h>

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef NDEBUG
#error "EGL DC tests require assertions"
#endif

namespace
{
constexpr int width = 16;
constexpr int height = 16;

void checkPresentation(const gUnmanagedSurface &surface)
{
	std::vector<uint8_t> actual(width * height * 4);
	glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, actual.data());
	assert(glGetError() == GL_NO_ERROR);
	const uint8_t *source = static_cast<const uint8_t *>(surface.data);
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const uint8_t *bgra = source + y * surface.stride + x * 4;
			const uint8_t *rgba = actual.data() + ((height - 1 - y) * width + x) * 4;
			assert(rgba[0] == bgra[2] && rgba[1] == bgra[1] &&
				rgba[2] == bgra[0] && rgba[3] == bgra[3]);
		}
	}
}
}

void testEglDC(gRC &rc, const char *fontPath)
{
	gAccel accel;
	fontRenderClass renderer;
	assert(renderer.AddFont(fontPath, "egl-dc-test", 100) == "egl-dc-test");
	ePtr<gFont> font = new gFont("egl-dc-test", 12);
	ePtr<gPixmap> pixmap = new gPixmap(eSize(width, height), 32, gPixmap::accelNever);
	std::memset(pixmap->surface->data, 0, height * pixmap->surface->stride);
	ePtr<gEGLDC> dc = new gEGLDC(pixmap);
	assert(dc->islocked());
	rc.invoke([&]() { assert(dc->startPbuffer(EGL_DEFAULT_DISPLAY)); });
	assert(!dc->islocked());
	assert(!dc->suspend());
	assert(!dc->islocked());

	{
		gPainter painter(dc);
		painter.resetClip(gRegion(eRect(0, 0, width, height)));
		painter.setForegroundColor(gRGB(200, 20, 10));
		painter.fill(eRect(1, 1, 7, 7));
		painter.clip(gRegion(eRect(3, 3, 2, 2)));
		painter.setForegroundColor(gRGB(5, 180, 90));
		painter.fill(eRect(0, 0, 10, 10));
		painter.clippop();
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		checkPresentation(*pixmap->surface);
	});

	std::vector<uint8_t> beforeText(height * pixmap->surface->stride);
	rc.invoke([&]() {
		std::memcpy(beforeText.data(), pixmap->surface->data, beforeText.size());
	});
	{
		gPainter painter(dc);
		painter.resetClip(gRegion(eRect(0, 0, width, height)));
		painter.setFont(font);
		painter.setForegroundColor(gRGB(255, 255, 255));
		painter.renderText(eRect(0, 0, width, height), "A", gPainter::RT_HALIGN_LEFT);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		assert(std::memcmp(beforeText.data(), pixmap->surface->data, beforeText.size()) != 0);
		checkPresentation(*pixmap->surface);
		uint8_t *pixel = static_cast<uint8_t *>(pixmap->surface->data);
		pixel[0] = 17;
		pixel[1] = 37;
		pixel[2] = 73;
		pixel[3] = 127;
	});
	{
		gPainter painter(dc);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		checkPresentation(*pixmap->surface);
	});

	rc.invoke([&]() { assert(dc->suspend()); });
	assert(dc->islocked());
	const uint8_t *data = static_cast<const uint8_t *>(pixmap->surface->data);
	std::vector<uint8_t> snapshot(data, data + height * pixmap->surface->stride);
	{
		gPainter painter(dc);
		painter.setForegroundColor(gRGB(255, 255, 255));
		painter.fill(eRect(0, 0, width, height));
		painter.flush();
	}
	gOpcode queued;
	queued.opcode = gOpcode::fill;
	queued.dc = dc.grabRef();
	queued.parm.fill = new gOpcode::para::pfillRect;
	queued.parm.fill->area = eRect(0, 0, width, height);
	rc.submit(queued);
	rc.invoke([&]() {
		assert(std::memcmp(snapshot.data(), pixmap->surface->data, snapshot.size()) == 0);
	}, dc);

	rc.invoke([&]() { assert(dc->startPbuffer(EGL_DEFAULT_DISPLAY)); });
	{
		gPainter painter(dc);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		checkPresentation(*pixmap->surface);
		pixmap->surface->stride = 1;
	});
	{
		gPainter painter(dc);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->islocked() && !dc->lastPresentSucceeded());
		pixmap->surface->stride = width * 4;
		assert(dc->suspend());
		assert(dc->startPbuffer(EGL_DEFAULT_DISPLAY));
	});
	{
		gPainter painter(dc);
		painter.flush();
	}
	rc.invoke([&]() {
		assert(dc->lastPresentSucceeded());
		checkPresentation(*pixmap->surface);
		assert(dc->suspend());
	});
	dc = nullptr;
	pixmap = nullptr;
	font = nullptr;

	ePtr<gPixmap> sharedPixmap = new gPixmap(eSize(width, height), 32, gPixmap::accelNever);
	std::memset(sharedPixmap->surface->data, 0, height * sharedPixmap->surface->stride);
	ePtr<gDC> softwareDC = new gDC(sharedPixmap);
	gEGLPresenter presenter(sharedPixmap);
	assert(presenter.isSuspended());
	assert(!presenter.presentFrame());
	rc.invoke([&]() { assert(presenter.startPbuffer(EGL_DEFAULT_DISPLAY)); });
	{
		gPainter painter(softwareDC);
		painter.resetClip(gRegion(eRect(0, 0, width, height)));
		painter.setForegroundColor(gRGB(200, 20, 10));
		painter.fill(eRect(1, 1, 7, 7));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(presenter.presentFrame() && presenter.lastPresentSucceeded());
		checkPresentation(*sharedPixmap->surface);
	});
	assert(!presenter.presentFrame());
	assert(presenter.lastPresentSucceeded());
	{
		gPainter painter(softwareDC);
		painter.fill(eRect(8, 8, 3, 3));
		painter.flush();
	}
	rc.invoke([&]() {
		assert(presenter.presentFrame());
		checkPresentation(*sharedPixmap->surface);
		const uint8_t *pixel = static_cast<const uint8_t *>(sharedPixmap->surface->data) +
			8 * sharedPixmap->surface->stride + 8 * 4;
		assert(pixel[0] == 10 && pixel[1] == 20 && pixel[2] == 200);
		assert(presenter.suspend());
	});
	softwareDC = nullptr;
	sharedPixmap = nullptr;
}
