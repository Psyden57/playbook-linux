# Report 298 — the Kumo NULL source sync, read from source: the count is copied but the array is not validated

Date: 2026-12-07 (session 92, Linux-era 86).  **Source read only — one boot, no
experiment, nothing flashed, no module changed.**  Answers HANDOFF-91 §0d
("The next step needs no bench time: read source").

Sessions 90 and 91 established the *symptom* by instrumentation: the
`WPEWebProcess` submits an `SGXDoKickBW` with `ui32NumSrcSyncs = 1` and
`ahSrcKernelSyncInfo[0] = 0`, and the KM refuses it with `e=149`
`PVRSRV_ERROR_HANDLE_INDEX_OUT_OF_RANGE`.  This report reads the **producer** and
the **consumer** of that array in the code we actually run, and names the defect
and the patch site.

## 0. Headline

**The handoff's leading hypothesis is not supported.**  WPE's
`AcceleratedSurface` fence path does *not* count a fence whose export failed:
`sync()` falls back to `clientWait()` when `exportFD()` returns nothing, and
`willRenderFrame()` only `serverWait()`s when `importFD()` succeeded.  The
defect is one layer lower, in the **closed DDK's GLES/UM source-sync
bookkeeping**, and it has an exact, testable shape:

* the **producer** stores a `PVRSRV_CLIENT_SYNC_INFO *` into the render
  surface's source-sync array and increments the count **without checking that
  the sync info's kernel handle is non-zero**; and
* the **consumer** (`SGXKickTA` in `libsrv_um`) copies the count and then copies
  each entry's `hKernelSyncInfo` (offset **+20**) into
  `sCCBKick.ahSrcKernelSyncInfo[i]` **with no validity check**.

A sync info that carries `hKernelSyncInfo == 0` therefore becomes
`ahSrcKernelSyncInfo[0] = 0` in the kick, and the KM's handle lookup computes
`HANDLE_TO_INDEX(0) = 0xFFFFFFFF` → `e=149`.  That is the observed failure,
exactly.

## 1. What WPE actually does (and does not do)

Read from `wpewebkit-2.54.3` (`local/work/src/wpe-src/wpewebkit-2.54.3.tar.xz`),
`Source/WebKit/WebProcess/WebPage/CoordinatedGraphics/AcceleratedSurface.cpp`:

```cpp
// line 252
void AcceleratedSurface::RenderTargetShareableBuffer::sync(bool useExplicitSync)
{
    if (auto fence = createRenderingFence(useExplicitSync)) {
        m_renderingFenceFD = fence->exportFD();
        if (!m_renderingFenceFD)
            fence->clientWait();          // <- export failed: wait, do NOT count
    } else if (!m_surface->useSkia())
        glFlush();
}

// line 242
std::unique_ptr<GLFence> ...::createRenderingFence(bool useExplicitSync) const
{
    auto& display = PlatformDisplay::sharedDisplay().glDisplay();
    if (useExplicitSync && supportsExplicitSync()) {
        if (auto fence = GLFence::createExportable(display))
            return fence;                 // <- fall back to a plain fence
    }
    return GLFence::create(display);
}

// line 228
void ...::willRenderFrame()
{
    if (m_releaseFenceFD) {
        if (auto fence = GLFence::importFD(..., WTF::move(m_releaseFenceFD)))
            fence->serverWait();          // <- only when the import succeeded
    }
    ...
}
```

`GLFenceEGL::createEGLFence()` (`Source/WebCore/platform/graphics/egl/
GLFenceEGL.cpp`) returns `nullptr` when `eglCreateSync*` yields `EGL_NO_SYNC`, and
`GLFence::createExportable()`/`importFD()` return `nullptr` when the context or
the extension is missing — all three are checked at each use above.  WPE never
writes into an array and increments a count independently; there is no
fence-counted-without-a-handle path here.  **The §0d hypothesis is closed.**

