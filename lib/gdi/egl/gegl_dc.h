#pragma once

#include <lib/gdi/egl/gegl_context.h>
#include <lib/gdi/egl/inative_window_provider.h>
#include <lib/gdi/egl/shader/gtexture_shader.h>
#include <lib/gdi/grc.h>
#include <atomic>

// Experimental CPU-drawn DC with EGL presentation. It is not a gMainDC and
// is never selected automatically. Lifecycle operations must run on gRC's
// render thread; the supplied 32-bit pixmap must remain owned by this DC.
class gEGLDC : public gDC
{
	gEGLContext m_context;
	gTextureShader m_shader;
	std::atomic<bool> m_suspended{true};
	std::atomic<bool> m_lastPresentSucceeded{false};
	bool m_contextOpen = false;
	bool m_shaderReady = false;
	int m_previousGlesVersion = 0;
	int m_width = 0;
	int m_height = 0;
	std::thread::id m_owner;
	INativeWindowProvider *m_provider = nullptr;

	bool start(EGLNativeDisplayType display, EGLNativeWindowType window, bool pbuffer);
	bool validSurface() const;
	bool present();

public:
	explicit gEGLDC(gPixmap *pixmap);
	~gEGLDC() override;

	bool startPbuffer(EGLNativeDisplayType display);
	// Provider must outlive the DC and remain available until suspend succeeds.
	bool startWindow(INativeWindowProvider &provider);
	bool suspend();
	bool lastPresentSucceeded() const { return m_lastPresentSucceeded.load(); }
	int islocked() const override { return m_suspended.load(); }
	void exec(const gOpcode *opcode) override;
};
