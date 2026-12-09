#include <lib/gdi/accel.h>
#include <lib/gdi/egl/gegl_context.h>
#include <lib/gdi/egl/gles_version.h>
#include <lib/gdi/egl/gtexture_cache.h>
#include <lib/gdi/egl/shader/gtext_shader.h>
#include <lib/gdi/font.h>
#include <lib/gdi/grc.h>

#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

#ifdef NDEBUG
#error "EGL text pipeline tests require assertions"
#endif

namespace
{
constexpr int width = 96;
constexpr int height = 64;

class TestEGLTextDC : public gDC
{
	gEGLContext m_context;
	gTextShader m_shader;
	gFontAtlas m_atlas;
	gTextureCache m_cache;
	glyph_key_t m_key = 0;

public:
	int glyphs = 0;

	explicit TestEGLTextDC(gPixmap *pixmap) : gDC(pixmap) {}
	bool isHardwareAccelerated() const override { return true; }

	void start()
	{
		assert(m_context.initPbuffer(EGL_DEFAULT_DISPLAY, width, height));
		gles::version = 2;
		assert(m_shader.init());
		assert(m_atlas.init(256, 256));
		glViewport(0, 0, width, height);
		glClearColor(0, 0, 0, 0);
		glClear(GL_COLOR_BUFFER_BIT);
		glEnable(GL_BLEND);
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		m_shader.setResolution(width, height);
		assert(glGetError() == GL_NO_ERROR);
	}

	void renderGlyph(const ePoint &pos, gPixmap *mask, const gRGB &color, const gRegion *clip) override
	{
		assert(mask && mask->surface && clip);
		const gUnmanagedSurface &source = *mask->surface;
		assert(source.bpp == 8 && source.bypp == 1);
		if (!source.x || !source.y)
			return;
		glyph_uv uv = {};
		assert(m_atlas.addGlyph(++m_key, source.x, source.y, source.stride,
			static_cast<const uint8_t *>(source.data), uv, false));
		const GLuint texture = m_cache.getTexture(*m_atlas.getPixmap()->surface);
		assert(texture);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glEnable(GL_SCISSOR_TEST);
		for (const eRect &rect : clip->rects) {
			if (rect.empty())
				continue;
			glScissor(rect.left(), height - rect.bottom(), rect.width(), rect.height());
			m_shader.drawGlyph(pos.x(), pos.y(), uv, color.r / 255.0f, color.g / 255.0f,
				color.b / 255.0f, 1.0f - color.a / 255.0f);
		}
		glDisable(GL_SCISSOR_TEST);
		assert(glGetError() == GL_NO_ERROR);
		++glyphs;
	}

	void stop()
	{
		m_cache.clear();
		m_atlas.release();
		m_shader.release();
		gles::version = 0;
		assert(m_context.close());
	}
};

void paintText(gDC *dc, gFont *font, const gRegion &clip, const char *text)
{
	gPainter painter(dc);
	painter.resetClip(clip);
	painter.setFont(font);
	painter.setBackgroundColor(gRGB(0, 0, 0));
	painter.setForegroundColor(gRGB(255, 255, 255));
	painter.renderText(eRect(4, 4, 80, 32), text, gPainter::RT_HALIGN_LEFT);
}
}

void testEglTextPipeline(gRC &rc, const char *fontPath)
{
	gAccel accel;
	fontRenderClass renderer;
	assert(renderer.AddFont(fontPath, "egl-pipeline-test", 100) == "egl-pipeline-test");
	ePtr<gFont> font = new gFont("egl-pipeline-test", 24);
	ePtr<gPixmap> softwarePixmap = new gPixmap(eSize(width, height), 32, gPixmap::accelNever);
	ePtr<gPixmap> hardwarePixmap = new gPixmap(eSize(width, height), 32, gPixmap::accelNever);
	std::memset(softwarePixmap->surface->data, 0, height * softwarePixmap->surface->stride);
	ePtr<gDC> software = new gDC(softwarePixmap);
	ePtr<TestEGLTextDC> hardware = new TestEGLTextDC(hardwarePixmap);
	rc.invoke([&]() { hardware->start(); });

	const gRegion clip = gRegion(eRect(0, 0, 19, height)) | gRegion(eRect(25, 0, 55, height));
	paintText(software, font, clip, "AB");
	paintText(hardware, font, clip, "AB");
	std::vector<uint8_t> pixels(width * height * 4);
	rc.invoke([&]() {
		assert(hardware->glyphs == 2);
		glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		assert(glGetError() == GL_NO_ERROR);
	});

	const uint32_t *softwarePixels = static_cast<const uint32_t *>(softwarePixmap->surface->data);
	int covered = 0;
	for (int y = 0; y < height; ++y) {
		for (int x = 0; x < width; ++x) {
			const bool softwareCovered = softwarePixels[y * width + x] != 0;
			const bool hardwareCovered = pixels[((height - 1 - y) * width + x) * 4 + 3] >= 16;
			assert(softwareCovered == hardwareCovered);
			covered += softwareCovered;
		}
	}
	assert(covered > 0);
	rc.invoke([&]() { hardware->stop(); });
	hardware = nullptr;
	software = nullptr;
	hardwarePixmap = nullptr;
	softwarePixmap = nullptr;
	font = nullptr;
}
