#include <lib/gdi/accel.h>
#include <lib/gdi/egl/gegl_dc.h>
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

void testEglDC(gRC &rc)
{
	gAccel accel;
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
}
