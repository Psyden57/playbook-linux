#!/usr/bin/env python3
"""
§0d, split into stages so a crash is attributable.

Stage 1  GBM BO on card1 (RENDERING|SCANOUT), export fd.
Stage 2  pvr EGL display + context (renderD129 GBM).
Stage 3  CONTROL: plain texture, FBO clear + readback.
Stage 4  import the card1 fd (EGL_NO_CONTEXT -- required for DMA_BUF),
         glEGLImageTargetTexture2DOES, attach to FBO.
Stage 5  clear through the FBO, glFinish.
Stage 6  (optional) glReadPixels.  This is the stage that segfaulted, so it runs
         only when asked:  STAGE_READ=1.

Every stage prints before it runs and flushes, so the last line printed names
the stage that died.  Exit codes: 0 pass, 2 no context, 3 bad fd, 4 import,
5 fbo, 6 crash-isolated (read stage disabled).
"""
import ctypes
import os
import sys

P = ctypes.c_void_p
I = ctypes.c_int
U = ctypes.c_uint32

AR24 = 0x34325241
RENDERING = 1 << 2
SCANOUT = 1 << 0
W = int(sys.argv[1]) if len(sys.argv) > 1 else 256
H = int(sys.argv[2]) if len(sys.argv) > 2 else 256
DO_READ = os.environ.get("STAGE_READ") == "1"


def say(*a):
    print(*a, flush=True)


gbm = ctypes.CDLL("libgbm.so.1")
gbm.gbm_create_device.argtypes = [I]
gbm.gbm_create_device.restype = P
gbm.gbm_bo_create.argtypes = [P, U, U, U, U]
gbm.gbm_bo_create.restype = P
gbm.gbm_bo_get_fd.argtypes = [P]
gbm.gbm_bo_get_fd.restype = I
gbm.gbm_bo_get_fd_for_plane.argtypes = [P, I]
gbm.gbm_bo_get_fd_for_plane.restype = I
gbm.gbm_bo_get_stride_for_plane.argtypes = [P, I]
gbm.gbm_bo_get_stride_for_plane.restype = U
gbm.gbm_bo_get_offset.argtypes = [P, I]
gbm.gbm_bo_get_offset.restype = U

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
SPEC = [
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
    ("glCopyTexImage2D", None, U, I, I, I, I, I, I),
    ("glGetError", U),
]
for n, r, *t in SPEC:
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

# ---- stage 1
say("=== stage 1: card1 BO + fd")
fd_c1 = os.open("/dev/dri/card1", os.O_RDWR | os.O_CLOEXEC)
dev_c1 = gbm.gbm_create_device(fd_c1)
bo = gbm.gbm_bo_create(dev_c1, W, H, AR24, RENDERING | SCANOUT)
if not bo:
    say("  gbm_bo_create FAILED"); sys.exit(3)
stride = gbm.gbm_bo_get_stride_for_plane(bo, 0)
offset = gbm.gbm_bo_get_offset(bo, 0)
fd = gbm.gbm_bo_get_fd_for_plane(bo, 0)
if fd < 0:
    fd = gbm.gbm_bo_get_fd(bo)
if fd < 0:
    say("  no fd"); sys.exit(3)
say(f"  fd={fd} stride={stride} offset={offset} fstat={os.fstat(fd).st_size}")

# ---- stage 2
say("=== stage 2: pvr EGL (renderD129 GBM) display + context")
fd_r = os.open("/dev/dri/renderD129", os.O_RDWR | os.O_CLOEXEC)
gdev = gbm.gbm_create_device(fd_r)
d = gpd(EGL_PLATFORM_GBM_MESA, gdev, None)
m, n = I(), I()
ini(d, ctypes.byref(m), ctypes.byref(n))
bapi(EGL_OPENGL_ES_API)
cfg = P(); c = I()
cc(d, (I * 3)(EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE),
   ctypes.byref(cfg), 1, ctypes.byref(c))
ctx = ec(d, cfg, None, (I * 3)(EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE))
cur = mc(d, None, None, ctx) if ctx else 0
say(f"  configs={c.value} ctx={hex(ctx or 0)} current={cur}")
if not ctx or not cur:
    say("  no context"); sys.exit(2)