## 2. The producer — the DDK GLES driver

`AttachTextureDependency` is the function that attaches a texture's sync object
to the surface's source-sync list.  The reference DDK source (1.8 drop,
`eurasia/eurasiacon/opengles2/drawvarray.c:2089-2137`) is:

```c
if (psTex->psEGLImageTarget && psTex->psEGLImageTarget->psMemInfo
        && ((psTex->psEGLImageTarget->ui32Flags & EGLIMAGE_FLAGS_COMPOSITION_SYNC)
                || (gc->sAppHints.bEnableAppTextureDependency)))
{
    psMemInfo = psTex->psEGLImageTarget->psMemInfo;
}
...
/* Don't add the dependency if we've already seen this sync object */
for (i = 0; i < gc->psRenderSurface->ui32NumSrcSyncs; i++)
    if (gc->psRenderSurface->apsSrcSurfSyncInfo[i] == psMemInfo->psClientSyncInfo)
        return;

if (gc->psRenderSurface->ui32NumSrcSyncs == SGX_MAX_SRC_SYNCS) { warn; return; }

gc->psRenderSurface->apsSrcSurfSyncInfo[...] = psMemInfo->psClientSyncInfo;  // <- no validity check
gc->psRenderSurface->ui32NumSrcSyncs++;                                     // <- count bumped anyway
```

**The strided 1.17 binary is the same routine.**  In the shipped
`libGLESv2_PVR_MESA.so.1.17.4948957` it is at **0xba80** (the nearest exported
symbol is `glDrawElements`, so objdump labels it `glDrawElements+0xa10`; the
binary is stripped, so the identification is by shape — same EGLImage-target
gate, same 32-entry cap, same store-then-increment — not by a symbol).  One
difference from the 1.8 source: 1.17 de-duplicates on the *kernel handle*
(`[entry + 20]`) rather than the client pointer.  The instruction sequence is:

```
ba80:  movw  r2, #8868 @ 0x22a4    ; r2 = offsetof(render surface, ui32NumSrcSyncs)
ba84:  push  {r4, r5, r6, r7}
ba86:  mov   r7, r0
ba88:  ldr   r5, [r0, r2]          ; r5 = ui32NumSrcSyncs
ba8a:  add   r2, r0
ba8c:  cbz   r5, bac6              ; count == 0 -> insert as entry 0
ba8e:  ldr   r6, [r1, #20]         ; r6 = candidate sync info's hKernelSyncInfo
ba90:  movs  r3, #0
ba98:  ldr.w r4, [r2, #4]!         ; r4 = apsSrcSurfSyncInfo[i]
ba9e:  ldr   r4, [r4, #20]         ; r4 = that entry's hKernelSyncInfo
baa0:  cmp   r4, r6                ; de-duplicate by KERNEL HANDLE, not pointer
baa2:  bne   ba94
baa4:  movs  r0, #0                ; already present -> return
...
baaa:  cmp   r5, #32               ; SGX_MAX_SRC_SYNCS
baac:  it    ne
baae:  addne r2, r5, #1            ; new count
bab0:  beq   baa4                  ; full -> return
bab2:  addw  r5, r5, #2218         ; array is at +0x22a8, count at +0x22a4
bab6:  movw  r3, #8868 @ 0x22a4
babc:  str.w r1, [r7, r5, lsl #2]  ; array[count] = psClientSyncInfo
bac0:  str   r2, [r7, r3]          ; ui32NumSrcSyncs = count + 1
bac4:  bx    lr
```

(An earlier draft began the listing at `0xba82`, which splits the 4-byte
`movw r2, #0x22a4` and made objdump print the second halfword as
`movs r2, #164`.  Starting at the real function entry `0xba80` gives the true
offset, and the store at `0xbac0` uses the same `0x22a4` — count at `+0x22a4`,
array at `+0x22a8`, i.e. adjacent.  This is trap 452 applied to objdump's own
alignment: a listing that starts mid-instruction invents constants that are not
there.)

