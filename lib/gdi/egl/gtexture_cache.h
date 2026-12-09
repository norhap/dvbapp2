#pragma once

#include <lib/gdi/egl/gtexture_upload.h>
#include <lib/gdi/gpixmap.h>
#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

// Render-thread only. Every operation except contextLost requires the owning
// GL context to be current. Surface data and palette must remain stable during
// getTexture. Returned IDs are borrowed until the next cache operation.
class gTextureCache
{
	struct Key {
		int width;
		int height;
		bool hasPalette;
		std::vector<uint8_t> pixels;
		std::vector<gRGB> palette;
		bool operator==(const Key &other) const;
	};
	struct Entry {
		Key key;
		GLuint texture;
		size_t bytes;
	};

	std::list<Entry> m_entries;
	size_t m_bytes = 0;

	void deleteEntry(std::list<Entry>::iterator entry);

public:
	gTextureCache() = default;
	~gTextureCache();
	gTextureCache(const gTextureCache &) = delete;
	gTextureCache &operator=(const gTextureCache &) = delete;

	// Caches 8-bit surfaces up to 262144 pixels. For other formats or larger
	// surfaces, use uploadSurfaceTexture and manage its result separately.
	GLuint getTexture(const gUnmanagedSurface &surface);
	void clear();
	// Call only after the owning context has been lost or destroyed.
	void contextLost();
};
