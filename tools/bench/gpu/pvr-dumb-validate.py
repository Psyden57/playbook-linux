import ctypes, os, mmap
P=ctypes.c_void_p; I=ctypes.c_int; U=ctypes.c_uint32; LL=ctypes.c_uint64
drm=ctypes.CDLL("libdrm.so.2")
class CD(ctypes.Structure):
    _fields_=[("height",U),("width",U),("bpp",U),("flags",U),("handle",U),("pitch",U),("size",LL)]
class MapDumb(ctypes.Structure):
    _fields_=[("handle",U),("pad",U),("offset",LL)]
drm.drmIoctl.argtypes=[I,ctypes.c_ulong,P]; drm.drmIoctl.restype=I
drm.drmPrimeHandleToFD.argtypes=[I,U,U,ctypes.POINTER(I)]; drm.drmPrimeHandleToFD.restype=I
fd=os.open("/dev/dri/card0",os.O_RDWR|os.O_CLOEXEC)
a=CD(600,1024,32,0,0,0,0); drm.drmIoctl(fd,0xc02064b2,ctypes.byref(a))
out=I(-1); drm.drmPrimeHandleToFD(fd,a.handle,os.O_RDWR|os.O_CLOEXEC,ctypes.byref(out))
print(f"dumb handle={a.handle} pitch={a.pitch} size={a.size} prime_fd={out.value}")
m=MapDumb(a.handle,0,0)
DRM_IOCTL_MODE_MAP_DUMB=0xc01064b3
rc=drm.drmIoctl(fd,DRM_IOCTL_MODE_MAP_DUMB,ctypes.byref(m))
print(f"MAP_DUMB rc={rc} offset={m.offset}")
mm=mmap.mmap(fd,a.size,mmap.MAP_SHARED,mmap.PROT_READ|mmap.PROT_WRITE,offset=m.offset)
print("mapped OK, first bytes:", list(mm[0:4]))
mm[0:4]=b"\x11\x22\x33\x44"
print("wrote pattern through the mapping")
try:
    got=os.pread(out.value,4,0)
    print("pread via dmabuf fd:", list(got), "  (matches => fd really is this buffer)")
except OSError as e:
    print("pread via dmabuf fd failed:", e)
st=os.fstat(out.value)
print("fstat(prime fd) size:", st.st_size, "(819200*h*... expect >= size", a.size, ")")