Two facts matter.  First, the de-duplication key is `[entry + 20]`, i.e.
`hKernelSyncInfo` (`PVRSRV_CLIENT_SYNC_INFO` field offsets measured on the unit's
own ABI, §4).  Second, **there is no branch that rejects a candidate whose
`hKernelSyncInfo` is 0** — the only guards are "already present" and "array
full".  A zero-handle sync info is therefore stored and counted like any other.

## 3. The consumer — `SGXKickTA` in the shipped `libsrv_um`

The reference source (`eurasia/services4/srvclient/devices/sgx/
sgxkick_client.c:3044`) is unambiguous:

```c
for (i=0; i<psKickSubmit->ui32NumSrcSyncs; i++)
    sCCBKick.ahSrcKernelSyncInfo[i] = psKickSubmit->apsSrcSurfSyncInfo[i]->hKernelSyncInfo;
sCCBKick.ui32NumSrcSyncs = psKickSubmit->ui32NumSrcSyncs;
```

**No check that `hKernelSyncInfo` is non-zero.**  The shipped 1.17
`libsrv_um.so.1.17.4948957` `SGXKickTA` (`0xaa3c`) implements exactly this at
**0xb2f2**, and the loop is the whole defect:

```
b2f2:  ldr.w ip, [sl, #484]      ; ip = source count (the submit record)
b2f6:  str.w r8, [r5, #52]
b2fa:  cmp.w ip, #0
b2fe:  beq.n b318                ; count == 0 -> skip
b300:  add   r3, sp, #548        ; r3 = &apsSrcSurfSyncInfo[0] copy on the stack
b302:  addw  r2, sp, #1196       ; r2 = &sCCBKick.ahSrcKernelSyncInfo[0] (stack)
b306:  add.w r0, r3, ip, lsl #2  ; r0 = end of the source array
b30a:  ldr.w r1, [r3], #4        ; r1 = apsSrcSurfSyncInfo[i]      (sync info PTR)
b30e:  cmp   r3, r0
b310:  ldr   r1, [r1, #20]       ; r1 = ->hKernelSyncInfo            <- no validity check
b312:  str.w r1, [r2], #4        ; destination handle array[i] = r1
b316:  bne.n b30a
b318:  ldr   r1, [sp, #8]
b31a:  str.w ip, [r5, #500]      ; kick.ui32NumSrcSyncs = count  (UM +500)
```

`[r1, #20]` is `hKernelSyncInfo` on the unit's 32-bit ABI (§4).  A zero there is
copied straight into the kick, and the count is copied unconditionally at
`0xb31a`.  This is the "count says N, array says 0" shape trap 476 described —
seen on the UM side, not the KM side.

## 4. The offsets, measured rather than assumed

Both offsets used above — `hKernelSyncInfo` at **`+20`** in
`PVRSRV_CLIENT_SYNC_INFO`, and the count at **`+500`** — were confirmed three
ways rather than read by eye.  Careful with `+500`: it is
`ui32NumSrcSyncs` in the **UM-side** `SGX_CCB_KICK` (the struct `SGXKickTA`
fills before the bridge call), with `ahSrcKernelSyncInfo[]` at `+504`.  The KM's
own kick has no `bLastInScene`, so the same count is at **`+496`** there and the
array at `+500` — which is why `khkick-offsets.py` prints the array at
`UM +504 / KM +500` and the disassembly's `str.w ip, [r5, #500]` is the UM count.
(An earlier draft of this paragraph had these two swapped.)

* **Compiled for the unit's own ABI.**  The shipped headers
  (`local/work/sgx-um/headers/usr/include/pvrsgx/include4/`) compiled with
  `arm-linux-gcc -DLINUX -static` and run **on the unit** give

  ```
  == PVRSRV_CLIENT_SYNC_INFO (size 24)
    psSyncData       +0
    hMappingInfo     +16
    hKernelSyncInfo  +20
  == PVRSRV_CLIENT_MEM_INFO (size 44)
    psClientSyncInfo +24
    hKernelMemInfo   +32
  ```

  A host 64-bit build of the same program prints `+24`/`+40`, which is **wrong**
  for the target — the first build here was a reminder of that.

