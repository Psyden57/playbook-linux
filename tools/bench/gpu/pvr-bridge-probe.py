#!/usr/bin/env python3
"""Read the PVRSRV_BRIDGE_PACKAGE a pvr client is submitting right now.

Session 93.  `/proc/PID/task/TID/syscall` names the argument pointer of the
syscall a thread is parked in; this decodes the 28-byte PVRSRV_BRIDGE_PACKAGE
there and prints the fields that name the command, so a spinning compositor can
be compared with a healthy client (the A/B is the bridge id and the result).

Target ABI: 32-bit ARM EABI, PVRSRV_BRIDGE_PACKAGE for PVR_ABI_COMPAT >=
1.17.4948957 (`services4/include/pvr_bridge.h`):

    0  ui32BridgeID        (u32, = PVRSRV_IOWR(idx) = 0xC01C67xx)
    4  ui32Size            (u32)
    8  hParamIn            (u32)
   12  hParamOut           (u32)
   16  ui32InBufferSize    (u32)
   20  ui32OutBufferSize   (u32)
   24  hKernelServices     (u32)

`_IOC_NR(ui32BridgeID)` is the command index; `pvr-bridge-ids.sh` prints the
index -> name table (pass it with --ids).

The OUT buffer (hParamOut) begins with `PVRSRV_ERROR eError`.  In this KM
`PVRSRV_BridgeDispatchKM` returns 0 for any completed dispatch and the failure
lives in eError (`BridgedDispatchKM` forces `err = 0` after the handler), so
eError is the field that distinguishes a real failure from success.  A negative
ioctl return would be a pre-dispatch rejection; `/proc/PID/syscall` cannot show
a return code (the kernel's `proc_pid_syscall` prints arguments only), so the
return is not reported here.

syscall numbers are from the kernel's own table (arch/arm/tools/syscall.tbl):
54 = ioctl, 240 = futex, 252 = epoll_wait, 336 = ppoll, 346 = epoll_pwait.

Usage:
    pvr-bridge-probe.py <pid>... [--samples N] [--interval S] [--ids PATH]
    pvr-bridge-probe.py --all [...]
"""

import argparse
import os
import struct
import sys
import time

NR_IOCTL = 54
BRIDGE_NR = 0x40          # DRM_COMMAND_BASE + PVR_DRM_SRVKM_CMD (0)
BRIDGE_SIZE = 28
CLIENTS = ("catacomb", "epitaph", "tabula", "kumo", "WPEWebProcess",
           "WPENetworkProcess", "gorm", "grim", "foot", "pvrclear")

SYSCALL_NAMES = {54: "ioctl", 240: "futex", 252: "epoll_wait",
                 336: "ppoll", 346: "epoll_pwait"}

