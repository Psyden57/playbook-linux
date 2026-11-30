import ctypes, os
P=ctypes.c_void_p; I=ctypes.c_int; U=ctypes.c_uint32; LL=ctypes.c_uint64
drm=ctypes.CDLL("libdrm.so.2")
class CD(ctypes.Structure):
    _fields_=[("height",U),("width",U),("bpp",U),("flags",U),("handle",U),("pitch",U),("size",LL)]
drm.drmIoctl.argtypes=[I,ctypes.c_ulong,P]; drm.drmIoctl.restype=I
drm.drmPrimeHandleToFD.argtypes=[I,U,U,ctypes.POINTER(I)]; drm.drmPrimeHandleToFD.restype=I
drm.drmPrimeFDToHandle.argtypes=[I,I,ctypes.POINTER(U)]; drm.drmPrimeFDToHandle.restype=I
fd_c0=os.open("/dev/dri/card0",os.O_RDWR|os.O_CLOEXEC)
a=CD(64,64,32,0,0,0,0); assert drm.drmIoctl(fd_c0,0xc02064b2,ctypes.byref(a))==0
out=I(-1); assert drm.drmPrimeHandleToFD(fd_c0,a.handle,os.O_RDWR|os.O_CLOEXEC,ctypes.byref(out))==0
print(f"omapdrm dumb handle={a.handle} dmabuf_fd={out.value}")
for node in ("/dev/dri/renderD129","/dev/dri/card1"):
    fd=os.open(node,os.O_RDWR|os.O_CLOEXEC)
    h=U(0)
    rc=drm.drmPrimeFDToHandle(fd, os.dup(out.value), ctypes.byref(h))
    print(f"{node}: drmPrimeFDToHandle rc={rc} handle={h.value}  <-- the wl_drm/PRIME path")
    if rc==0:
        back=I(-1)
        rc2=drm.drmPrimeHandleToFD(fd,h.value,os.O_RDWR|os.O_CLOEXEC,ctypes.byref(back))
        print(f"   round-trip drmPrimeHandleToFD rc={rc2} fd={back.value}")
    os.close(fd)
