# Handoff — session 92 (absolute) → session 93

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 93 = Linux-era 87**, written at the
session-92 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 92 RESULT: the guard is deployed and the handle error is GONE — but
> the wedge changed.**  Session 92 read the source, found an **unvalidated
> sync-info handle** in the DDK userspace (`AttachTextureDependency` stored a sync
> info and bumped the count without checking `hKernelSyncInfo != 0`; `SGXKickTA`
> copied it unchecked), patched the producer, and installed it:
> `libGLESv2_PVR_MESA.so.1.17.4948957` is now **`5727eaa7…`** (stock `ce00fb37…`
> kept as `…stock-s92`).
>
> * **No handle error of any kind** across two full Kumo runs — no 149, 150, 151,
>   no `SGXKickSubmit` failure.  The desktop is unregressed (SGX540, 0 `PVR_K`).
> * **The page still does not composite**, and the wedge is no longer a blocked
>   fence: `catacomb` **spins** (`wchan` 0, ~39 % of a core) in `ioctl` on
>   `renderD129` command `401c6440` (`DRM_IOWR(DRM_COMMAND_BASE+0,
>   PVRSRV_BRIDGE_PACKAGE)`) returning `0xb` **EAGAIN**.
>
> **Next: identify that bridge command** — a fresh question, not the old one.
> Full account: **report 298** and capture
> `kumo-srcsync-guard-run-2026-12-07.txt`.
>
> **The symptom that started this** (session 91, instrumented): `pid 1818` is
> `WPEWebProcess`; the kick declared **`ui32NumSrcSyncs = 1`** and set
> **`ahSrcKernelSyncInfo[0] = 0`**, so `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒
> `e=149`.  `catacomb` in the same log allocated real SYNC_INFO handles and
> kicked with real source syncs (`0x122`–`0x13a`) and never failed — which is
> how the KM's *handle machinery* was cleared.  (It still has the **separate**
> unchecked-allocation defect report 298 §5 describes — different function.)
>
> **A "disable dmabuf" Kumo/WPE build is NOT the fix**: WebKit's
> `RenderTargetShareableBuffer` creates and imports fences through every render
> target, including the SHM one, so removing dmabuf removes the buffer and not
> the dependency — and the DMABufBuffer path it would remove is the one that
> works.
>
> **The wedge has two forms now.**  Before the guard: a blocked fence in
> `LinuxEventObjectWait` (system compositor usually, the web process's
> `ThreadedCompositor` once).  After it: the busy bridge retry above.  Both have
> 0 `HWRecoveryResetSGX` / 0 DSI errors and both end in `reboot -f`; closing
> Kumo is never needed.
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
> **The DDK userspace is NOT the lever for the RENDER NODE — but the source-sync
> bug did live there.**  Two separate findings, do not merge them:
> (a) *Render-node allocation.*  `PVRDRIGetDeviceTypeFromFd` returns **3** for a
> pvr render node (`strcmp(name,"pvr")==0` ⇒ 3, else 2), and the type-3 branch
> deliberately skips `dbm_device_create`, so that screen has no dbm device.
> Session 90 tried patching the `moveq` to 2: it fixed nothing and **breaks
> `card1`** (measured — the library then segfaults at
> `glEGLImageTargetTexture2DOES`).  That gate is vendor design; do not force it.
> (b) *The source-sync handle.*  Session 91 found a genuine **userspace defect**
> (the web process submits `ui32NumSrcSyncs = 1` with a NULL handle), and
> DECISIONS §141 permitted patching the 1.17 pvrports userspace.  **Session 92
> fixed it** — that is the deployed guard (§0d); only the KM half is owed.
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
driver GEM/dumb/PRIME, session 90 made the **render node** export a buffer,
session 91 instrumented the remaining fault to a **NULL source-sync handle the
web process puts in its kick**, and session 92 traced that to an **unvalidated
sync-info handle in the DDK userspace and patched it** — the handle error is
gone.  What is left is a **busy bridge retry** (§0d), not a kick refusal.

## 0a. Where the graphics work has got to — the closed stack is LIVE, patched, and renders

* **Measured state at the session-90 close; unchanged at the session-91 and
  session-92 closes except where §0d differs:** `56000000.gpu` bound to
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
  decade-old DDK 1.8 drop is out of scope.  **Session 91's source-sync defect
  was a userspace bug and session 92 fixed it under this permission** (§0d) —
  the first binary patch shipped against this userspace.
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
  (`module_layout` `0x4b198d2a`).  See §0a for both rollbacks; §0d's remaining
  fault is the bridge retry, not the unpark and not the (fixed) source sync.
* **The session-90 Mesa package is live-root only** — it is *not* in the hd3
  image.  Reflashing hd3 `5d3eac8f…` would therefore **revert** the render-node
  fix (the image carries the stock `libgbm`/`libEGL_amber`) **and the session-92
  GLES guard** (the image's `libGLESv2_PVR_MESA` is the stock `ce00fb37…`).  After
  any hd3 reflash, reinstall `mesa-pvr-dri-classic-21.3.9-r1.apk` from
  `local/work/nura/work/packages/edge/armv7/` **and re-apply the guard with
  `tools/bench/gpu/gles2-srcsync-guard.py`** (report 298 §10).
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x825 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.

## 0d. WHERE SESSION 93 STARTS — the guard is DEPLOYED and the handle error is gone; the wedge is now a busy bridge retry

**The buffer gate is passed and the source-sync guard is installed; do not redo
the Mesa/libdbm work, the unpark, or the patch.**  Verify in four commands:

```sh
readlink /sys/bus/platform/devices/56000000.gpu/driver   # .../drivers/pvrsrvkm
md5sum /lib/modules/7.3.3/kernel/drivers/gpu/drm/pvrsgx/1.17.4948957/\
eurasia_km/pvrsrvkm_omap4_sgx540_120.ko                   # 1b561565… (GEM build)
md5sum /usr/lib/libgbm.so.1.0.0                           # 3b95d1b8… (patched)
md5sum /usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957        # 5727eaa7… (GUARDED)
```

**The path in one line.**  Session 91: the web process kicks with
`ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] = 0` → `e=149`.  Session 92:
read the source, found an **unvalidated sync-info handle** in the DDK userspace,
patched the producer, deployed it, and **the handle error is gone** — but the
page still does not composite and the wedge changed form.

**What session 92 established (report 298, capture
`kumo-srcsync-guard-run-2026-12-07.txt`):**

1. **The defect.**  `libGLESv2_PVR_MESA` `AttachTextureDependency` (1.8 name;
   the 1.17 binary is stripped) stored a sync info and bumped `ui32NumSrcSyncs`
   with **no check that `hKernelSyncInfo` (+20) is non-zero**; `libsrv_um`
   `SGXKickTA` (loop at `0xb2f2`) copied it unchecked into the kick.  A second
   origin exists in the KM: `PVRSRVMapDmaBufBW` allocates the handle with the
   no-return-value `PVRSRVAllocSubHandleNR` and opens **no handle batch**.
2. **The patch, installed.**  `tools/bench/gpu/gles2-srcsync-guard.py` writes 12
   bytes at `0xba88..0xba93`: `ldr r6,[r1,#20]` moved up plus `cbz r6, baa4`.
   `libGLESv2_PVR_MESA.so.1.17.4948957` is **`5727eaa7…`**; stock kept as
   `…so.1.17.4948957.stock-s92` (**`ce00fb37…`**); `--undo` round-trips exactly.
   **The tool refuses to write unless its output disassembles to the documented
   listing and its control-flow model shows only the zero-handle cases change** —
   two earlier drafts were wrong (deleting the loop's `cmp`/`beq`; dropping
   `cbz r5, bac6`, which guards the empty array).  Do not hand-edit around it.
3. **Result: no handle error of any kind** across two full Kumo runs (no 149,
   150 or 151, no `SGXKickSubmit` failure), and the desktop is unregressed.
4. **The page still does not composite, and the wedge CHANGED.**  Not a blocked
   fence any more: `catacomb` **spins** — `wchan` 0, ~39 % of a core, half its
   `/proc/PID/syscall` samples in `ioctl` on fd 27 (`/dev/dri/renderD129`)
   command `401c6440` = `DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`
   returning `0xb` **EAGAIN**; `epitaph` freezes; `grim` hangs.  **0
   `PVR_K:(Error)`, 0 DSI errors, no `HWRecoveryResetSGX`.**

**THE NEXT STEP — ONE experiment: read the bridge package and name the command.**
Why does the compositor busy-retry
`PVRSRV_BRIDGE_PACKAGE` with EAGAIN after Kumo's first frames?  Cheapest order:

1. **Identify the bridge command** in that package.  `/proc/PID/syscall` gives the
   argument pointer (`0xbea64e2c`); the `PVRSRV_BRIDGE_PACKAGE` there names the
   `ui32BridgeID`.  A small `probe` that reads the 28-byte struct for a spinning
   pid is enough, and it costs no boot.
2. **Compare with the same call on a healthy client** (`epitaph` draws normally
   before Kumo starts) — the A/B is the command id and the return code.
3. **The likeliest class:** a bridge command that returns EAGAIN when the
   serviced resource is exhausted (`PVRSRV_ERROR_...` mapped to EAGAIN), in the
   same family as the `PVRSRVAllocSubHandleNR` defect report 298 §5 records —
   i.e. the KM half of the fix is still owed.  Instrument 4 from report 298 §7
   (a PID-gated `PVR_DPF` in `PVRSRVMapDmaBufBW`) remains the one boot that
   would settle it.

**Two things NOT to do.**  Do not re-run the WPE `WPE_*` permutations (report 275
§1.2–§1.4).  Do not spend a run on `WPE_DRM_DEVICE=/dev/dri/card1` — the web
process selects the main device's *render* node, and `card1`/`renderD129` are the
same device.

**Telling the two wedges apart** (both end in `reboot -f`, both 0 `PVR_K`/DSI):
`catacomb`'s `wchan` is a pathname (`LinuxEventObjectWait`) when *blocked*, and
`0` when *spinning*; `/proc/PID/syscall` distinguishes them further.

**Instrument hygiene, learned the hard way (trap 476).**  The `handle.c`
instrument printed on the hottest path in the driver with `ignore_loglevel` on
the cmdline, and one boot took minutes to answer SSH with a black panel.  Gate
such prints on a PID or a counter — an unconditional `PVR_DPF` there is not safe
to boot with.

## 1. Bench state at the session-92 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3` `#5 SMP`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  Re-read from media in session 92 (`dd bs=1M skip=129 count=10 \| head -c 10450520 \| sha256sum` = **`70474c01…`**, identical to `boot/chainloader/kernel.img`; trailer end-4 = `02 c1 dd c2` = the CRC) |
| region 1 | sha256 **`20a5edd3…`** — re-read from media in session 92 (`dd bs=1M skip=656 count=64`) |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G — ext4 magic `53ef` at raw `0x49000438` and UUID `aed244ce…` re-read in session 92; `/dev/loop0` rw, 122191872 sectors |
| `BOOTCTR_FCTRY` | **`0x2c`** (`pbrpmb: topup: 0x2c >= threshold 0x1e, no write`) — health check, not a budget; the Linux `/init` tops it up below `0x1e` |
| CPU | `nproc` 2 |
| GPU | **`card1`/`renderD129` = the CLOSED `pvrsrvkm`**, `card0`/`renderD128` = `omapdrm`.  `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`.  `dri/1/clients` = 8 lines (a header + **7 client rows**: `catacomb`×2, `tabula`×2, `epitaph`×2, `elogind`×1); **0 `PVR_K:(Error)`** |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa776110534e9fd6df7fdb615c1`** (the zero-handle guard, report 298 §10; the one device-side file this session changed).  **Rollback:** stock is on the unit as `…so.1.17.4948957.stock-s92` = **`ce00fb378c0efc99d4974333c9cc8e18`** (`cp` it back), or `tools/bench/gpu/gles2-srcsync-guard.py --undo`.  **A hd3 reflash reverts it** (§0c) |
| desktop | **SGX540** — `epitaph: GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957"` |
| module | **patched** closed **`pvrsrvkm_omap4_sgx540_120`** md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B, GEM/dumb/PRIME) + `drm_dma_helper`.  **Stock** kept as `…ko.stock-0x56e` (`56eac1ba…`, 348 024 B); **working copy** as `…ko.work-s91`.  The two session-91 instrumented modules are gone |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; **`powervr-open.conf` is gone** |
| firmware | the OPEN stack's files are all still on the unit and untouched (`sgx540_ukernel.bin` = `kick18ccb`, etc.).  **Inert while `powervr_sgx` cannot load** |
| panel | LVDS `card0-LVDS-1` `connected`, `bl_power` 0 |
| GEM | **not read in session 92** — `dri/1/gem` does not exist on this build (`ls` gives `clients`, `gem_names`, `name`).  The session-90 figures (8 objects / 14 725 120 B, largest 2 457 600 B) stand as history; the 8 lines in `dri/1/clients` are a header plus **7 client rows** (see the GPU row), not GEM objects |
| WLAN | DHCP — **read it every time**.  **UP and ASSOCIATED at the session-92 close** (`192.168.0.231/24`; an earlier boot this session showed it merely `DORMANT`, so state varies boot to boot — never inherit).  `usb0` `169.254.0.1/16` UP, dropbear up (3 procs) — **use usb0 for the bench** |
| **Mesa** | **`mesa-pvr-dri-classic` 21.3.9-r1 replaced (session 90)**: `libgbm.so.1.0.0` **`3b95d1b8…`**, `libEGL_amber.so.0.0.0` **`a041c092…`** — the patched pair.  Stock libgbm kept as `/usr/lib/libgbm.so.1.0.0.stock-s90` |
| libdbm | **stock on the unit** (`fb3b3350…`).  The session-90 source fixes are in the tree but **not deployed** |
| battery | `Full`, 100 %, **4.152 V** |
| browser | `wpewebkit-2.54.3-r1000`, `kumo-1.10.0-r1000` on the **live root only** (not in the hd3 image).  **Kumo not running**; the page was still gray — §0d |
| host | probes in `tools/bench/gpu/` (**27** Python/`ctypes` scripts + 6 C probes incl. `gbmprime{,2}.c`; results table in that directory's `README.md`), plus the pinned `sgx-ddk-um` source (**and its headers**, `local/work/sgx-um/`; the tarball `local/work/sgx-ddk-um.tar.gz` is **blob-only**) and the kernel patch under `kernel/vendor/`; Mesa pvr source `local/work/mesa-pvr-src/`; the **shipped 1.17 KM source** in `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`; DDK 1.8 drop at `/home/psyden/Pdrive/GFX_Linux_DDK-master` (not the code we run); open-stack archive `local/open_powervr_sgx/`; trees `local/kernel-tree` (closed) and `local/kernel-tree-sgx` (open) |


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
`ui32NumSrcSyncs = 1`, and the KM's handle machinery is correct (`catacomb`
exercises the same path successfully).  The `PVR_ABI_COMPAT` struct fork is
eliminated.  The three error codes (149/150/151) are one defect.  Captures in
`docs/captures/kumo-*`.

