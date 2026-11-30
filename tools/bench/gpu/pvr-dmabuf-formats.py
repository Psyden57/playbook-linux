import ctypes, os
P=ctypes.c_void_p; I=ctypes.c_int; U=ctypes.c_uint32; LL=ctypes.c_uint64
drm=ctypes.CDLL("libdrm.so.2")
class CD(ctypes.Structure):
    _fields_=[("height",U),("width",U),("bpp",U),("flags",U),("handle",U),("pitch",U),("size",LL)]
drm.drmIoctl.argtypes=[I,ctypes.c_ulong,P]; drm.drmIoctl.restype=I
drm.drmPrimeHandleToFD.argtypes=[I,U,U,ctypes.POINTER(I)]; drm.drmPrimeHandleToFD.restype=I
fd_c0=os.open("/dev/dri/card0",os.O_RDWR|os.O_CLOEXEC)
a=CD(600,1024,32,0,0,0,0); assert drm.drmIoctl(fd_c0,0xc02064b2,ctypes.byref(a))==0
out=I(-1); assert drm.drmPrimeHandleToFD(fd_c0,a.handle,os.O_RDWR|os.O_CLOEXEC,ctypes.byref(out))==0
gbm=ctypes.CDLL("libgbm.so.1"); gbm.gbm_create_device.argtypes=[I]; gbm.gbm_create_device.restype=P
egl=ctypes.CDLL("libEGL.so.1"); egl.eglGetProcAddress.restype=P; egl.eglGetProcAddress.argtypes=[ctypes.c_char_p]
def pr(n): return egl.eglGetProcAddress(n.encode())
def fn(a_,r,*t): return ctypes.CFUNCTYPE(r,*t)(a_)
gpd=fn(pr("eglGetPlatformDisplay"),P,I,P,ctypes.POINTER(I)); ini=fn(pr("eglInitialize"),I,P,ctypes.POINTER(I),ctypes.POINTER(I))
cc=fn(pr("eglChooseConfig"),I,P,ctypes.POINTER(I),ctypes.POINTER(P),I,ctypes.POINTER(I))
ec=fn(pr("eglCreateContext"),P,P,P,P,ctypes.POINTER(I)); mc=fn(pr("eglMakeCurrent"),I,P,P,P,P)
bapi=fn(pr("eglBindAPI"),I,I); ci=fn(pr("eglCreateImage"),P,P,P,ctypes.c_uint,P,ctypes.POINTER(I)); ge=fn(pr("eglGetError"),I)
fd_pvr=os.open("/dev/dri/renderD129",os.O_RDWR|os.O_CLOEXEC); dev=gbm.gbm_create_device(fd_pvr)
d=gpd(0x31D7,dev,None); m,n=I(),I(); ini(d,ctypes.byref(m),ctypes.byref(n)); bapi(0x30A0)
cfg=P(); cnt=I(); cc(d,(I*3)(0x3040,0x0004,0x3038),ctypes.byref(cfg),1,ctypes.byref(cnt))
ctx=ec(d,cfg,None,(I*3)(0x3098,2,0x3038)); mc(d,None,None,ctx)
print(f"dumb pitch={a.pitch} fd={out.value}")
for fmt,name in ((0x34325258,"XR24"),(0x34325241,"AR24"),(0x34324241,"AB24")):
    img=ci(d,ctx,0x3270,P(0),(I*13)(0x3057,1024,0x3056,600,0x3271,fmt,
          0x3272,os.dup(out.value),0x3273,0,0x3274,a.pitch,0x3038))
    print(f"  {name}: image={hex(img or 0)} err=0x{ge():x}")
