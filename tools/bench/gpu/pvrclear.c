/* Minimal pvr EGL/GLES2 client: create an EGL context, clear an FBO, finish,
 * exit.  Session 93.
 *
 * Purpose: a *controllable* healthy client for the bridge-ioctl A/B.  A real
 * compositor (catacomb) must not be closed or killed (trap 472), so the arm to
 * compare against the wedged compositor is a client we can start and stop at
 * will.  This is the sequence tools/bench/gpu/pvr-wpe-path.py proves on the SGX,
 * in C, and it uses the same dlopen approach so it needs no link-time EGL/GLES
 * (the units tree has no musl EGL stubs; the probes that work all dlopen).
 *
 * Build for the unit (musl):
 *   $MUSL_CC -O2 -Wall -o pvrclear pvrclear.c -ldl
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>

typedef void *(*getproc_t)(const char *);
typedef unsigned int EGLenum;
typedef void *EGLDisplay, *EGLConfig, *EGLContext, *EGLSurface;
typedef int EGLint;

#define EGL_NO_DISPLAY      ((EGLDisplay)0)
#define EGL_NO_CONTEXT      ((EGLContext)0)
#define EGL_NO_SURFACE      ((EGLSurface)0)
#define EGL_DEFAULT_DISPLAY ((void *)0)
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD

#define EGL_SURFACE_TYPE    0x3033
#define EGL_PBUFFER_BIT     0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT  0x0004
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API   0x30A0
#define EGL_NONE            0x3038

#define GL_TEXTURE_2D        0x0DE1
#define GL_RGBA              0x1908
#define GL_UNSIGNED_BYTE     0x1401
#define GL_FRAMEBUFFER       0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_COLOR_BUFFER_BIT  0x4000
#define GL_NO_ERROR          0

typedef EGLDisplay (*fn_gpd)(EGLint, void *, const EGLint *);
typedef EGLint (*fn_init)(EGLDisplay, EGLint *, EGLint *);
typedef EGLint (*fn_bindapi)(EGLint);
typedef EGLint (*fn_choose)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
typedef EGLContext (*fn_ctx)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
typedef EGLint (*fn_makecurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
typedef EGLint (*fn_terminate)(EGLDisplay);
typedef EGLint (*fn_geterr)(void);

static void *sym(void *h, const char *n)
{
    void *p = dlsym(h, n);
    if (!p)
        fprintf(stderr, "missing symbol %s\n", n);
    return p;
}

int main(void)
{
    void *egl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!egl) { fprintf(stderr, "dlopen libEGL: %s\n", dlerror()); return 1; }
    void *gl = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
    if (!gl) { fprintf(stderr, "dlopen libGLESv2: %s\n", dlerror()); return 1; }

    fn_gpd gpd = (fn_gpd)sym(egl, "eglGetPlatformDisplay");
    if (!gpd) {
        getproc_t gp = (getproc_t)sym(egl, "eglGetProcAddress");
        if (gp) gpd = (fn_gpd)gp("eglGetPlatformDisplayEXT");
    }
    fn_init init = (fn_init)sym(egl, "eglInitialize");
    fn_bindapi bindapi = (fn_bindapi)sym(egl, "eglBindAPI");
    fn_choose choose = (fn_choose)sym(egl, "eglChooseConfig");
    fn_ctx mkctx = (fn_ctx)sym(egl, "eglCreateContext");
    fn_makecurrent mkcur = (fn_makecurrent)sym(egl, "eglMakeCurrent");
    fn_terminate term = (fn_terminate)sym(egl, "eglTerminate");
    fn_geterr gerr = (fn_geterr)sym(egl, "eglGetError");
    if (!gpd || !init || !bindapi || !choose || !mkctx || !mkcur || !term || !gerr)
        return 1;

    void (*genTex)(int, unsigned int *) = (void (*)(int, unsigned int *))sym(gl, "glGenTextures");
    void (*bindTex)(unsigned int, unsigned int) = (void (*)(unsigned int, unsigned int))sym(gl, "glBindTexture");
    void (*texImage)(unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void *) =
        (void (*)(unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void *))sym(gl, "glTexImage2D");
    void (*genFb)(int, unsigned int *) = (void (*)(int, unsigned int *))sym(gl, "glGenFramebuffers");
    void (*bindFb)(unsigned int, unsigned int) = (void (*)(unsigned int, unsigned int))sym(gl, "glBindFramebuffer");
    void (*fbTex)(unsigned int, unsigned int, unsigned int, unsigned int, int) =
        (void (*)(unsigned int, unsigned int, unsigned int, unsigned int, int))sym(gl, "glFramebufferTexture2D");
    unsigned int (*checkFb)(unsigned int) = (unsigned int (*)(unsigned int))sym(gl, "glCheckFramebufferStatus");
    void (*clearColor)(float, float, float, float) = (void (*)(float, float, float, float))sym(gl, "glClearColor");
    void (*clear)(unsigned int) = (void (*)(unsigned int))sym(gl, "glClear");
    void (*finish)(void) = (void (*)(void))sym(gl, "glFinish");
    unsigned int (*glErr)(void) = (unsigned int (*)(void))sym(gl, "glGetError");
    if (!genTex || !clear || !finish)
        return 1;

    EGLDisplay dpy = gpd(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (dpy == EGL_NO_DISPLAY) {
        fprintf(stderr, "eglGetPlatformDisplayEXT failed: 0x%x\n", gerr());
        return 1;
    }
    EGLint major = 0, minor = 0;
    if (!init(dpy, &major, &minor)) {
        fprintf(stderr, "eglInitialize failed: 0x%x\n", gerr());
        return 1;
    }
    printf("EGL %d.%d\n", major, minor);
    bindapi(EGL_OPENGL_ES_API);

    EGLint cfg_attr[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
                          EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
                          EGL_NONE };
    EGLConfig cfg = NULL;
    EGLint n = 0;
    if (!choose(dpy, cfg_attr, &cfg, 1, &n) || n < 1) {
        fprintf(stderr, "eglChooseConfig n=%d: 0x%x\n", n, gerr());
        return 1;
    }
    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLContext ctx = mkctx(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (ctx == EGL_NO_CONTEXT) {
        fprintf(stderr, "eglCreateContext failed: 0x%x\n", gerr());
        return 1;
    }
    if (!mkcur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        fprintf(stderr, "eglMakeCurrent failed: 0x%x\n", gerr());
        return 1;
    }

    unsigned int fb = 0, tex = 0;
    genTex(1, &tex);
    bindTex(GL_TEXTURE_2D, tex);
    texImage(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    genFb(1, &fb);
    bindFb(GL_FRAMEBUFFER, fb);
    fbTex(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    unsigned int st = checkFb(GL_FRAMEBUFFER);
    clearColor(0, 1, 0, 1);
    clear(GL_COLOR_BUFFER_BIT);
    finish();
    unsigned int ge = glErr();
    printf("FBO=0x%x (complete=0x%x) clear_err=0x%x\n", st, GL_FRAMEBUFFER_COMPLETE, ge);

    int iters = getenv("PVRCLEAR_ITERS") ? atoi(getenv("PVRCLEAR_ITERS")) : 30;
    for (int i = 0; i < iters; i++) {
        clearColor((float)(i & 1), 1, 0, 1);
        clear(GL_COLOR_BUFFER_BIT);
        finish();
    }

    mkcur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    term(dpy);
    printf("RESULT: %s\n",
           (st == GL_FRAMEBUFFER_COMPLETE && ge == GL_NO_ERROR) ? "PASS" : "FAIL");
    return (st == GL_FRAMEBUFFER_COMPLETE && ge == GL_NO_ERROR) ? 0 : 2;
}
