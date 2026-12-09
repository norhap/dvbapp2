#pragma once

#ifdef HAVE_GLES3
#include <GLES3/gl3.h>
#else
#include <GLES2/gl2.h>
#endif

struct gUnmanagedSurface;

// The caller owns the returned texture and must delete it in the current GL context.
// This uploads a snapshot; it does not track later surface or palette changes.
GLuint uploadSurfaceTexture(const gUnmanagedSurface &surface);
