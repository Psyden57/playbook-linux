# Handoff — session 91 (absolute) → session 92

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 92 = Linux-era 86**, written at the
session-91 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 91 RESULT: THE BUG IS FOUND — in USERSPACE.  The web process sends a
> NULL source-sync handle.**  Instrumenting `handle.c` (every `SYNC_INFO`
> alloc/free) *and* the kick together gave one line pair:
>
> ```
> S91LIFE KICK  pid=1818 nsrc=1 s0=0 s1=0 s2=0
> S91LIFE FAILED at ahSrcKernelSyncInfo[0] (h=0 e=149)
> ```
>
> `pid 1818` is `WPEWebProcess`.  The kick declares **`ui32NumSrcSyncs = 1`** and
> sets **`ahSrcKernelSyncInfo[0] = 0`** — a NULL — and **no `ALLOC` in the whole
> log ever produced `h=0`** (`INDEX_TO_HANDLE(i) = i+1`), so
> `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒ `e=149`.  4 such kicks, 4 failures; every
> `nsrc=0` kick passed.
>
> **The KM is exonerated:** `catacomb` in the same log allocates real SYNC_INFO
> handles and kicks with real source syncs (`0x122`–`0x13a`), never failing.  The
> three error codes seen across sessions (149/150/151) are ONE userspace defect
> with whatever value occupied that slot.
>
> **Next step needs no bench time: READ SOURCE.**  `AcceleratedSurface.cpp`'s
> `sync()`/`willRenderFrame()`/`RenderTargetShareableBuffer` (a fence counted
> while its `GLFence::create()`/`importFD()` failed ⇒ 0 in the slot) and
> `SGXKickTA` in `libsrv_um` (where `ui32NumSrcSyncs` is derived).  The fix is in
> userspace, which DECISIONS §141 explicitly permits patching.
>
> **A "disable dmabuf" Kumo/WPE build is still NOT the fix** — but for a
> different reason now: the fence path is exactly what produces the bad source
> sync, so the work belongs in that path, not in removing it.
>
> **The wedge victim varies** (system compositor usually, the web process's own
> `ThreadedCompositor` once) and is always a fence wait in
> `LinuxEventObjectWait` with 0 `HWRecoveryResetSGX` / 0 DSI errors.  `reboot -f`
> clears it; closing Kumo is never needed.
>
> **Session 90's fix — the render-node BUFFER — is in Mesa `gbm_dri`, and it is
> installed.  It is not the fix for the session-91 bug.**  DRM core refuses
> `CREATE_DUMB`/`MAP_DUMB` to **any** render client with `EACCES` (measured on
> `renderD128`/omapdrm as well — not a driver defect).  So `gbm_dri` now opens
> the matching **primary** node once, allocates a dumb buffer through it,
> skips `map_dumb` on that path (the pvr driver's own `PVRMMap` cannot serve
> dumb objects), and PRIME-exports the handle through the fd that owns it.
> `mesa-pvr-dri-classic` was **replaced on the unit** via
> `apk add --force-overwrite` from the session-90 build.
>
> **The DDK userspace is NOT the lever for the RENDER NODE — but it is where the
> remaining bug lives.**  Two separate findings, do not merge them:
> (a) *Render-node allocation.*  `PVRDRIGetDeviceTypeFromFd` returns **3** for a
> pvr render node (`strcmp(name,"pvr")==0` ⇒ 3, else 2), and the type-3 branch
> deliberately skips `dbm_device_create`, so that screen has no dbm device.
> Session 90 tried patching the `moveq` to 2: it fixed nothing and **breaks
> `card1`** (measured — the library then segfaults at
> `glEGLImageTargetTexture2DOES`).  That gate is vendor design; do not force it.
> (b) *The source-sync handle.*  Session 91 found a genuine **userspace defect**
> (the web process submits `ui32NumSrcSyncs = 1` with a NULL handle), and
> DECISIONS §141 permits patching the 1.17 pvrports userspace.  That one should
> be fixed.
>
> **`libgbm` and `libEGL_amber` are a matched pair.**  The EGL platform code
> compiles `struct gbm_dri_device`/`gbm_dri_bo`, so installing one without the
> other **segfaults in `eglInitialize`**.  Install the APK, never single files.
>
> **Three wrong turns that cost time — read them before touching this area.**
> (a) Driving `PVRDRIBufferCreate` directly from ctypes with a guessed signature
> **hung the unit** and cost the operator a power cycle; use the GBM/EGL path a
> real client uses.  (b) A library override must carry the name the loader looks
> up (`libdbm.so.1` by SONAME, `libpvr_dri_support.so` as the bare name
> `pvr_dri.so` `dlopen`s) — a copy under any other name is silently ignored and
> makes a working patch look inert.  (c) `0x300c` is `EGL_BAD_PARAMETER`, not
> `EGL_BAD_MATCH`: `EGL_LINUX_DMA_BUF_EXT` requires `ctx == EGL_NO_CONTEXT`, so
> session 89's "the pvr EGL refuses imports" was a probe error.

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH, and a
GPU-composited desktop **on the closed stack** are **done**; the one open item is
the **browser**.  It is no longer a driver gap: session 89 gave the pvr DRM
driver GEM/dumb/PRIME, session 90 made the **render node** export a buffer, and
session 91 identified the remaining fault as a **NULL source-sync handle the web
process puts in its kick** — a userspace defect (§0d).

## 0a. Where the graphics work has got to — the closed stack is LIVE, patched, and renders

* **Measured state at the session-90 close; unchanged at the session-91 close
  except where §0d differs:** `56000000.gpu` bound to
  `/sys/bus/platform/devices/56000000.gpu/driver` → `pvrsrvkm`; `card1`
  `DRIVER=pvrsrvkm`; module `pvrsrvkm_omap4_sgx540_120` md5
  **`1b56156591cf0d10a54b4cced306b94c`** (the **patched** GEM build, 349 288 B)
  plus `drm_dma_helper`; `PVR_K: UM DDK-(4948957) and KM DDK-(4948957) match.
  [ OK ]`; desktop on the SGX540; 0 `PVR_K:(Error)`, 0 DSI errors.  **GEM
  8 objects / 14 725 120 B, largest 2 457 600 B (1.00× a frame) is a session-90
  reading and was NOT re-read in session 91** — `dri/1/gem` does not exist on
  this build (`ls /sys/kernel/debug/dri/1/` = `clients`, `gem_names`, `name`),
  and `gem_names` has 1 line.  The **8** in the session-91 table is the *clients*
  count from `dri/1/clients`, not GEM objects; do not confuse the two.
* **The stock module is on the unit** as
  `…/eurasia_km/pvrsrvkm_omap4_sgx540_120.ko.stock-0x56e` (`56eac1ba…`).
  **Rollback of the kernel patch = copy it back, `depmod -a 7.3.3`, `reboot -f`.**
* **The two unpark blocks and the fix** — read `STATE.md`.
  In short: `/etc/modprobe.d/powervr-open.conf` removed, and
  `/etc/modprobe.d/powervr-closed.conf` added
  (`blacklist powervr_sgx`, `install powervr_sgx /bin/false`).
  **Rollback:** delete `powervr-closed.conf`, recreate `powervr-open.conf` with
  `install pvrsrvkm_omap4_sgx540_120 /bin/false`, `reboot -f`.
* **Why a load path and not a config value** (trap 461, still worth honouring):
  the module is ABI-identical to the kernel (`module_layout` `0x4b198d2a`,
  77/77 shared CRCs), so nothing about the build was ever the problem.
* **What the kernel patch changed:** the driver had no GEM/dumb/PRIME at all
  (trap 464).  With `0001-pvrsgx-gem-dumb-prime.patch`, **`card1`** exports a
  GBM buffer (`fd_for_plane0=5`, `gbm_bo_get_fd=6`) and `CREATE_DUMB`/PRIME
  round-trip.
* **The render node now exports too, and that is session 90's work** — not the
  kernel patch.  `renderD129` `gbm_bo_create(RENDERING)` returns
  `fd_for_plane0=6, gbm_bo_get_fd=7` once Mesa's `gbm_dri` allocates through the
  primary node and PRIME-exports it (installed; §0d).  The kernel patch is
  necessary for that (it gives the primary node dumb buffers) but not
  sufficient.
* **Patching the 1.17 pvrports userspace is ALLOWED** (DECISIONS §141) — that is
  how the Mesa patch was shipped — but it is **not the lever for the render
  node**; the DDK's type-3 gate is deliberate (§0d, DECISIONS §142).  Only the
  decade-old DDK 1.8 drop is out of scope.  **Session 91's remaining bug *is* a
  userspace defect**, so this permission applies to it directly.
* **netsurf is not an answer** (operator: modern pages do not load).  WebKit/Kumo
  is the requirement.


## 0b. What the open stack established — do NOT re-derive, and do not restart it casually

The whole account is in `local/open_powervr_sgx/` (reports 276–297, sessions
73–88, `canonical/DECISIONS-107-139.md`).  The four facts that matter:

1. **The VDM never leaves the control stream in a stalling frame** —
   `VDM_WAIT_FOR_KICK` (0x0348) b0 = 0 through the full 2 s, two clean boots; 1
   at idle and 1 throughout under `SGXGEN_NO_STATE`.
2. **`MTE_EMIT` b17 is what holds it there.**  Clearing it wakes the TE; clearing
   `SD` or setting `USEPIPE_ALL` does not.  The state-copy USSE task never emits.
3. **The client is proven** against the DDK's own 540 capture — so the wall is
   µkernel-side, not the stream.
4. **Nine axes closed**, ending with the launch-stub/dispatcher rewrite (three
   stages, three negatives) and the vendor-µkernel control (a launch-contract
   project — reports 296/297).

**To restart it** you would build the PDS dispatch layer: `DOUTD`/`DOUTA` in the
assembler, a real PDS program region, a routed entry offset, and the
vendor-contract secondary-attribute DMA whose numbers are derived in
`canonical/DECISIONS-107-139.md` (32 words = one chunk; `DOUTD` control
`0x01E0001F`, sideband `0x01800800`).  Multi-session, no frame guarantee.  **Do
not drift into this; it is a decision.**

## 0c. The media, and the way back

* **region 0 = `0x02C1DDC2`** — `boot/chainloader/kernel.img`, sha256 `70474c01…`,
  magic `0xD7C82D1F`.  Keep the image FILE.
* **region 1 = `20a5edd3…`** (64 MiB at raw `0x29000000`).
* **hd3 = the session-71 rebake** `5d3eac8f…`, block `0x4915`, grown to 62.5 G.
* **The closed-stack kernel** is `local/kernel-tree` (it built the running
  module after the session-89 GEM patch); the open-driver tree is
  `local/kernel-tree-sgx`.  **Unparking and the module swap both need no flash**
  — the closed module in `/lib/modules` is ABI-identical to the running kernel
  (`module_layout` `0x4b198d2a`).  See §0a for both rollbacks; §0d is the
  remaining userspace bug, not the unpark.
* **The session-90 Mesa package is live-root only** — it is *not* in the hd3
  image.  Reflashing hd3 `5d3eac8f…` would therefore **revert** the render-node
  fix (the image carries the stock `libgbm`/`libEGL_amber`).  After any hd3
  reflash, reinstall `mesa-pvr-dri-classic-21.3.9-r1.apk` from
  `local/work/nura/work/packages/edge/armv7/`.
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x825 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.

## 0d. WHERE SESSION 92 STARTS — the bug is found and it is USERSPACE

**The buffer gate is passed; do not re-do the Mesa/libdbm work or the unpark.**
Verify in three commands:

```sh
readlink /sys/bus/platform/devices/56000000.gpu/driver   # .../drivers/pvrsrvkm
md5sum /lib/modules/7.3.3/kernel/drivers/gpu/drm/pvrsgx/1.17.4948957/\
eurasia_km/pvrsrvkm_omap4_sgx540_120.ko                   # 1b561565… (GEM build)
md5sum /usr/lib/libgbm.so.1.0.0                           # 3b95d1b8… (patched)
```

**Session 91 found the bug.**  Three instruments on the closed-DDK KM.  The
decisive one logged every `SYNC_INFO` alloc/free in `handle.c` **and** the kick
in `SGXDoKickBW`, all with `%lx` (never `%p` — trap 475):

```
S91LIFE ALLOC pid=1818 h=215 idx=532 data=d912a580
S91LIFE KICK  pid=1818 nsrc=1 s0=0 s1=0 s2=0
S91LIFE FAILED at ahSrcKernelSyncInfo[0] (h=0 e=149)
```

* `pid 1818` = **`WPEWebProcess`**.  It declares **`ui32NumSrcSyncs = 1`** and
  puts **`ahSrcKernelSyncInfo[0] = 0`** — a **NULL**.
* **`h=0` is not producible:** `INDEX_TO_HANDLE(i) = i + 1`, and **no `ALLOC` in
  the entire log ever returned 0**.  So `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒
  `e=149` `INDEX_OUT_OF_RANGE`.
