#!/usr/bin/env python3
"""
Which gbm_bo_create usage flags make the pvr GBM return an EXPORTABLE buffer?

Report 275 tested only GBM_BO_USE_RENDERING (0x4) and found
gbm_bo_get_fd_for_plane = -1 with no GEM handle (trap 366).  But Mesa's classic
drivers route GBM buffers that cannot be exported through a DUMB buffer instead,
and that route (CREATE_DUMB + drmPrimeHandleToFD) is exactly what libdbm uses
successfully for the desktop (report 271/285).

So sweep the usage flags -- including WRITE, which forces the dumb path in Mesa
-- and report fd/handle/handle_for_plane for each.
"""
import ctypes, os, sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32

gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]; gbm.gbm_create_device.restype = P
gbm.gbm_device_destroy.argtypes = [P]
gbm.gbm_bo_create.argtypes = [P, U, U, U, U]; gbm.gbm_bo_create.restype = P
gbm.gbm_bo_destroy.argtypes = [P]
gbm.gbm_bo_get_fd.argtypes = [P]; gbm.gbm_bo_get_fd.restype = I
gbm.gbm_bo_get_fd_for_plane.argtypes = [P, I]; gbm.gbm_bo_get_fd_for_plane.restype = I
gbm.gbm_bo_get_stride.argtypes = [P]; gbm.gbm_bo_get_stride.restype = U
gbm.gbm_bo_get_plane_count.argtypes = [P]; gbm.gbm_bo_get_plane_count.restype = I

class Handle(ctypes.Union):
    _fields_ = [("ptr", P), ("s32", ctypes.c_int32), ("u32", U),
                ("s64", ctypes.c_int64), ("u64", ctypes.c_uint64)]

gbm.gbm_bo_get_handle_for_plane.argtypes = [P, I]
gbm.gbm_bo_get_handle_for_plane.restype = Handle

drm = ctypes.CDLL("libdrm.so.2")
drm.drmPrimeHandleToFD.argtypes = [I, U, U, ctypes.POINTER(I)]
drm.drmPrimeHandleToFD.restype = I

AR24 = 0x34325241
AB24 = 0x34324241

# GBM_BO_USE_* (gbm.h)
SCANOUT   = 1 << 0   # 0x1
CURSOR    = 1 << 1   # 0x2
RENDERING = 1 << 2   # 0x4
WRITE     = 1 << 3   # 0x8
LINEAR    = 1 << 4   # 0x10

COMBOS = [
    ("rendering",             RENDERING),
    ("write",                 WRITE),
    ("linear",                LINEAR),
    ("write|linear",          WRITE | LINEAR),
    ("rendering|write",       RENDERING | WRITE),
    ("rendering|linear",      RENDERING | LINEAR),
    ("rendering|write|linear", RENDERING | WRITE | LINEAR),
    ("scanout",               SCANOUT),
    ("scanout|write",         SCANOUT | WRITE),
]


def probe(node, fmt, fmtname):
    print(f"\n=== {node}  format={fmtname}")
    try:
        fd = os.open(node, os.O_RDWR | os.O_CLOEXEC)
    except OSError as e:
        print(f"  open failed: {e}"); return
    dev = gbm.gbm_create_device(fd)
    if not dev:
        print("  gbm_create_device FAILED"); os.close(fd); return
    for name, usage in COMBOS:
        bo = gbm.gbm_bo_create(dev, 64, 64, fmt, usage)
        if not bo:
            print(f"  {name:24s} usage=0x{usage:02x} -> create FAILED"); continue
        n = gbm.gbm_bo_get_plane_count(bo)
        fda = gbm.gbm_bo_get_fd(bo)
        fdp = gbm.gbm_bo_get_fd_for_plane(bo, 0)
        h = gbm.gbm_bo_get_handle_for_plane(bo, 0)
        outfd = I(-1)
        rc = drm.drmPrimeHandleToFD(fd, h.u32, 0, ctypes.byref(outfd)) if h.u32 != 0xFFFFFFFF else -99
        st = gbm.gbm_bo_get_stride(bo)
        mark = ""
        if fda >= 0 or fdp >= 0 or rc == 0:
            mark = "   <=== EXPORTABLE"
        print(f"  {name:24s} usage=0x{usage:02x} planes={n} fd={fda} fd_plane0={fdp} "
              f"handle=0x{h.u32:08x} prime_rc={rc} stride={st}{mark}")
        for f in (fda, fdp, outfd.value):
            if f >= 0:
                try: os.close(f)
                except OSError: pass
        gbm.gbm_bo_destroy(bo)
    gbm.gbm_device_destroy(dev)
    os.close(fd)


probe("/dev/dri/renderD129", AR24, "AR24")
probe("/dev/dri/renderD129", AB24, "AB24")
print("\n(control: omapdrm exports on every usage)")
probe("/dev/dri/renderD128", AR24, "AR24")
