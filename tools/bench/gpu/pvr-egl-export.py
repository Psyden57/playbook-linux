#!/usr/bin/env python3
"""
The one question left for RenderTargetTexture: does the pvr EGL export a
dma-buf from a GL texture, in a REAL config/context?

WPE's AcceleratedSurface::SwapChain picks RenderTargetTexture only for a
Surfaceless display; for GBM it picks RenderTargetEGLImage (the by-plane path
that returns -1 here).  But the pvr GBM display advertises
EGL_MESA_image_dma_buf_export, which is RenderTargetTexture's requirement.

Earlier this export segfaulted -- but that probe used a CONFIGLESS surfaceless
context.  Here it runs on the pvr GBM display with a real config, i.e. as close
to the compositor's own setup as a probe can get.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint
LL = ctypes.c_uint64

gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]; gbm.gbm_create_device.restype = P

egl = ctypes.CDLL("libEGL.so.1")
egl.eglGetProcAddress.restype = P
egl.eglGetProcAddress.argtypes = [ctypes.c_char_p]


def pr(n):
    return egl.eglGetProcAddress(n.encode())


def fn(a, r, *t):
    return ctypes.CFUNCTYPE(r, *t)(a)


gpd = fn(pr("eglGetPlatformDisplay"), P, I, P, ctypes.POINTER(I))
ini = fn(pr("eglInitialize"), I, P, ctypes.POINTER(I), ctypes.POINTER(I))
qc = fn(pr("eglQueryString"), ctypes.c_char_p, P, I)
cc = fn(pr("eglChooseConfig"), I, P, ctypes.POINTER(I), ctypes.POINTER(P), I, ctypes.POINTER(I))
ec = fn(pr("eglCreateContext"), P, P, P, P, ctypes.POINTER(I))
mc = fn(pr("eglMakeCurrent"), I, P, P, P, P)
bapi = fn(pr("eglBindAPI"), I, I)
ci = fn(pr("eglCreateImage"), P, P, P, U, P, ctypes.POINTER(I))
ge = fn(pr("eglGetError"), I)
q = fn(pr("eglExportDMABUFImageQueryMESA"), I, P, P,
       ctypes.POINTER(I), ctypes.POINTER(I), ctypes.POINTER(LL))
ex = fn(pr("eglExportDMABUFImageMESA"), I, P, P,
        ctypes.POINTER(I), ctypes.POINTER(I), ctypes.POINTER(I))

EGL_PLATFORM_GBM_MESA = 0x31D7
EGL_GL_TEXTURE_2D = 0x30B1
EGL_NONE = 0x3038
EGL_OPENGL_ES_API = 0x30A0
EGL_CONTEXT_CLIENT_VERSION = 0x3098
EGL_RENDERABLE_TYPE = 0x3040
EGL_OPENGL_ES2_BIT = 0x0004

gles = ctypes.CDLL("libGLESv2.so.2")
gles.glGenTextures.argtypes = [I, ctypes.POINTER(U)]
gles.glBindTexture.argtypes = [U, U]
gles.glTexImage2D.argtypes = [U, I, I, I, I, I, U, U, P]
gles.glGetError.restype = U
gles.glFinish.restype = None

W = H = 64

fd_pvr = os.open("/dev/dri/renderD129", os.O_RDWR | os.O_CLOEXEC)
dev = gbm.gbm_create_device(fd_pvr)
d = gpd(EGL_PLATFORM_GBM_MESA, dev, None)
m, n = I(), I()
ini(d, ctypes.byref(m), ctypes.byref(n))
bapi(EGL_OPENGL_ES_API)
cfg = P(); cnt = I()
cc(d, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg), 1, ctypes.byref(cnt))
ctx = ec(d, cfg, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
print(f"display: pvr GBM  config={cnt.value} ctx={hex(ctx or 0)} current={mc(d, None, None, ctx)}")
if not ctx:
    sys.exit(1)

tex = U(0)
gles.glGenTextures(1, ctypes.byref(tex))
gles.glBindTexture(0x0DE1, tex.value)
gles.glTexImage2D(0x0DE1, 0, 0x1908, W, H, 0, 0x1908, 0x1401, None)
gles.glFinish()
print(f"texture {tex.value} allocated, glGetError=0x{gles.glGetError():x}")

img = ci(d, ctx, EGL_GL_TEXTURE_2D, P(tex.value), None)
print(f"eglCreateImage(EGL_GL_TEXTURE_2D) -> {hex(img or 0)} err=0x{ge():x}")
if not img:
    sys.exit(1)

fourcc = I(0); planes = I(0); mod = LL(0)
rc = q(d, img, ctypes.byref(fourcc), ctypes.byref(planes), ctypes.byref(mod))
print(f"query rc={rc} fourcc=0x{fourcc.value:08x} planes={planes.value} modifier=0x{mod.value:x}")
if not rc or planes.value < 1 or planes.value > 4:
    sys.exit(1)

fds = (I * planes.value)(); st = (I * planes.value)(); of = (I * planes.value)()
print("calling eglExportDMABUFImageMESA ...", flush=True)
rc = ex(d, img, fds, st, of)
print(f"*** export rc={rc} err=0x{ge():x} ***")
if rc:
    for i in range(planes.value):
        sz = os.fstat(fds[i]).st_size if fds[i] >= 0 else -1
        print(f"   plane {i}: fd={fds[i]} stride={st[i]} offset={of[i]} fstat_size={sz}")
    print("\n*** RENDER TARGET TEXTURE IS VIABLE: the pvr EGL exports a dma-buf ***")
else:
    print("\n*** export refused ***")
