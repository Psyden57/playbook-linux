#!/usr/bin/env python3
"""
Why does eglCreateImage(EGL_LINUX_DMA_BUF_EXT) give EGL_BAD_MATCH on the pvr
display?  Ask the display directly which fourccs/modifiers it can import, then
try the import with each attribute form the spec allows.

EGL_EXT_image_dma_buf_import_modifiers adds
  eglQueryDmaBufFormatsEXT(display, max, formats, num)
  eglQueryDmaBufModifiersEXT(display, fourcc, max, mods, ext_only, num)
which is the implementation's own answer to "what can I import".  Compare that
list with what we pass; if AR24 is missing there, the BAD_MATCH is explained and
the fix is a different format, not a driver incapability.
"""
import ctypes
import os
import sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32
LL = ctypes.c_uint64

gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]
gbm.gbm_create_device.restype = P

egl = ctypes.CDLL("libEGL.so.1")
egl.eglGetProcAddress.restype = P
egl.eglGetProcAddress.argtypes = [ctypes.c_char_p]


def pr(n):
    a = egl.eglGetProcAddress(n.encode())
    return a


def fn(a, r, *t):
    return ctypes.CFUNCTYPE(r, *t)(a) if a else None


gpd = fn(pr("eglGetPlatformDisplay"), P, I, P, ctypes.POINTER(I))
ini = fn(pr("eglInitialize"), I, P, ctypes.POINTER(I), ctypes.POINTER(I))
qc = fn(pr("eglQueryString"), ctypes.c_char_p, P, I)
cc = fn(pr("eglChooseConfig"), I, P, ctypes.POINTER(I), ctypes.POINTER(P), I, ctypes.POINTER(I))
ec = fn(pr("eglCreateContext"), P, P, P, P, ctypes.POINTER(I))
mc = fn(pr("eglMakeCurrent"), I, P, P, P, P)
bapi = fn(pr("eglBindAPI"), I, I)
ci = fn(pr("eglCreateImage"), P, P, P, ctypes.c_uint, P, ctypes.POINTER(I))
ge = fn(pr("eglGetError"), I)

qf = fn(pr("eglQueryDmaBufFormatsEXT"), I, P, I, ctypes.POINTER(I), ctypes.POINTER(I))
qm = fn(pr("eglQueryDmaBufModifiersEXT"), I, P, I, I,
        ctypes.POINTER(LL), ctypes.POINTER(I), ctypes.POINTER(I))

EGL_PLATFORM_GBM_MESA = 0x31D7
EGL_LINUX_DMA_BUF_EXT = 0x3270
EGL_LINUX_DRM_FOURCC_EXT = 0x3271
EGL_DMA_BUF_PLANE0_FD_EXT = 0x3272
EGL_DMA_BUF_PLANE0_OFFSET_EXT = 0x3273
EGL_DMA_BUF_PLANE0_PITCH_EXT = 0x3274
EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT = 0x3443
EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT = 0x3444
EGL_WIDTH, EGL_HEIGHT, EGL_NONE = 0x3057, 0x3056, 0x3038
EGL_OPENGL_ES_API = 0x30A0
EGL_CONTEXT_CLIENT_VERSION = 0x3098
EGL_RENDERABLE_TYPE = 0x3040
EGL_OPENGL_ES2_BIT = 0x0004
EGL_IMAGE_PRESERVED_KHR = 0x30D2

FORMATS = {0x34325241: "AR24", 0x34324241: "AB24", 0x34325258: "XR24",
           0x32315241: "RA24", 0x32314241: "BA24", 0x36314752: "RG16",
           0x34325247: "GR24", 0x34324258: "XB24", 0x34325258: "XR24"}

node = "/dev/dri/renderD129"
fd = os.open(node, os.O_RDWR | os.O_CLOEXEC)
gdev = gbm.gbm_create_device(fd)
if not gdev:
    print("gbm_create_device failed")
    sys.exit(1)
d = gpd(EGL_PLATFORM_GBM_MESA, gdev, None)
m, n = I(), I()
if not ini(d, ctypes.byref(m), ctypes.byref(n)):
    print(f"eglInitialize failed 0x{ge():x}")
    sys.exit(1)

ext = (qc(d, 0x3055) or b"").decode()
print("=== display extensions (dma-buf related)")
for e in ext.split():
    if "dma_buf" in e or "dma-buf" in e or "dmabuf" in e.lower():
        print("   ", e)

print("\n=== eglQueryDmaBufFormatsEXT (what the display says it can import)")
if qf:
    big = (I * 64)()
    cnt = I(0)
    ok = qf(d, 64, big, ctypes.byref(cnt))
    print(f"   rc={ok} count={cnt.value}")
    for i in range(cnt.value):
        f = big[i]
        name = FORMATS.get(f, "?")
        line = f"   0x{f:08x} {name}"
        if qm:
            mods = (LL * 32)()
            ext_only = (I * 32)()
            mc2 = I(0)
            qm(d, f, 32, mods, ext_only, ctypes.byref(mc2))
            ms = ", ".join(f"0x{mods[j]:x}" for j in range(min(mc2.value, 4)))
            line += f"  modifiers({mc2.value}): {ms}"
        print(line)
else:
    print("   eglQueryDmaBufFormatsEXT NOT available (no import_modifiers ext)")

