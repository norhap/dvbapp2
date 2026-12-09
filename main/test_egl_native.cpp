#include <lib/gdi/accel.h>
#include <lib/gdi/egl/gegl_dc.h>
#include <lib/gdi/grc.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cassert>
#include <cstring>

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
}
