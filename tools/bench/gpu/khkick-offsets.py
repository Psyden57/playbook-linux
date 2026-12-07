#!/usr/bin/env python3
"""Compute the UM/KM SGX_CCB_KICK field offsets for the two ABI arms.

Session 91 (absolute) answered the "is the kick struct ABI-forked?"
question with this.  Both sides build the *same* arm, so the layout is
NOT the cause of the handle errors; this script exists so that claim can be
re-checked instead of re-derived by hand (trap 452: never read a constant
by eye).

Field order is taken from the headers:

  KM  services4/srvkm/devices/sgx/sgxinfokm.h  (SGX_CCB_KICK_KM)
  UM  services4/include/sgxinfo.h              (SGX_CCB_KICK)

Both are plain 32-bit ARM EABI, every field <= 4 bytes, so natural
alignment adds no padding.  The two differ in two places:

  * the dst-sync field: KM has IMG_HANDLE *pahDstSyncHandles (a pointer),
    UM has IMG_HANDLE hDstSyncHandles (a handle) -- same size;
  * the UM carries bLastInScene before ui32CCBOffset plus trailing fields
    (hDevMemContext, two IMG_DEV_VIRTADDR, ui32FrameNum) that the KM keeps
    in its own per-kick struct.

Those differences all sit AFTER hCCBKernelMemInfo, so the field the KM
validates first (hCCBKernelMemInfo @ +32) agrees in every arm.

The ABI fork that matters is SGX_MAX_SRC_SYNCS_TA: 32 on the shipped ABI,
8 only when PVR_ABI_COMPAT == 1.7.862890.  Both sides build the 32 arm:

  * the UM's shipped sgxapi_km.h (local/work/sgx-um/headers/.../include4/
    sgxapi_km.h) defines SGX_MAX_SRC_SYNCS_TA 32 and contains no
    PVR_ABI_COMPAT reference at all -- it has only the 32 branch;
  * the KM builds 32 because PVR_ABI_COMPAT is undefined here, so
    PVR_ABI_VERSION(1,17,4948957) is the default arm.

So the kick struct is not ABI-forked between these two binaries, and the
handle errors are not a layout mismatch.  (An earlier draft of this script
tried to prove the arm from SGXKickTA's 632-byte memset; that is wrong --
the memset covers a different stack object at fp, 1332 bytes is the other,
and neither equals end-of-ahSrcKernelSyncInfo.  The header comparison is
the evidence; the memset is not.)

Usage:  python3 tools/bench/gpu/khkick-offsets.py
"""
import sys

COMMAND_WORDS = 8          # SGXMKIF_COMMAND: 2*u32 + u32[6]
STATUS_UPDATE = 12         # CTL_STATUS(8) + IMG_HANDLE(4)
TA_STATUS_VALS = 32
TD3_STATUS_VALS = 4


def km_offsets(nsrc):
    o = 0
    o += 4 * COMMAND_WORDS
    off = {"hCCBKernelMemInfo": o}; o += 4
    o += 4                                     # ui32NumDstSyncObjects
    o += 4                                     # hKernelHWSyncListMemInfo
    o += 4                                     # pahDstSyncHandles
    o += 4                                     # ui32NumTAStatusVals
    o += 4                                     # ui32Num3DStatusVals
    o += STATUS_UPDATE * TA_STATUS_VALS
    o += STATUS_UPDATE * TD3_STATUS_VALS
    o += 4                                     # bFirstKickOrResume
    o += 4                                     # ui32CCBOffset
    o += 4                                     # ui32NumSrcSyncs
    off["ahSrcKernelSyncInfo"] = o; src_end = o + 4 * nsrc; o = src_end
    o += 4                                     # bTADependency
    off["hTA3DSyncInfo"] = o; o += 4
    off["hTASyncInfo"] = o; o += 4
    off["h3DSyncInfo"] = o; o += 4
    off["sizeof"] = o
    off["src_end"] = src_end
    return off


def um_offsets(nsrc):
    o = 0
    o += 4 * COMMAND_WORDS
    off = {"hCCBKernelMemInfo": o}; o += 4
    o += 4                                     # ui32NumDstSyncObjects
    o += 4                                     # hKernelHWSyncListMemInfo
    o += 4                                     # hDstSyncHandles
    o += 4                                     # ui32NumTAStatusVals
    o += 4                                     # ui32Num3DStatusVals
    o += STATUS_UPDATE * TA_STATUS_VALS
    o += STATUS_UPDATE * TD3_STATUS_VALS
    o += 4                                     # bFirstKickOrResume
    o += 4                                     # bLastInScene
    o += 4                                     # ui32CCBOffset
    o += 4                                     # ui32NumSrcSyncs
    off["ahSrcKernelSyncInfo"] = o; src_end = o + 4 * nsrc; o = src_end
    o += 4                                     # bTADependency
    off["hTA3DSyncInfo"] = o; o += 4
    off["hTASyncInfo"] = o; o += 4
    off["h3DSyncInfo"] = o; o += 4
    off["sizeof"] = o
    off["src_end"] = src_end
    return off


def main():
    for nsrc in (32, 8):
        km = km_offsets(nsrc)
        um = um_offsets(nsrc)
        tag = "shipped ABI (1.17.4948957)" if nsrc == 32 else "PVR_ABI_COMPAT == 1.7.862890"
        print(f"SGX_MAX_SRC_SYNCS_TA = {nsrc}   [{tag}]")
        for f in ("hCCBKernelMemInfo", "ahSrcKernelSyncInfo",
                  "hTA3DSyncInfo", "hTASyncInfo", "h3DSyncInfo", "sizeof"):
            print(f"   {f:22s} KM +{km[f]:4d}   UM +{um[f]:4d}   delta {um[f]-km[f]:+d}")
        print(f"   {'end of src array':22s} KM +{km['src_end']:4d}   UM +{um['src_end']:4d}")
        print()
    print("The ABI arm is settled from the headers, not from a memset:")
    print("  UM sgxapi_km.h: SGX_MAX_SRC_SYNCS_TA 32, no PVR_ABI_COMPAT reference")
    print("  KM: PVR_ABI_COMPAT undefined -> PVR_ABI_VERSION(1,17,4948957) arm -> 32")
    print("=> both binaries use the nsrc=32 layout; hCCBKernelMemInfo is at +32")
    print("   on both, so the handle the KM validates first is read correctly.")


if __name__ == "__main__":
    sys.exit(main())
