#!/usr/bin/env python3
"""
The composition path, end to end: omapdrm dumb buffer -> dmabuf -> pvr EGL
import -> GL render into it -> read back.

This is what the desktop does (libdbm allocates on an omapdrm-style node and
exports PRIME handles; the pvr driver imports the dma-buf).  If GL can render
into an IMPORTED buffer on the pvr node, then WebKit does not need pvr to
*allocate* exportable buffers at all -- it needs the buffer to come from a node
that supports dumb, imported into pvr.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32
LL = ctypes.c_uint64

drm = ctypes.CDLL("libdrm.so.2")


class CD(ctypes.Structure):
    _fields_ = [("height", U), ("width", U), ("bpp", U), ("flags", U),
                ("handle", U), ("pitch", U), ("size", LL)]


drm.drmIoctl.argtypes = [I, ctypes.c_ulong, P]; drm.drmIoctl.restype = I
drm.drmPrimeHandleToFD.argtypes = [I, U, U, ctypes.POINTER(I)]
drm.drmPrimeHandleToFD.restype = I

W = H = 64
fd_c0 = os.open("/dev/dri/card0", os.O_RDWR | os.O_CLOEXEC)
a = CD(H, W, 32, 0, 0, 0, 0)
assert drm.drmIoctl(fd_c0, 0xc02064b2, ctypes.byref(a)) == 0
out = I(-1)
assert drm.drmPrimeHandleToFD(fd_c0, a.handle, os.O_RDWR | os.O_CLOEXEC, ctypes.byref(out)) == 0
dmabuf = out.value
print(f"omapdrm dumb: handle={a.handle} pitch={a.pitch} size={a.size} dmabuf_fd={dmabuf}")

egl = ctypes.CDLL("libEGL.so.1")
egl.eglGetProcAddress.restype = P
egl.eglGetProcAddress.argtypes = [ctypes.c_char_p]


def pr(n):
    return egl.eglGetProcAddress(n.encode())


def fn(addr, r, *t):
    return ctypes.CFUNCTYPE(r, *t)(addr)


gpd = fn(pr("eglGetPlatformDisplay"), P, I, P, ctypes.POINTER(I))
ini = fn(pr("eglInitialize"), I, P, ctypes.POINTER(I), ctypes.POINTER(I))
qc = fn(pr("eglQueryString"), ctypes.c_char_p, P, I)
cc = fn(pr("eglCreateContext"), P, P, P, P, ctypes.POINTER(I))
mc = fn(pr("eglMakeCurrent"), I, P, P, P, P)
ci = fn(pr("eglCreateImage"), P, P, P, ctypes.c_uint, P, ctypes.POINTER(I))
ge = fn(pr("eglGetError"), I)
bapi = fn(pr("eglBindAPI"), I, I)
di = fn(pr("eglDestroyImage"), I, P, P)

EGL_LINUX_DMA_BUF_EXT = 0x3270
EGL_LINUX_DRM_FOURCC_EXT = 0x3271
EGL_DMA_BUF_PLANE0_FD_EXT = 0x3272
EGL_DMA_BUF_PLANE0_OFFSET_EXT = 0x3273
EGL_DMA_BUF_PLANE0_PITCH_EXT = 0x3274
EGL_WIDTH, EGL_HEIGHT, EGL_NONE = 0x3057, 0x3056, 0x3038
EGL_GL_TEXTURE_2D = 0x30B1

d = gpd(0x31DD, None, None)
m, n = I(), I()
ini(d, ctypes.byref(m), ctypes.byref(n))
print("ext has EXT_image_dma_buf_import:",
      "EGL_EXT_image_dma_buf_import" in (qc(d, 0x3055) or b"").decode())
bapi(0x30A0)
ctx = cc(d, None, None, (I * 3)(0x3098, 2, EGL_NONE))
ok = mc(d, None, None, ctx)
print(f"ctx={hex(ctx or 0)} current={ok}")
if not ok or not ctx:
    print("FAIL no context"); sys.exit(1)

img = ci(d, ctx, EGL_LINUX_DMA_BUF_EXT, P(0),
         (I * 13)(EGL_WIDTH, W, EGL_HEIGHT, H,
                  EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,   # AR24
                  EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dmabuf),
                  EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
                  EGL_DMA_BUF_PLANE0_PITCH_EXT, a.pitch,
                  EGL_NONE))
print(f"eglCreateImage(DMA_BUF on pvr) -> {hex(img or 0)} err=0x{ge():x}")
if not img:
    sys.exit(1)

gles = ctypes.CDLL("libGLESv2.so.2")
gles.glGenTextures.argtypes = [I, ctypes.POINTER(U)]
gles.glBindTexture.argtypes = [U, U]
gles.glEGLImageTargetTexture2DOES.argtypes = [U, P]
gles.glGetError.restype = U
gles.glClearColor.argtypes = [ctypes.c_float] * 4
gles.glClear.argtypes = [U]
gles.glFinish.restype = None
gles.glReadPixels.argtypes = [I, I, I, I, U, U, P]

tex = U(0)
gles.glGenTextures(1, ctypes.byref(tex))
gles.glBindTexture(0x0DE1, tex.value)
gles.glEGLImageTargetTexture2DOES(0x0DE1, img)
print(f"glEGLImageTargetTexture2DOES err=0x{gles.glGetError():x}")

# Render: clear the imported buffer to green through an FBO.
gles.glGenFramebuffers.argtypes = [I, ctypes.POINTER(U)]
gles.glBindFramebuffer.argtypes = [U, U]
gles.glFramebufferTexture2D.argtypes = [U, U, U, U, I]
gles.glCheckFramebufferStatus.argtypes = [U]
gles.glCheckFramebufferStatus.restype = U
fbo = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fbo))
gles.glBindFramebuffer(0x8D40, fbo.value)
gles.glFramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, tex.value, 0)
st = gles.glCheckFramebufferStatus(0x8D40)
print(f"FBO status=0x{st:x} (complete=0x8cd5)")
gles.glClearColor(0.0, 1.0, 0.0, 1.0)
gles.glClear(0x4000)
gles.glFinish()
print(f"after clear err=0x{gles.glGetError():x}")

buf = (ctypes.c_ubyte * 4)()
gles.glReadPixels(0, 0, 1, 1, 0x1908, 0x1401, buf)
print(f"glReadPixels one texel = {list(buf)}   (expect ~[0,255,0,255])")
print("\nDONE")
