#pragma once

#include <lib/gdi/egl/gegl_context.h>
#include <lib/gdi/egl/inative_window_provider.h>
#include <lib/gdi/egl/shader/gtexture_shader.h>
#include <lib/gdi/grc.h>
#include <atomic>
#include <functional>

// Experimental presentation of a 32-bit CPU pixmap. All operations except
// the atomic status queries must run on the rendering thread.
class gEGLPresenter
{
	ePtr<gPixmap> m_pixmap;
	gEGLContext m_context;
	gTextureShader m_shader;
	std::atomic<bool> m_suspended{true};
	std::atomic<bool> m_lastPresentSucceeded{false};
	std::atomic<bool> m_usingFallback{false};
	std::function<bool(gPixmap &)> m_fallbackPresent;
	bool m_contextOpen = false;
	bool m_shaderReady = false;
	int m_previousGlesVersion = 0;
	int m_width = 0;
	int m_height = 0;
	std::thread::id m_owner;
	std::thread::id m_fallbackOwner;
	INativeWindowProvider *m_provider = nullptr;

	bool start(EGLNativeDisplayType display, EGLNativeWindowType window, bool pbuffer);
	bool closeEgl();
	bool validSurface() const;
	bool present();

public:
	explicit gEGLPresenter(gPixmap *pixmap);
	~gEGLPresenter();
	gEGLPresenter(const gEGLPresenter &) = delete;
	gEGLPresenter &operator=(const gEGLPresenter &) = delete;

	bool startPbuffer(EGLNativeDisplayType display);
	// Provider must outlive the DC and remain available until suspend succeeds.
	bool startWindow(INativeWindowProvider &provider);
	// Both provider and callback captures must outlive this DC until suspend succeeds.
	// The callback presents the current CPU pixmap after EGL resources are closed.
	// A failed start can still retain resources; retryFallback or suspend must
	// succeed on the render thread before the provider and captures are destroyed.
	bool startWindowWithFallback(INativeWindowProvider &provider, std::function<bool(gPixmap &)> fallbackPresent);
	bool retryFallback();
	bool suspend();
	bool presentFrame();
	bool lastPresentSucceeded() const { return m_lastPresentSucceeded.load(); }
	bool usingFallback() const { return m_usingFallback.load(); }
	bool isSuspended() const { return m_suspended.load(); }
};

// Experimental CPU-drawn DC; it is not a gMainDC or automatically selected.
class gEGLDC : public gDC, public gEGLPresenter
{
public:
	explicit gEGLDC(gPixmap *pixmap);
	int islocked() const override { return isSuspended(); }
	void exec(const gOpcode *opcode) override;
};
