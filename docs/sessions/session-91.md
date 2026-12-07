# Session 91 (absolute) — the Kumo handle bug is found: the web process sends a NULL source-sync handle

> Numbering: absolute `91` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 85**
> (`absolute = Linux-era + 6`).  Continues session 90, which made the pvr render
> node export a buffer and found the page still gray on a handle error.

Date: 2026-12-06 (local; the bench ran past midnight UTC into 2026-12-07).
Unit state at the end: **Linux 7.3.3** on hd3, region 0 `0x02C1DDC2` (no flash),
region 1 `20a5edd3…`, `BOOTCTR_FCTRY` **`0x31`**, GPU bound to the closed
`pvrsrvkm`, desktop on the SGX540, Kumo not running.

## Goal of this session

HANDOFF §0d's experiment: ask for a second composite and see whether the
one-shot handle mismatch repeats, moves, or resolves.  The operator steered the
session twice — first to (B) a confirmation run then (A) host-side disassembly,
then to instrumentation when run-to-run variation made a single log line
untrustworthy.  The session ended by identifying the defect and its owner.

## Confirmed (measured, read in a file, or seen on the bench)

* **The inherited stack was exactly the session-90 state.**  Driver
  `pvrsrvkm`; module md5 `1b561565…`; `libgbm.so.1.0.0` `3b95d1b8…` and
  `libEGL_amber.so.0.0.0` `a041c092…` (the matched pair).  Checked before every
  run (trap 450's "arms actually in place" applies to inheriting a fix).
* **THE BUG: the web process submits a kick with `ui32NumSrcSyncs = 1` and
  `ahSrcKernelSyncInfo[0] = 0`.**  Instrument 3 (below) logged the kick and every
  `SYNC_INFO` alloc/free together:

  ```
  S91LIFE KICK  pid=1818 nsrc=1 s0=0 s1=0 s2=0
  S91LIFE FAILED at ahSrcKernelSyncInfo[0] (h=0 e=149)
  ```

  `pid 1818` = `WPEWebProcess`.  **No `ALLOC` in the entire log returned
  `h=0`**, and `INDEX_TO_HANDLE(i) = i + 1` (`services4/srvkm/common/handle.c:81`),
  so 0 is not a producible handle.  `HANDLE_TO_INDEX(0) = 0xFFFFFFFF`
  (same file, line 82) ⇒ `INDEX_IS_VALID` false ⇒ `e=149`
  `PVRSRV_ERROR_HANDLE_INDEX_OUT_OF_RANGE`.  **4** kicks with `nsrc=1 s0=0`,
  **4** failures; every `nsrc=0` kick from that process passed.
  (`docs/captures/kumo-null-srcsync-2026-12-06.txt`)
* **The KM is exonerated — this is the control.**  In the same boot log
  `catacomb` (pid 1553) allocates real `SYNC_INFO` handles
  (`h=18/22/24/66/68/6a/6c`, indices 23/33/35/101/103/105/107) and kicks with
  real source syncs (`0x122`, `0x124`, `0x126`, `0x12e`, `0x130`, `0x13a`,
  `nsrc` 1 and 2) throughout — **140 kicks, 0 failures** (59 with `nsrc=0`,
  25 with 1, 8 with 2).  Instrument 2 agrees on a different boot: pid 1529
  (the same compositor) did **192 kicks, 0 failures**, 62 of them carrying
  source syncs.  The allocator, the lookup and the free path are correct.
  (both captures)
* **The three error codes seen across sessions are ONE defect.**  149
  `INDEX_OUT_OF_RANGE` (this session, `h=0`), 150 `NOT_ALLOCATED` (`h=0x222`,
  index 545 inside the table but `TYPE_NONE`) and 151 `TYPE_MISMATCH`
  (session 90's `6 != 5`) are the same UM defect carrying whatever value
  occupied the array slot.  (instrument-2 and instrument-3 captures)
* **Handles are small integers — `INDEX_TO_HANDLE(i) = i + 1` holds.**  Real
  values printed with `%lx`: `hDev=1 hCCB=15 hTA3D=18 hTA=0 h3D=24`; desktop
  source syncs `0x122`–`0x13a`.  (`kumo-kick-values-2026-12-06.txt`)
* **`%p` in a kernel printf is a HASH.**  Instrument 1 printed
  `hCCB=9dd237b3` for **all 226 kicks from 8 different processes** — the tell.
  The DDK formats through `vsnprintf` (`VBAppend`, `pvr_debug.c:290`), so
  `%p` hashing applies.  (`kumo-kick-field-2026-12-06.txt`; trap 475)
* **The `e` ordinals agree with the messages.**  149/150/151 in
  `services4/include/servicesext.h` are exactly the three handle errors, so the
  `(%d)` in `PVRSRVLookupHandle: Error looking up handle (%d)` **is** the enum
  value.  Session 90's "(151) is `UNABLE_TO_LOCK_PAGES`, a coincidence" was
  over-cautious.
* **The `PVR_ABI_COMPAT` struct fork is not in play.**  The shipped UM's
  `headers/usr/include/pvrsgx/include4/sgxapi_km.h`
  (`local/work/sgx-um/…`, md5 `b0ac4007…`) defines `SGX_MAX_SRC_SYNCS_TA 32`
  and references `PVR_ABI_COMPAT` **zero** times; the KM builds the same arm.
  Reproduce the offsets with `tools/bench/gpu/khkick-offsets.py`.
* **The wedge victim varies, and it is always a fence wait.**  Most runs left
  `catacomb` in `LinuxEventObjectWait`; one run left `catacomb` in
  `do_epoll_wait` (IPC responsive) and parked `ThreadedCompositor` **inside the**
  web process instead.  Always **0** `HWRecoveryResetSGX`, **0** additional
  `PVR_K:(Error)` and **0** DSI errors.  `reboot -f` clears it; Kumo was never
  closed.  (operator: "the panel is now wedged")
* **The desktop is unregressed, including on the instrumented modules:** every
  fresh boot had 0 `PVR_K`/DSI errors, 8 clients on dev 129,
  `GL renderer "PowerVR SGX 540"`, panel `connected`/`On`, `bl_power` 0.
* **Kumo fetches the page over usb0.**  With `wlan0` down there is no default
  route, so `https://example.com` never loads (run 1 was therefore a non-run);
  a host `python3 -m http.server` on `169.254.0.2:8000` is fetched every time
  (host log `GET /` 200/304).
* **Bench values read at the close (measured, not recalled):** region 0 sha256
  `70474c0169c8771a29cfa2cf9edea2e196e4d725becd5706b01d23a5bf205975`, read
  from media (`dd if=/dev/mmcblk1 bs=1M skip=129 count=10 | head -c 10450520`)
  and **identical to `boot/chainloader/kernel.img`** (10 450 520 B, CRC
  `0x02C1DDC2`, magic `0xD7C82D1F`); region 1
  `20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`; hd3
  ext4 magic `53ef` at `0x49000438`, UUID
  `aed244ce021b4bd8903105c4a56dd213`, 122191872 sectors (= 62.5 G loop);
  `BOOTCTR_FCTRY = 0x31`
  (`pbrpmb: topup: BOOTCTR_FCTRY at block 0x3a record@196 = 31000000`,
  `0x31 >= threshold 0x1e, no write`).

## Inferred (reasoning from evidence, not directly measured)

* **The defect is userspace, in the fence/submit path.**  Strength: strong.
  The KM's own machinery is exercised successfully by `catacomb` on the same
  boot, and the bad value is a *zero*, which no allocator state can produce.  It
  must be written by the UM between obtaining a fence and submitting the kick.
* **The leading candidate is a fence whose creation/import failed while the
  count was already incremented.**  Strength: moderate.  It explains the
  intermittency (only the failing import produces 0) and the fact that the same
  array otherwise carries valid handles.  Not yet read in source.
* **The bug only bites the web process because it is the only client that
  imports a fence from another process.**  Strength: moderate — `catacomb`
  produces fences, the web process consumes them; the other clients hold no
  source syncs in most kicks.
* **One refused kick is enough to explain the gray page.**  Strength: strong.
  After it, that web process issues zero further kicks while the desktop keeps
  kicking, and its compositor thread is parked on the refused fence.

## Part A — the free host-side read (the shipped userspace)

Blobs pulled from the unit and md5-verified byte-identical (`libsrv_um.so`
`9a3f0ef1…`, `libpvr_dri_support.so` `52e71076…`, `libdbm.so` `fb3b3350…`).

`SGX_CCB_KICK` has a `PVR_ABI_COMPAT` fork in `include4/sgxapi_km.h`:
`SGX_MAX_SRC_SYNCS_TA` is **32**, or **8** when `PVR_ABI_COMPAT == 1.7.862890`.
The fork moves `hTA3DSyncInfo` from +632 to +536 — a 96-byte shift that would
make the KM read a `MEM_INFO` where the client wrote a `SYNC_INFO`, i.e. exactly
session 90's `(6 != 5)`.  It is **not** that: the shipped UM header defines 32
and references `PVR_ABI_COMPAT` zero times, the KM builds 32, and
`hCCBKernelMemInfo` is at **+32 on both**.  `tools/bench/gpu/khkick-offsets.py`
reproduces both layouts and states which evidence is load-bearing.

`SGXKickTA` (`libsrv_um`, `0xaa3c`) is the counterpart of `SGXDoKickBW`: it
zeroes its temporaries, fills the kick, and calls the bridge dispatcher.
`PVRSRVAllocSyncInfo` (`0x6da0`) creates the SYNC_INFO objects (type 6) — 24
bytes of UM memory, then a bridge call.  Neither library names the failing field
in a symbol, which is why the decisive step was a kernel instrument.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Instrument the handles with `%p`."**  The kernel hashes `%p`, so instrument
  1's values were meaningless — and worse, *invariant*
  (`hCCB=9dd237b3` for 226 kicks from 8 processes) in a way I read past.  Killed
  by printing with `%lx` on the next boot: real values were small integers.
  **Trap 475.**
* **"Therefore `HANDLE_TO_INDEX(h) = h − 1` is wrong; withdraw it."**  Wrong
  twice over: the retraction rested on a hash, and the arithmetic is correct
  (verified against real alloc/free pairs).  A retraction built on bad data
  closes a correct line of reasoning.  **Trap 475.**
* **"632 bytes of memset proves the UM's struct arm."**  `SGXKickTA` zeroes 632
  bytes; 632 *looked* like `end-of-ahSrcKernelSyncInfo` for the 32-sync arm, but
  that is **628** (632 is the UM struct's end, and the zeroed object is a
  different stack buffer).  The conclusion (32 arm) was right and came from the
  headers, not from that number.
* **"Run 1 reproduced the fault."**  It was not a run: `wlan0` was down, so the
  page never loaded and no composite happened.  The tell is `kumo.log` stopping
  after three lines with no `SGXKickSubmit`, and no `GET /` in the host log.
* **"Disable dmabuf in Kumo/WPE and it will render"** (the operator's proposal,
  investigated at their request).  Killed by reading `AcceleratedSurface.cpp`:
  even `RenderTargetSHMImage` calls `RenderTargetShareableBuffer::sync()` →
  `GLFence::create()` → `eglCreateSyncKHR`, i.e. the very fence that becomes the
  source sync.  A SHM build would have cost hours and left the same defect.
  (The operator's instinct that dmabuf is WPE-only was *correct*; only the fix
  direction was wrong.)
* **"`WPE_DRM_DEVICE=/dev/dri/card1` changes the allocator"** (session 90's
  attempt 3).  The web process selects
  `DRMDeviceManager::mainGBMDevice(NodeType::Render)` — the main device's render
  node — and `card1`/`renderD129` are the same pvr device, so it cannot.  A
  prescribed experiment contradicted by the record (trap 459's class); recorded
  so it is not run.
* **"An unconditional `PVR_DPF` is a safe instrument in `handle.c`."**  It is
  not: with `ignore_loglevel` on the cmdline it prints on the hottest path in
  the driver, and one boot took minutes to answer SSH with a black panel (the
  operator had to reboot).  It also produced a false alarm on my side — I
  guessed the boot was dead when the instrument was merely flooding.  **Trap
  476.**

## Unknown / open questions

* **Which layer writes the 0 and increments the count.**  *Settle with:* reading
  `AcceleratedSurface.cpp` (`sync()`, `willRenderFrame()`,
  `createRenderingFence()`) and `SGXKickTA` in `libsrv_um`.  No bench time
  needed.
* **Whether a failed import, or a release/use ordering, is the trigger.**
  *Settle with:* the same source read; instrument 2 caught a *stale* (freed)
  handle and instrument 3 a *null*, so both orderings may exist.
* **Whether a UM fix is sufficient or WPE also needs changing.**  *Settle with:*
  locating the write, then choosing the patch site (DECISIONS §141 permits
  patching the 1.17 pvrports userspace).
* **The `card1` DRI-image BO segfault at an FBO clear** (session 90) is
  unchanged and still only matters if something imports `card1` GBM BOs through
  EGL.
* The `7a-*` non-GPU items are unchanged (CPU supply, PID-1 affinity, USB
  teardown, GEM growth, DPMS binding, `pvr-dbmfix` packaging).

## Superseded / uncertain

* **"The first composite fails with a handle-TYPE mismatch"** (STATE/HANDOFF,
  session 90) — it fails with a type mismatch, an index-out-of-range or a
  not-allocated depending on the run; all three are the same UM defect.
  Current: STATE's NEXT paragraph, traps 473–476.
* **"`(151)` is `UNABLE_TO_LOCK_PAGES`, a coincidence of numbering"** (session
  90) — it is `HANDLE_TYPE_MISMATCH`; the ordinal and the message agree.
  Current: trap 473.
* **"The failing handle is stale (released before the kick)"** (this session's
  intermediate result, `h=0x222`) — the null (`h=0`) is the reproducible case;
  the stale handle is the same defect with a recycled slot.  Current: trap 476.
* **"`HANDLE_TO_INDEX(h) = h − 1` is not the encoding"** (this session's
  intermediate retraction) — it is, and was verified against real handles.
  Current: trap 475.
* **"Disabling dmabuf is the fix"** — it is not; the fence path is where the bad
  source sync originates.  Current: ROADMAP 7a-browser, HANDOFF §0d.

## Artefacts produced

* **Captures (tracked):** `docs/captures/kumo-null-srcsync-2026-12-06.txt`
  (**the answer**), `kumo-kick-values-2026-12-06.txt` (real values, the stale
  handle, the non-wedging compositor), `kumo-kick-field-2026-12-06.txt` (field
  name; its values are `%p` hashes and are marked superseded),
  `kumo-handle-errors-2026-12-06.txt` (the three pre-instrument runs, the ordinal
  decode, the ABI elimination).
* **Probe (tracked):** `tools/bench/gpu/khkick-offsets.py` — the KM/UM
  `SGX_CCB_KICK` offsets for both `PVR_ABI_COMPAT` arms, with the load-bearing
  evidence named.
* **Traps added:** 473, 474, 475, 476 (see KNOWN-ISSUES §2).
* **Two instrumented KMs, both reverted and proven:** `04d4f4ac…` (`%p`,
  worthless values) and `aa9db39a…` (`%lx` + `handle.c` lifetime, the run that
  produced the answer).  `pvrsrvkm_omap4_sgx540_120.ko` is back to
  `1b561565…` and `depmod -a 7.3.3` was re-run; the working module is kept on
  the unit as `…ko.work-s91`; `dmesg | grep -c S9` is 0 on the closing boot.
  **The source revert had to be done twice:** the first restore replaced only
  the *module* and left instrument 3 in `handle.c` and
  `bridged_sgx_bridge.c` — caught at wrap-up by grepping the tree, which I
  should have done before reporting it clean.  Both files are now byte-identical
  to their pristine copies (`79cc8c7e…` / `677c8fe7…`) with 0 `S9` hits.
* **No flash, no RPMB write, no MCT/NVRAM write.**  Six `reboot -f` (wedges, the
  two instrument loads, the two reverts, one operator-initiated).
