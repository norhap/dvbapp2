#include <lib/gdi/egl/gtexture_cache.h>
#include <lib/base/eerror.h>

#include <cstring>
#include <limits>
#include <utility>

namespace
{
const size_t maxPixels = 262144;
const size_t maxEntries = 64;
const size_t maxBytes = 16 * 1024 * 1024;
}

bool gTextureCache::Key::operator==(const Key &other) const
{
	return width == other.width && height == other.height && hasPalette == other.hasPalette &&
		pixels == other.pixels && palette == other.palette;
}

gTextureCache::~gTextureCache()
{
	if (!m_entries.empty())
		eWarning("[gTextureCache] destroyed without clearing textures or reporting context loss");
}

void gTextureCache::deleteEntry(std::list<Entry>::iterator entry)
{
	glDeleteTextures(1, &entry->texture);
	const GLenum error = glGetError();
	if (error != GL_NO_ERROR)
		eWarning("[gTextureCache] failed to delete texture %u: 0x%x", entry->texture, error);
	m_bytes -= entry->bytes;
	m_entries.erase(entry);
}

GLuint gTextureCache::getTexture(const gUnmanagedSurface &surface)
{
	if (surface.bpp != 8 || surface.bypp != 1 || !surface.data ||
		surface.x <= 0 || surface.y <= 0 || surface.stride < surface.x ||
		(surface.clut.data && (surface.clut.colors < 0 || surface.clut.colors > 256))) {
		eWarning("[gTextureCache] invalid or unsupported surface %dx%d bpp=%d stride=%d",
			surface.x, surface.y, surface.bpp, surface.stride);
		return 0;
	}
	const size_t width = static_cast<size_t>(surface.x);
	const size_t height = static_cast<size_t>(surface.y);
	const size_t addressLimit = static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());
	if (height > maxPixels / width ||
		(height - 1) > (addressLimit - width) / static_cast<size_t>(surface.stride)) {
		eWarning("[gTextureCache] surface %dx%d exceeds cache or address limit", surface.x, surface.y);
		return 0;
	}

	Key key;
	key.width = surface.x;
	key.height = surface.y;
	key.hasPalette = surface.clut.data != nullptr;
	key.pixels.resize(width * height);
	const uint8_t *source = static_cast<const uint8_t *>(surface.data);
	for (size_t y = 0; y < height; ++y)
		std::memcpy(key.pixels.data() + y * width, source + y * surface.stride, width);
	if (key.hasPalette)
		key.palette.assign(surface.clut.data, surface.clut.data + surface.clut.colors);

	for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
		if (it->key == key) {
			const GLuint texture = it->texture;
			m_entries.splice(m_entries.begin(), m_entries, it);
			return texture;
		}
	}

	// Upload from the captured key, not from mutable surface storage.
	gUnmanagedSurface snapshot(key.width, key.height, 8);
	snapshot.data = key.pixels.data();
	gRGB emptyPalette;
	if (key.hasPalette) {
		snapshot.clut.data = key.palette.empty() ? &emptyPalette : key.palette.data();
		snapshot.clut.colors = static_cast<int>(key.palette.size());
	}
	const GLuint texture = uploadSurfaceTexture(snapshot);
	if (!texture)
		return 0;

	struct TextureGuard {
		GLuint texture;
		~TextureGuard() { if (texture) glDeleteTextures(1, &texture); }
	} guard{texture};
	const size_t bytes = key.pixels.size() * (key.hasPalette ? 5 : 2) + key.palette.size() * sizeof(gRGB);
	m_entries.push_front(Entry{std::move(key), texture, bytes});
	guard.texture = 0;
	m_bytes += bytes;
	while (m_entries.size() > maxEntries || m_bytes > maxBytes)
		deleteEntry(--m_entries.end());
	return texture;
}

void gTextureCache::clear()
{
	while (!m_entries.empty())
		deleteEntry(m_entries.begin());
}

void gTextureCache::contextLost()
{
	m_entries.clear();
	m_bytes = 0;
}