**Settled in session 92 — do not re-derive (report 298):** WPE's
`AcceleratedSurface` fence path is correct and is **not** the producer; the
producer is `libGLESv2_PVR_MESA` `AttachTextureDependency` (1.8 name) (`0xba80`)
and the consumer is `libsrv_um` `SGXKickTA` (`0xb2f2`), and **both copy an
unvalidated `hKernelSyncInfo` (+20)**; the KM's `PVRSRVMapDmaBufBW` can also
leave the handle 0 (unchecked `PVRSRVAllocSubHandleNR`, no batch).  The struct
offsets were measured on the unit's own ABI, not read by eye.

* **Which of the two origins actually fired** — the producer storing a
  zero-handle sync info, or the KM's sub-handle allocation failing.  It did
  **not** block the fix (the producer guard is deployed and the handle error is
  gone).  *Settle with:* instrument 4 in `PVRSRVMapDmaBufBW` (report 298 §7) —
  one boot, if the distinction matters for the KM fix.
* **Whether a failed import or a release/use ordering is the trigger.**
  *Settle with:* the same instrument.  Instrument 2 caught a *stale* (freed)
  handle and instrument 3 a *null*, so both orderings may exist.
* **Whether the producer guard alone is enough once the bridge retry is fixed**,
  or the consumer (`SGXKickTA`) also needs clamping.  *Settle with:* a Kumo run
  after the bridge issue is fixed — the guard already removes the handle error,
  so this is only reachable behind the new fault.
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
PlayBook (OMAP4430 "winchester") — session 93 (absolute; Linux-era 87)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: the deployed guard and the bridge retry),
ROADMAP.md
item 7a, KNOWN-ISSUES.md §2 (traps, especially 477 and 478) and §3,
DEVELOPMENT.md
§2/3/3a/4/5/7a, DECISIONS.md (§140 the route, §141 the permission to patch the
1.17 pvrports userspace, §142 the render-node fix, §143 the guard),
docs/reports/INDEX.md,
docs/reports/298-kumo-srcsync-source-read-2026-12-07.md (the cause),
docs/reports/275-*.md, docs/sessions/session-91.md and session-92.md, and the
captures docs/captures/kumo-srcsync-guard-run-2026-12-07.txt (the patched runs)
and kumo-null-srcsync-2026-12-06.txt (the original symptom).

