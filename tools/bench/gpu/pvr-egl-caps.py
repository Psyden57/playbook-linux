#!/usr/bin/env python3
"""
Does the pvr EGL export a dma-buf BY PLANE, and can pvr import one?

Decision inputs for the two remaining WebKit routes:

  * RenderTargetEGLImage (what Kumo gets today: GBM -> gbm_bo_get_fd_for_plane)
  * RenderTargetTexture    (needs eglExportDMABUFImageMESA, NOT by plane)

Session 89 established that the by-plane GBM route is closed on this stack:
pvr's on-render-node guard refuses every non-RENDERING usage
("PVRDRIPlaneCreate: Cannot create display buffer without a display device"),
and RENDERING buffers come back with fd=-1 / handle=0xffffffff.

So the question this probe answers is whether the OTHER export exists.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint
LL = ctypes.c_uint64


class Handle(ctypes.Union):
    _fields_ = [("ptr", P), ("s32", ctypes.c_int32), ("u32", U),
                ("s64", ctypes.c_int64), ("u64", ctypes.c_uint64)]


gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]; gbm.gbm_create_device.restype = P
gbm.gbm_bo_create.argtypes = [P, U, U, U, U]; gbm.gbm_bo_create.restype = P
gbm.gbm_bo_get_fd_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_fd_for_plane.restype = I
gbm.gbm_bo_get_handle_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_handle_for_plane.restype = Handle
gbm.gbm_bo_get_stride_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_stride_for_plane.restype = U
gbm.gbm_bo_get_offset.argtypes = [P, I]; gbm.gbm_bo_get_offset.restype = U
gbm.gbm_bo_get_format.argtypes = [P]; gbm.gbm_bo_get_format.restype = U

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
di = fn(pr("eglDestroyImage"), I, P, P)
ge = fn(pr("eglGetError"), I)

EGL_PLATFORM_GBM_MESA = 0x31D7
EGL_LINUX_DMA_BUF_EXT = 0x3270
EGL_LINUX_DRM_FOURCC_EXT = 0x3271
EGL_DMA_BUF_PLANE0_FD_EXT = 0x3272
EGL_DMA_BUF_PLANE0_OFFSET_EXT = 0x3273
EGL_DMA_BUF_PLANE0_PITCH_EXT = 0x3274
EGL_WIDTH = 0x3057
EGL_HEIGHT = 0x3056
EGL_NONE = 0x3038
EGL_OPENGL_ES_API = 0x30A0
EGL_CONTEXT_CLIENT_VERSION = 0x3098
EGL_RENDERABLE_TYPE = 0x3040
EGL_OPENGL_ES2_BIT = 0x0004
EGL_GL_TEXTURE_2D = 0x30B1

W = H = 64

# --- 1. a RENDERING BO on the pvr render node -------------------------------
fd_r = os.open("/dev/dri/renderD129", os.O_RDWR | os.O_CLOEXEC)
dev = gbm.gbm_create_device(fd_r)
bo = gbm.gbm_bo_create(dev, W, H, 0x34325241, 4)   # RENDERING
if not bo:
    print("FAIL gbm_bo_create RENDERING"); sys.exit(1)

d = gpd(EGL_PLATFORM_GBM_MESA, dev, None)
m, n = I(), I()
ini(d, ctypes.byref(m), ctypes.byref(n))
ext = (qc(d, 0x3055) or b"").decode()
print("=== pvr GBM display extensions")
for e in ("EGL_MESA_image_dma_buf_export", "EGL_EXT_image_dma_buf_import",
          "EGL_KHR_image_base", "EGL_WL_bind_wayland_display"):
    print(f"   {e:34s} {'YES' if e in ext else 'NO'}")

bapi(EGL_OPENGL_ES_API)
cfg = P(); cnt = I()
cc(d, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg), 1, ctypes.byref(cnt))
ctx = ec(d, cfg, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
print(f"   config={cnt.value} ctx={hex(ctx or 0)} current={mc(d, None, None, ctx)}")

# --- 2. the BY-PLANE export the GBM path uses -------------------------------
print("\n=== by-plane export (RenderTargetEGLImage's route)")
print(f"   fd_for_plane(0) = {gbm.gbm_bo_get_fd_for_plane(bo, 0)}")
print(f"   handle_for_plane(0) = 0x{gbm.gbm_bo_get_handle_for_plane(bo, 0).u32:08x}")

# --- 3. wrap the BO's memory as an EGL image and export it ------------------
print("\n=== EGL image from the BO (the route Mesa's export path would take)")
s = gbm.gbm_bo_get_stride_for_plane(bo, 0)
off = gbm.gbm_bo_get_offset(bo, 0)
fmt = gbm.gbm_bo_get_format(bo)
print(f"   stride={s} offset={off} format=0x{fmt:08x}")

# We cannot get the fd, so try importing by the handle we were refused.
img = ci(d, ctx, EGL_LINUX_DMA_BUF_EXT, P(0),
         (I * 13)(EGL_WIDTH, W, EGL_HEIGHT, H,
                  EGL_LINUX_DRM_FOURCC_EXT, fmt,
                  EGL_DMA_BUF_PLANE0_FD_EXT, -1,   # deliberately invalid
                  EGL_DMA_BUF_PLANE0_OFFSET_EXT, off,
                  EGL_DMA_BUF_PLANE0_PITCH_EXT, s,
                  EGL_NONE))
print(f"   eglCreateImage(fd=-1) -> {hex(img or 0)} err=0x{ge():x} (negative control)")

print("\nDONE")
