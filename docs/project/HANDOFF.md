# Handoff — session 94 (absolute) → session 95

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 95 = Linux-era 89**, written at the
session-94 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 94 RESULT: the desktop UI IS Cheip OS, catacomb is gone — and the
> removal took 215 packages with it — and the renderer question is measured.**
>
> **Done:** Cheip OS cross-built for armv7 musl on the host, installed and
> running as the tinydm session from a normal boot, touch working; `catacomb`,
> `tabula` and `epitaph` uninstalled (APKs kept in `/root/retired-s94/`).  Files
> and rationale in `rootfs/cheip/` and its `README.md`; decision **§146**;
> record **`docs/sessions/session-94.md`**.
>
> **The GPU is NOT the faster path here, and that is measured, not assumed.**
> Same scene at 1024x600: **FemtoVG/GL 3 fps at ~12 % of one core** (waiting on
> the driver) against **software 30 fps**.  Cause (`tools/bench/gpu/pvr-gles-bench.c`):
> fill rate is excellent (12.3 Mpix of blended overdraw in 5 ms) but the closed
> DDK charges **~0.16 ms per draw call** — 400 draws over a VBO take 63 ms, the
> same geometry in one draw 0.1 ms — and femtovg emits one draw per path, two
> plus 2×16 uniform uploads for every antialiased path.  The desktop runs
> **`linuxkms-software`**.  Getting the GPU back needs a **batching** renderer
> (Skia): ROADMAP `7a-cheip-renderer`.
>
> **SESSION 95 = GPU rendering from the bottom up, and a clean, upstreamable
> port.**  Full brief and ordering: **`docs/sessions/session-95.md`**.  Read it
> first.  Two invariants from it: **decide the renderer with one measurement
> before any Skia build** (step 0), and **inventory the 67-file kernel patch by
> purpose before rebuilding anything from scratch** (step 1) — the knowledge of
> which hunks are essential lives in the tree as it is now.
>
> **THE UNIT IS MISSING MOST OF ITS SYSTEM STACK — read this before planning any
> bench work.**  `apk del postmarketos-ui-catacomb` (the session-94 catacomb
> removal) **purged 215 packages**: `networkmanager` (+ wifi/cli/tui/wwan),
> `wpa_supplicant`, **`dbus`**, `polkit`, `elogind`, `pipewire`, `pulseaudio`,
> `alsa-utils`, `bluez`, `plymouth`, and basics like `dmesg`/`lsblk`/`findmnt`.
> Consequences on the unit **right now**: **no Wi-Fi** (Cheip's page scans through
> `nmcli`, which does not exist; nothing listens on the system D-Bus), **no
> audio**, no Bluetooth, no boot splash, and **no DNS**, so `apk` cannot reach a
> mirror to fix it.  The session, display, touch and `usb0`/ssh are fine.
> **Foreground task for session 95: restore it offline** from the host cache
> `local/work/nura/work/cache_apk_armv7/` — recipe and the full reasoning in
> **trap 483**.  Do this *before* any GPU work, because a Wi-Fi-less unit cannot
> fetch a build dependency and a half-system cannot be called a clean port.
>
> **One defect is still open and is INTERMITTENT:** the GL renderer damages
> small glyphs and icons (the lock icon).  Seen at `SLINT_SCALE_FACTOR` 1.0, 1.5
> and 2.0 on different runs; the driver and every one of our patches were
> swapped for vendor stock (including a full Mesa rebuild and the stock
> `pvrsrvkm`) and it persisted, so none of them *reproducibly* causes it.  Do not
> A/B it again without a deterministic reproducer (trap 485).  Moot for now: the
> desktop runs software, where it does not occur.
>
> **Guard/Mesa/libdbm state is unchanged and good:** `libGLESv2_PVR_MESA`
> `5727eaa7…` (guard), `libdbm` `fb3b3350…` (the patched pitch fix), `libgbm`
> `3b95d1b8…`, driver `pvrsrvkm`, 0 `PVR_K:(Error)`.  **The kernel module on the
> unit is the vendor-stock `56eac1ba…`** (swapped in for the glyph test) —
> restore `…ko.keep-s94-gem` (`1b561565…`) before any Kumo work.
>
> **The Kumo/WebKit line stays PARKED** (sessions 88–93; §0d is its record).  Do
> not spend session-95 bench time on it.
>
> ---
>
> **What follows (§0 … §0e) is the session-93/94 record, kept for its reasoning.
> It was executed.  Read it as history, not as a task list.**

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH, and a
GPU-composited desktop **on the closed stack** are **done**.

**Where it stands (session 94 close).**  Linux, the root, the display, the
peripherals, SSH and a working desktop are **done**, and the desktop is now
**Cheip OS** (catacomb removed).  What is open is *not* a missing capability but
quality and cleanliness: the **GPU is slower than the software renderer** for the
renderer in use (`7a-cheip-renderer`), the port is one 67-file patch that cannot
be offered upstream (`7a-port-clean`), a GL glyph/icon artifact is open and
intermittent (`7a-cheip-gl`), **and the session-94 `apk del` purged 215 system
packages on the unit** (`7a-restore` — Wi-Fi, audio and Bluetooth are down until
that is fixed; see the banner above).  The **browser** stays **parked** with the
whole Kumo line (§0d is its record, not a task); it is not a driver gap any more
— session 89 gave the pvr DRM driver GEM/dumb/PRIME, session 90 made the render
node export a buffer, session 91/92 traced and fixed the NULL source-sync handle,
and session 93 named the remaining fence wedge but showed the kick is never
refused (§0d).

## 0a. Where the graphics work has got to — the closed stack is LIVE, patched, and renders