* **4** kicks with `nsrc=1 s0=0`; **4** failures.  Every `nsrc=0` kick passed.
* **The KM is exonerated:** `catacomb` (pid 1553) allocates real `SYNC_INFO`
  handles (`18/22/24/66/68/6a/6c`) and kicks with real source syncs
  (`0x122`–`0x13a`, `nsrc` 1 and 2 in that run; instrument 2 saw 1–4) —
  **140 kicks, 0 failures**.
* The three error codes seen over three sessions — 149 `INDEX_OUT_OF_RANGE`,
  150 `NOT_ALLOCATED`, 151 `TYPE_MISMATCH` — are **one userspace defect** with
  whatever value happened to sit in that slot.

**THE NEXT STEP NEEDS NO BENCH TIME — READ SOURCE.**  The UM counts a source
sync that is not a live SYNC_INFO handle.  In order:

1. **WPE** `Source/WebKit/WebProcess/WebPage/CoordinatedGraphics/AcceleratedSurface.cpp`
   and `AcceleratedSurface.h` — `RenderTargetShareableBuffer::sync()`,
   `willRenderFrame()`, `createRenderingFence()`.  Leading hypothesis: a fence is
   counted (or the array slot written) when `GLFence::createExportable()` /
   `importFD()` **fails**, leaving 0 while the count is already incremented.
   That also explains the intermittency — it only bites when the import fails.
   (Tree: `/tmp` extraction or re-extract from
   `local/work/src/wpe-src/wpewebkit-2.54.3.tar.xz`.)
