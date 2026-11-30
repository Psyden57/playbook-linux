# Kumo's first composite: a user/kernel handle-type mismatch — DDK ABI, or the client's buffer path?

Session 90.  **Open.**

## The claims

**A. The mismatch is a DDK handle-ABI problem.**  The pvr userspace
(`libsrv_um`, from the `MightyM17/sgx-ddk-um` `c7dbb0a0` tarball) and the kernel
module are built from the same DDK (1.17.4948957 — the module prints
`UM DDK-(4948957) and KM DDK-(4948957) match`), so this would mean the *handle
types the client asks for* are wrong for the buffers it was given, not that the
two halves disagree about numbering.

**B. The mismatch is in the buffer path the Mesa patch introduced.**  The web
process now receives a dumb buffer allocated on `card1` and PRIME-exported,
rather than a DDK device-memory buffer.  If WPE/the DDK expects a
device-memory-backed `MEM_INFO` where it now gets a dma-buf-imported one, the
type it looks up (a `SYNC_INFO` handle) would not be the type registered.

## Evidence

**For both, shared — the measurement** (`docs/captures/kumo-render-node-2026-11-30.txt`):

```
[ 3323.236755] PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 5)
[ 3323.236938] PVR_K:(Error): PVRSRVLookupHandle: Error looking up handle (151)
[ 3323.601531] PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 4)
[ 3323.601745] PVR_K:(Error): PVRSRVLookupHandle: Error looking up handle (151)
```

* `handle.h`: 4 = `DEV_MEM_HEAP`, 5 = `MEM_INFO`, 6 = `SYNC_INFO`.  The KM is
  asked to look up a **`SYNC_INFO`** on a slot holding a **`MEM_INFO`** (once a
  `DEV_MEM_HEAP`).
* `(151)` is the **error code** in `PVRSRVLookupHandle: Error looking up handle
  (%d)`, not a handle number.  151 in the error enum happens to be
  `UNABLE_TO_LOCK_PAGES`, which is a coincidence of numbering and misled the
  first reading of this log.
* **One-shot**: 4 lines in 0.36 s at t = 3323 s, then silence for the rest of
  the run.  The page never paints.
* The **same run** shows the buffer gate passed: `WPEWebProcess` on dev 129, no
  `Failed to extract DMA-buf attributes`.

**For A.**  The DDK's own recovery path then could not re-initialise the SGX
(`SGXInitialise failed (24)` = `DEVICE_REGISTER_FAILED`, looping), which is a
kernel-side failure independent of which client asked.  That is consistent with
a driver in a bad state rather than a client bug — though it followed a client
teardown, so it does not separate the two.

**For B.**  This is the *only* thing session 90 changed in the buffer path, and
the mismatch appears at the first composite, i.e. exactly when the new
`card1`-allocated buffer is first handed to the SGX.  Before the Mesa patch the
web process never got a buffer at all, so there is no "before" measurement of
this stage to compare against.

## What is uncertain

* Whether the type mismatch would also occur with a **DDK-allocated**
  (device-memory) buffer — i.e. whether it is caused by the dma-buf import path
  specifically.  There is no run in which the web process got a device-memory
  buffer AND a working export, so the two cannot be separated from existing
  evidence.
* Whether `SYNC_INFO`-vs-`MEM_INFO` is a *stale handle* (freed and reused by a
  different object type) rather than a type confusion at the API boundary.  A
  handle-reuse bug would look identical in this log.

## What would settle it

1. One Kumo run with the web process on **`card1`** (`WPE_DRM_DEVICE`), where the
   buffer comes from the DDK's own DRI-image path rather than the dumb/PRIME
   detour (session 89's wedge predates the Mesa fix, so that run needs
   repeating).  If the mismatch disappears, B is right.
2. A second composite after the first (reload).  If the mismatch is *only* the
   first buffer, it is a per-buffer type confusion, not a systemic ABI fault.
3. The `libsrv_um` side: `dbm` and `pvrsrvinit` are source, so the handle types
   they request can be read; only `libpvr_dri_support` is a blob.
4. A `PVR_K` trace of the handle allocation (`PVRSRVAllocHandle` with its
   `eType`) around the first composite would name the caller directly.
