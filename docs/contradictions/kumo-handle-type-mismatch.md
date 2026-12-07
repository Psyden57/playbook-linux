# Kumo's first composite: the web process sends a NULL source-sync handle

Session 90 opened this; **session 91 identified the field, the value, and the
owner.**  Captures (in order of usefulness):
`docs/captures/kumo-null-srcsync-2026-12-06.txt` (**the answer**),
`kumo-kick-values-2026-12-06.txt`, `kumo-kick-field-2026-12-06.txt` (its values
were `%p` hashes; trap 475).

## The answer, measured

`handle.c` was instrumented to log every `SYNC_INFO` alloc/free, and
`SGXDoKickBW` to log the kick (all `%lx`):

```
S91LIFE KICK  pid=1818 nsrc=1 s0=0 s1=0 s2=0
S91LIFE FAILED at ahSrcKernelSyncInfo[0] (h=0 e=149)
```

* `pid 1818` = **`WPEWebProcess`**.
* The kick declares **`ui32NumSrcSyncs = 1`** and sets
  **`ahSrcKernelSyncInfo[0] = 0`** — a **NULL** handle.
* **Nothing ever allocated it:** not one `ALLOC ... h=0` in the whole log, and
  `INDEX_TO_HANDLE(i) = i + 1`, so 0 is not a producible handle.
  `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒ `e=149` `INDEX_OUT_OF_RANGE`.
* **4** kicks with `nsrc=1 s0=0`, **4** failures; every `nsrc=0` kick passed.

## Why three different error codes were seen

The slot holds whatever the UM put there:

| value | error | seen |
|---|---|---|
| `0` (null) | 149 `INDEX_OUT_OF_RANGE` | this run; and run 2 (`0xFFFFFFFF`) |
| recycled-then-freed slot | 150 `NOT_ALLOCATED` | `h=0x222` |
| live slot of another type | 151 `TYPE_MISMATCH` | session 90 (`6 != 5`) |

**One defect, three symptoms.**  The UM puts a non-live entry in a source-sync
array slot while claiming `ui32NumSrcSyncs` counts it.

## The claims, resolved

**A. DDK handle-ABI / struct-layout problem — DEAD.**  The shipped UM's
`sgxapi_km.h` has only the 32-sync arm; `hDevCookie`/`hCCB`/`hTA3D`/`h3D` all
validate on the failing kick.

**B. The Mesa buffer path is not the failing object.**  The failing slot is a
source sync, not the CCB mem-info.

**C. A userspace defect — CONFIRMED, and the KM is exonerated.**  `catacomb`
(pid 1553) allocates real SYNC_INFO handles (`h=18/22/24/66/68/6a/6c`) and kicks
with real source syncs (`0x122`–`0x13a`, `nsrc` 1–2) throughout, **never
failing**.  The KM allocates, looks up and releases correctly; the web process
hands it a zero.

## Consequence for the "bypass dmabuf" idea

Still not a fix: `AcceleratedSurface`'s fence path is exactly what produces the
source sync.  But note the direction has changed — the question is now "why does
WPE/the DDK count a fence it does not have?", which is a **userspace** bug of the
kind DECISIONS §141 explicitly permits patching.

## The wedge

Victim varies: sometimes `catacomb` (system compositor), sometimes the web
process's own `ThreadedCompositor` — both park in `LinuxEventObjectWait` on the
fence of the refused kick.  **0 `HWRecoveryResetSGX`, 0 additional DSI errors.**
`reboot -f` clears it; closing Kumo is never needed.

## What is uncertain

* **Which layer writes the 0 and increments the count.**  Candidates, cheapest
  first: (1) WPE's `AcceleratedSurface`/`RenderTargetShareableBuffer::sync()`
  incrementing a count for a fence whose import failed; (2) `libsrv_um`'s
  `SGXKickTA` copying a UM list containing an empty entry; (3) the imported
  fence's provenance (the web process is the only client importing a fence).
  *Settle with:* source reading — this is now a UM question and needs no bench
  time.
* Whether a failed `eglCreateSyncKHR`/import is silently leaving 0 (most likely,
  and it would explain the intermittency: the failure only happens when the
  import fails).

## What would settle it

1. Read `AcceleratedSurface.cpp`'s `sync()`/`willRenderFrame()` and
   `RenderTargetShareableBuffer` for a path that counts a sync before/without a
   successful `GLFence::create()`/`importFD()`.
2. Read `SGXKickTA` in `libsrv_um` for where `ui32NumSrcSyncs` is derived.
3. Only then decide the patch site (UM vs WPE).