* **The CCB kick field offsets** were already solved in session 91 by
  `tools/bench/gpu/khkick-offsets.py` (`ahSrcKernelSyncInfo` UM `+504`, KM
  `+500`), consistent with the `str.w ip, [r5, #500]` above.

* **The consumer's dereference** `ldr r1, [r1, #20]` matches the compiled
  `hKernelSyncInfo +20` exactly, and the producer de-duplicates on the same
  field.

## 5. Why `hKernelSyncInfo` can be 0, and what publishes it

The KM path that *creates* a client sync info for an imported dma-buf is
`PVRSRVMapDmaBufBW` (`local/kernel-tree/drivers/gpu/drm/pvrsgx/
1.17.4948957/eurasia_km/services4/srvkm/bridged/bridged_pvr_bridge.c:1584`).
It has two arms:

```c
if (psMapDmaBufIN->ui32Attribs & PVRSRV_MEM_NO_SYNCOBJ) {
    OSMemSet(&psMapDmaBufOUT->sClientSyncInfo, 0, sizeof(PVRSRV_CLIENT_SYNC_INFO));
    psMapDmaBufOUT->sClientMemInfo.psClientSyncInfo = IMG_NULL;   // NULL pointer
} else {
    ... fill psSyncData / devVAddrs / hMappingInfo ...
    PVRSRVAllocSubHandleNR(psPerProc->psHandleBase,
                           &psMapDmaBufOUT->sClientSyncInfo.hKernelSyncInfo, ...);
    psMapDmaBufOUT->sClientMemInfo.psClientSyncInfo = &psMapDmaBufOUT->sClientSyncInfo;
}
```

Two observations, both load-bearing:

1. **The `NO_SYNCOBJ` arm publishes a NULL *pointer*.**  That would fault at the
   consumer's `ldr r1, [r1, #20]` — it does not produce `h = 0`.  So the
   observed failure is **not** the `NO_SYNCOBJ` flag: it is a **non-NULL sync
   info whose handle field is 0**.

2. **The sub-handle allocation is `PVRSRVAllocSubHandleNR` — the no-return-value
   variant** (`handle.h:536`), which is documented as safe *only* when the
   caller has an open handle batch and `PVRSRVCommitHandleBatch` can detect the
   failure.  `PVRSRVMapDmaBufBW` **opens no batch** (the `NEW_HANDLE_BATCH_*`
   macro is used by `AllocDeviceMem`, `MapDevMem`, `MapDevClassMem`,
   `WrapExtMem`, the SGX context registrations and the shared-PB calls — not by
   `MapDmaBuf`).  `PVRSRVAllocSubHandle` sets `*phHandle = IMG_NULL` on entry and
   only overwrites it on success, so a failed allocation **leaves the field 0,
   silently, and the function still returns success.**  The `NO_SYNCOBJ` arm's
   `OSMemSet` is the only zeroing on this path; the else arm relies on the handle
   value alone.

That is the most plausible origin of `hKernelSyncInfo == 0` for an imported
buffer, and it is a *separate, genuine defect* from the one in §2/§3: the
GLES/UM pair would be fixed by validating the handle, and the KM would be fixed
by batching the sub-handle (or checking the result).  **Which of the two bit us
is not proven by this read** — the fix must tolerate either, and instrument 4
(§7) names it.

Note also that this arm's `psClientMemInfo.psClientSyncInfo` is a **pointer into
the bridge OUT buffer**, not a separately-allocated object, which is why the UM
must copy it (see the UM's own `PVRSRVMapDmaBuf` at `0x574c`: it allocates 24
bytes at `0x585a` and copies the 24-byte OUT sync info into it, storing the
pointer at `meminfo + 24`).

