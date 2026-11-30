#!/usr/bin/env python3
"""
Go/no-go: can the pvr stack consume an EXPORTABLE dumb buffer?

The gnome: PVRDRIBufferGetHandle/GetFd forward to libdbm (disassembly, session
89), and libdbm allocates with DRM_IOCTL_MODE_CREATE_DUMB + drmPrimeHandleToFD
(dbm.c:441/333) -- the path that already works for the whole desktop.  GBM's
image path instead calls PVRSRVAllocDeviceMem, which produces NO dbm object, so
the getters return -1.

So: make the buffer exportable ourselves (dumb + PRIME), then ask whether
  (a) gbm_bo_import(fd) succeeds on the pvr node, and
  (b) EGL can wrap that fd as a pvr image (EGL_LINUX_DMA_BUF_EXT).

If both work, routing Mesa's GBM pvr image allocation through the dumb/PRIME
path is a real fix.  If they do not, the GBM route is closed.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32
LL = ctypes.c_uint64

drm = ctypes.CDLL("libdrm.so.2")


class CreateDumb(ctypes.Structure):
    _fields_ = [("height", U), ("width", U), ("bpp", U),
                ("flags", U), ("handle", U), ("pitch", U), ("size", LL)]


drm.drmIoctl.argtypes = [I, ctypes.c_ulong, P]
drm.drmIoctl.restype = I
drm.drmPrimeHandleToFD.argtypes = [I, U, U, ctypes.POINTER(I)]
drm.drmPrimeHandleToFD.restype = I

DRM_IOCTL_MODE_CREATE_DUMB = 0xc02064b2

W = H = 64
BPP = 32

print("=== 1. allocate an exportable dumb buffer on the pvr primary node")
fd_card1 = os.open("/dev/dri/card1", os.O_RDWR | os.O_CLOEXEC)
arg = CreateDumb(H, W, BPP, 0, 0, 0, 0)
rc = drm.drmIoctl(fd_card1, DRM_IOCTL_MODE_CREATE_DUMB, ctypes.byref(arg))
print(f"  CREATE_DUMB rc={rc} handle={arg.handle} pitch={arg.pitch} size={arg.size}")
if rc != 0:
    print("  FAIL cannot create dumb on card1"); sys.exit(1)

outfd = I(-1)
rc = drm.drmPrimeHandleToFD(fd_card1, arg.handle, os.O_RDWR | os.O_CLOEXEC,
                            ctypes.byref(outfd))
print(f"  drmPrimeHandleToFD rc={rc} fd={outfd.value}")
if rc != 0 or outfd.value < 0:
    print("  FAIL no PRIME fd"); sys.exit(1)
prime_fd = outfd.value
st = os.fstat(prime_fd)
print(f"  prime fd stat: size={st.st_size}")

print("\n=== 2. can the pvr GBM import that fd?")
gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]; gbm.gbm_create_device.restype = P
gbm.gbm_bo_import.argtypes = [P, U, P, U]; gbm.gbm_bo_import.restype = P
gbm.gbm_bo_get_fd.argtypes = [P]; gbm.gbm_bo_get_fd.restype = I
gbm.gbm_bo_get_stride.argtypes = [P]; gbm.gbm_bo_get_stride.restype = U


class Handle(ctypes.Union):
    _fields_ = [("ptr", P), ("s32", ctypes.c_int32), ("u32", U),
                ("s64", ctypes.c_int64), ("u64", ctypes.c_uint64)]


gbm.gbm_bo_get_handle_for_plane.argtypes = [P, I]
gbm.gbm_bo_get_handle_for_plane.restype = Handle


class ImportFd(ctypes.Structure):
    _fields_ = [("fd", I), ("width", U), ("height", U), ("stride", U), ("format", U)]


GBM_BO_IMPORT_FD = 0x0003
GBM_FORMAT_ARGB8888 = 0x34325241

fd_r129 = os.open("/dev/dri/renderD129", os.O_RDWR | os.O_CLOEXEC)
dev = gbm.gbm_create_device(fd_r129)
imp = ImportFd(os.dup(prime_fd), W, H, arg.pitch, GBM_FORMAT_ARGB8888)
bo = gbm.gbm_bo_import(dev, GBM_BO_IMPORT_FD, ctypes.byref(imp), 4)
if bo:
    h = gbm.gbm_bo_get_handle_for_plane(bo, 0)
    back = gbm.gbm_bo_get_fd(bo)
    print(f"  gbm_bo_import OK   handle=0x{h.u32:08x}  re-export fd={back}  "
          f"stride={gbm.gbm_bo_get_stride(bo)}")
else:
    print("  gbm_bo_import FAILED")

print("\n=== 3. can pvr EGL wrap the fd as an image? (EGL_LINUX_DMA_BUF_EXT)")
egl = ctypes.CDLL("libEGL.so.1")
egl.eglGetProcAddress.restype = P
egl.eglGetProcAddress.argtypes = [ctypes.c_char_p]


def pr(n):
    return egl.eglGetProcAddress(n.encode())


def fn(a, r, *t):
    return ctypes.CFUNCTYPE(r, *t)(a)


gpd = fn(pr("eglGetPlatformDisplay"), P, I, P, ctypes.POINTER(I))
ini = fn(pr("eglInitialize"), I, P, ctypes.POINTER(I), ctypes.POINTER(I))
cc = fn(pr("eglCreateContext"), P, P, P, P, ctypes.POINTER(I))
mc = fn(pr("eglMakeCurrent"), I, P, P, P, P)
ci = fn(pr("eglCreateImage"), P, P, P, ctypes.c_uint, P, ctypes.POINTER(I))
ge = fn(pr("eglGetError"), I)
bapi = fn(pr("eglBindAPI"), I, I)

EGL_LINUX_DMA_BUF_EXT = 0x3270
EGL_LINUX_DRM_FOURCC_EXT = 0x3271
EGL_DMA_BUF_PLANE0_FD_EXT = 0x3272
EGL_DMA_BUF_PLANE0_OFFSET_EXT = 0x3273
EGL_DMA_BUF_PLANE0_PITCH_EXT = 0x3274
EGL_WIDTH, EGL_HEIGHT = 0x3057, 0x3056
EGL_NONE = 0x3038

d = gpd(0x31DD, None, None)   # EGL_PLATFORM_SURFACELESS_MESA
m, n = I(), I()
ini(d, ctypes.byref(m), ctypes.byref(n))
bapi(0x30A0)
ctx = cc(d, None, None, (I * 3)(0x3098, 2, EGL_NONE))
print(f"  surfaceless context current: {mc(d, None, None, ctx)}")

# Use a fresh dup: EGL takes ownership of the fd.
img = ci(d, ctx, EGL_LINUX_DMA_BUF_EXT, P(0),
         (I * 13)(EGL_WIDTH, W, EGL_HEIGHT, H,
                  EGL_LINUX_DRM_FOURCC_EXT, GBM_FORMAT_ARGB8888,
                  EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(prime_fd),
                  EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
                  EGL_DMA_BUF_PLANE0_PITCH_EXT, arg.pitch,
                  EGL_NONE))
if img:
    print(f"  eglCreateImage(DMA_BUF) OK -> {img:#x}  ** pvr can consume it **")
else:
    print(f"  eglCreateImage(DMA_BUF) FAILED err=0x{ge():x}")

print("\nDONE")
