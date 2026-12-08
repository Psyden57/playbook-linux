/* LD_PRELOAD ioctl logger for the pvr bridge command.
 *
 * Session 93.  Logs, for every DRM_COMMAND_BASE+ioctl with size 28 (a
 * PVRSRV_BRIDGE_PACKAGE), the bridge id, the buffer sizes, the ioctl's own
 * return value, and — after the call — the OUT struct's leading
 * PVRSRV_ERROR eError.
 *
 * Why both numbers: in this KM `PVRSRV_BridgeDispatchKM`
 * (services4/srvkm/env/linux/pvr_bridge_k.c) returns `BridgedDispatchKM`'s
 * result, and that function (services4/srvkm/bridged/bridged_pvr_bridge.c)
 * copies the handler's eError into the OUT struct and then sets `err = 0`
 * before returning.  So for a completed dispatch the ioctl return is 0 even
 * when the bridge failed; the failure is only in eError.  A negative return
 * means a pre-dispatch rejection (bad pointer / bad services handle / init not
 * done).  Printing both is what tells those apart.
 *
 * Target ABI: 32-bit ARM.  PVRSRV_BRIDGE_PACKAGE, PVR_ABI_COMPAT >= 1.17:
 *     0  ui32BridgeID      4  ui32Size
 *     8  hParamIn         12  hParamOut
 *    16  ui32InBufferSize 20  ui32OutBufferSize
 *    24  hKernelServices
 *
 * Build (musl, the unit's libc):
 *   $MUSL_CC -shared -fPIC -O2 -o pvrbridgelog.so pvrbridgelog.c -ldl
 * Use:
 *   LD_PRELOAD=/tmp/pvrbridgelog.so <pvr client>
 * Gated on PVRL='1' or just always on — a real GL clear issues a handful, not a
 * flood (unlike handle.c, trap 476).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/ioctl.h>

typedef int (*ioctl_fn)(int, int, ...);

#define BRIDGE_NR    0x40   /* DRM_COMMAND_BASE + PVR_DRM_SRVKM_CMD(0) */
#define PKG_SIZE     28

struct pkg {
    uint32_t bridge_id;
    uint32_t size;
    uint32_t hParamIn;
    uint32_t hParamOut;
    uint32_t in_size;
    uint32_t out_size;
    uint32_t hKernelServices;
};

int ioctl(int fd, int req, ...)
{
    static ioctl_fn real;
    if (!real)
        real = (ioctl_fn)dlsym(RTLD_NEXT, "ioctl");

    va_list ap;
    va_start(ap, req);
    void *arg = va_arg(ap, void *);
    va_end(ap);

    unsigned int r = (unsigned int)req;
    unsigned int nr = r & 0xff;
    unsigned int ty = (r >> 8) & 0xff;
    unsigned int sz = (r >> 16) & 0x3fff;
    unsigned int dir = (r >> 30) & 0x3;

    /* Only the bridge command: type 'd', nr 0x40, size 28.  Accept _IOW and
     * _IOWR (the shipped UM and the KM headers disagree on the direction). */
    int is_bridge = (nr == BRIDGE_NR && ty == 0x64 && sz == PKG_SIZE);

    if (!is_bridge) {
        int ret = real(fd, req, arg);
        return ret;
    }

    struct pkg before;
    int havepkg = 0;
    if (arg) {
        before = *(struct pkg *)arg;
        havepkg = 1;
    } else {
        before.bridge_id = before.size = before.hParamIn = before.hParamOut = 0;
        before.in_size = before.out_size = before.hKernelServices = 0;
    }

    int ret = real(fd, req, arg);

    uint32_t eError = 0xdeadbeef;
    int haveerr = 0;
    if (havepkg && before.hParamOut) {
        eError = *(volatile uint32_t *)(uintptr_t)before.hParamOut;
        haveerr = 1;
    }

    fprintf(stderr,
            "[pvrb] pid=%d fd=%d dir=%u id=%u(0x%x) size=%u in=0x%x/%u "
            "out=0x%x/%u ret=%d eError=%s\n",
            (int)getpid(), fd, dir, before.bridge_id, before.bridge_id,
            before.size, before.hParamIn, before.in_size,
            before.hParamOut, before.out_size, ret,
            haveerr ? "shown" : "n/a");
    if (haveerr)
        fprintf(stderr, "[pvrb] pid=%d id=%u eError=%u(0x%x)\n",
                (int)getpid(), before.bridge_id, eError, eError);
    fflush(stderr);

    return ret;
}