* **Measured state at the session-90 close; unchanged at the session-91,
  session-92 and session-93 closes except where §0d differs, and with ONE further
  change at the session-94 close: the kernel module is now the VENDOR-STOCK
  `56eac1ba…`, not the GEM build `1b561565…` (§1).**  `56000000.gpu` bound to
  `/sys/bus/platform/devices/56000000.gpu/driver` → `pvrsrvkm`; `card1`
  `DRIVER=pvrsrvkm`; module `pvrsrvkm_omap4_sgx540_120`, **GEM build
  `1b56156591cf0d10a54b4cced306b94c`** (349 288 B, kept on the unit as
  `…ko.keep-s94-gem`) plus `drm_dma_helper`; `PVR_K: UM DDK-(4948957) and KM
  DDK-(4948957) match.  [ OK ]`; 0 `PVR_K:(Error)`, 0 DSI errors.  **GEM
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
  fault is a fence a *succeeding* kick does not advance, not the unpark and not
  the (fixed) source sync.
* **The session-90 Mesa package is live-root only** — it is *not* in the hd3
  image.  Reflashing hd3 `5d3eac8f…` would therefore **revert** the render-node
  fix (the image carries the stock `libgbm`/`libEGL_amber`) **and the session-92
  GLES guard** (the image's `libGLESv2_PVR_MESA` is the stock `ce00fb37…`).
  **And it also reverts the libdbm pitch fix**: the image carries
  `libdbm.so.1.17.4948957` = **`9a496937…` (15 040 B, vendor stock)**, where the
  unit now runs **`fb3b3350…` (17 980 B, the patched build)**.  Measured in
  session 93 by dumping all three files out of
  `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` with
  `debugfs`:

  | file in the hd3 image | md5 | vs the unit today |
  |---|---|---|
  | `/usr/lib/libgbm.so.1.0.0` | `30aad539…` | `3b95d1b8…` (session 90 patched pair) |
  | `/usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957` | `ce00fb37…` | `5727eaa7…` (the guard) |
  | `/usr/lib/libdbm.so.1.17.4948957` | `9a496937…` (15 040 B) | `fb3b3350…` (17 980 B, patched) |

  So after any hd3 reflash: reinstall `mesa-pvr-dri-classic-21.3.9-r1.apk` from
  `local/work/nura/work/packages/edge/armv7/`, **re-apply the guard with
  `tools/bench/gpu/gles2-srcsync-guard.py`** (report 298 §10), **and redeploy the
  patched libdbm** (`tools/bench/gpu/build-libdbm.sh` from
  `kernel/vendor/dbm-1.17.4948957/dbm.c`, keeping the vendor file as `.stock`),
  then verify all three with `md5sum` and with `/tmp/dbmtest/dbmcheck` (1.00×).
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x825 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.

## 0d. THE PARKED KUMO LINE — the wedge is named: `EVENT_OBJECT_WAIT` (id 73), with the kick NEVER refused

**PARKED — this is the record, not a task** (§0e is the session-94 history).  The buffer
gate is passed, the source-sync guard is installed, and the remaining wedge is
named.  Do not redo the Mesa/libdbm work, the unpark, or the guard patch.
Verify in four commands — **and note the module line: a session-95 reader will
see `56eac1ba…` (vendor stock), NOT the `1b561565…` below, because session 94
swapped it for the glyph test; restore `…ko.keep-s94-gem` before any Kumo work**:

```sh
readlink /sys/bus/platform/devices/56000000.gpu/driver   # .../drivers/pvrsrvkm
md5sum /lib/modules/7.3.3/kernel/drivers/gpu/drm/pvrsgx/1.17.4948957/\
eurasia_km/pvrsrvkm_omap4_sgx540_120.ko                   # 1b561565… (GEM build)
md5sum /usr/lib/libgbm.so.1.0.0                           # 3b95d1b8… (patched)
md5sum /usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957        # 5727eaa7… (GUARDED)
```

**The path in one line.**  Session 91: the web process kicks with
`ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] = 0` → `e=149`.  Session 92:
read the source, patched the **unvalidated sync-info handle** in the DDK
userspace (the guard), deployed it, and **the handle error is gone**.  Session
93: named the remaining fault.

**What session 93 established (capture
`kumo-wedge-eventobjectwait-2026-12-08.txt`, and its two addenda):**

1. **The command is `PVRSRV_BRIDGE_EVENT_OBJECT_WAIT` (index 73).**  The
   compositor stops there and the desktop/page freeze; 0 `PVR_K:(Error)`, 0
   `HWRecoveryResetSGX`, 0 DSI errors, every DRM handle still held.
2. **The `SGX_DOKICK` (90) is NEVER refused.**  A boot-time post-return logger
   in `catacomb` (the live probe reads mid-flight, i.e. the previous call's OUT —
   trap 479) recorded **every kick with `eError=0 (OK)`** on every instrumented
   run.  The wait itself returns both `eError=0 (OK)` and
   **`eError=9 (PVRSRV_ERROR_TIMEOUT)`**; the timeouts are the fence never
   advancing, measured directly.  (The earlier `INVALID_DEVICE=6` reading on a
   kick was a mid-flight artifact and is **withdrawn**.)
3. **The wedge has THREE states, and identically-armed boots produce different
   ones.**  Tell them apart by CPU ticks and `grep 147 /proc/interrupts`, **not**
   `wchan` (the blocked and storm forms both report `LinuxEventObjectWait`):
   * healthy (no Kumo) — idle-blocked, IRQ 147 ~13/s;
   * **blocked fence** — `state=S`, 0 % CPU, **IRQ 147 0/s**, waits return
     `TIMEOUT`, last kick ~150 s earlier, no new kick;
   * **interrupt storm** — `state=R`, ~49 % CPU, **IRQ 147 13 000–26 000/s**,
     waits return `OK` instantly (the MISR signals the global event object on
     every interrupt, so the wait never blocks).  Trap-423/424 class in the
     *sustained* form — the kernel did **not** disable IRQ 147 here.
4. **The `0xb`/EAGAIN is NOT a bridge return.**  `BridgedDispatchKM` forces
   `err = 0` for a completed dispatch and puts the failure in the OUT `eError`;
   every instrumented call returned `ret=0`.  `-EAGAIN` occurs in exactly one
   place in the KM — `PVRMMap` (`mmap.c:1156`), the `.mmap` fop.
   `/proc/PID/syscall` prints arguments only (`fs/proc/base.c:673`).  Enum 11 is
   `INVALID_SWAPINTERVAL`, not RETRY (24).

**THE PARKED NEXT STEP (when the line resumes) — ONE boot: instrument the
*target* of a successful kick.**  The kick returns OK but the fence the
compositor waits on is not advanced, so the fault is on the **consume/target**
side, not a rejected submit.  First `grep 147 /proc/interrupts` to know which
state you inherited, then add a
**pid-gated `PVR_DPF` in `SGXDoKickBW`** printing `hDevCookie` and the
`sCCBKick` target handles, paired with a `PVR_DPF` in `LinuxEventObjectWait`
printing `(handle, timestamp, timeout)` to show that same object never
advancing.  Gate both (trap 476).  `SGXScheduleCCBCommandKM`
(`sgxutils.c:662`) can still return `PVRSRV_ERROR_RETRY` (24) internally —
worth logging even though the bridge-level `eError` is 0.

**Two things NOT to do.**  Do not re-run the WPE `WPE_*` permutations (report 275
§1.2–§1.4).  Do not spend a run on `WPE_DRM_DEVICE=/dev/dri/card1` — the web
process selects the main device's *render* node, and `card1`/`renderD129` are the
same device.

**Tools built in session 93** (all in `tools/bench/gpu/`, results in that
directory's `README.md`): `pvr-bridge-probe.py` (decode the in-flight
`PVRSRV_BRIDGE_PACKAGE` for a pid), `pvr-bridge-ids.sh` +
`pvr-bridge-ids-eval.py` (id → name from the module's own preprocessor),
`pvrbridgelog.c` (post-return `ioctl` logger), `pvrclear.c` (a controllable
healthy GL client, `RESULT: PASS`).

**Telling the three states apart** (all end in `reboot -f`, all 0 `PVR_K`/DSI):
**not by `wchan`** — the blocked and the storm form both report
`LinuxEventObjectWait`, and `wchan` reads `0` only in a *fourth*, unrecorded
case.  Use the thread's state and **`grep 147 /proc/interrupts`**: `state=S`,
0 CPU, IRQ 0/s is the blocked fence; `state=R`, ~49 % of a core, IRQ
13 000–26 000/s is the storm.  `/proc/PID/syscall` shows *which* syscall (54 =
ioctl) but **never a return code**.

**Instrument hygiene, learned the hard way (trap 476).**  The `handle.c`
instrument printed on the hottest path in the driver with `ignore_loglevel` on
the cmdline, and one boot took minutes to answer SSH with a black panel.  Gate
such prints on a PID or a counter — an unconditional `PVR_DPF` there is not safe
to boot with.

**Reboot reliability (new, trap 479).**  A `reboot -f` backgrounded inside an
ssh command can die with the session and **silently not reboot**.  Use
`nohup sh -c "sleep 2; reboot -f"` and **confirm a fresh `uptime`**; the spent
`BOOTCTR_FCTRY` unit is the cross-check.

## 0e. SESSION 94's JOB — switch the desktop UI from catacomb to Cheip OS — **DONE**

> **DONE IN SESSION 94.**  Cheip OS is installed and runs as the tinydm session
> from a normal boot, touch works, and **catacomb (with `tabula`/`epitaph`) is
> uninstalled**.  **Renderer is the SOFTWARE one** (`linuxkms-software`), 30 fps:
> the FemtoVG GL path measured **3 fps at 12 % CPU** because the closed DDK
> charges ~0.16 ms per draw call and femtovg emits one draw per path (fill rate
> is fine; `tools/bench/gpu/pvr-gles-bench.c`).  A batching GL renderer (Skia)
> is ROADMAP `7a-cheip-renderer`.  Files: `rootfs/cheip/` (launcher, build script,
> desktop entry, udev rule, runtime-dir service) and its `README.md`; decision
> **DECISIONS §146**; record **`docs/sessions/session-94.md`**.
> **The glyph/icon damage is NOT closed — it is INTERMITTENT, and every A/B this
> session was a single run.**  The driver and all our patches were swapped for
> vendor stock (including a full Mesa rebuild and the stock `pvrsrvkm`) and the
> damage persisted, so none of them reproducibly causes it; the driver's GL paths
> (upload, atlas sub-rectangles, filtered sampling) measure faithful.  A
> mechanism exists — `i-slint-renderer-femtovg` passes femtovg
> `scale_factor().ceil()` as its dpi — but the icon was then seen damaged at 1.0
> as well.  **Build a deterministic reproducer and repeat each arm before any
> further verdict** (trap 485).  Moot for now: the desktop runs the software
> renderer, where it does not occur.  See ROADMAP `7a-cheip-gl`.

**Operator direction, session 93.**  Full brief: **report 299**
(`docs/reports/299-cheip-os-ui-route-2026-12-08.md`).  Do not re-derive it.
**Everything below in §0e is what was then executed in session 94 — history.**

**What it is.**  [`cheipstudio-cmyk/cheip-os`](https://github.com/cheipstudio-cmyk/cheip-os),
GPL-3.0-later: a **Rust + Slint 1.19** shell on **mainline Linux +
Nura/postmarketOS**, packaged in pmaports as `cheip-shell` +
`postmarketos-ui-cheip` (selected with `pmbootstrap config ui cheip`),
cross-built for `armv7-unknown-linux-musleabihf`.

**Why it can work where catacomb does not.**  It draws through Slint's
**`i-slint-backend-linuxkms`** — *direct DRM/KMS, and **no compositor*** — with
FemtoVG and then a software renderer as fallbacks.  The whole of this project's
GPU trouble since session 88 is on the Wayland client path; linuxkms never opens
it.  Our scanout device is `card0`/`renderD128` = **omapdrm**, which does dumb
buffers (report 271).

**The renderer inventory, read from `shell/vendor/i-slint-backend-linuxkms-1.19.1/`
(session 93):** `renderer/{femtovg,skia,sw}.rs` and the Lumia ones
`{femtovg,skia}_mdp.rs`, plus `{femtovg,skia}_dmabuf.rs`.  In its `Cargo.toml`,
**`renderer-skia-software` and `renderer-software` depend only on `drm` +
`memmap2`/`bytemuck` — no GL at all**, while `renderer-femtovg`/`renderer-skia`
pull in **`gbm` + `glutin`** (i.e. GL through GBM — the path that is broken on
our pvr render node).  So the **software renderer into omapdrm dumb buffers is
the fallback that does not touch the SGX**, and it is compiled into the `device`
build (`slint/renderer-software`).  Aim there first; treat GLES as the stretch.

**Three knobs to force it** (`system/cheip-session`, read from source):
`SLINT_BACKEND` (it sets `linuxkms-skia-mdp`, `linuxkms-femtovg-mdp` or
`linuxkms-software`), `/var/lib/cheip/renderer` (`femtovg` or `skia`), and
`/var/lib/cheip/shell.env` (sourced last, so it can override anything).

**A trap this creates on our unit, and it will bite:** `cheip-session` picks the
**`-mdp`** backends whenever `/dev/dri/renderD128` exists — those are the Lumia
MDP display-pipe renderers, and the S4 port's note is explicit that the MDP
backends "write MSM8226 registers that do not exist on this SoC".  **Our unit
has `/dev/dri/renderD128`** (it is omapdrm's render node), so the script will
take the GPU branch and select an `-mdp` backend, which is wrong here.  Force
`SLINT_BACKEND=linuxkms-software` (or the plain non-`-mdp` KMS backend the
Galaxy S4 uses, `linuxkms-skia-opengl`) before concluding anything about
the shell not working.

**Its device list is not msm8x26-only** — read the four `devices/*/device.json`:
Galaxy S4 (**APQ8064**, and its note documents that the Lumia MDP backend does
not apply there — *plain KMS* is the portable path), Yoga Tab 3 (**MSM8909**,
stock `linux-postmarketos-qcom-msm8916`), Motorola Backflip (**ARMv6, 256 MB,
no NEON, no KMS, no GPU** — the shell runs).  The shell has **no device
checks** by rule; differences go in `devices/<codename>/`.

**Do it in this order** (each step is cheap and gates the next):

1. **Read, on the host, no bench time.**  `shell/vendor/
   i-slint-backend-linuxkms-1.19.1/` — `renderer/sw.rs` and `renderer/skia.rs`
   plus `drmoutput.rs` hold every DRM ioctl it issues and the formats/modifiers
   it asks for; then `shell/src/wl.rs`, `shell/src/main.rs`,
   `packaging/postmarketos-ui-cheip/`.  `system/cheip-session` is already read
   (above).  **Check each requirement against `omapdrm` before building** — in
   particular whether `sw.rs` uses a dumb buffer or a GEM/PRIME one.
2. **Cross-build on the host** for `armv7-unknown-linux-musleabihf` (their
   `scripts/cross-sysroot.sh` + `scripts/cross-shell.sh`, or the Nura chroot's
   Rust).  The unit must **not** compile it (nproc 2).
3. **Run it out-of-session** — a spare VT, or `tinydm` stopped (**trap 353:
   ask the operator**).  A failed first frame must not leave the unit with no
   desktop.  **Force `SLINT_BACKEND=linuxkms-software` for the first attempt**
   — the unmodified `cheip-session` picks a Lumia `-mdp` backend here (above).
   Only once the software path draws is a GLES attempt meaningful.
4. **Then** install it as the UI and let `tinydm` start it.
5. **Keep catacomb installed and revertible** until Cheip runs.

**Do not** touch the SGX work to make this happen.  **Do not** put Kumo in
scope: it is a Wayland client and would run inside Cheip's own smithay
compositor (`shell/src/wl.rs`) — a different path, same underlying question,
for later.

**Closes when:** the shell comes up on the panel from a normal boot, started by
`tinydm`, touch works, and catacomb is no longer the session.

## 1. Bench state at the session-94 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3` `#5 SMP`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — **verified at the session-94 wrap-up from the image FILE**: `boot/chainloader/kernel.img`, 10 450 520 B (`0x9F7658`), sha256 `70474c01…`, trailer CRC recomputes to `0x02C1DDC2`.  **Not re-read from media** (no flash) |
| region 1 | sha256 **`20a5edd3…`** — **not re-read in session 94**; session-92 read |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G.  **Freshly verified at the wrap-up**: ext4 superblock magic `53 ef` at raw `0x49000000 + 1024`, mounted root `/dev/loop0` ext4 rw UUID `aed244ce-021b-4bd8-9031-05c4a56dd213`.  The hd3 **image** sha256 was not re-read (no media write) |
| `BOOTCTR_FCTRY` | **`0x27`** logged at the session-94 start.  **NOT readable at the wrap-up** — dmesg had wrapped (uptime 2:39) — so **read it fresh** (`dmesg \| grep pbrpmb`) on the next boot; an unread value is UNREAD.  Health check, not a budget; `/init` tops it up below `0x1e` |
| CPU | `nproc` 2 |
| GPU | **`card0`/`renderD128` = `omapdrm`** (scanout, `card0-LVDS-1` connected, 1024x600), **`card1`/`renderD129` = the CLOSED `pvrsrvkm`** (exposes no connector).  `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; **0 `PVR_K:(Error)`** |
| **module** | **VENDOR STOCK `56eac1ba18d39dcad1088647ab13c709`** at the close — swapped in to test whether our kernel patch caused the glyph damage (it did not).  **Restore `…ko.keep-s94-gem` (`1b56156591cf0d10a54b4cced306b94c`, the GEM/dumb/PRIME build) before any Kumo work.**  Stock archive also at `…ko.stock-0x56e` |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa7…`** (the zero-handle guard).  **Rollback:** stock on the unit as `…stock-s92` = **`ce00fb37…`** (`cp` it back), or `tools/bench/gpu/gles2-srcsync-guard.py --undo`.  **A hd3 reflash reverts it** (§0c) |
| **session** | **Cheip OS** via tinydm: `/var/lib/tinydm/default-session.desktop` → `/usr/share/wayland-sessions/cheip.desktop` → `/usr/local/bin/cheip-playbook-session` → `/usr/bin/cheip-shell`, holding `card0` as master.  **`catacomb`, `tabula`, `epitaph` uninstalled** (APKs in `/root/retired-s94/` and `local/work/nura/work/packages/edge/armv7/`); **`tinydm` reinstalled** by hand after `apk del` took it out — `/etc/conf.d/tinydm` needs `AUTOLOGIN_UID=10000` (trap 483) |
| **renderer** | **`SLINT_BACKEND=linuxkms-software`**, `SLINT_DRM_FLIP=1`, `SLINT_SCALE_FACTOR=1.0` — **30 fps** on a redraw, ~1 % of one core idle.  The **GL path (`linuxkms-femtovg`) does 3 fps** here (draw-call bound in the closed DDK, trap 485a) |
| panel | LVDS `card0-LVDS-1` `connected`, `bl_power` 0 |
| WLAN | DHCP — **read it every time**.  **DOWN on the session-94 closing boot** (it has been UP, and was UP mid-session before DNS was lost, so — never inherit).  `usb0` `169.254.0.1/16` UP, dropbear up — **use usb0 for the bench** |
| **Mesa** | `libgbm.so.1.0.0` **`3b95d1b8…`**, `libEGL_amber.so.0.0.0` **`a041c092…`** — the session-90 patched pair (restored after a full no-0002 rebuild was tested and found neutral) |
| libdbm | **the patched build is deployed**: `/usr/lib/libdbm.so.1.17.4948957` = **`fb3b3350…`** (17 980 B), vendor stock beside it as `.stock` = `9a496937…`.  Verified 1.00× |
| battery | `Full`, 100 %, **4.135 V** at the wrap-up |
| browser | `wpewebkit-2.54.3-r1000`, `kumo-1.10.0-r1000` on the **live root only** (not in the hd3 image).  **Kumo not running** |
| host | `tools/bench/gpu/` probes (Python/`ctypes` + C, results in that directory's `README.md` — **three added in session 94: `pvr-gles-upload.c`, `pvr-gles-atlas.c`, `pvr-gles-filter.c`, plus `pvr-gles-bench.c`**); `local/work/cheip-os/` (the GPL Cheip OS checkout, gitignored — **its `shell/vendor/` is what we build**); the PMOS chroot `local/work/nura/` (`run-build-*` scripts; the Mesa no-0002 build script is `run-build-mesa-nogbm.sh`); the shipped 1.17 KM source in `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`; trees `local/kernel-tree` (closed) and `local/kernel-tree-sgx` (open) |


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
* **A render can (intermittently) storm IRQ 147** (traps 423/424) — measured
  again in session 93 in its **sustained** form (~13 000–26 000/s with the
  kernel *not* disabling the line, and 0 interrupt CPU), not only as trap 423's
  100 001-limit `Disabling IRQ #147`: treat a *successful* kick plus a spinning
  compositor as this class first.  **A `.mmap` can also wedge the DMM** (trap
  424): reboot, or read the GPU's registers mid-hang.
* **The client is proven (session 82)** — match the DDK capture/encoder before
  touching the µkernel; the wall is there.
* **Do not trust the SGX545's init-register offsets for the 540** (trap 428).

## 3. Appendix — the OPEN stack's build recipe (archived; not the active loop)

**Retained for reference only — the closed stack is the active route and needs no
build to run** (two modprobe.d files, §0a; the kernel patch is already built and
installed, `kernel/vendor/README.md`).  This recipe matters only if the open
stack is resumed, or if the next region-0 image has to change — e.g. to drop both
the cmdline `modprobe.blacklist=` and `powervr-open.conf` from a shipped rootfs
instead of patching them on the unit).  For a closed-stack kernel rebuild the tree
is `local/kernel-tree` (`CONFIG_SGX=y`, `CONFIG_PVRSGX_1_17_4948957=y`), the
driver comes from the vendored archive plus
`kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`, and the loop is
DEVELOPMENT.md §3, which builds region 0 and flashes block `0x825`.

**Do not be confused by `/proc/config.gz` on the unit: it says `# CONFIG_SGX is
not set`, while `local/kernel-tree/.config` says `CONFIG_SGX=y`.**  Both are
correct and it does not matter for loading: the running *kernel image* was built
before the module existed, and `CONFIG_SGX` is only the in-tree Makefile switch
that builds `pvrsrvkm_*.ko` — not a built-in core the module links against
(trap 461).  The module is built out of that tree with `M=` and loads anyway.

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
  `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch` (the session-89 GEM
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
  `libdbm` on the unit IS the patched build** — `fb3b3350…` (17 980 B,
  2026-11-29), the vendor stock preserved beside it as
  `libdbm.so.1.17.4948957.stock` (`9a496937…`, 15 040 B).  The `LD_PRELOAD`
  pitch shim is **retired by design** and `catacomb.desktop` is deliberately
  back to the plain `Exec=catacomb` (`.dbmfix-bak` kept): the fix is now
  unconditional in the library rather than depending on an inherited env var.
  Verified in session 93 with the deployed `/tmp/dbmtest/dbmcheck`: every
  allocation **1.00×** (2 457 600 B → 2 457 600 B).  History:
  `docs/history/STATE-HISTORY.md` ("THE LIBDBM 8× PITCH BUG IS FIXED AT
  SOURCE, A/B-VALIDATED AND DEPLOYED"), report 285, DECISIONS §135.
  *(This corrects the earlier wording here and in STATE, which called
  `fb3b3350…` "stock, fixes not deployed" — it is the deployed patched file.)*
* **The clone** (`local/work/powervr_sgx/`, gitignored) is the *open* stack's
  tree; keep it for reference, but it is not the active route.


## 4a. THE ONE EXPERIMENT for session 95 — measure whether the GPU can be made fast

**Question.**  Is the 3 fps GL result caused by *the number of draw calls* (fixable
by a batching renderer such as Skia) or by a *fixed cost per kick/state change*
that no renderer can avoid?

**Inputs (all already on the host; nothing on the unit changes).**
* Source: `tools/bench/gpu/pvr-gles-bench.c` (session 94; already measures
  fill rate, 400 draws over a VBO, and one batched indexed draw).
* Build: `cc-armv7 -O2 -o pvr-gles-bench pvr-gles-bench.c -lEGL -lGLESv2 -lm`,
  where `cc-armv7` is the wrapper `rootfs/cheip/build-shell.sh` writes at
  `/tmp/cheipbuild/wrap/cc-armv7` (it points clang at the Alpine armv7 sysroot).
* Run on the unit as **root**, with the unit's own DDK selected:
  `MESA_LOADER_DRIVER_OVERRIDE=pvr /tmp/pvr-gles-bench`.
  **The display does not have to be free** — this is a surfaceless EGL context and
  a unit test, so `tinydm` can stay up (no trap-353 risk).
* Session-94 baseline to beat, from `tools/bench/gpu/README.md`: fill 20 quads
  (12.3 Mpix) **5 ms**; 400 draws over a VBO **63 ms** (0.16 ms/draw); the same
  400 quads in **one** indexed draw **0.1 ms**; 50 draw+`glFinish` **16 ms**
  (0.32 ms/kick).

**What to add.**  Two arms over the *same* VBO and the same 400 quads:
1. **state-heavy arm** — between each draw upload femtovg's real per-draw
   uniforms (2 blocks × 16 vec4 via `glUniform4fv`) and toggle its state
   (`glEnable/Disable(STENCIL_TEST)`, `glColorMask`, `glStencilFunc`,
   `glStencilOp`, blend), i.e. what `concave_fill` does.
2. **batched arm** — the same quads in one indexed draw with those uniforms
   uploaded once.

**How to read the result.**
* **state-heavy ≈ 63 ms/400 and batched ≈ 0.1 ms** → the cost is per draw call
  and per uniform upload, i.e. **batching fixes it**: go to step 1 of
  `docs/sessions/session-95.md` and evaluate Skia (`device-skia`), first timing a
  few hundred rects through Ganesh before committing to the build.
* **state-heavy ≫ 63 ms** (e.g. 300+ ms) → the *uniform uploads / state changes*
  dominate, which Skia may also pay; measure a Ganesh prototype before building.
* **batched is also slow** → the cost is per kick and unavoidable through GL on
  this DDK: **keep the software renderer, say so in DECISIONS, and close
  `7a-cheip-renderer` as answered** — the GPU path is then not worth pursuing for
  the UI.
* Any arm prints `PVR:(Error): SGXKickTA: TA went out of Mem and SPM occurred` →
  record it; TA exhaustion per kick would explain a fixed per-kick cost and is a
  lead for the GPU driver (a larger TA/parameter heap), independent of renderer.

**Do not** start the Skia build, the bare-7.3.3 rebuild, or any glyph/icon A/B
before this returns a number.  Each of those is expensive or invalid without it.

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

**Settled in session 93 — do not re-derive (capture
`kumo-wedge-eventobjectwait-2026-12-08.txt`):** the command the compositor stops
in is `EVENT_OBJECT_WAIT` (73); **its `SGX_DOKICK` is never refused** (every kick
`eError=0`, read post-return); the wait itself returns both `OK` and `TIMEOUT`;
the wedge has **three** states (healthy / blocked fence / interrupt storm) and
identically-armed boots differ; and **the bridge ioctl cannot return `0xb` or
EAGAIN** — the "busy retry with EAGAIN" in the session-92 record is withdrawn
(trap 479).

**Settled in session 94 — do not re-derive (session note):** Cheip OS is the
session and runs at 30 fps on the **software** renderer; the GL path is 3 fps
because the closed DDK charges ~0.16 ms per draw call while fill rate is fine
(`tools/bench/gpu/pvr-gles-bench.c`, reproduced at the wrap-up); the driver's own
GL texture paths — upload, atlas sub-rectangles, filtered sampling — measure
**faithful**; and `sgx-ddk-um` ships **no patches**, so DDK `.so` A/Bs are valid.
**Not settled:** the GL glyph/icon artifact (intermittent — trap 485).

**Everything below is PARKED with the line** — it is a ledger for when Kumo is
resumed, not work in play.  The one item that also touches the new UI route is
named as such.

* **Which of the two origins actually fired** — the producer storing a
  zero-handle sync info, or the KM's sub-handle allocation failing.  It did
  **not** block the fix (the producer guard is deployed and the handle error is
  gone).  *Settle with:* instrument 4 in `PVRSRVMapDmaBufBW` (report 298 §7) —
  one boot, if the distinction matters for the KM fix.
* **Whether a failed import or a release/use ordering is the trigger.**
  *Settle with:* the same instrument.  Instrument 2 caught a *stale* (freed)
  handle and instrument 3 a *null*, so both orderings may exist.
* **Whether the producer guard alone is enough once the wedge is fixed**, or the
  consumer (`SGXKickTA`) also needs clamping.  *Settle with:* a Kumo run after
  the fence issue is fixed — the guard already removes the handle error, so this
  is only reachable behind the current fault.
* **Why the `card1` DRI-image BO segfaults at an FBO clear.**  Its export is
  1.067× at 1024×600 (the DDK's own pitch rounding, pre-existing) and the crash
  reproduces **with stock libraries**, so it is not a regression from session 90
  and it is not the compositor's path.  *Settle with:* only if something starts
  importing `card1` GBM BOs through EGL.
* **Whether the hd3 image should bake the new Mesa package, the GLES guard and
  the libdbm fix.**  All three are live-root only, and §0c now has the exact
  md5s each revert to (measured from the image).  *Settle with:* a rebake — and
  **this one matters for the Cheip route too**, since the UI work may want a
  fresh image rather than more live-root patches.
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
* **The 215-package purge is DEFERRED, not dismissed** — the operator chose to
  document rather than restore at the session-94 close.  It is bounded and
  recoverable: the exact versions are in `local/work/nura/work/cache_apk_armv7/`,
  the recipe is trap 483, and ROADMAP `7a-restore` carries the close test.
  *Settle with:* `nmcli dev wifi list` returning networks and `wlan0` at
  `state UP`.


## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 95 (absolute; Linux-era 89)

Workspace: this repository — a git checkout.  Map: docs/README.md.

THE JOB THIS SESSION: GET THE DESKTOP RENDERING ON THE GPU, SMOOTHLY — AND MAKE
THE PORT CLEAN ENOUGH TO UPSTREAM.  Full brief: docs/sessions/session-95.md.
Read it before anything else; it sets the order.

  FIRST, AND BEFORE ANY OTHER BENCH WORK — RESTORE THE SYSTEM STACK.
  Session 94's catacomb removal (apk del postmarketos-ui-catacomb ...) PURGED
  215 PACKAGES: networkmanager (+wifi/cli/tui/wwan), wpa_supplicant, dbus,
  polkit, elogind, pipewire, pulseaudio, alsa-utils, bluez, plymouth, and basics
  like dmesg/lsblk/findmnt.  On the unit that is NO WI-FI (Cheip's page drives
  nmcli, which does not exist, and nothing listens on the system D-Bus), no
  audio, no Bluetooth, no boot splash, and NO DNS — so it cannot repair itself
  online.  Session, display, touch and usb0/ssh are fine.  Restore it OFFLINE
  from local/work/nura/work/cache_apk_armv7/ (every purged version is there), in
  closures: dbus + dbus-openrc first, then networkmanager +
  networkmanager-wifi/-openrc, wpa_supplicant + wpa_supplicant-openrc (NOT iw --
  never installed, not purged); then
  rc-update add dbus default, rc-update add NetworkManager default, start them,
  and confirm with nmcli dev wifi list.  Full recipe: KNOWN-ISSUES trap 483.
  Verify: nmcli -t -f RUNNING,STATE general answers, nmcli dev wifi list is
  non-empty, wlan0 is state UP.

  WHERE IT STANDS.  Cheip OS is the desktop session (tinydm, no compositor,
  direct DRM/KMS), and it runs on the SOFTWARE renderer at 30 fps.  The GPU path
  is SLOWER, and that is measured, not assumed: FemtoVG on the SGX540 does 3 fps
  at ~12% of one core (it is waiting on the driver) against software's 30 fps.
  Cause: the closed DDK charges ~0.16 ms per DRAW CALL — 400 draws over a VBO
  take 63 ms, the same geometry in one draw 0.1 ms — while fill rate is fine
  (12.3 Mpix of blended overdraw in 5 ms), and femtovg emits one draw per path,
  two plus 2x16 uniform uploads for every antialiased path.  Bench:
  tools/bench/gpu/pvr-gles-bench.c.  Decision record: DECISIONS §146.

  STEP 0 — DECIDE THE RENDERER WITH ONE MEASUREMENT, BEFORE ANY BUILD.
    Prove the premise "a batching renderer fixes it" before paying for Skia.
    Extend pvr-gles-bench.c to time (a) draws with NO state change between them
    and (b) femtovg's real per-draw sequence.  Chase the anomaly it prints:
    "PVR:(Error): SGXKickTA: TA went out of Mem and SPM occurred" on a trivial
    workload — TA memory exhaustion per kick is a concrete lead.  GATE: if a
    realistic batched sequence is still ~0.16 ms/draw, the GPU cannot be made
    smooth through GL on this DDK; keep software and record that.

  STEP 1 — THE CLEAN, UPSTREAMABLE BASE (operator direction: this is why the
  session exists).  The operator suggests going back to bare Linux 7.3.3 and a
  fresh postmarketOS; that is worth doing ONLY after the inventory below,
  because the knowledge of which hunks are essential lives in the tree now.
    kernel/patches/0001-playbook-winchester-7.3.3.patch is 67 files, +7546/-84.
    Split it by purpose: (a) board description (the DTS is the real upstream
    vehicle), (b) new drivers (playbook-munin, playbook-wm8994, isl9519, cm3217,
    leds-fan5702, pbmon), (c) generic upstreamable driver fixes (u_ether TX
    alignment, omap2430 mailbox mutex, phy-twl6030-usb comparator lifetime,
    wl12xx CAM + firmware floor), (d) bring-up instrumentation (pb_event/pr_debug
    checkpoints across mm/, init/, kernel/async.c, base/power/runtime.c,
    gpio-omap.c, ti-sysc.c) and board hacks (omap4-common.c DRAM barrier off,
    clk-twl.c clk32kg, twl-core.c watchdog reload).  Deliverable: line counts per
    class and a devices/blackberry-playbook/ layout mirroring Cheip's PORTING.md
    (read local/work/cheip-os/docs/PORTING.md).  Drop class (d) from the
    production patch into a separate debug patch.  Only then consider the
    from-scratch rebuild — it is a flash cycle: SAFETY.md, trap 353, ask the
    operator, and keep hd3 5d3eac8f... as the way back.

  STEP 2 — THE GPU, BOTTOM UP (only if step 0 says it is worth it).  In Cheip's
  bring-up order, not the UI's: display (omapdrm dumb-buffer scanout, one commit
  per flip, pitch) -> GPU driver (card1/renderD129, the TA memory limit) ->
  Mesa (pvr_dri allocations) -> renderer (FemtoVG vs Skia with step 0's number).

  STEP 3 — THE GLYPH/ICON DEFECT IS OPEN AND INTERMITTENT.  Seen damaged at
  SLINT_SCALE_FACTOR 1.0, 1.5 and 2.0 on different runs.  Every session-94 A/B
  was ONE RUN PER ARM, so none of it can settle an intermittent artifact
  (trap 485).  Do not A/B it again until there is a deterministic reproducer;
  the lead worth trying is forcing a full redraw (fresh boot, or a rotation that
  re-renders everything) and seeing whether damage appears every time — that
  separates damage tracking from AA.

READ FIRST: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this file), then
docs/sessions/session-95.md (the brief), ROADMAP.md 7a-RESTORE first and then
7a-cheip-renderer / 7a-cheip-gl / 7a-port-clean, KNOWN-ISSUES.md §2 traps
473/481/483/485/485a, DECISIONS.md §146/§147, docs/sessions/session-94.md.

THE PARKED KUMO/WebKit LINE — NOT this session.  Sessions 88-93; HANDOFF §0d is
the record.  Its next step, if ever resumed: a pid-gated PVR_DPF in SGXDoKickBW
and LinuxEventObjectWait (trap 476).  Do not spend bench time on it.

DO NOT: re-do the Cheip install or the catacomb removal (done, §146); re-run the
libGLESv2/libdbm/Mesa/kernel-patch swaps for the glyph defect (done, single-run);
stop tinydm without asking (trap 353); or treat a single run as evidence.

THE UNIT RIGHT NOW: Linux 7.3.3 #5 SMP on hd3; Cheip OS is the session
(SLINT_BACKEND=linuxkms-software, SLINT_DRM_FLIP=1, SLINT_SCALE_FACTOR=1.0),
catacomb/tabula/epitaph uninstalled (APKs in /root/retired-s94/);
libGLESv2_PVR_MESA 5727eaa7... (guard), libdbm fb3b3350..., libgbm 3b95d1b8...,
0 PVR_K:(Error).  THE KERNEL MODULE IS VENDOR-STOCK 56eac1ba... (swapped in for
the glyph test): restore ...ko.keep-s94-gem (1b561565...) before any Kumo work.
region 0 0x02C1DDC2 verified from the image FILE at the wrap-up (its trailer CRC
recomputes); region 1 20a5edd3... and the hd3 image 5d3eac8f... were NOT re-read
in session 94 (no flash) -- the hd3 FILESYSTEM was verified (ext4 magic 53ef at
raw 0x49000000+1024, UUID aed244ce-021b-4bd8-9031-05c4a56dd213).  usb0
169.254.0.1/16 UP, dropbear; wlan0 DOWN and UNFIXABLE until the purge is
restored (no NetworkManager, no system D-Bus -- see the top of this prompt).
Panel connected, bl_power 0, battery Full 4.135 V.  BOOTCTR_FCTRY is UNREAD at
the close (dmesg had wrapped at 2:39 uptime); it was 0x27 at the session start.
Read it fresh, never inherit a value.

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check the
cable, the host VPN (341) and ufw (342) first).  nproc 2; panel bl_power 0.
Kernel printk goes to the panel; use reboot -f and confirm a fresh uptime
(nohup sh -c "sleep 2; reboot -f"); ask the operator for visual checks; do not
screenshot.  An agent never writes RPMB; NVRAM read-only.  Revert experiments and
prove the revert; look up every external fact; do not call sync (300); /tmp is
on the ext4 (354).  There is NO RAM-boot path.

SAFETY: read SAFETY.md first.  One variable per boot; never unbind pvrsrvkm live
(383).  Flash region 0 only when only it changed; both regions in one bootrom
session only when both changed.  Start the flasher, then reset with reboot -f.

WRAP-UP: only the operator decides when the session stops; then record the bench
state, write the session note, update the canonical docs (STATE, HANDOFF,
ROADMAP, KNOWN-ISSUES, DECISIONS), verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