# ---- stage 3 control
say("=== stage 3: CONTROL plain texture, FBO clear + read")
ct = U(0)
gles.glGenTextures(1, ctypes.byref(ct))
gles.glBindTexture(GL_TEXTURE_2D, ct.value)
gles.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, None)
fb = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fb))
gles.glBindFramebuffer(GL_FRAMEBUFFER, fb.value)
gles.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ct.value, 0)
st = gles.glCheckFramebufferStatus(GL_FRAMEBUFFER)
say(f"  FBO=0x{st:x}")
gles.glClearColor(0.0, 1.0, 0.0, 1.0)
gles.glClear(GL_COLOR_BUFFER_BIT)
gles.glFinish()
buf = (ctypes.c_ubyte * 4)()
gles.glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, buf)
say(f"  control texel={list(buf)} err=0x{gles.glGetError():x}")

# ---- stage 4 import
say("=== stage 4: import card1 fd (ctx = EGL_NO_CONTEXT) + target texture")
img = ci(d, None, EGL_LINUX_DMA_BUF_EXT, P(0), (I * 13)(
    EGL_WIDTH, W, EGL_HEIGHT, H,
    EGL_LINUX_DRM_FOURCC_EXT, AR24,
    EGL_DMA_BUF_PLANE0_FD_EXT, os.dup(fd),
    EGL_DMA_BUF_PLANE0_OFFSET_EXT, offset,
    EGL_DMA_BUF_PLANE0_PITCH_EXT, stride,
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
fb2 = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fb2))
gles.glBindFramebuffer(GL_FRAMEBUFFER, fb2.value)
gles.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex.value, 0)
st2 = gles.glCheckFramebufferStatus(GL_FRAMEBUFFER)
say(f"  imported FBO=0x{st2:x}")
if st2 != COMPLETE:
    say("RESULT: FAIL - imported image is not renderable"); sys.exit(5)

# ---- stage 5 clear
say("=== stage 5: clear green through the imported FBO")
gles.glClearColor(0.0, 1.0, 0.0, 1.0)
gles.glClear(GL_COLOR_BUFFER_BIT)
gles.glFinish()
e = gles.glGetError()
say(f"  clear done err=0x{e:x}")

# ---- stage 6 read
if not DO_READ:
    say("=== stage 6: readback SKIPPED (set STAGE_READ=1 to run it)")
    say("RESULT: import + FBO + clear all succeeded; readback not run")
    sys.exit(0)
say("=== stage 6a: glCopyTexImage2D the imported FBO into a plain texture")
# glReadPixels on the imported image segfaults in the pvr driver; copy the
# rendered result into an ordinary texture instead (a different driver path),
# then read THAT back.  If the copy shows green, the GPU wrote into the
# imported (card1) buffer's memory.
gles.glBindFramebuffer(GL_FRAMEBUFFER, fb2.value)
copy = U(0)
gles.glGenTextures(1, ctypes.byref(copy))
gles.glBindTexture(GL_TEXTURE_2D, copy.value)
say("  calling glCopyTexImage2D ...")
gles.glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 0, 0, W, H, 0)
e = gles.glGetError()
say(f"  copy done err=0x{e:x}")
say("=== stage 6b: read back the COPY through a plain FBO")
fb3 = U(0)
gles.glGenFramebuffers(1, ctypes.byref(fb3))
gles.glBindFramebuffer(GL_FRAMEBUFFER, fb3.value)
gles.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, copy.value, 0)
st3 = gles.glCheckFramebufferStatus(GL_FRAMEBUFFER)
say(f"  copy FBO=0x{st3:x}")
if st3 != COMPLETE:
    say("RESULT: FAIL - copy texture not readback-able"); sys.exit(6)
say("  calling glReadPixels on the copy ...")
out = (ctypes.c_ubyte * 4)()
gles.glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, out)
say(f"  texel={list(out)} err=0x{gles.glGetError():x}")
ok = out[1] > 200 and out[0] < 50 and out[2] < 50
say("RESULT:", "PASS" if ok else "FAIL")
sys.exit(0 if ok else 6)
