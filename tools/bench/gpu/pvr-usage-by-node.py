#!/usr/bin/env python3
"""
Does the shipped DDK create an EXPORTABLE buffer when told it is SCANOUT?

Session 89 disassembled PVRDRIBufferCreate in the shipped
libpvr_dri_support.so.1.17.4948957 and found two entry shapes:

  ldr  fp, [r6, #8]        ; screen->is_secondary (0 on the primary node)
  cmp.w fp, #0 ; beq 5d54
  tst.w sl, #7 ; bne 5d8e  ; `use` SHARE|SCANOUT|CURSOR -> dbm path (exportable)
  ...
  5d54: tst.w sl, #6 ; bne 5e84   ; SECONDARY node only

So on the primary node (card1) a SHARE bit must reach the dbm path; on a render
node it is unreachable.  Mesa always sets __DRI_IMAGE_USE_SHARE (=1) for its GBM
images, so the dd-mum question is whether the DDK sees it.

This probe drives the DRI image path directly, through the same libEGL the
compositor uses, and reports handle/fd per node and per usage.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32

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
ge = fn(pr("eglGetError"), I)

# EGL_MESA_image_dma_buf_export is present on this stack (session 89).
print("EGL_MESA_image_dma_buf_export:",
      "EGL_MESA_image_dma_buf_export" in (qc(None, 0x3055) or b"").decode())

gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]; gbm.gbm_create_device.restype = P
gbm.gbm_bo_create.argtypes = [P, U, U, U, U]; gbm.gbm_bo_create.restype = P
gbm.gbm_bo_get_fd.argtypes = [P]; gbm.gbm_bo_get_fd.restype = I
gbm.gbm_bo_get_fd_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_fd_for_plane.restype = I
gbm.gbm_bo_get_stride.argtypes = [P]; gbm.gbm_bo_get_stride.restype = U
gbm.gbm_bo_get_plane_count.argtypes = [P]; gbm.gbm_bo_get_plane_count.restype = I


class Handle(ctypes.Union):
    _fields_ = [("ptr", P), ("s32", ctypes.c_int32), ("u32", U),
                ("s64", ctypes.c_int64), ("u64", ctypes.c_uint64)]


gbm.gbm_bo_get_handle_for_plane.argtypes = [P, I]
gbm.gbm_bo_get_handle_for_plane.restype = Handle

SCANOUT = 1 << 0
CURSOR = 1 << 1
RENDERING = 1 << 2
WRITE = 1 << 3
LINEAR = 1 << 4

for node in ("/dev/dri/card1", "/dev/dri/renderD129"):
    print(f"\n=== {node}")
    fd = os.open(node, os.O_RDWR | os.O_CLOEXEC)
    dev = gbm.gbm_create_device(fd)
    if not dev:
        print("  gbm_create_device FAILED"); os.close(fd); continue
    for usage in (SCANOUT, SCANOUT | WRITE, RENDERING, RENDERING | SCANOUT,
                  LINEAR | SCANOUT, RENDERING | LINEAR | SCANOUT):
        bo = gbm.gbm_bo_create(dev, 64, 64, 0x34325241, usage)
        if not bo:
            print(f"  usage=0x{usage:02x} -> create FAILED"); continue
        print(f"  usage=0x{usage:02x} planes={gbm.gbm_bo_get_plane_count(bo)} "
              f"fd={gbm.gbm_bo_get_fd(bo)} fd0={gbm.gbm_bo_get_fd_for_plane(bo,0)} "
              f"handle=0x{gbm.gbm_bo_get_handle_for_plane(bo,0).u32:08x} "
              f"stride={gbm.gbm_bo_get_stride(bo)}")
    os.close(fd)
print("\nDONE")
