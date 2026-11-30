#!/usr/bin/env python3
"""
§0d, CPU-verified: does the SGX render into a card1-allocated, card1-EXPORTED
buffer?

The gbm path's readback is not trustworthy here (glReadPixels on the imported
image segfaults in the driver; glCopyTexImage2D gives an ambiguous value).  So
allocate the buffer with DRM_IOCTL_MODE_CREATE_DUMB on card1 -- a dumb buffer is
CPU-mappable, so the *memory the GPU wrote* can be read directly, with no GL
readback at all.  That is the strongest available evidence and it is exactly the
buffer class WPE would get from card1's gbm after the kernel GEM/PRIME patch
(measured 1.00x: stride 1024 for 256x256x4, so it is the dumb path, not the
8x-inflated DDK device memory).

Stages:
  1  CREATE_DUMB on card1 -> handle/pitch/size; map it RW and zero it
  2  drmPrimeHandleToFD -> dmabuf fd
  3  pvr EGL display (renderD129 GBM) + context
  4  import fd (ctx = EGL_NO_CONTEXT), target texture, FBO (must be complete)
  5  clear green through the FBO, glFinish
  6  read the mapped memory from the CPU: expect B,G,R,A = 0,255,0,255
Control:
  * the mapped memory is read BEFORE the clear too (must not be green), so a
    pass cannot be a buffer that was green all along;
  * a plain GL texture FBO clear+readpixels runs first, proving the harness.

Exit: 0 PASS, 2 no context, 3 no dumb/prime, 4 import, 5 fbo, 6 FAIL memory.
"""
import ctypes
import mmap
import os
import sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32
LL = ctypes.c_uint64

AR24 = 0x34325241
W = int(sys.argv[1]) if len(sys.argv) > 1 else 256
H = int(sys.argv[2]) if len(sys.argv) > 2 else 256


def say(*a):
    print(*a, flush=True)


drm = ctypes.CDLL("libdrm.so.2")


class CreateDumb(ctypes.Structure):
    _fields_ = [("height", U), ("width", U), ("bpp", U),
                ("flags", U), ("handle", U), ("pitch", U), ("size", LL)]


class MapDumb(ctypes.Structure):
    _fields_ = [("handle", U), ("pad", U), ("offset", LL)]


DRM_IOCTL_MODE_CREATE_DUMB = 0xc02064b2
DRM_IOCTL_MODE_MAP_DUMB = 0xc01064b3    # _IOWR('d', 0xb3, struct drm_mode_map_dumb)

drm.drmIoctl.argtypes = [I, ctypes.c_ulong, P]
drm.drmIoctl.restype = I
drm.drmPrimeHandleToFD.argtypes = [I, U, U, ctypes.POINTER(I)]
drm.drmPrimeHandleToFD.restype = I

gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]
gbm.gbm_create_device.restype = P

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
ci = fn(pr("eglCreateImage"), P, P, P, ctypes.c_uint, P, ctypes.POINTER(I))
ge = fn(pr("eglGetError"), I)

EGL_PLATFORM_GBM_MESA = 0x31D7
EGL_LINUX_DMA_BUF_EXT = 0x3270
EGL_LINUX_DRM_FOURCC_EXT = 0x3271
EGL_DMA_BUF_PLANE0_FD_EXT = 0x3272
EGL_DMA_BUF_PLANE0_OFFSET_EXT = 0x3273
EGL_DMA_BUF_PLANE0_PITCH_EXT = 0x3274
EGL_WIDTH, EGL_HEIGHT, EGL_NONE = 0x3057, 0x3056, 0x3038
EGL_OPENGL_ES_API = 0x30A0
EGL_RENDERABLE_TYPE = 0x3040
EGL_OPENGL_ES2_BIT = 0x0004
EGL_CONTEXT_CLIENT_VERSION = 0x3098