# PVRSRV_ERROR ordinals, from services4/srvkm/include4/servicesext.h (counted
# from PVRSRV_OK = 0).  Only the ones a bridge handler plausibly returns here.
PVRSRV_ERROR = {
    0: "OK", 1: "OUT_OF_MEMORY", 2: "TOO_FEW_BUFFERS", 3: "INVALID_PARAMS",
    4: "INIT_FAILURE", 5: "CANT_REGISTER_CALLBACK", 6: "INVALID_DEVICE",
    7: "NOT_OWNER", 8: "BAD_MAPPING", 9: "TIMEOUT", 10: "FLIP_CHAIN_EXISTS",
    11: "INVALID_SWAPINTERVAL", 12: "SCENE_INVALID", 13: "STREAM_ERROR",
    14: "FAILED_DEPENDENCIES", 15: "CMD_NOT_PROCESSED", 16: "CMD_TOO_BIG",
    17: "DEVICE_REGISTER_FAILED", 18: "TOOMANYBUFFERS", 19: "NOT_SUPPORTED",
    20: "PROCESSING_BLOCKED", 21: "CANNOT_FLUSH_QUEUE",
    22: "CANNOT_GET_QUEUE_SPACE", 23: "CANNOT_GET_RENDERDETAILS", 24: "RETRY",
    25: "DDK_VERSION_MISMATCH", 26: "BUILD_MISMATCH", 27: "CORE_REVISION_MISMATCH",
    28: "UPLOAD_TOO_BIG", 29: "INVALID_FLAGS", 30: "FAILED_TO_REGISTER_PROCESS",
    31: "UNABLE_TO_LOAD_LIBRARY", 32: "UNABLE_GET_FUNC_ADDR",
    33: "UNLOAD_LIBRARY_FAILED", 34: "BRIDGE_CALL_FAILED", 35: "IOCTL_CALL_FAILED",
    36: "MMU_CONTEXT_NOT_FOUND", 37: "BUFFER_DEVICE_NOT_FOUND",
    38: "BUFFER_DEVICE_ALREADY_PRESENT", 39: "PCI_DEVICE_NOT_FOUND",
    40: "PCI_CALL_FAILED", 41: "PCI_REGION_TOO_SMALL", 42: "PCI_REGION_UNAVAILABLE",
    43: "BAD_REGION_SIZE_MISMATCH", 44: "REGISTER_BASE_NOT_SET",
    45: "BM_BAD_SHAREMEM_HANDLE", 46: "FAILED_TO_ALLOC_USER_MEM",
    47: "FAILED_TO_ALLOC_VP_MEMORY", 48: "FAILED_TO_MAP_SHARED_PBDESC",
    49: "FAILED_TO_GET_PHYS_ADDR", 50: "FAILED_TO_ALLOC_VIRT_MEMORY",
    51: "FAILED_TO_COPY_VIRT_MEMORY", 52: "FAILED_TO_ALLOC_PAGES",
    53: "FAILED_TO_FREE_PAGES", 54: "FAILED_TO_COPY_PAGES",
    55: "UNABLE_TO_LOCK_PAGES", 56: "UNABLE_TO_UNLOCK_PAGES", 57: "STILL_MAPPED",
    58: "MAPPING_NOT_FOUND", 59: "PHYS_ADDRESS_EXCEEDS_32BIT",
    60: "FAILED_TO_MAP_PAGE_TABLE", 61: "INVALID_SEGMENT_BLOCK",
    62: "INVALID_SGXDEVDATA", 63: "INVALID_DEVINFO", 64: "INVALID_MEMINFO",
    65: "INVALID_MISCINFO", 66: "UNKNOWN_IOCTL", 67: "INVALID_CONTEXT",
    68: "UNABLE_TO_DESTROY_CONTEXT", 69: "INVALID_HEAP", 70: "INVALID_KERNELINFO",
    71: "UNKNOWN_POWER_STATE", 72: "INVALID_HANDLE_TYPE", 73: "INVALID_WRAP_TYPE",
    74: "INVALID_PHYS_ADDR", 75: "INVALID_CPU_ADDR", 76: "INVALID_HEAPINFO",
    77: "INVALID_PERPROC", 78: "FAILED_TO_RETRIEVE_HEAPINFO",
    79: "INVALID_MAP_REQUEST", 80: "INVALID_UNMAP_REQUEST",
    81: "UNABLE_TO_FIND_MAPPING_HEAP", 82: "MAPPING_STILL_IN_USE",
    83: "EXCEEDED_HW_LIMITS", 84: "NO_STAGING_BUFFER_ALLOCATED",
    85: "UNABLE_TO_CREATE_PERPROC_AREA", 86: "UNABLE_TO_CREATE_EVENT",
    87: "UNABLE_TO_ENABLE_EVENT", 88: "UNABLE_TO_REGISTER_EVENT",
    89: "UNABLE_TO_DESTROY_EVENT", 90: "UNABLE_TO_CREATE_THREAD",
    91: "UNABLE_TO_CLOSE_THREAD", 92: "THREAD_READ_ERROR",
    93: "UNABLE_TO_REGISTER_ISR_HANDLER", 94: "UNABLE_TO_INSTALL_ISR",
    95: "UNABLE_TO_UNINSTALL_ISR", 96: "ISR_ALREADY_INSTALLED",
    97: "ISR_NOT_INSTALLED", 98: "UNABLE_TO_INITIALISE_INTERRUPT",
    99: "UNABLE_TO_RETRIEVE_INFO", 100: "UNABLE_TO_DO_BACKWARDS_BLIT",
    101: "UNABLE_TO_CLOSE_SERVICES", 102: "UNABLE_TO_REGISTER_CONTEXT",
    103: "UNABLE_TO_REGISTER_RESOURCE", 104: "UNABLE_TO_CLOSE_HANDLE",
    105: "INVALID_CCB_COMMAND", 106: "UNABLE_TO_LOCK_RESOURCE",
    107: "INVALID_LOCK_ID", 108: "RESOURCE_NOT_LOCKED", 109: "FLIP_FAILED",
    110: "UNBLANK_DISPLAY_FAILED", 111: "TIMEOUT_POLLING_FOR_VALUE",
    112: "CREATE_RENDER_CONTEXT_FAILED", 113: "UNKNOWN_PRIMARY_FRAG",
    114: "UNEXPECTED_SECONDARY_FRAG", 115: "UNEXPECTED_PRIMARY_FRAG",
    116: "UNABLE_TO_INSERT_FENCE_ID", 117: "BLIT_SETUP_FAILED",
    118: "PDUMP_NOT_AVAILABLE", 119: "PDUMP_BUFFER_FULL", 120: "PDUMP_BUF_OVERFLOW",
    121: "PDUMP_NOT_ACTIVE", 122: "INCOMPLETE_LINE_OVERLAPS_PAGES",
    123: "MUTEX_DESTROY_FAILED", 124: "MUTEX_INTERRUPTIBLE_ERROR",
    125: "INSUFFICIENT_SCRIPT_SPACE", 126: "INSUFFICIENT_SPACE_FOR_COMMAND",
    127: "PROCESS_NOT_INITIALISED", 128: "PROCESS_NOT_FOUND",
    129: "SRV_CONNECT_FAILED", 130: "SRV_DISCONNECT_FAILED",
    131: "DEINT_PHASE_FAILED", 132: "INIT2_PHASE_FAILED",
    133: "UNABLE_TO_FIND_RESOURCE", 134: "NO_DC_DEVICES_FOUND",
    135: "UNABLE_TO_OPEN_DC_DEVICE", 136: "UNABLE_TO_REMOVE_DEVICE",
    137: "NO_DEVICEDATA_FOUND", 138: "NO_DEVICENODE_FOUND",
    139: "NO_CLIENTNODE_FOUND", 140: "FAILED_TO_PROCESS_QUEUE",
    141: "UNABLE_TO_INIT_TASK", 142: "UNABLE_TO_SCHEDULE_TASK",
    143: "UNABLE_TO_KILL_TASK", 144: "UNABLE_TO_ENABLE_TIMER",
    145: "UNABLE_TO_DISABLE_TIMER", 146: "UNABLE_TO_REMOVE_TIMER",
    147: "UNKNOWN_PIXEL_FORMAT", 148: "UNKNOWN_SCRIPT_OPERATION",
    149: "HANDLE_INDEX_OUT_OF_RANGE", 150: "HANDLE_NOT_ALLOCATED",
    151: "HANDLE_TYPE_MISMATCH", 152: "UNABLE_TO_ADD_HANDLE",
    153: "HANDLE_NOT_SHAREABLE", 154: "HANDLE_NOT_FOUND", 155: "INVALID_SUBHANDLE",
    156: "HANDLE_BATCH_IN_USE", 157: "HANDLE_BATCH_COMMIT_FAILURE",
    158: "UNABLE_TO_CREATE_HASH_TABLE", 159: "INSERT_HASH_TABLE_DATA_FAILED",
    160: "UNSUPPORTED_BACKING_STORE", 161: "UNABLE_TO_DESTROY_BM_HEAP",
    162: "UNKNOWN_INIT_SERVER_STATE", 163: "NO_FREE_DEVICEIDS_AVALIABLE",
    164: "INVALID_DEVICEID", 165: "DEVICEID_NOT_FOUND", 166: "MEMORY_TEST_FAILED",
    167: "CPUPADDR_TEST_FAILED", 168: "COPY_TEST_FAILED",
    169: "SEMAPHORE_NOT_INITIALISED", 170: "UNABLE_TO_RELEASE_CLOCK",
    171: "CLOCK_REQUEST_FAILED", 172: "DISABLE_CLOCK_FAILURE",
    173: "UNABLE_TO_SET_CLOCK_RATE", 174: "UNABLE_TO_ROUND_CLOCK_RATE",
    175: "UNABLE_TO_ENABLE_CLOCK", 176: "UNABLE_TO_GET_CLOCK",
    177: "UNABLE_TO_GET_PARENT_CLOCK", 178: "UNABLE_TO_GET_SYSTEM_CLOCK",
    179: "UNKNOWN_SGL_ERROR", 180: "SYSTEM_POWER_CHANGE_FAILURE",
    181: "DEVICE_POWER_CHANGE_FAILURE", 182: "BAD_SYNC_STATE",
    183: "CACHEOP_FAILED", 184: "CACHE_INVALIDATE_FAILED", 185: "TASK_FAILED",
    186: "NOT_READY",
}