2. **`libsrv_um`** `SGXKickTA` (`0xaa3c` in the shipped binary; disassemble with
   `local/toolchains/armv7-eabihf/bin/arm-linux-objdump`) — where
   `ui32NumSrcSyncs` is derived and copied into the kick.
3. Only then pick the patch site.  **Patching the 1.17 pvrports userspace is
   allowed** (DECISIONS §141) and this — unlike the type-3 gate — is a genuine
   defect, not vendor design.

**Two things NOT to do.**  Do not re-run the WPE `WPE_*` permutations (report 275
§1.2–§1.4).  Do not spend a run on `WPE_DRM_DEVICE=/dev/dri/card1` — the web
process selects the main device's *render* node, and `card1`/`renderD129` are the
same device.

**The wedge.**  Whichever thread waits on the refused kick's fence parks in
`LinuxEventObjectWait` — usually the system compositor (`catacomb`), once the web
process's own `ThreadedCompositor`.  **0** `HWRecoveryResetSGX`, **0** additional
`PVR_K:(Error)`, **0** DSI errors: it is a never-signalled fence, not a GPU
fault.  **`reboot -f` clears it**, and closing Kumo is never needed.

**Instrument hygiene, learned the hard way (trap 476).**  The `handle.c`
instrument printed on the hottest path in the driver with `ignore_loglevel` on
the cmdline, and one boot took minutes to answer SSH with a black panel.  Gate
such prints on a PID or a counter — an unconditional `PVR_DPF` there is not safe
to boot with.

