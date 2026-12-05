/**
 * @file tr_webgl.c
 * @brief Client-side vertex array shim for the browser build, see tr_webgl.h
 */
#ifdef __EMSCRIPTEN__

#define TR_WEBGL_IMPLEMENTATION
#include "tr_local.h"

#define WEBGL_MAX_TMUS 2
#define WEBGL_ARRAYS   (3 + WEBGL_MAX_TMUS)  // vertex, color, normal, texcoord 0..1

enum { A_VERTEX, A_COLOR, A_NORMAL, A_TEXCOORD0 };

typedef struct
{
	qboolean enabled;
	GLint size;
	GLenum type;
	GLsizei stride;
	const byte *pointer;
} webglArray_t;

static webglArray_t webglArrays[WEBGL_ARRAYS];
static int          webglClientTMU;
static byte         *webglScratch;
static size_t       webglScratchSize;

static int WebGL_TypeSize(GLenum type)
{
	switch (type)
	{
	case GL_BYTE:
	case GL_UNSIGNED_BYTE:  return 1;
	case GL_SHORT:
	case GL_UNSIGNED_SHORT: return 2;
	default:                return 4;
	}
}

static int WebGL_ArrayIndex(GLenum array)
{
	switch (array)
	{
	case GL_VERTEX_ARRAY:        return A_VERTEX;
	case GL_COLOR_ARRAY:         return A_COLOR;
	case GL_NORMAL_ARRAY:        return A_NORMAL;
	case GL_TEXTURE_COORD_ARRAY: return A_TEXCOORD0 + webglClientTMU;
	default:                     return -1;
	}
}

void webgl_EnableClientState(GLenum array)
{
	int i = WebGL_ArrayIndex(array);

	if (i >= 0)
	{
		webglArrays[i].enabled = qtrue;
	}
	glEnableClientState(array);
}

void webgl_DisableClientState(GLenum array)
{
	int i = WebGL_ArrayIndex(array);

	if (i >= 0)
	{
		webglArrays[i].enabled = qfalse;
	}
	glDisableClientState(array);
}

void webgl_ClientActiveTexture(GLenum texture)
{
	webglClientTMU = texture - GL_TEXTURE0;
	if (webglClientTMU < 0 || webglClientTMU >= WEBGL_MAX_TMUS)
	{
		webglClientTMU = 0;
	}
	glClientActiveTexture(texture);
}

static void WebGL_SetArray(int i, GLint size, GLenum type, GLsizei stride, const void *pointer)
{
	webglArrays[i].size    = size;
	webglArrays[i].type    = type;
	webglArrays[i].stride  = stride ? stride : size * WebGL_TypeSize(type);
	webglArrays[i].pointer = (const byte *)pointer;
}

void webgl_VertexPointer(GLint size, GLenum type, GLsizei stride, const void *pointer)
{
	WebGL_SetArray(A_VERTEX, size, type, stride, pointer);
}

void webgl_TexCoordPointer(GLint size, GLenum type, GLsizei stride, const void *pointer)
{
	WebGL_SetArray(A_TEXCOORD0 + webglClientTMU, size, type, stride, pointer);
}

void webgl_ColorPointer(GLint size, GLenum type, GLsizei stride, const void *pointer)
{
	WebGL_SetArray(A_COLOR, size, type, stride, pointer);
}

void webgl_NormalPointer(GLenum type, GLsizei stride, const void *pointer)
{
	WebGL_SetArray(A_NORMAL, 3, type, stride, pointer);
}

/**
 * @brief Interleave vertices [0, numVerts) of every enabled array into one
 * buffer and point the real GL arrays at it.
 */
static void WebGL_Interleave(int numVerts)
{
	int    i, v, stride = 0, offsets[WEBGL_ARRAYS], sizes[WEBGL_ARRAYS];
	size_t need;
	byte   *dst;

	for (i = 0; i < WEBGL_ARRAYS; i++)
	{
		if (!webglArrays[i].enabled || !webglArrays[i].pointer)
		{
			continue;
		}
		sizes[i]   = webglArrays[i].size * WebGL_TypeSize(webglArrays[i].type);
		offsets[i] = stride;
		stride    += (sizes[i] + 3) & ~3;
	}
	if (!stride)
	{
		return;
	}

	need = (size_t)stride * numVerts;
	if (need > webglScratchSize)
	{
		webglScratchSize = need * 2;
		webglScratch     = realloc(webglScratch, webglScratchSize);
	}

	for (i = 0; i < WEBGL_ARRAYS; i++)
	{
		const byte *src;

		if (!webglArrays[i].enabled || !webglArrays[i].pointer)
		{
			continue;
		}
		src = webglArrays[i].pointer;
		dst = webglScratch + offsets[i];
		for (v = 0; v < numVerts; v++)
		{
			Com_Memcpy(dst, src, sizes[i]);
			src += webglArrays[i].stride;
			dst += stride;
		}

		switch (i)
		{
		case A_VERTEX:
			glVertexPointer(webglArrays[i].size, webglArrays[i].type, stride, webglScratch + offsets[i]);
			break;
		case A_COLOR:
			glColorPointer(webglArrays[i].size, webglArrays[i].type, stride, webglScratch + offsets[i]);
			break;
		case A_NORMAL:
			glNormalPointer(webglArrays[i].type, stride, webglScratch + offsets[i]);
			break;
		default:
			glClientActiveTexture(GL_TEXTURE0 + (i - A_TEXCOORD0));
			glTexCoordPointer(webglArrays[i].size, webglArrays[i].type, stride, webglScratch + offsets[i]);
			break;
		}
	}
	glClientActiveTexture(GL_TEXTURE0 + webglClientTMU);
}

void webgl_DrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices)
{
	int maxIndex = 0, i;

	if (count <= 0)
	{
		return;
	}

	if (type == GL_UNSIGNED_SHORT)
	{
		const unsigned short *idx = (const unsigned short *)indices;
		for (i = 0; i < count; i++)
		{
			if (idx[i] > maxIndex)
			{
				maxIndex = idx[i];
			}
		}
	}
	else
	{
		const unsigned int *idx = (const unsigned int *)indices;
		for (i = 0; i < count; i++)
		{
			if ((int)idx[i] > maxIndex)
			{
				maxIndex = (int)idx[i];
			}
		}
	}

	WebGL_Interleave(maxIndex + 1);
	glDrawElements(mode, count, type, indices);
}

void webgl_DrawArrays(GLenum mode, GLint first, GLsizei count)
{
	if (count <= 0)
	{
		return;
	}
	WebGL_Interleave(first + count);
	glDrawArrays(mode, first, count);
}

#endif // __EMSCRIPTEN__