THE BIG CHANGE — read this before doing anything:

 (1) THE SOURCE READ IS DONE (session 92).  The web process submits a kick with
     ui32NumSrcSyncs = 1 and ahSrcKernelSyncInfo[0] = 0 -- and that zero is an
     UNVALIDATED SYNC INFO at both ends of the DDK userspace list, not a WPE
     bug:
       - WPE's AcceleratedSurface fence path is CORRECT: sync() clientWait()s
         when exportFD() fails, createRenderingFence() falls back to
         GLFence::create(), willRenderFrame() only serverWait()s on a successful
         import.  The old "fence counted while export/import failed" hypothesis
         is DISPROVED -- do not spend time there.
       - PRODUCER: shipped libGLESv2_PVR_MESA.so.1.17.4948957,
         AttachTextureDependency (1.8 name) at 0xba80 -- de-dups on [entry+20]
         (hKernelSyncInfo), caps at 32, stores the sync info and bumps the count
         with NO check that the handle is non-zero.
       - CONSUMER: shipped libsrv_um.so.1.17.4948957, SGXKickTA (0xaa3c) loop at
         0xb2f2 -- ldr r1,[r1,#20] into sCCBKick.ahSrcKernelSyncInfo[i], then
         the count at 0xb31a, with NO validity check.
       - A zero handle ALSO has a KM origin: PVRSRVMapDmaBufBW allocates it with
         PVRSRVAllocSubHandleNR -- the NO-RETURN-VALUE macro -- and opens NO
         handle batch, so a failed allocation leaves 0 and the map still
         returns success.

 (2) STRUCT OFFSETS MUST BE MEASURED ON THE TARGET ABI.  hKernelSyncInfo is +20
     in PVRSRV_CLIENT_SYNC_INFO on the unit's 32-bit ABI.  A 64-bit host build
     of the same offsetof program prints +24 and will make you decode the wrong
     instruction -- this bit session 92 briefly.  Trap 477(c).

 (3) THE 1.17 PACKAGE SHIPS BLOBS ONLY.  local/work/sgx-ddk-um.tar.gz has dbm/,
     pvrsrvinit/ and the headers; libGLESv2/libsrv_um are prebuilt .so files.  So
     the fix is a BINARY PATCH, and the DDK 1.8 drop is not the code we run
     (trap 463) -- it only shows the shape.

 (4) NEVER PRINT A HANDLE WITH %p.  The kernel hashes it and the DDK formats
     through vsnprintf.  Use %lx with an (unsigned long)(IMG_UINTPTR_T) cast.
     Trap 475.

 (5) INSTRUMENT HYGIENE.  Gate any PVR_DPF on a PID or a counter; an
     unconditional one on a hot path (with ignore_loglevel) hung a boot for
     minutes.  Trap 476.

 (6) THE WEDGE HAS TWO FORMS, NEITHER IS TRAP 472.  Before the guard it was a
     BLOCKED FENCE: catacomb parked in LinuxEventObjectWait, 0
     HWRecoveryResetSGX, 0 DSI errors.  With the guard installed it is a BUSY
     RETRY: catacomb SPINS (wchan 0, ~39 % of a core) in ioctl on renderD129,
     command 401c6440, returning 0xb EAGAIN.  Both end in reboot -f; closing
     Kumo is never needed.  Tell them apart by catacomb's wchan (a pathname =
     blocked, 0 = spinning).