## 6. The patch site

The defect that produces the refused kick is the **unvalidated handle in the
userspace source-sync list**.  Three candidate sites, cheapest and narrowest
first:

1. **The producer, `libGLESv2_PVR_MESA` 0xba80 (preferred).**  Reject the
   candidate when its `hKernelSyncInfo` is 0 *before* storing and incrementing.
   This fixes the invariant at its origin — the array and the count stay
   consistent, so the consumer needs no change and every later kick is clean.
   The candidate value is already in `r6` (`ldr r6, [r1, #20]` at `0xba8e`), but
   only on the `count != 0` path; the `count == 0` path (`0xbac6 → 0xbab2`)
   bypasses it, so the guard has to be entered from both.  That is a small
   rewrite, not a one-instruction patch.

2. **The consumer, `libsrv_um` `SGXKickTA` 0xb2f2.**  Load `[entry, #20]`, skip
   entries whose value is 0, and store *the clamped count*.  This is
   conceptually the exact inverse of the producer bug ("copy the count
   unconditionally") and needs no knowledge of which producer wrote the entry —
   but it is a tight 4-instruction loop with no spare register and no nearby
   code cave, so it is the more fragile patch.

3. **The KM, `PVRSRVMapDmaBufBW`.**  Add a `NEW_HANDLE_BATCH_OR_ERROR` /
   `COMMIT_HANDLE_BATCH_OR_ERROR` pair, so a failed sub-handle allocation fails
   the map instead of returning success with handle 0.  This is correct and
   upstream-shaped, but it makes the import fail rather than the kick — the web
   process would then have no buffer at all — and a KM change costs a boot and
   the module swap.  Do this as well, after 1, not instead of it.

**DECISIONS §141 permits patching the 1.17 pvrports userspace**, and this is a
genuine defect (unlike §142's type-3 gate, which is deliberate design).  The
measured `card1` behaviour must be re-checked after any patch: trap 467's rule is
that a conditional's two arms are a matched pair, and the same applies to any
change near this de-duplication.

## 7. What would settle the remaining question, in one boot

**Instrument 4** — a PID-gated `PVR_DPF` in `PVRSRVMapDmaBufBW` printing
`attribs`, the allocated `hKernelSyncInfo`, and the caller's pid, for the web
process only (`PVR_DPF` on this path is *not* the hot `handle.c` path trap 476
warned about, but gate it anyway).  It answers: is the handle 0 because the
sub-handle allocation failed (KM), or because the meminfo reaching the GLES
array was never given one at all (UM)?  The answer chooses between patch 3 and
patch 1 — but patch 1 is correct either way, which is why it is preferred.

## 8. What was *not* done

No flash, no module change, no `reboot -f`, no RPMB/NVRAM/MCT write.  The unit
was read over `usb0` after the session-92 boot:

| item | value |
|---|---|
| OS | Linux `7.3.3 #5 SMP`, uptime 278 s at first read |
| GPU | `56000000.gpu` → `pvrsrvkm`; `card1`/`renderD129` + `card0`/`renderD128` |
| module | `1b561565…` (the working GEM build) — the instrumented ones are gone |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…` (the patched pair) |
| `BOOTCTR_FCTRY` | **`0x30`** (`pbrpmb: topup: … = 30000000`, `0x30 >= threshold 0x1e, no write`) — health check only |
| panel | `card0-LVDS-1 connected`, `bl_power` 0 |
| battery | Full, 100 %, 4.077 V |
| net | `usb0` `169.254.0.1/16` UP; **`wlan0` UP** this boot (DORMANT); dropbear up |
| clients | 8 lines in `dri/1/clients`; 0 `PVR_K:(Error)` |
| Kumo | **not running** |

## 9. Artefacts

* This report.
* `tools/bench/gpu/khkick-offsets.py` (session 91) — the kick field offsets.
* The offset probe source and its on-unit output are reproduced in §4 (the probe
  is three lines of `offsetof` and is not worth tracking as a tool).
* Source read: `wpewebkit-2.54.3` `AcceleratedSurface.cpp` / `GLFenceEGL.cpp`;
  the 1.8 DDK drop `drawvarray.c` / `sgxkick_client.c`; the **shipped** 1.17
  `libGLESv2_PVR_MESA.so.1.17.4948957` (0xba80) and
  `libsrv_um.so.1.17.4948957` (0xaa3c, loop at 0xb2f2) disassembled with
  `arm-linux-objdump -M force-thumb`; the **shipped 1.17 KM source** at
  `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`
  (`bridged_pvr_bridge.c:1584`, `handle.h:536`, `handle.c:1684`).

**The 1.8 drop is *not* the code we run** (trap 463); every claim above about the
1.17 binaries is backed by the 1.17 disassembly, and the 1.8 source is cited only
where it matches — which, on these two functions, it does instruction for
instruction.

## 10. The patch, built and run (same session)

Patch 1 was implemented and deployed.  `tools/bench/gpu/gles2-srcsync-guard.py`
writes only bytes `0xba88..0xba93`:

    ba88  ldr  r6, [r1, #20]   ; reordered from ba8e
    ba8a  cbz  r6, baa4        ; <- the guard: handle 0 -> return without storing
    ba8c  ldr  r5, [r0, r2]
    ba8e  add  r2, r0
    ba90  cbz  r5, bac6        ; empty-array case, unchanged
    ba92  movs r3, #0
    ba94  cmp  r3, r5          ; the de-dup loop and everything after is untouched
    ba96  beq.n baaa

stock `ce00fb37…` -> patched `5727eaa7…`, same size.  The stock file is kept on
the unit as `…so.1.17.4948957.stock-s92`; `--undo` round-trips byte-identically.

**Two drafts were rejected before one was deployed, and both are worth
recording.**  (a) The first deleted `ba94`/`ba96` as "slack" — they are the
de-dup loop's `cmp`/`beq`, and removing them makes the loop read past the array.
(b) The second dropped `cbz r5, bac6` as redundant with the loop's own compare —
it is not: the loop reads `array[0]` *before* its first compare, so with
`count == 0` it reads an element that does not exist (the first-ever entry on a
fresh surface).  Both were caught by modelling the control flow over seven input
classes before writing anything, which is now part of the tool.

**Result, measured (capture `kumo-srcsync-guard-run-2026-12-07.txt`):**

* **Not one handle error of any kind** across two full Kumo runs — no 149, no
  150, no 151, no `SGXKickSubmit: failed call to SGXDoKick`.  The defect this
  report names is fixed.  (Previous four sessions: that line defined the run.)
* **The desktop is unregressed**: on the SGX540, `catacomb`/`tabula`/`epitaph`
  on dev 129, `catacomb` in `do_epoll_wait` at idle, `PVR_K:(Error)` 0.
* **The page still does not composite, and the wedge has changed.**  Session 91's
  wedge was `catacomb` blocked in `LinuxEventObjectWait`; on the patched library
  `catacomb` instead **spins** — wchan 0, ~39 % of a core, half its samples in
  `/proc/PID/syscall` = 54 (`ioctl`) on fd 27 (`/dev/dri/renderD129`) with
  command `0x401c6440` = `DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`
  returning `0xb` (EAGAIN).  `epitaph` freezes and `grim` cannot complete.  So
  the remaining failure is a **busy retry in the pvr bridge**, not a blocked
  fence, and there is no kernel-side error accompanying it.

**What that leaves.**  The source-sync defect is closed.  The next question is
why the compositor spins in `PVRSRV_BRIDGE_PACKAGE` with EAGAIN after Kumo's
first frames — a fresh investigation, and the capture has the fd, the command,
the return code and the CPU profile for it.

