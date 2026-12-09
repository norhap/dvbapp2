#include <lib/gdi/egl/gtexture_upload.h>
#include <lib/base/eerror.h>
#include <lib/gdi/egl/gles_version.h>
#include <lib/gdi/gpixmap.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

GLuint uploadSurfaceTexture(const gUnmanagedSurface &surface)
{
	const int bytesPerPixel = surface.bpp == 32 ? 4 : surface.bpp == 16 ? 2 : surface.bpp == 8 ? 1 : 0;
	if (!surface.data || !bytesPerPixel || surface.bypp != bytesPerPixel || surface.x <= 0 ||
		surface.y <= 0 || surface.stride <= 0 ||
		surface.x > surface.stride / bytesPerPixel ||
		(surface.clut.data && (surface.clut.colors < 0 || surface.clut.colors > 256))) {
		eWarning("[gTextureUpload] invalid surface %dx%d bpp=%d stride=%d", surface.x, surface.y, surface.bpp, surface.stride);
		return 0;
	}

	GLint maxSize = 0;
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
	GLenum error = glGetError();
	if (error != GL_NO_ERROR || surface.x > maxSize || surface.y > maxSize) {
		eWarning("[gTextureUpload] texture size %dx%d exceeds GL limit %d or query failed: 0x%x", surface.x, surface.y, maxSize, error);
		return 0;
	}
	const size_t width = static_cast<size_t>(surface.x);
	const size_t height = static_cast<size_t>(surface.y);
	const size_t outputBytesPerPixel = surface.bpp == 32 || (surface.bpp == 8 && surface.clut.data) ? 4 : bytesPerPixel;
	const size_t addressLimit = static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());
	if (height > addressLimit / width / outputBytesPerPixel ||
		(height - 1) > (addressLimit - width * bytesPerPixel) / static_cast<size_t>(surface.stride)) {
		eWarning("[gTextureUpload] surface size exceeds addressable memory");
		return 0;
	}

	std::vector<uint8_t> bytes;
	std::vector<uint16_t> rgb565;
	const uint8_t *source = static_cast<const uint8_t *>(surface.data);
	const void *uploadData = nullptr;
	GLenum format = GL_RGBA;
	GLenum type = GL_UNSIGNED_BYTE;
	GLint internalFormat = GL_RGBA;
	GLint alignment = 4;

	if (surface.bpp == 32) {
		bytes.resize(width * height * 4);
		for (size_t y = 0; y < height; ++y) {
			const uint8_t *row = source + y * surface.stride;
			uint8_t *dst = bytes.data() + y * width * 4;
			for (size_t x = 0; x < width; ++x) {
				dst[x * 4] = row[x * 4 + 2];
				dst[x * 4 + 1] = row[x * 4 + 1];
				dst[x * 4 + 2] = row[x * 4];
				dst[x * 4 + 3] = row[x * 4 + 3];
			}
		}
		uploadData = bytes.data();
	} else if (surface.bpp == 16) {
		rgb565.resize(width * height);
		for (size_t y = 0; y < height; ++y) {
			const uint8_t *row = source + y * surface.stride;
			for (size_t x = 0; x < width; ++x) {
				const uint16_t bgr = (uint16_t(row[x * 2]) << 8) | row[x * 2 + 1];
				rgb565[y * width + x] = ((bgr & 0x1f) << 11) | (bgr & 0x7e0) | (bgr >> 11);
			}
		}
		uploadData = rgb565.data();
		internalFormat = format = GL_RGB;
		type = GL_UNSIGNED_SHORT_5_6_5;
		alignment = 2;
	} else if (surface.clut.data) {
		bytes.resize(width * height * 4);
		for (size_t y = 0; y < height; ++y) {
			const uint8_t *row = source + y * surface.stride;
			uint8_t *dst = bytes.data() + y * width * 4;
			for (size_t x = 0; x < width; ++x) {
				const unsigned int index = row[x];
				if (index < static_cast<unsigned int>(surface.clut.colors)) {
					const gRGB &color = surface.clut.data[index];
					dst[x * 4] = color.r;
					dst[x * 4 + 1] = color.g;
					dst[x * 4 + 2] = color.b;
					dst[x * 4 + 3] = 255 - color.a;
				} else {
					dst[x * 4] = dst[x * 4 + 1] = dst[x * 4 + 2] = index;
					dst[x * 4 + 3] = 255;
				}
			}
		}
		uploadData = bytes.data();
	} else {
		bytes.resize(width * height);
		for (size_t y = 0; y < height; ++y)
			std::memcpy(bytes.data() + y * width, source + y * surface.stride, width);
		uploadData = bytes.data();
		internalFormat = format = GL_LUMINANCE;
		alignment = 1;
#ifdef HAVE_GLES3
		if (gles::isGLES3()) {
			internalFormat = GL_R8;
			format = GL_RED;
		}
#endif
	}

	GLint previousTexture = 0;
	GLint previousAlignment = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
	error = glGetError();
	if (error != GL_NO_ERROR) {
		eWarning("[gTextureUpload] failed to query GL state: 0x%x", error);
		return 0;
	}
	GLuint texture = 0;
	glGenTextures(1, &texture);
	if (texture) {
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
		glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, surface.x, surface.y, 0, format, type, uploadData);
	}
	error = glGetError();
	glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
	glBindTexture(GL_TEXTURE_2D, previousTexture);
	const GLenum restoreError = glGetError();
	if (!texture || error != GL_NO_ERROR || restoreError != GL_NO_ERROR) {
		eWarning("[gTextureUpload] upload failed: texture=%u error=0x%x restore=0x%x", texture, error, restoreError);
		if (texture)
			glDeleteTextures(1, &texture);
		return 0;
	}
	return texture;
}