THE PATCH IS ALREADY INSTALLED -- do not re-do it.  libGLESv2_PVR_MESA is
5727eaa7... (stock ce00fb37... kept as ...stock-s92); the guard tool is
tools/bench/gpu/gles2-srcsync-guard.py.  Verify with the four md5 commands in
HANDOFF 0d.

THE NEXT STEP: NAME THE BRIDGE COMMAND THAT RETURNS EAGAIN.  On the wedged run
catacomb spins in ioctl on fd 27 (/dev/dri/renderD129), command 0x401c6440 =
DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE), return 0xb (EAGAIN).
/proc/PID/syscall gives the argument pointer (0xbea64e2c on that run); the
28-byte PVRSRV_BRIDGE_PACKAGE there names ui32BridgeID.  Read it for a spinning
catacomb, then compare with the same call from a healthy client (epitaph draws
normally before Kumo starts) -- the A/B is the command id and the return code.
A small probe that reads the struct for a given pid is enough; no boot needed.
The likeliest class is a bridge command whose resource is exhausted -- the same
family as the KM's unchecked PVRSRVAllocSubHandleNR (report 298 §5), whose
batching fix is still owed.  Instrument 4 (report 298 §7: a PID-gated PVR_DPF
in PVRSRVMapDmaBufBW) is the one boot that would settle that half.