## 1. Bench state at the session-91 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3` `#5 SMP`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  Read from media at the close (`dd if=/dev/mmcblk1 bs=1M skip=129 count=10 \| head -c 10450520`): sha256 `70474c0169c8771a29cfa2cf9edea2e196e4d725becd5706b01d23a5bf205975`, **identical to `boot/chainloader/kernel.img`** (10 450 520 B, magic `0xD7C82D1F`) |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — re-read from media this session (`dd bs=1M skip=656 count=64`); no flash |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G; verified this session by ext4 magic `53ef` at `0x49000438` and UUID `aed244ce021b4bd8903105c4a56dd213`; `/dev/loop0` ext4 rw, 122191872 sectors, 1009 MB used |
| `BOOTCTR_FCTRY` | **`0x31`** (`pbrpmb: topup: BOOTCTR_FCTRY at block 0x3a record@196 = 31000000`, `0x31 >= threshold 0x1e, no write`) — health check, not a budget; the Linux `/init` tops it up below `0x1e` |
| CPU | `nproc` 2; PID 1 affinity mask `3` (`0,1`) |
| GPU | **`card1`/`renderD129` = the CLOSED `pvrsrvkm`**, `card0`/`renderD128` = `omapdrm`.  `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`.  `/sys/kernel/debug/dri/1/clients` = 6 dev-129 entries from 3 clients (`catacomb`, `tabula`, `epitaph`) plus `elogind` on dev 1 |
| desktop | **SGX540** — `epitaph: GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957"` |
| module | **patched** closed **`pvrsrvkm_omap4_sgx540_120`** md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B, GEM/dumb/PRIME) + `drm_dma_helper`.  **Stock** kept as `…ko.stock-0x56e` (`56eac1ba…`, 348 024 B); **working copy** as `…ko.work-s91` (the rollback used this session) |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; **`powervr-open.conf` is gone** |
| firmware | the OPEN stack's files are all still on the unit and untouched (`sgx540_ukernel.bin` = `kick18ccb`, etc.).  **Inert while `powervr_sgx` cannot load** |
| panel | LVDS `card0-LVDS-1` `connected`, dpms `On`, `bl_power` 0; **0 DSI errors** on the closing boot |
| GEM | **not read this session** — `dri/1/gem` does not exist on this build (`ls` gives `clients`, `gem_names`, `name`).  The session-90 figures (8 objects / 14 725 120 B, largest 2 457 600 B) stand as history; the `8` clients on dev 129 are a *client* count, not GEM objects |
| WLAN | DHCP — **read it every time**.  **DOWN** at the close.  `usb0` `169.254.0.1/16` UP, dropbear running (3 procs) — **use usb0 for the bench** |
| **Mesa** | **`mesa-pvr-dri-classic` 21.3.9-r1 replaced (session 90)**: `libgbm.so.1.0.0` **`3b95d1b8…`**, `libEGL_amber.so.0.0.0` **`a041c092…`** — the patched pair.  Stock libgbm kept as `/usr/lib/libgbm.so.1.0.0.stock-s90` |
| libdbm | **stock on the unit** (`fb3b3350…`).  The session-90 source fixes are in the tree but **not deployed** |
| battery | `Full`, 100 %, **4.146 V** |
| browser | `wpewebkit-2.54.3-r1000`, `kumo-1.10.0-r1000` on the **live root only** (not in the hd3 image).  **Kumo not running**; the page was still gray — §0d |
| host | probes in `tools/bench/gpu/` (**27** Python/`ctypes` scripts + 6 C probes incl. `gbmprime{,2}.c`; results table in that directory's `README.md`), plus the pinned `sgx-ddk-um` source (**and its headers**, `local/work/sgx-um/`) and the kernel patch under `kernel/vendor/`; Mesa pvr source `local/work/mesa-pvr-src/`; DDK 1.8 drop at `/home/psyden/Pdrive/GFX_Linux_DDK-master` (not the code we run); open-stack archive `local/open_powervr_sgx/`; trees `local/kernel-tree` (closed) and `local/kernel-tree-sgx` (open) |


## 2. Working rules

* Read `docs/project/SAFETY.md` before any write.  One variable per boot.  An
  agent never writes RPMB; NVRAM read-only.
* Kernel printk goes to the panel; `console=ttyGS0` is inert.  Use `reboot -f`.
  **Ask the operator what is on the panel**; do not screenshot.
* **Do not restart `tinydm`** (trap 353), **do not leave Kumo running or kill it**
  (trap 367) — reboot.  **Closing a pvr client is the same hazard as killing
  one** (trap 472): a swipe-away wedged the GPU in a non-converging
  `HWRecoveryResetSGX` loop that only `reboot -f` clears.
* **Do not call `sync`** (trap 300).  `/tmp` is on the ext4 (trap 354).
* **Register reads:** only from inside the driver (trap 384).
* **Revert experiments and prove the revert.**  Look up every external fact.
  Write the durable fact into the repository in the same turn.
* **A uAPI "pass" is only evidence once the fence is understood** (trap 388).
* **Parse every ctlblk dump BY WORD INDEX**; **one word, one instrument** (trap
  422); **a word is free only if no store anywhere touches it** (trap 403).
* **A GPU-side marker's zero is not evidence** (trap 430, session 83) until a
  task of the **same class and pipe** has been seen to write.  On the open stack
  **no client task class could be that control in a stalling frame** — the
  vertex pipe services nothing, and the event pipe that ran is the µkernel's.
  (The per-instruction pitfalls are itemised once, in the archive:
  `local/open_powervr_sgx/canonical/KNOWN-ISSUES-traps-416-460.md`.)
* **A knob that RELOCATES is not a knob that COVERS** (trap 433, DECISIONS §125,
  session 84).  Check what an instrument does to the *layout* it is meant
  to probe, before trusting a sweep built on it — and prove it with `-n 0`
  (setup only, no render, so no GPU reset).  Session 83's
  `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` moved the tool's own general allocations
  instead of adding a range, so its size sweep was three duplicate points and its
  readings also unmapped the baseline.
* **A footprint that does not respond to the client is not a client field**
  (trap 433, session 84).  Before matching a measured size against a field, try
  to move it with that field's inputs; the writer here was invariant to surface
  size, kick count and the draw, which ruled out every candidate in one pass.
* **Time every failure mode, with a real clock** (trap 434, DECISIONS §126,
  session 84).  The page fault ends the job in ~0.07 s while the timeout takes
  2.05 s — the fault has been *masking* the wall, so **clear it before any
  mid-hang sample**.  Use `/proc/uptime`: the device's BusyBox `date` has no `%N`,
  and "0 ms" for every run is the tell that the clock is not working.
* **A readback must be shown able to see the write** (trap 434, session 84).
  `__clear_cache` on ARM *cleans*, so a read-time clean of a dirty pre-fill writes
  the pattern back over the GPU's data; flush the fill to DRAM once, before the
  render, and pre-fill with a pattern (not zeros) so "wrote zeros" and "never
  wrote" differ.  A zero from an unvalidated readback is *directional*, not
  evidence (trap 430 still stands).
* **Firmware builds**: explicit output paths; `build.py`'s output is raw and must
  be wrapped by `mkukfw --manifest`; the SAME `UK_*` flags for `test_emu.py`.
  **A module change costs a reboot**; never unbind pvrsrvkm live (trap 383).
  **GPU resets take `wlan0` down.**
* **Reboot before measuring anything if the boot's `open microkernel` line has
  wrapped out of dmesg** (trap 390) — or confirm the firmware file's md5.
* **A render can (intermittently) wedge the DMM and storm IRQ 147** (traps
  423/424): reboot, or read the GPU's registers mid-hang.
* **The client is proven (session 82)** — match the DDK capture/encoder before
  touching the µkernel; the wall is there.
* **Do not trust the SGX545's init-register offsets for the 540** (trap 428).

## 3. Appendix — the OPEN stack's build recipe (archived; not the active loop)

**Retained for reference only — the closed stack is the active route and needs no
build to run** (two modprobe.d files, §0a; the kernel patch is already built and
installed, `kernel/vendor/README.md`).  This recipe matters only if the open
stack is resumed, or if the next region-0 image has to change — e.g. to drop both
the cmdline `modprobe.blacklist=` and `powervr-open.conf` from a shipped rootfs
instead of patching them on the unit.  For a closed-stack kernel rebuild the tree
is `local/kernel-tree` (`CONFIG_SGX=y`, `CONFIG_PVRSGX_1_17_4948957=y`), the
driver comes from the vendored archive plus
`kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`, and the loop is
DEVELOPMENT.md §3, which builds region 0 and flashes block `0x825`.

```bash
# ALL paths below are relative to the CLONE (local/work/powervr_sgx), which is
# gitignored -- not to the repo root.  ROOT is the repo.
cd local/work/powervr_sgx
ROOT=$(cd ../../.. && pwd); export PATH=$ROOT/local/toolchains/armv7-eabihf/bin:$PATH
export SGX_ASM=$PWD/../sgxasm/sgx-asm

# 1. firmware (only if the µkernel changes).  The PRODUCTION recipe, verified in
#    session 87 to rebuild kick18ccb to d4087521... exactly, is UK_CCBTRACE=1 and
#    **NOT** UK_WAITLOG -- the two collide on ctlblk word 0x38 (DECISIONS 120,
#    trap 422).  Use the same UK_* flags for the gate.
F="UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100 UK_CCBTRACE=1"
env $F UK_BUILD_ID=<id> python3 ukernel/build.py sgx540 /tmp/<id>.bin /tmp/<id>.json
env $F SGX_CORE=sgx540 python3 ukernel/test_emu.py                 # all OK
python3 ukernel/golden/check.py                    # SGX545 golden 83b5b0a7…
python3 drm/tools/mkukfw.py /tmp/<id>.bin -o /tmp/<id>w.bin --manifest /tmp/<id>.json
python3 drm/tools/mkukfw.py --check /tmp/<id>w.bin                            # ok
# push (hd3 has NO scp/sftp-server — trap 391); preserve the old file first:
cat /tmp/<id>w.bin | ../../../tools/pbssh.sh 'cat > /lib/firmware/powervr_sgx/<name>.new; md5sum …'
# 2. module: build BOTH source copies (env.sh at the REPO root)
. $ROOT/tools/env.sh
cp drm/powervr_sgx/*.c drm/powervr_sgx/*.h $ROOT/local/kernel-tree-sgx/drivers/gpu/drm/powervr_sgx/
cd $ROOT/local/kernel-tree-sgx && make ARCH=arm CROSS_COMPILE=$CROSS_COMPILE \
  M=drivers/gpu/drm/powervr_sgx modules
#    deploy to /lib/modules/7.3.3/kernel/drivers/gpu/drm/powervr_sgx.ko, keeping
#    the old as .pre-<change>; then reboot -f (a module change costs a boot).
# 3. the frame tool (client-side; no reboot).  Plain usse_progs.h = production.
python3 tools/gen/mkusse.py > tools/gen/usse_progs.h     # needs SGX_ASM
arm-buildroot-linux-gnueabihf-gcc -static -O2 -Wall -DSGXGEN_DRM \
  -Idocs/uapi -Itools/gen \
  -I$ROOT/local/toolchains/armv7-eabihf/arm-buildroot-linux-gnueabihf/sysroot/usr/include/drm \
  -o /tmp/pb-frame drm/tests/powervr_sgx_frame.c tools/gen/sgxgen.c -lm
#    push as /tmp/powervr_sgx_frame.* and chmod +x (an upload loses the exec bit).
#    NOTE: the DDK drop lives on /home/psyden/Pdrive, which is NTFS (ntfs3).  That
#    is fine for the builds done so far (the drop has ZERO symlinks, so nothing
#    breaks), but if anything starts failing with permissions, case-folding or
#    symlink errors, copy the drop under local/work/ (ext4) and build there.
# 4. confirm `open microkernel <id>` in dmesg; null family FIRST; then background
#    the frame tool and sample /sys/kernel/debug/dri/129/status at ~0.5/1.4 s:
#      S=/sys/kernel/debug/dri/129/status
#      /tmp/powervr_sgx_frame.loc -n 1 >/tmp/r.txt 2>&1 & P=$!
#      sleep 0.5; grep -E 'CLKGATESTATUS|TE_STATE|DPM_PAGE_STATUS|DMS_CTRL|USE_CTRL' $S
#      sleep 0.9; grep CLKGATESTATUS $S; wait $P; grep -E 'frame 0|frames right' /tmp/r.txt
```

## 4. Useful local extracts

**All paths are repo-relative unless marked gitignored.**  The open-stack
material was archived in session 88; `local/` and `local/work/` are gitignored.

* **The open-stack archive** (`local/open_powervr_sgx/`, gitignored): `README.md`
  explains it; `reports/` = 276–297, `sessions/` = 73–88, `captures/`,
  `contradictions/`, `reference/` (the two SGX540 factsheets), and `canonical/`
  with the **removed canonical sections** (`KNOWN-ISSUES-traps-416-460.md`,
  `DECISIONS-107-139.md`, `ROADMAP-7a.md`) plus full snapshots of the five docs.
  **This is where traps 416+ and §107–139 now live**; the stubs in the tracked
  docs point here.
* **For the closed route:** `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz`,
  `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch` (this session's GEM
  work) and `kernel/vendor/README.md` (source, licence, sha256, the copy step,
  the build recipe and the `depmod` step) — the closed DDK is vendored and
  `local/kernel-tree` is the tree that builds it.
* **The browser gap:** `docs/reports/275-*.md` **is tracked** (kept on purpose —
  it is the closed-stack evidence).  All probes are in `tools/bench/gpu/`
  (tracked, `ctypes`, no compiler needed on the unit); the results table and
  what each one answers are in that directory's `README.md`.
* **The DDK drop** (`/home/psyden/Pdrive/GFX_Linux_DDK-master`, **on NTFS**): read
  it for anything about the closed stack's own behaviour — it is the
  `srvinit`/`srvclient` source the closed userspace is built from, and
  DECISIONS §118 cleared the whole drop as evidence.
* **libdbm:** `kernel/vendor/dbm-1.17.4948957/` (`dbm.c` patched with the 8×
  pitch fix **and** session 90's three pvr fixes; `dbm_stock.c` is the control
  arm) and `tools/bench/gpu/{build-libdbm.sh,dbmcheck.c}`.  **The system
  `libdbm` on the unit is stock (`fb3b3350…`)** — session 90's three fixes are
  validated in `/tmp` only.  Measured on the session-91 closing boot with that
  stock library: the desktop still renders on the SGX540 with 0 `PVR_K` errors.
  Result and history: report 285 (archived), `§135` in the tracked DECISIONS.
* **The clone** (`local/work/powervr_sgx/`, gitignored) is the *open* stack's
  tree; keep it for reference, but it is not the active route.


## 5. What could not be verified

Each item names what would settle it.  The open-stack questions moved with the
archive (`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`); what follows is
what is still open **on the closed route**.

**Settled in session 90 — do not re-test:** the pvr render node exports a
1.000× buffer; the SGX renders into an imported dumb buffer (CPU-verified); the
whole WebKit surface chain passes on `renderD129`; `CREATE_DUMB` is
`EACCES` on *any* render node (DRM core policy); the DDK classifies a pvr render
node as type 3 by design.  `STATE.md` carries the numbers.

**Settled in session 91 — do not re-derive:** the failing handle is the kick's
`ahSrcKernelSyncInfo[0]`, the web process writes **0** there while declaring
`ui32NumSrcSyncs = 1`, and the KM is correct (`catacomb` exercises the same path
successfully).  The `PVR_ABI_COMPAT` struct fork is eliminated.  The three error
codes (149/150/151) are one defect.  Captures in `docs/captures/kumo-*`.

* **Which userspace layer writes the 0.**  *Settle with:* reading
  `AcceleratedSurface.cpp` (`sync()`, `willRenderFrame()`,
  `createRenderingFence()`) and `SGXKickTA` in `libsrv_um` — no bench work.
  Then the patch site follows (DECISIONS §141 permits patching the 1.17
  pvrports userspace).
* **Whether a failed import or a release/use ordering is the trigger.**
  *Settle with:* the same source read.  Instrument 2 caught a *stale* (freed)
  handle and instrument 3 a *null*, so both orderings may exist.
* **Whether a UM fix is sufficient or WPE also needs changing.**  *Settle with:*
  locating the write, then choosing the site.
* **Why the `card1` DRI-image BO segfaults at an FBO clear.**  Its export is
  1.067× at 1024×600 (the DDK's own pitch rounding, pre-existing) and the crash
  reproduces **with stock libraries**, so it is not a regression from session 90
  and it is not the compositor's path.  *Settle with:* only if something starts
  importing `card1` GBM BOs through EGL.
* **Whether the hd3 image should bake the new Mesa package and the libdbm fix.**
  Both are live-root only today.  *Settle with:* a rebake once Kumo is confirmed.
* **Where the cmdline `modprobe.blacklist=pvrsrvkm_omap4_sgx540_120` came from**,
  and whether the next region-0 image should drop it together with
  `powervr-open.conf`.  *Settle with:* the DTS/bootargs history for the image.
* **Whether the trap-350 cosmetic glitches persist on the hardware renderer** —
  they were seen on the GPU desktop before, so probably unchanged, but session
  89 did not ask the operator to look.  *Settle with:* his eye on a redraw.
* **The owed patch-series export** for the earlier driver/µkernel/tool work —
  the open-stack part is archived with its code still tracked; **nothing is in a
  patch** (DECISIONS §110).  Not needed unless the open stack resumes.
* **The intermittent USB teardown** (trap 337), **the CPU supply / 1.35 V
  question** (report 266), **PID-1 affinity** (report 266), **the heavy-redraw
  measurement** — all still open and unchanged; they are ROADMAP 7a's non-GPU
  items.


## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 92 (absolute; Linux-era 86)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: the bug and the next step), ROADMAP.md item 7a,
KNOWN-ISSUES.md §2 (traps) and §3, DEVELOPMENT.md §2/3/3a/4/5/7a, DECISIONS.md
(§140 the route, §141 the permission to patch the 1.17 pvrports userspace, §142
the render-node fix), docs/reports/INDEX.md, docs/reports/275-*.md,
docs/sessions/session-90.md and session-91.md, and the captures
docs/captures/kumo-null-srcsync-2026-12-06.txt (the answer) and
kumo-kick-values-2026-12-06.txt.

THE BIG CHANGE — read this before doing anything:

 (1) THE BUG IS FOUND, AND IT IS USERSPACE.  The web process submits a kick with
     ui32NumSrcSyncs = 1 and ahSrcKernelSyncInfo[0] = 0 -- a NULL -- and no ALLOC
     ever produced h=0 (INDEX_TO_HANDLE(i)=i+1), so HANDLE_TO_INDEX(0) =
     0xFFFFFFFF and the KM returns e=149 INDEX_OUT_OF_RANGE.  Proven by
     instrumenting handle.c (SYNC_INFO alloc/free) AND the kick together.  The
     KM is exonerated: catacomb allocates real SYNC_INFO handles and kicks with
     real source syncs (0x122-0x13a) and never fails.

 (2) THE STRUCT-ABI FORK IS ELIMINATED.  SGX_CCB_KICK's PVR_ABI_COMPAT fork
     (SGX_MAX_SRC_SYNCS_TA 32 vs 8) would move hTA3DSyncInfo by 96 bytes -- but
     the shipped UM header has only the 32 arm and references PVR_ABI_COMPAT
     zero times.  hDevCookie/hCCB/hTA3D/h3D all validate on the failing kick.

 (3) NEVER PRINT A HANDLE WITH %p.  The kernel hashes %p and the DDK formats
     through vsnprintf, so instrument 1's values were all hashes.  Use %lx with
     an (unsigned long)(IMG_UINTPTR_T) cast.  Trap 475.

 (4) INSTRUMENT HYGIENE.  An unconditional PVR_DPF on the handle path (with
     ignore_loglevel on the cmdline) hung a boot for minutes.  Gate prints on a
     PID or a counter.  Trap 476.

 (5) THE WEDGE IS A BLOCKED FENCE, NOT TRAP 472.  The waiting thread (catacomb
     usually, the web process's ThreadedCompositor once) parks in
     LinuxEventObjectWait with 0 HWRecoveryResetSGX and 0 DSI errors.
     reboot -f clears it; closing Kumo is never needed.

THE NEXT STEP NEEDS NO BENCH TIME: READ SOURCE.  The web process counts a source
sync it has no handle for.  Read AcceleratedSurface.cpp's
sync()/willRenderFrame()/createRenderingFence() (a fence counted while
GLFence::createExportable()/importFD() failed leaves 0 with the count already
incremented -- this also explains the intermittency) and SGXKickTA in libsrv_um
(where ui32NumSrcSyncs is derived).  Then pick the patch site; patching the 1.17
pvrports userspace is allowed (DECISIONS §141) and this is a real defect.

NEVER CLOSE OR KILL KUMO.  A swipe-away wedged the GPU in a non-converging
HWRecoveryResetSGX loop (SGXInitialise fails 24, and the omap4 build has no
recovery limit so there is no panic escape); only reboot -f clears it.
Trap 472.  (The session-91 blocked-fence wedge also ends with reboot -f, but it
has no HWRecoveryResetSGX loop -- check the log before assuming which one.)

DO NOT: re-do the unpark, the kernel module swap, or the Mesa build; re-run the
WPE_* env permutations (report 275 §1.2-§1.4); spend a run on
WPE_DRM_DEVICE=/dev/dri/card1 (the web process selects the main device's RENDER
node, and card1/renderD129 are the same device, so it does not change the
allocator); or drive PVRDRIBufferCreate / any PVRSRV entry directly from ctypes
-- a guessed signature HUNG the unit and cost a power cycle in session 90.

WHERE IT STANDS: Linux 7.3.3 #5 SMP (Nura edge) on hd3.  region 0 0x02C1DDC2 (no
flash; media read back this session, sha256 70474c01..., identical to
boot/chainloader/kernel.img), region 1 20a5edd3..., hd3 5d3eac8f at 0x4915 grown
to 62.5 G (verified by ext4 magic + UUID aed244ce...).
card1/renderD129 = the CLOSED pvrsrvkm (patched 1b561565...; working copy kept
as ...ko.work-s91), card0/renderD128 = omapdrm.  BOOTCTR_FCTRY = 0x31 at the
close (`>= threshold 0x1e, no write`); it is a health check, and if the ring has
wrapped the value is UNREAD -- do not report one you did not see.  usb0
169.254.0.1/16 UP, dropbear UP (3 procs), wlan0 DOWN -- read it.  Panel
connected/On, bl_power 0, battery Full 4.146 V.  Desktop on the SGX540;
Kumo not running.

TRAPS THAT STILL APPLY (KNOWN-ISSUES §2): a block "verified as one file" can be
two -- read all four load paths and the ordering (462); a vendor getter that
returns -1 is not proof the vendor cannot do it -- disassemble the wrapper (463);
a DRM ioctl returning -1 with errno 0 means the DRIVER LACKS THE OP -- read
struct drm_driver before blaming a blob (464); "upstream has X" needs a check we
do not already have X (449); an A/B is two runs with the arms ACTUALLY in place
(450); never read a bit out of a hex constant by eye (452); never treat a
cross-field inequality as an anomaly without confirming the fields measure the
same quantity (453); a size match is not a content match (456); a scripted doc
edit can silently delete sections -- verify heading counts (458); a prescribed
experiment must be checked against the record that documents its blocker (459);
an errata entry marked "workaround in uKernel" is not automatically ours (460).
New in session 90: a library override must carry the name the loader looks up
(libdbm.so.1 by SONAME, libpvr_dri_support.so as the bare dlopen name) or it is
silently ignored; and 0x300c is EGL_BAD_PARAMETER (ctx must be EGL_NO_CONTEXT
for EGL_LINUX_DMA_BUF_EXT), not EGL_BAD_MATCH.
New in session 91 (trap 473): an error ordinal in a log line may simply BE the
enum value -- decode it from the header before hedging (149/150/151 are exactly
the three handle errors); a one-shot failure must be re-measured run to run
before it is treated as a constant (three runs, three different handle errors);
and a "confirming" arithmetic equality must have both sides printed (632 vs 628
was a meaningless match).

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check
the cable, the host VPN (341) and ufw (342) first).  nproc 2; panel bl_power 0,
dpms On.  For a Kumo run the page must come from the HOST over usb0
(`python3 -m http.server` bound to 169.254.0.2) -- wlan0 is DHCP and was DOWN,
and with no default route `https://example.com` never fetches, which silently
turns a run into a non-run (session 91 run 1).  Host: L=local/kernel-tree (the
CLOSED tree), local/work/mesa-pvr-src (Mesa 21.3.9 pvr source),
local/work/nura/pmaports (the Mesa/libdbm APKBUILDs), local/work/src/wpe-src
(WPE 2.54.3), local/work/sgx-um (the shipped UM source + headers),
local/open_powervr_sgx (the archive), the DDK 1.8 drop at
/home/psyden/Pdrive/GFX_Linux_DDK-master (NOT the code we run).

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill/close Kumo --
reboot (367, 472).  A wedged compositor is catacomb in LinuxEventObjectWait with
0 DSI and 0 PVR_K errors; if dmesg also shows HWRecoveryResetSGX looping with
"SGXInitialise failed (24)", the GPU cannot re-initialise and only reboot -f
clears it -- but if dmesg shows NO HWRecoveryResetSGX (session 91's case) the
GPU is healthy and the compositor is just blocked on an unsignalled fence;
reboot -f is still the cure.  An agent never writes RPMB; NVRAM read-only.
Revert experiments and prove the revert; look up every external fact; do not
call sync (300); /tmp is on the ext4 (354).  There is NO RAM-boot path.

SAFETY: read SAFETY.md first.  One variable per boot (a module change costs a
boot; never unbind pvrsrvkm live, 383).  Flash region 0 only when only it
changed; both regions in one bootrom session only when both changed.  Start the
flasher, then reset with reboot -f; the bootrom holds ~20 s.

UPDATE THE DOCS as you go and commit: STATE.md, HANDOFF.md, ROADMAP.md,
KNOWN-ISSUES.md, DECISIONS.md and the session note.  WRAP-UP: only the operator
decides when the session stops; then record the bench state, write the session
note, update the canonical docs, verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