gles = ctypes.CDLL("libGLESv2.so.2")
for n, r, *t in [
    ("glGenTextures", None, I, ctypes.POINTER(U)),
    ("glBindTexture", None, U, U),
    ("glTexImage2D", None, U, I, I, I, I, I, U, U, P),
    ("glGenFramebuffers", None, I, ctypes.POINTER(U)),
    ("glBindFramebuffer", None, U, U),
    ("glFramebufferTexture2D", None, U, U, U, U, I),
    ("glCheckFramebufferStatus", U, U),
    ("glClearColor", None, ctypes.c_float, ctypes.c_float, ctypes.c_float, ctypes.c_float),
    ("glClear", None, U),
    ("glFinish", None),
    ("glReadPixels", None, I, I, I, I, U, U, P),
    ("glGetError", U),
]:
    f = getattr(gles, n)
    f.restype = r
    f.argtypes = list(t)
tgt = fn(pr("glEGLImageTargetTexture2DOES"), None, U, P)

GL_TEXTURE_2D = 0x0DE1
GL_FRAMEBUFFER = 0x8D40
GL_COLOR_ATTACHMENT0 = 0x8CE0
GL_RGBA = 0x1908
GL_UNSIGNED_BYTE = 0x1401
GL_COLOR_BUFFER_BIT = 0x4000
COMPLETE = 0x8CD5

# ---- 1
say(f"=== 1. CREATE_DUMB on card1 ({W}x{H}, 32bpp)")
fd_c1 = os.open("/dev/dri/card1", os.O_RDWR | os.O_CLOEXEC)
a = CreateDumb(H, W, 32, 0, 0, 0, 0)
rc = drm.drmIoctl(fd_c1, DRM_IOCTL_MODE_CREATE_DUMB, ctypes.byref(a))
say(f"  CREATE_DUMB rc={rc} handle={a.handle} pitch={a.pitch} size={a.size} "
    f"(expect pitch={W*4} size={W*H*4}, i.e. 1.00x)")
if rc != 0:
    say("  FAIL no dumb"); sys.exit(3)

# The pvr GEM object does NOT mmap from the DRM fd (EINVAL; omapdrm does), but
# it DOES mmap from its dma-buf fd.  Use that -- it is the same memory.
m = MapDumb(a.handle, 0, 0)
rc = drm.drmIoctl(fd_c1, DRM_IOCTL_MODE_MAP_DUMB, ctypes.byref(m))
say(f"  MAP_DUMB rc={rc} offset=0x{m.offset:x} (kept for the record)")
mem = None

# ---- 2
say("=== 2. drmPrimeHandleToFD")
outfd = I(-1)
rc = drm.drmPrimeHandleToFD(fd_c1, a.handle, os.O_RDWR | os.O_CLOEXEC, ctypes.byref(outfd))
say(f"  rc={rc} fd={outfd.value} fstat={os.fstat(outfd.value).st_size if outfd.value>=0 else -1}")
if rc != 0 or outfd.value < 0:
    say("  FAIL no prime fd"); sys.exit(3)
prime = outfd.value
try:
    mem = mmap.mmap(prime, a.size, mmap.MAP_SHARED,
                    mmap.PROT_READ | mmap.PROT_WRITE)
    say(f"  mmap(prime fd) OK, {a.size} B")
    # A whole-buffer write faults on this mapping, but a small write lands, so
    # put a NON-green marker in the first texel: "the GPU wrote green" and
    # "nothing ever wrote" then cannot be confused (trap 430).
    PATTERN = b"\x11\x22\x33\x44"      # B,G,R,A -> not green
    mem[0:4] = PATTERN
    try:
        mem.flush()          # msync over the whole mapping gives EINVAL here
    except (OSError, ValueError) as e:
        say(f"  (flush not available: {e}; dma-buf mappings are uncached)")
    say(f"  prefill texel0 = {list(PATTERN)}  readback = {list(mem[0:4])}")
except OSError as e:
    say(f"  mmap(prime fd) FAILED: {e}; CPU verification unavailable")
    sys.exit(3)