NEVER CLOSE OR KILL KUMO.  A swipe-away wedged the GPU in a non-converging
HWRecoveryResetSGX loop (SGXInitialise fails 24, and the omap4 build has no
recovery limit so there is no panic escape); only reboot -f clears it.
Trap 472.  (The session-91 blocked-fence wedge also ends with reboot -f, but it
has no HWRecoveryResetSGX loop -- check the log before assuming which one.)

DO NOT: re-do the unpark, the kernel module swap, the Mesa build, or the GLES
guard patch (it is installed); re-run the WPE_* env permutations
(report 275 §1.2-§1.4); spend a run on
WPE_DRM_DEVICE=/dev/dri/card1 (the web process selects the main device's RENDER
node, and card1/renderD129 are the same device, so it does not change the
allocator); or drive PVRDRIBufferCreate / any PVRSRV entry directly from ctypes
-- a guessed signature HUNG the unit and cost a power cycle in session 90.

WHERE IT STANDS: Linux 7.3.3 #5 SMP (Nura edge) on hd3.  region 0 0x02C1DDC2 (no
flash; re-read from media at the session-92 close, sha256 70474c01..., identical to
boot/chainloader/kernel.img), region 1 20a5edd3..., hd3 5d3eac8f at 0x4915 grown
to 62.5 G (ext4 magic 53ef and UUID aed244ce... re-read this session).
card1/renderD129 = the CLOSED pvrsrvkm (1b561565...), card0/renderD128
= omapdrm.  libGLESv2_PVR_MESA = 5727eaa7... (the GUARDED build; stock
ce00fb37... as ...stock-s92).  BOOTCTR_FCTRY = 0x2c at the session-92 close (`>= threshold 0x1e, no
write`); it is a health check, and if the ring has wrapped the value is UNREAD --
do not report one you did not see.  usb0 169.254.0.1/16 UP, dropbear UP; wlan0
was UP and ASSOCIATED (192.168.0.231/24) at the session-92 close but it is DHCP -- READ IT, never inherit.  Panel
connected, bl_power 0, battery Full 4.152 V.  Desktop on the SGX540; Kumo not
running.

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
New in session 92 (trap 477): validate a count-and-array pair at the PRODUCER,
not only at the consumer (a conditional element copy beside an unconditional
count copy is the same defect one layer up); and measure a struct offset on the
target ABI (a 64-bit host build gets hKernelSyncInfo wrong).

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check
the cable, the host VPN (341) and ufw (342) first).  nproc 2; panel bl_power 0.
For a Kumo run the page must come from the HOST over usb0
(`python3 -m http.server` bound to 169.254.0.2) -- wlan0 is DHCP and may be down,
and with no default route `https://example.com` never fetches, which silently
turns a run into a non-run (session 91 run 1).  Host: local/kernel-tree (the
CLOSED tree, which includes the 1.17 KM source), local/work/mesa-pvr-src (Mesa
21.3.9 pvr source), local/work/nura/pmaports (the Mesa/libdbm APKBUILDs),
local/work/src/wpe-src (WPE 2.54.3), local/work/sgx-um (the shipped DDK blobs +
headers -- and local/work/sgx-ddk-um.tar.gz, which is blob-only),
local/open_powervr_sgx (the archive), the DDK 1.8 drop at
/home/psyden/Pdrive/GFX_Linux_DDK-master (NOT the code we run).

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill/close Kumo --
reboot (367, 472).  A wedged compositor has TWO forms (see (6) above): catacomb
BLOCKED in LinuxEventObjectWait (the pre-guard form; if dmesg also shows
HWRecoveryResetSGX looping with "SGXInitialise failed (24)" the GPU cannot
re-initialise and only reboot -f clears it), or catacomb SPINNING (wchan 0,
busy in ioctl on renderD129 -- the post-guard form; 0 PVR_K errors).  Either
way reboot -f is the cure.  An agent never writes RPMB; NVRAM read-only.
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
