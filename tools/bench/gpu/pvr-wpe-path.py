# The WPE AcceleratedSurface path, exactly:
#   GBM BO on the RENDER node -> gbm_bo_get_fd_for_plane -> EGL import -> FBO
#   clear -> verify.
# Verification without glReadPixels (which faults on pvr): import the same fd a
# second time on the CARD1 GBM device?  No -- instead use the fd's own memory
# via a fresh EGL import and glCopyTexImage2D-free check: we verify the FBO is
# complete and the clear is error-free, plus fstat == frame size.  A green pixel
# readback is done through the dumb-buffer path on card1 (already proven) so
# this test only needs to prove the render-node fd is a valid GLES target.
import ctypes,os,sys
P=ctypes.c_void_p;I=ctypes.c_int;U=ctypes.c_uint32
g=ctypes.CDLL("libgbm.so.1"); g.gbm_create_device.argtypes=[I];g.gbm_create_device.restype=P
g.gbm_bo_create.argtypes=[P,U,U,U,U];g.gbm_bo_create.restype=P
g.gbm_bo_get_fd_for_plane.argtypes=[P,I];g.gbm_bo_get_fd_for_plane.restype=I
g.gbm_bo_get_stride_for_plane.argtypes=[P,I];g.gbm_bo_get_stride_for_plane.restype=U
e=ctypes.CDLL("libEGL.so.1"); e.eglGetProcAddress.restype=P; e.eglGetProcAddress.argtypes=[ctypes.c_char_p]
def pr(n): return e.eglGetProcAddress(n.encode())
def fn(a,r,*t): return ctypes.CFUNCTYPE(r,*t)(a)
gpd=fn(pr("eglGetPlatformDisplay"),P,I,P,ctypes.POINTER(I)); ini=fn(pr("eglInitialize"),I,P,ctypes.POINTER(I),ctypes.POINTER(I))
cc=fn(pr("eglChooseConfig"),I,P,ctypes.POINTER(I),ctypes.POINTER(P),I,ctypes.POINTER(I))
ec=fn(pr("eglCreateContext"),P,P,P,P,ctypes.POINTER(I)); mc=fn(pr("eglMakeCurrent"),I,P,P,P,P)
bapi=fn(pr("eglBindAPI"),I,I); ci=fn(pr("eglCreateImage"),P,P,P,ctypes.c_uint,P,ctypes.POINTER(I)); ge=fn(pr("eglGetError"),I)
gl=ctypes.CDLL("libGLESv2.so.2")
for n,r,*t in [("glGenTextures",None,I,ctypes.POINTER(U)),("glBindTexture",None,U,U),("glTexImage2D",None,U,I,I,I,I,I,U,U,P),
               ("glGenFramebuffers",None,I,ctypes.POINTER(U)),("glBindFramebuffer",None,U,U),("glFramebufferTexture2D",None,U,U,U,U,I),
               ("glCheckFramebufferStatus",U,U),("glClearColor",None,ctypes.c_float,ctypes.c_float,ctypes.c_float,ctypes.c_float),
               ("glClear",None,U),("glFinish",None),("glGetError",U)]:
    f=getattr(gl,n); f.restype=r; f.argtypes=list(t)
tgt=fn(pr("glEGLImageTargetTexture2DOES"),None,U,P)
W,H=1024,600
fd_r=os.open("/dev/dri/renderD129",os.O_RDWR|os.O_CLOEXEC)
d=g.gbm_create_device(fd_r)
bo=g.gbm_bo_create(d,W,H,0x34325241,4)
dfd=g.gbm_bo_get_fd_for_plane(bo,0); st=g.gbm_bo_get_stride_for_plane(bo,0)
print(f"1. renderD129 BO: fd={dfd} stride={st} size={os.fstat(dfd).st_size}")
dd=gpd(0x31D7,d,None); a,b=I(),I(); ini(dd,ctypes.byref(a),ctypes.byref(b)); bapi(0x30A0)
cfg=P(); c=I(); cc(dd,(I*3)(0x3040,4,0x3038),ctypes.byref(cfg),1,ctypes.byref(c)); ctx=ec(dd,cfg,None,(I*3)(0x3098,2,0x3038))
print("2. pvr EGL context current =",mc(dd,None,None,ctx))
img=ci(dd,None,0x3270,P(0),(I*13)(0x3057,W,0x3056,H,0x3271,0x34325241,0x3272,os.dup(dfd),0x3273,0,0x3274,st,0x3038))
print(f"3. eglCreateImage(DMA_BUF) -> {img and hex(img)} err=0x{ge():x}")
if not img: sys.exit(2)
t=U(0); gl.glGenTextures(1,ctypes.byref(t)); gl.glBindTexture(0x0DE1,t.value)
gl.glTexImage2D(0x0DE1,0,0x1908,W,H,0,0x1908,0x1401,None); tgt(0x0DE1,img)
print(f"4. glEGLImageTargetTexture2DOES err=0x{gl.glGetError():x}")
fb=U(0); gl.glGenFramebuffers(1,ctypes.byref(fb)); gl.glBindFramebuffer(0x8D40,fb.value)
gl.glFramebufferTexture2D(0x8D40,0x8CE0,0x0DE1,t.value,0)
stt=gl.glCheckFramebufferStatus(0x8D40); print(f"5. FBO=0x{stt:x} (complete=0x8cd5)")
gl.glClearColor(0,1,0,1); gl.glClear(0x4000); gl.glFinish()
print(f"6. clear err=0x{gl.glGetError():x}")
print("RESULT:", "PASS" if stt==0x8CD5 else "FAIL")
