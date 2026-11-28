






#ifndef LUMINA_COMPAT_EGL_EGL_H
#define LUMINA_COMPAT_EGL_EGL_H

#include <stdint.h>

typedef int32_t  EGLint;
typedef uint32_t EGLBoolean;
typedef uint32_t EGLenum;
typedef int32_t  EGLAttrib;

typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef void *EGLClientBuffer;
typedef void *EGLNativeDisplayType;
typedef void *EGLNativePixmapType;
typedef void *EGLNativeWindowType;
typedef void (*__eglMustCastToProperFunctionPointerType)(void);

#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)

#endif