bapi(EGL_OPENGL_ES_API)
cfg = P(); c = I()
cc(d, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg), 1, ctypes.byref(c))
ctx = ec(d, cfg, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
print(f"\ncontext: configs={c.value} ctx={hex(ctx or 0)} current={mc(d, None, None, ctx)}")
if not ctx:
    sys.exit(1)


def try_import(label, attrs, oneshot=False):
    before = ge()
    img = ci(d, ctx, EGL_LINUX_DMA_BUF_EXT, P(0), attrs)
    err = ge()
    ok = bool(img)
    print(f"  {label:42s} -> {'OK ' if ok else 'FAIL'} err=0x{err:x}")
    return img, err


print("\n=== import attempts (fd is a real card1 dmabuf, 64x64, stride 256)")
# a tiny real dmabuf via card1 gbm so the fd is genuine and same-device
gbm.gbm_bo_create.argtypes = [P, U, U, U, U]; gbm.gbm_bo_create.restype = P
gbm.gbm_bo_get_fd_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_fd_for_plane.restype = I
gbm.gbm_bo_get_stride_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_stride_for_plane.restype = U
fd_c1 = os.open("/dev/dri/card1", os.O_RDWR | os.O_CLOEXEC)
dev_c1 = gbm.gbm_create_device(fd_c1)
bo = gbm.gbm_bo_create(dev_c1, 64, 64, 0x34325241, 4 | 1)
dfd = gbm.gbm_bo_get_fd_for_plane(bo, 0)
st = gbm.gbm_bo_get_stride_for_plane(bo, 0)
print(f"  (dmabuf fd={dfd} stride={st})")

def A(*vals):
    lst = []
    for v in vals:
        lst.append(v)
    lst.append(EGL_NONE)
    return (I * len(lst))(*lst)


# 1. minimal AR24, no pitch, no modifier
try_import("AR24 minimal", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0))

# 2. AR24 with pitch
try_import("AR24 + pitch", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, st))

# 3. AR24 + pitch + LINEAR modifier (modifier 0 = LINEAR)
try_import("AR24 + pitch + LINEAR modifier", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, st,
    EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, 0,
    EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, 0))

# 4. AR24 + pitch + IMAGE_PRESERVED
try_import("AR24 + pitch + PRESERVED", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, st,
    EGL_IMAGE_PRESERVED_KHR, 1))

# 5. AB24 (the format eglExportDMABUFImageQueryMESA reported)
try_import("AB24 + pitch", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34324241,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, st))

# 6. XR24 (X ignores alpha; the DDK may insist on it)
try_import("XR24 + pitch", A(
    EGL_WIDTH, 64, EGL_HEIGHT, 64,
    EGL_LINUX_DRM_FOURCC_EXT, 0x34325258,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(dfd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, st))

# 7. BGR-ish so the channel order becomes the variable
try_import("AR24 + pitch, from a renderD129 own BO", None) if False else None

print("\n=== the same import on the omapdrm node (CONTROL)")
fd_c0 = os.open("/dev/dri/card0", os.O_RDWR | os.O_CLOEXEC)
drm = ctypes.CDLL("libdrm.so.2")


class CD(ctypes.Structure):
    _fields_ = [("height", U), ("width", U), ("bpp", U), ("flags", U),
                ("handle", U), ("pitch", U), ("size", LL)]


drm.drmIoctl.argtypes = [I, ctypes.c_ulong, P]; drm.drmIoctl.restype = I
drm.drmPrimeHandleToFD.argtypes = [I, U, U, ctypes.POINTER(I)]
drm.drmPrimeHandleToFD.restype = I
a = CD(64, 64, 32, 0, 0, 0, 0)
rc = drm.drmIoctl(fd_c0, 0xc02064b2, ctypes.byref(a))
ofd = I(-1)
drm.drmPrimeHandleToFD(fd_c0, a.handle, os.O_RDWR | os.O_CLOEXEC, ctypes.byref(ofd))
print(f"  omapdrm dumb handle={a.handle} pitch={a.pitch} fd={ofd.value}")
# import it on the OMAP display: this is the control the session-89 probe lacked
gdev0 = gbm.gbm_create_device(fd_c0)
d0 = gpd(EGL_PLATFORM_GBM_MESA, gdev0, None)
m0, n0 = I(), I()
ok0 = ini(d0, ctypes.byref(m0), ctypes.byref(n0))
bapi(EGL_OPENGL_ES_API)
cfg0 = P(); c0 = I()
cc(d0, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg0), 1, ctypes.byref(c0))
ctx0 = ec(d0, cfg0, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
print(f"  omapdrm display init={ok0} configs={c0.value} ctx={hex(ctx0 or 0)} "
      f"current={mc(d0, None, None, ctx0) if ctx0 else 0}")
if ctx0:
    img = ci(d0, ctx0, EGL_LINUX_DMA_BUF_EXT, P(0), (I * 11)(
        EGL_WIDTH, 64, EGL_HEIGHT, 64,
        EGL_LINUX_DRM_FOURCC_EXT, 0x34325241,
        EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(ofd.value),
        EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
        EGL_DMA_BUF_PLANE0_PITCH_EXT, a.pitch, EGL_NONE))
    print(f"  omapdrm EGL import -> {'OK' if img else 'FAIL'} err=0x{ge():x}")

print("\nDONE")