def syscall_name(nr):
    return SYSCALL_NAMES.get(nr, "sys_%d" % nr)


def decode_cmd(cmd):
    return (cmd & 0xFF, (cmd >> 8) & 0xFF, (cmd >> 16) & 0x3FFF,
            (cmd >> 30) & 0x3)


def is_bridge_cmd(cmd):
    nr, typ, size, _ = decode_cmd(cmd)
    return nr == BRIDGE_NR and typ == ord('d') and size == BRIDGE_SIZE


def read_syscall(path):
    try:
        with open(path, "r") as f:
            line = f.read().strip()
    except (FileNotFoundError, ProcessLookupError, PermissionError):
        return None
    if not line or line.startswith("running"):
        return None
    parts = line.split()
    try:
        nr = int(parts[0])
        args = [int(x, 16) for x in parts[1:]]
    except (ValueError, IndexError):
        return None
    return nr, args


def read_mem(pid, addr, length):
    try:
        with open("/proc/%d/mem" % pid, "rb", buffering=0) as f:
            f.seek(addr)
            return f.read(length)
    except (OSError, ValueError):
        return None


def read_u32(pid, addr):
    raw = read_mem(pid, addr, 4)
    if not raw or len(raw) != 4:
        return None
    return struct.unpack("<I", raw)[0]


