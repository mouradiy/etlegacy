/**
 * @file tr_webgl.h
 * @brief Client-side vertex array shim for the browser build.
 *
 * WebGL has no client-side vertex arrays, so Emscripten's GL emulation copies
 * them into a buffer for every draw. Its copy path for separate (planar)
 * arrays reuses stale data and sizes the copy by index count, which renders
 * the world black. We interleave the arrays ourselves right before each
 * draw, so the emulation always takes its simple, correct path.
 */
#ifndef TR_WEBGL_H
#define TR_WEBGL_H

#if defined(__EMSCRIPTEN__) && !defined(TR_WEBGL_IMPLEMENTATION)

void webgl_EnableClientState(GLenum array);
void webgl_DisableClientState(GLenum array);
void webgl_ClientActiveTexture(GLenum texture);
void webgl_VertexPointer(GLint size, GLenum type, GLsizei stride, const void *pointer);
void webgl_TexCoordPointer(GLint size, GLenum type, GLsizei stride, const void *pointer);
void webgl_ColorPointer(GLint size, GLenum type, GLsizei stride, const void *pointer);
void webgl_NormalPointer(GLenum type, GLsizei stride, const void *pointer);
void webgl_DrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices);
void webgl_DrawArrays(GLenum mode, GLint first, GLsizei count);

#define glEnableClientState   webgl_EnableClientState
#define glDisableClientState  webgl_DisableClientState
#define glClientActiveTexture webgl_ClientActiveTexture
#define glVertexPointer       webgl_VertexPointer
#define glTexCoordPointer     webgl_TexCoordPointer
#define glColorPointer        webgl_ColorPointer
#define glNormalPointer       webgl_NormalPointer
#define glDrawElements        webgl_DrawElements
#define glDrawArrays          webgl_DrawArrays

#endif

#endif // TR_WEBGL_H