# ---- 3
say("=== 3. pvr EGL (renderD129 GBM) + context")
fd_r = os.open("/dev/dri/renderD129", os.O_RDWR | os.O_CLOEXEC)
gdev = gbm.gbm_create_device(fd_r)
d = gpd(EGL_PLATFORM_GBM_MESA, gdev, None)
mm, nn = I(), I()
ini(d, ctypes.byref(mm), ctypes.byref(nn))
bapi(EGL_OPENGL_ES_API)
cfg = P(); ccnt = I()
cc(d, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg), 1, ctypes.byref(ccnt))
ctx = ec(d, cfg, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
cur = mc(d, None, None, ctx) if ctx else 0
say(f"  configs={ccnt.value} ctx={hex(ctx or 0)} current={cur}")
if not ctx or not cur:
    say("  FAIL no context"); sys.exit(2)

# control
say("=== 3b. CONTROL plain texture FBO clear+read")
ct = U(0)
gles.glGenTextures(1, ctypes.byref(ct))
gles.glBindTexture(GL_TEXTURE_2D, ct.value)
gles.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, None)
fbc = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fbc))
gles.glBindFramebuffer(GL_FRAMEBUFFER, fbc.value)
gles.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ct.value, 0)
say(f"  FBO=0x{gles.glCheckFramebufferStatus(GL_FRAMEBUFFER):x}")
gles.glClearColor(0.0, 1.0, 0.0, 1.0)
gles.glClear(GL_COLOR_BUFFER_BIT)
gles.glFinish()
cb = (ctypes.c_ubyte * 4)()
gles.glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, cb)
say(f"  control texel={list(cb)} err=0x{gles.glGetError():x}")

# ---- 4
say("=== 4. import the dumb buffer's prime fd into the pvr EGL")
img = ci(d, None, EGL_LINUX_DMA_BUF_EXT, P(0), (I * 13)(
    EGL_WIDTH, W, EGL_HEIGHT, H,
    EGL_LINUX_DRM_FOURCC_EXT, AR24,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(prime),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, 0,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, a.pitch,
    EGL_NONE))
say(f"  eglCreateImage -> {hex(img or 0)} err=0x{ge():x}")
if not img:
    say("RESULT: FAIL at import"); sys.exit(4)
tex = U(0)
gles.glGenTextures(1, ctypes.byref(tex))
gles.glBindTexture(GL_TEXTURE_2D, tex.value)
gles.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, None)
tgt(GL_TEXTURE_2D, img)
say(f"  target texture err=0x{gles.glGetError():x}")
fb = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fb))
gles.glBindFramebuffer(GL_FRAMEBUFFER, fb.value)
gles.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex.value, 0)
st = gles.glCheckFramebufferStatus(GL_FRAMEBUFFER)
say(f"  imported FBO=0x{st:x}")
if st != COMPLETE:
    say("RESULT: FAIL - imported image not renderable"); sys.exit(5)

# pre-clear memory sample (must NOT be green)
def sample(tag):
    mem.seek(0)
    b = mem.read(4)
    say(f"  {tag}: bytes={list(b)} (B,G,R,A)")
    return b

say("=== 5. memory BEFORE the clear")
before = sample("mapped memory")
gles.glClearColor(0.0, 1.0, 0.0, 1.0)
gles.glClear(GL_COLOR_BUFFER_BIT)
gles.glFinish()
say(f"  clear done err=0x{gles.glGetError():x}")

# ---- 6
say("=== 6. memory AFTER the clear (read by the CPU, no GL readback)")
after = sample("mapped memory")
green = (after[1] > 200 and after[0] < 50 and after[2] < 50)
already = (before[1] > 200 and before[0] < 50 and before[2] < 50)
say(f"  was green before: {already}   is green after: {green}")
say("RESULT:", "PASS - the SGX rendered into the card1-exported dumb buffer"
    if (green and not already) else "FAIL")
sys.exit(0 if (green and not already) else 6)