def parse_package(pid, addr):
    raw = read_mem(pid, addr, BRIDGE_SIZE)
    if not raw or len(raw) != BRIDGE_SIZE:
        return None
    bid, size, pin, pout, insz, outsz, hsvc = struct.unpack("<IIIIIII", raw)
    out = dict(bridge_id=bid, index=bid & 0xFF, size=size, hParamIn=pin,
               hParamOut=pout, in_size=insz, out_size=outsz,
               hKernelServices=hsvc)
    if pout:
        e = read_u32(pid, pout)
        if e is not None:
            out["eError"] = e
    return out


def comm(pid):
    try:
        with open("/proc/%d/comm" % pid, "r") as f:
            return f.read().strip()
    except OSError:
        return "?"


def threads(pid):
    try:
        return [int(t) for t in os.listdir("/proc/%d/task" % pid)
                if t.isdigit()]
    except OSError:
        return []


def scan(pid, verbose):
    """Return a bridge package if any thread is parked in the bridge ioctl."""
    c = comm(pid)  # read once, at sample time, so it is never '?' post-exit
    for tid in threads(pid):
        sc = read_syscall("/proc/%d/task/%d/syscall" % (pid, tid))
        if not sc:
            continue
        nr, args = sc
        if verbose:
            sys.stdout.write("  pid=%d tid=%d %s\n"
                             % (pid, tid, syscall_name(nr)))
        if nr != NR_IOCTL or len(args) < 3:
            continue
        fd, cmd, arg = args[0], args[1], args[2]
        if not is_bridge_cmd(cmd):
            continue
        pkg = parse_package(pid, arg)
        if pkg is None:
            continue
        pkg.update(pid=pid, tid=tid, comm=c, fd=fd, cmd=cmd, arg=arg)
        return pkg
    return None


def load_ids(path):
    names = {}
    if not path or not os.path.exists(path):
        return names
    for line in open(path):
        m = line.split()
        if len(m) >= 2 and m[0].isdigit():
            names[int(m[0])] = m[1]
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pids", nargs="*", type=int)
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--samples", type=int, default=500)
    ap.add_argument("--interval", type=float, default=0.003)
    ap.add_argument("--ids", default="/tmp/bridge-ids.txt")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    if args.all:
        pids = [int(n) for n in os.listdir("/proc") if n.isdigit()
                and comm(int(n)) in CLIENTS]
    elif args.pids:
        pids = args.pids
    else:
        ap.error("give one or more pids, or --all")

    names = load_ids(args.ids)
    seen = {}
    for _ in range(args.samples):
        for pid in pids:
            pkg = scan(pid, args.verbose)
            if not pkg:
                continue
            key = (pid, pkg["comm"], pkg["index"], pkg.get("eError"))
            seen[key] = seen.get(key, 0) + 1
            if args.verbose:
                print_line(pkg, names)
                sys.stdout.flush()
        time.sleep(args.interval)

    sys.stdout.write("--- %d reads over %d pids ---\n"
                     % (args.samples, len(pids)))
    if not seen:
        sys.stdout.write(
            "(no thread was inside the bridge ioctl; a healthy compositor "
            "idles in epoll_pwait)\n")
        return 2
    for (pid, c, idx, e), n in sorted(seen.items(), key=lambda kv: -kv[1]):
        sys.stdout.write("pid=%-6d %-12s id=%-4d %-34s eError=%s x%d\n"
                         % (pid, c, idx, names.get(idx, "?"),
                            err_name(e), n))
    return 0


def err_name(e):
    if e is None:
        return "?"
    return "%u(%s)" % (e, PVRSRV_ERROR.get(e, "?"))


def print_line(pkg, names):
    sys.stdout.write(
        "t=%.3f BRIDGE pid=%d tid=%d %-12s fd=%d id=%d %-30s size=%d "
        "in=0x%x/%d out=0x%x/%d arg=0x%x eError=%s\n"
        % (time.monotonic(), pkg["pid"], pkg["tid"], pkg["comm"], pkg["fd"],
           pkg["index"], names.get(pkg["index"], "?"), pkg["size"],
           pkg["hParamIn"], pkg["in_size"], pkg["hParamOut"],
           pkg["out_size"], pkg["arg"], err_name(pkg.get("eError"))))


if __name__ == "__main__":
    sys.exit(main())
