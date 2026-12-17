# Roadmap

Open work only; closed and parked item history is archived in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md).  Each open
item states the evidence that would close it.  Completed *steps* are kept inline
only where an open item's sequence needs them (item 7a), marked "Done (session N)".

**Current focus: restore the system stack (session 94's `apk del` purged 215
packages — `7a-restore`), then GPU rendering from the bottom up, and a clean,
upstreamable port (session 95).**  Brief: `docs/sessions/session-95.md`.  The desktop UI is
**done** — Cheip OS is the session and catacomb is gone (§146).  What is open is
(a) **speed on the GPU**, which is currently slower than the CPU for the renderer
in use (`7a-cheip-renderer`), (b) **cleaning the 67-file kernel patch** into
something upstreamable (board DTS + new drivers + generic fixes, with the
bring-up instrumentation split out), and (c) the **intermittent GL glyph/icon
defect** (`7a-cheip-gl`), which needs a reproducer before any further verdict.

The GPU itself is **DONE** and renders (sessions 55–56, 89); the browser line is
**parked** (§140/§145).  The open `powervr_sgx` port stays parked.

The GPU work's three root-caused defects: the
compositor bound imported dma-bufs as incomplete GLES2 NPOT textures (catacomb
`smithay-eglimage-clamp.patch`, r10003); the panel client hard-coded GL
attribute/uniform indexes the PowerVR linker assigns differently (epitaph
`bind-attribs.patch`, r10008); and **the vendor allocator asked omapdrm for a
1-pixel-wide buffer**, so omapdrm's 8-byte pitch alignment inflated every
allocation 8× (report 271, deployed as an `LD_PRELOAD` shim — idle desktop
59.4 → 9.5 MiB pinned, every GEM object 1.00×, trap 349 gone).
**The durability rebake is built, flashed and validated (session 71):**
`local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (sha256
`5d3eac8f…`) applies catacomb r10003, epitaph r10008, the inittab affinity line,
the pitch shim, **the live ARMv7 module tree** (the base carried ARMv6 — trap
356) and **the permissions set** (trap 358), leaving the hand-tuned
`/etc/catacomb/initrc` alone (trap 357).  The first GPU-only rebake is
`…-preperm.img` (`9b656d36…`).  `tools/rebake-hd3.sh`/`tools/rebake_hd3.py`
reproduce it, as root (loop mount) or a normal user (debugfs).
**The browser stack is built and installed on the live root (session 71):**
WPE WebKit 2.54.3 from the fork (official WPE tarball + six patches) and Kumo
1.10.0 (reports 273/274).  **The Kumo GUI experiment was then run and is a
negative** (session 72, report 275): the engine is on the SGX but the pvr GBM
cannot export dmabufs.  Open now: the browser path itself (7a-browser), a
heavy-redraw measurement, trap 350, and packaging the pitch fix as `pvr-dbmfix`
(now `7a-pkg`).
The SGX540 works (kernel driver + pvrports userspace; EGL/GLES 2.0 on
`PowerVR SGX 540`), catacomb serves a **PRIME-only `wl_drm`**, and the clients
run on the SGX.  The two presentation defects are fixed and installed on the
live root: the imported dma-buf is bound with `CLAMP_TO_EDGE`
(`rootfs/catacomb/smithay-eglimage-clamp.patch`, catacomb `1.5.0-r10003`,
trap 347, report 269 §4g) and epitaph binds its GL locations explicitly
(`rootfs/epitaph/bind-attribs.patch`, r10008, trap 348, report 269 §4h).
**Long-term route:** the fully open `powervr_sgx` stack is **parked, not rejected** —
it is the better long-term architecture (DECISIONS §107/§108 stand) but its
restart cost is a PDS dispatch layer (7a).  The **active** route is the closed
stack.  The unit runs
**dual-core ARMv7 at 1008 MHz** with `cpufreq-dt` bound (OPPs 300/600/800/1008
MHz; the only gap is the unattached CPU supply), on region 0 `0x3547D613`; hd3
holds the Nura root, **writable, grown to 62.5 G**, with **SSH working**
(`PB_LINK=usb tools/pbssh.sh`).  Session 67 fixed the **MUSB mailbox fault** (a
freed TWL6030 `phy_companion` — report 265) and found that the **second core
was taking no userspace work** (PID 1 affinity-masked to CPU0 — report 266).
Closed by earlier sessions: the eMMC cache-flush item (no cache, trap 300), the
OSK repeat (wvkbd), touch-to-wake DPMS, and the `epitaph` panel (r10005).  The
region-1 BusyBox root stays the fallback.
The audio goal is closed (reports 214/215), and the **WL1283's WLAN associates
and passes traffic**.  On the same chip, **BT's core works** (real inquiry;
`hci0` registers with mgmt) with the controller-open blocked on a stray byte,
then FM and GPS.

## 7. Packaging (postmarketOS-style)

The intended end state: a reproducible artefact that builds the kernel from the
patch + config, produces the chainloader image, and installs onto the device —
the shape postmarketOS uses (a device package + a kernel package + an installer).
Nothing about tooling, licence or distribution has been decided
(`DECISIONS.md` §Open policy decisions); this item records the target, not a plan.

**Closes when:** a clean checkout plus documented host prerequisites reproduces
the image byte-for-byte (same CRC) and installs it on a unit without manual
steps.

## 7a. A real root on hd3, then SGX540 — **off the open stack; back on the closed one (session 88)**

**The open `powervr_sgx` port is PARKED and its history is archived.**  Sessions
72–88 were spent on it and it did not produce a frame; at the operator's
direction the whole run moved to `local/open_powervr_sgx/` (gitignored) and the
project returned to the **closed** PowerVR stack, which renders today.  DECISIONS
§140; archive README for the full account.

**Why it was parked — the wall, in four facts (all closed by measurement):**

1. The VDM **never leaves the control stream** in a stalling frame:
   `VDM_WAIT_FOR_KICK` (0x0348) b0 = 0 through the full 2 s, twice.
2. **`MTE_EMIT` b17 is what holds it there** — clearing it wakes the TE; the
   state-copy USSE task never delivers the emit.
3. **The client is proven** against the DDK's own 540 capture, so the wall is
   µkernel-side.
4. **Nine explanation axes were closed**, ending with the launch-stub/dispatcher
   rewrite (three stages, three negatives) — and session 88 showed the
   vendor-µkernel control is a **launch-contract project**, not a file swap:
   our loader rejects the image's patch form, and our launch has no PDS-input
   routing (`DOUTD`/`DOUTA`) to feed it.  **Both designs need a PDS-level
   dispatch layer this port does not have.**

**What would restart it** (the archive has everything): build the PDS dispatch
layer — `DOUTD`/`DOUTA` in the assembler, a real PDS program region, a routed
entry offset, and the vendor-contract secondary-attribute DMA that
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md` derives numerically
(32 words, one chunk; `DOUTD` control `0x01E0001F`, sideband `0x01800800`).
That is multi-session firmware work with no frame guarantee.

**The closed stack, which is the active route again:** `pvrsrvkm_omap4_sgx540_120`
binds and renders (session 56), the closed userspace is installed on the root.
**Unparked and measured in session 89**: the desktop now runs on the SGX540 (all
three clients map `pvr_dri`, `GL renderer "PowerVR SGX 540"`, 0.4–1.4 ms per
1024×585 frame, `PVR_K` errors 0), and **no flash was needed**.  The block was
**two** things, not one: `/etc/modprobe.d/powervr-open.conf`
(`install … /bin/false`) **and** the DTB bootargs'
`modprobe.blacklist=pvrsrvkm_omap4_sgx540_120`.  Blocking the *open* driver
instead (`blacklist powervr_sgx` + `install powervr_sgx /bin/false` in
`/etc/modprobe.d/powervr-closed.conf`) lets `/etc/modules` load `pvrsrvkm` first,
and it binds.  DECISIONS §140; traps 462 and 381.

**Open items under this route:**

* **(7a-closed-boot) DONE (session 89)** — the closed stack renders on this
  image, and it took two modprobe.d changes plus one reboot.  Details in
  STATE.md and DECISIONS §140.  What it did **not** buy is the browser.
* **(7a-netsurf) CLOSED — netsurf is not an answer.**  Operator, session 88:
  modern pages do not load.  The browser requirement means **WebKit/Kumo**; do
  not propose netsurf as a substitute.
* **(7a-browser) the render target is FIXED; the app has not been run.**
  Session 90 removed the last driver-side gate.  `gbm_bo_create(RENDERING)` on
  `renderD129` now returns `fd_for_plane0=6, gbm_bo_get_fd=7`, exactly **1.000×**
  at 1024×600 and 1024×515, and the whole WebKit surface chain
  (`gbm_bo_get_fd_for_plane` → `eglCreateImage(EGL_LINUX_DMA_BUF_EXT)` →
  `glEGLImageTargetTexture2DOES` → complete FBO → clear) passes 3/3 with the
  **installed** libraries.  So `RenderTargetEGLImage`, the target Kumo's GBM
  display selects, is no longer shut.

  | target | needs | state |
  |---|---|---|
  | `RenderTargetEGLImage` (GBM display; Kumo's) | `gbm_bo_get_fd_for_plane` | **OPEN** — `fd_for_plane0=6` on `renderD129` since session 90 |
  | `RenderTargetTexture` (Surfaceless) | `EGL_MESA_image_dma_buf_export` | advertised YES but `eglExportDMABUFImageMESA` **SIGSEGVs** — irrelevant now |
  | `RenderTargetWPEBackend` (`PlatformDisplay::WPE`) | host fd, no dmabuf | not needed |

  **How it was fixed — two layers, both app-wide:**
  1. **Mesa `gbm_dri`** (`mesa-pvr-dri-classic`
     `0002-gbm-dumb-buffer-on-render-node.patch`, built with
     `local/work/nura/run-build-mesa-pvr.sh`, **installed on the unit**).  DRM
     core refuses `CREATE_DUMB`/`MAP_DUMB` to **any** render client with
     `EACCES` (`DRM_IOCTL_MODE_CREATE_DUMB` has no `DRM_RENDER_ALLOW`; measured
     on `renderD128`/omapdrm as well, so it is policy, not a driver defect).
     `gbm_dri` therefore opens the matching **primary** node once, allocates the
     dumb buffer through it, skips `map_dumb` on that path (the pvr driver's own
     `PVRMMap` cannot serve dumb objects), and PRIME-exports/destroys via the fd
     that owns the handle.  `RENDERING`-only requests divert there; `SCANOUT`/
     `CURSOR`/`RENDERING|SCANOUT` keep the DRI-image path, so the compositor is
     untouched.
  2. **`libdbm`** (`kernel/vendor/dbm-1.17.4948957/dbm.c`): it accepted only the
     `omapdrm` driver name (now also `pvr`), asked for `bpp=8` which the pvr
     `dumb_create` refuses (now `bpp=32, width=bytes/4`), and mapped through
     `dev->fd` instead of `get_primary_fd()`.

  **What is NOT the lever — recorded so it is not retried:** the DDK userspace.
  `PVRDRIGetDeviceTypeFromFd` returns **3** for a pvr render node
  (`strcmp(name,"pvr")==0` ⇒ 3, else 2) and the type-3 branch deliberately skips
  `dbm_device_create`, so that screen has no dbm device.  Patching the `moveq`
  to 2 fixed nothing and **broke `card1`** (segfault at
  `glEGLImageTargetTexture2DOES`, measured).

  **Also note:** `libgbm` and `libEGL_amber` are a **struct-ABI pair** (the EGL
  platform code compiles `struct gbm_dri_device`/`gbm_dri_bo`) — install the
  APK, never a single file, or `eglInitialize` segfaults.

  **Where it stands after the Kumo runs: THE GUARD IS DEPLOYED, THE HANDLE ERROR
  IS GONE, AND THE REMAINING WEDGE IS NAMED.**  Session 91 instrumented
  `handle.c` (every `SYNC_INFO` alloc/free) and the kick together and found the
  web process submitting `ui32NumSrcSyncs = 1` with `ahSrcKernelSyncInfo[0] = 0`
  → `e=149`.  Session 92 read the source and located the defect:

  * **WPE is not the producer.**  `AcceleratedSurface::
    RenderTargetShareableBuffer::sync()` calls `clientWait()` when `exportFD()`
    fails and `willRenderFrame()` only `serverWait()`s on a successful import —
    the "fence counted while it failed" hypothesis is disproved.
  * **Producer** — `libGLESv2_PVR_MESA` `AttachTextureDependency` (1.8 name; the
    1.17 binary is stripped) at `0xba80` de-duplicates on `[entry + 20]`
    (`hKernelSyncInfo`), caps the count at 32, then stores the sync info and
    bumps the count with **no check that the handle is non-zero**.
  * **Consumer** — `libsrv_um` `SGXKickTA` (`0xb2f2`) does `ldr r1, [r1, #20]`
    into `sCCBKick.ahSrcKernelSyncInfo[i]` and writes the count, **unchecked**.
  * **A zero handle can also originate in the KM**: `PVRSRVMapDmaBufBW` allocates
    the sync-info handle with the no-return-value `PVRSRVAllocSubHandleNR` and
    opens **no handle batch**, so a failed allocation leaves 0 silently.

  **The guard is installed** (`tools/bench/gpu/gles2-srcsync-guard.py`: 12 bytes
  at `0xba88..0xba93`, `ldr r6,[r1,#20]` + `cbz r6, baa4`);
  `libGLESv2_PVR_MESA.so.1.17.4948957` is **`5727eaa7…`**, stock `ce00fb37…`
  kept as `…stock-s92`.  **Measured: no handle error of any kind** across two
  full Kumo runs, and the desktop is unregressed.  **But the page still does not
  composite**, and the wedge changed: session 92 saw `catacomb` **spinning**
  (`wchan` 0, ~39 % of a core) in the same `ioctl` "returning `0xb` EAGAIN";
  **session 93 named the command and corrected the return.**

  * **The remaining wedge, instrumented (session 93).**  A boot-time post-return
    logger in `catacomb` shows: it stops inside **`EVENT_OBJECT_WAIT` (73)**,
    the desktop/page freeze, 0 `PVR_K`/`HWRecoveryResetSGX`/DSI — and its
    **`SGX_DOKICK` (90) is never refused** (every kick `eError=0`).  The wait
    returns both `OK` and **`TIMEOUT` (9)**; the timeouts are the fence never
    advancing.  **Three states, alternating:** healthy (IRQ 147 ~13/s),
    **blocked fence** (`state=S`, 0 % CPU, IRQ 0/s, waits TIMEOUT) and
    **interrupt storm** (`state=R`, ~49 % CPU, IRQ 13 000–26 000/s, waits OK —
    the MISR signals the global event object on every interrupt).  Trap 423's
    class in the sustained form; identically-armed boots produce different ones.
  * **The `0xb`/EAGAIN is NOT a bridge return.**  `BridgedDispatchKM` forces
    `err = 0` for a completed dispatch and puts the failure in the OUT `eError`;
    every instrumented call `ret=0`; the only `-EAGAIN` in the KM is `PVRMMap`
    (`.mmap`); enum 11 is `INVALID_SWAPINTERVAL`, not RETRY (24).
    `/proc/PID/syscall` shows arguments only.  Trap 479.

  **Closes when:** Kumo renders a page.  **Next:** the kick succeeds but the
fence it targets is not advanced, so the fault is on the **consume/target** side,
not a rejected submit.  One boot: `grep 147 /proc/interrupts` first (which
form), then a **pid-gated `PVR_DPF` in `SGXDoKickBW`** printing `hDevCookie` and
the `sCCBKick` target handles, with a `PVR_DPF` in `LinuxEventObjectWait` on the
same object.  Report 298 §7's instrument 4 (a PID-gated `PVR_DPF` in
`PVRSRVMapDmaBufBW`) is still the one boot for the KM half.  The 1.17 package
ships **blobs only**, so further userspace work is binary patching (DECISIONS
§141).  Tools: `tools/bench/gpu/pvr-bridge-probe.py`, `pvr-bridge-ids.sh`,
`pvrbridgelog.c`, `pvrbridgelog-file.c`, `catacomb-pvrlog` (the reversible
launch wrapper).  Captures:
`docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt` (session 93: the
command, the three states, the A/B),
`kumo-srcsync-guard-run-2026-12-07.txt` (the patched runs),
`kumo-null-srcsync-2026-12-06.txt` (the symptom),
`kumo-kick-values-2026-12-06.txt`, `kumo-kick-field-2026-12-06.txt`.
  **Session-100 update:** Cheip's own browser (`cheip-web`) opens and works
  on the clean stack once `CONFIG_USER_NS=y` and the initramfs switch_root
  (`MS_MOVE`, trap 513) are in; it is very slow (WebKit). The Kumo/WPE line
  above stays parked. **Closes when** a page is usable at acceptable speed.
* **(7a-a2) a heavy-redraw / frame-latency measurement** — now meaningful twice
  over: the TILER pressure is gone and the renderer is real hardware.  The
  `epitaph` draw counters (`render=`/`swap=`) are already in the tinydm log and
  are the cheap instrument.  Also the cosmetic-glitch item (trap 350).

* **(7a-restore) DONE (session 95) — the purged system stack is restored and the
  unit is online again.**  The session-94 catacomb removal (`apk del
  postmarketos-ui-catacomb …`) had **purged 215 packages**, because that UI
  package was the dependency hub for the whole Nura stack: `networkmanager`
  (+ wifi/cli/tui/wwan), `wpa_supplicant`, **`dbus`**, `polkit`, `elogind`,
  `pipewire`, `pulseaudio`, `alsa-utils`, `bluez`, `plymouth`, `chrony`, and
  basics like `dmesg`/`lsblk`/`findmnt`/`iproute2`.  That left **no Wi-Fi** (no
  `nmcli`, no system D-Bus), no audio, no Bluetooth, no boot splash, **no DNS**,
  and no way to repair itself online.
  **Restored offline in session 95** from the host cache
  `local/work/nura/work/cache_apk_armv7/` — 20 packages in the dbus/NetworkManager/
  wpa_supplicant/util-linux closures, then the rest online once DNS returned
  (chrony, the audio/Bluetooth/polkit/elogind/plymouth closure).
  **The recipe's missing piece was `dbus-daemon-launch-helper`** — without it
  every D-Bus *activation* fails with ENOENT and `wlan0` never leaves
  `unavailable`, even though `wpa_supplicant` itself runs.  **Full recipe, the
  trap, and the three red herrings (the lowercase `networkmanager` service name,
  the harmless `1 error` mkinitfs trigger, and the `NO_IR` 5 GHz channels under
  `country=00`): trap 483.**
  **Verified on the unit:** `nmcli -t -f RUNNING,STATE general` ->
  `running:connected`; `nmcli dev wifi list` returns 33–41 networks (non-empty);
  `wlan0` is `connected` with `192.168.0.231/24` and a default route; DNS
  resolves; `apk update` reaches all four mirrors (34 292 packages); audio
  enumerates (`aplay -l` shows the WM8994); Bluetooth, elogind, polkit, chrony
  and plymouth are installed and their services start.  **`rfkill`'s dangling
  runlevel link was deleted** — `CONFIG_RFKILL` is not in the kernel, so that
  service can never exist.

* **(7a-wifi) the cold-boot association delay — OPEN, small, and a DIFFERENT
  fault from the one just fixed. Session-98 update:** manual cold connects
  are 1–2 s in both scan arms; unattended autoconnect is the slow path
  (101 s / 194 s timeout, no auth in dmesg) — NM backoff, not the channel
  (trap 504, DECISIONS §152). Wi-Fi now associates reliably once it tries
  properly (trap 487: NM was randomising the MAC per scan and each change
  restarted the firmware; fixed with `rootfs/cheip/99-playbook-wifi.conf`,
  2/5 → 11/11).  **But unattended, a cold boot still takes ~2 minutes:** `wlan0`
  sits `disconnected` for ~60 s, fails `authenticating -> disconnected` four
  times (the AP does not answer — `send auth ... try 3/3` →
  `authentication timed out`), then connects and is solid.  The one remaining
  firmware panic happens **after** an auth timeout, so it is a consequence, not
  the cause.  **Candidate causes:** the firmware is `booted` at 14 s but not
  ready to authenticate for far longer, so NetworkManager may be racing it; or
  the first scans after boot genuinely miss `TeleCentro-AW` (which is why "the
  first scan misses nearby APs" still reads true).  **Closes when** a cold boot
  reaches `connected` unattended within a sensible time (under ~30 s), and the
  fix is one of: a supplicant/NM start ordering change, `bgscan`/scan tuning, or
  a firm reason the firmware needs longer.  **Do not** re-open the MAC question;
  it is answered.  (Found at the session-95 close, after the MAC fix was proven
  across a reboot.)

  **UPDATE (session 97): the clean stack DOES associate — the session-96
  reading was a 5-second measurement window.** NetworkManager retries for
  1–5 min; each early auth gets 3 tries in ~33 ms, the firmware watchdog
  (`pc 0xc0011d80`) restarts the firmware, then a later attempt lands
  (`authenticated` → `associated` → `wlcore: Association completed.`),
  DHCP `192.168.0.232` and pings fine. The catacomb hand stack shows the
  same failure/recovery/success, so this is the unit/firmware, not a
  codegen delta (compiler, the full module set, config, both NVS files,
  regulatory, MAC, PS, governor and cpuidle were all excluded —
  `docs/sessions/session-97.md`). A retry policy is now in `cheip-shell`
  (up to 300 s, `autoconnect-retries=0`), and `cheip-device` r3 removes
  the Lumia `cheip-firmware`/PS defaults and pins the OTA host.
  **What is still open is discovery**: the full-band scan is erratic
  (0–29 BSS; the AP can vanish for minutes) while a directed scan on 2462
  is reliable (trap 502). **Closes when** a scan policy (directed/
  known-channel scan or `bgscan`) lists the AP on the first attempt and a
  cold boot associates unattended in a sensible time; **also** finish the
  `cheip-shell` 0.6.34-r2 apk and the version/OTA pin. Experiment:
  HANDOFF §3 (session 98). Do not re-open the compiler/module question.

* **(7a-cheip) DONE (session 94) — the desktop UI is Cheip OS and catacomb is
  removed.**  Full history, settings and traps in
  `docs/history/ROADMAP-CLOSED.md` §7a-cheip, DECISIONS §146 and
  `docs/sessions/session-94.md`.  Two threads stay open below.

* **(7a-cheip-gl) the GL glyph/icon defect — OPEN and INTERMITTENT.**  The FemtoVG
  renderer **damages small glyphs and icons** (seen on the lock icon); the same
  content is correct under the software renderer, so it is the GL renderer, not
  the app.  It is trap 350's class (cosmetic, pre-existing on the catacomb GPU
  desktop).  **The driver and ALL our patches are exonerated by measurement
  (session 94) — but note each A/B was a SINGLE run, and the artifact is
  intermittent, so they are "not reproducibly causing it" rather than proof:**

  | suspect | test | result |
  |---|---|---|
  | our `libGLESv2` zero-handle guard | vendor-stock lib | same damage |
  | our `libdbm` pitch fix | vendor-stock lib | same damage |
  | our Mesa `libgbm`/`libEGL_amber` pair | stock pair from the hd3 image | same damage |
  | **all** our Mesa patches | **full rebuild of `mesa-pvr-dri-classic` with `0002` removed from `source=`** | same damage |
  | our kernel GEM/dumb/PRIME patch | vendor-stock `pvrsrvkm` module | same damage (and GL still works — Cheip does not need it) |
  | stencil config request | rebuilt + installed + looked | same damage |
  | fractional-pixel positions | ran at `SLINT_SCALE_FACTOR=2.0` | same damage |

  And the driver's own GL paths are faithful: full texture upload, atlas
  sub-rectangle writes, and **filtered sampling** (identity, half/quarter-texel
  offsets, 2x magnification — worst error 0.5 of one level against a CPU
  bilinear reference) all pass (`tools/bench/gpu/pvr-gles-{upload,atlas,filter}.c`).
  Note `sgx-ddk-um` provably ships **no patches at all** (its APKBUILD has no
  patch files, it pins the `MightyM17` fork), so the DDK `.so` A/Bs are valid.

  **So it is the consumer, not the stack.**  Catacomb shows the same class
  (`trap 350`), and its damage tracker is its own (`DamageBag` +
  `CropRenderElement`); Cheip's is Slint's.  **A mechanism that predicts the
  damage exists:** `i-slint-renderer-femtovg` passes femtovg's canvas dpi as
  **`window.scale_factor().ceil()`** (`lib.rs`), so a fractional scale gives
  femtovg a canvas smaller than the surface and its AA fringes land on the wrong
  pixel grid.  **But it is NOT confirmed:** the operator then saw the lock icon
  damaged at `SLINT_SCALE_FACTOR=1.0` too, on a later run, and again at 1.5.  The
  artifact is **intermittent**, which is the single most important fact about it
  and which the session's single-run A/Bs cannot settle.  **Next step must be a
  reproducer, not a fix:** find a sequence that shows it every time (the lock
  screen on a fresh boot, a specific app page, or a redraw after a rotation),
  capture the frame from inside the shell if a readback path can be added, and
  only then A/B with repeated runs.  Note the desktop now runs the **software**
  renderer (see `7a-cheip-renderer`), where this artifact does not occur.
  **Closes with:** the lock screen's icon and small text clean on the GL
  renderer across repeated runs.

* **(7a-cheip-renderer) a BATCHING GL renderer for the GPU back — the premise is
  now MEASURED, and the next step is a Ganesh prototype, not a build.**  Step 0
  of session 95 re-ran the question with a real barrier (trap 484: session 94's
  `glFinish` timings were lower bounds — `glFinish` does not wait for FBO work on
  this DDK, and 12.3 Mpix "finished" in 0.0 ms).  Corrected, over the same 400
  quads and the same VBO, median of 5 runs:

  | arm | per frame | per element |
  |---|---|---|
  | femtovg's real `concave_fill` sequence | **427 ms** | **0.133 ms/path** |
  | batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
  | fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

  `0.133 ms/path × ~2 500 paths ≈ 3 fps`, reproducing session 94 from first
  principles.  So **the cost is per-draw/per-state and batching is the cure** —
  but ~5 ms/frame is a floor for *400 same-paint rects*, and a real UI is many
  paint classes plus text; Skia still pays C++ prep on a 2-core 1 GHz Cortex-A9.
  **Closes when** a Ganesh/`device-skia` **prototype times a realistic element
  set end-to-end on the unit**: under ~16 ms and it is worth building; if not,
  the software renderer is the answer and the GL route is closed on this DDK.
  **The desktop stays on `linuxkms-software` until that number exists**
  (DECISIONS §148).  Numbers and the `glFinish` trap: `tools/bench/gpu/README.md`,
  `pvr-gles-bench.c`.
  **Session-98 update:** the clean stack's missing pvr userspace was
  installed (trap 503), and the operator drove `linuxkms-femtovg` on it:
  works, but laggy/choppy with believed lockscreen glyph damage.
  The GPU renderer is the development target and stays live
  (operator). Skia was then built and profiled: components cheap
  (7–27 ms), per-frame `ctx.flush()` 126–2900 ms = the transition
  freezes; skipping flush = black panel. Paced/deferred flushing is
  the remaining fix (DECISIONS §152 addendum). Browser also needs
  `CONFIG_USER_NS=y` (bwrap fails without it).
  **Session-99 update:** the freeze is the SGX540 DDK's whole-texture
  cost on `glTexSubImage2D` to already-drawn textures and the next draw
  (512² ~125 ms, 2048² ~1.2 s; traps 507–508). The two 2048² GL_R8
  textures are Skia's glyph atlas (default 8 MiB budget) and the
  hard-coded `SmallPathAtlas` (2048²). `CHEIP_SKIA_GLYPH_KB=256` (512²
  glyph page) cut glyph uploads from ~850 ms to ~50 ms on unit; the
  SmallPathAtlas patch (`CHEIP_SKIA_SMALL_PATH_KB`,
  `CHEIP_SKIA_NO_SMALL_PATHS`) is built into `cheip-shell-exp8` but not
  yet verified. Also `partial_rendering_state()` was always `None` under
  the shell's rendering notifier (trap 506); `SLINT_SKIA_FORCE_PARTIAL`
  re-enables it. **Closes when** the patched Skia shell passes the
  operator shade/app-open test with no ≥0.5 s freeze and a live panel;
  then Skia can replace FemtoVG (operator decision).
  **Session-100 update:** Skia OpenGL is **live** with the PowerVR54x
  ALPHA8 workaround (`cheip-shell-exp9`, md5 `d041e4cc…`;
  `skia-0001-powerpvr54x-alpha8.patch`); operator confirmed the
  quick-settings shade and Settings app smooth (0 frames ≥0.5 s, max
  non-boot flush 118 ms; overlay ~32 fps main / 20–28 fps Settings).
  SmallPathRenderer disabled; forced partial and tile bands rejected
  (trap 510). Remaining: 60 fps (vblank serialisation + pacer +
  render ~18.4 ms over 16.6 ms; needs a shell change). DECISIONS §154.
  **Session-101 direction (operator): investigate the Linux GPU/UI
  performance gap first next session** — SGX clock/OPP Linux vs the
  reference, the same GLES workload on both, Cheip Web CPU vs GPU, and
  whether the Waydroid 2D game runs on the GPU or SwiftShader.  Android
  Store verification follows.  See `HANDOFF.md` §3.
  **Session-102 result (report 300): the gap is explained.**  The SGX is at
  **192 MHz** (DPLL_PER 192, M7 ÷2) vs the reference's **307.2 MHz**
  (DPLL_PER 768, M7 ÷5); the DT's 307.2 MHz rate is lost because DPLL_PER is
  shared with DSS and `pvrsrvkm` never sets a rate.  Per-draw/state cost is
  still the wall (`pvr-gles-bench`: 400 paths 0.115 ms/path = 46.0 ms/frame;
  batched 1.94 ms/frame; fill 13.4 ms) — a DDK round-trip, mostly CPU/driver.
  **Cheip Web is CPU-bound** and never gets GL: the GPU option gates on
  `/dev/dri/renderD128` (omapdrm; SGX is `renderD129`) and failed/pinned to
  the CPU path; WebKit's single main thread is 93 % (JS page), 96 %
  (CSS-only), 18 % (google idle), both cores 73–75 % busy.  **Tower is the
  shell's built-in Slint/Skia game on the SGX** (not Waydroid/SwiftShader);
  its ~15 fps is the Skia render/page-flip pacing.  Open: try the
  DPLL_PER 768 MHz clock in a one-variable boot image (DSS at M5=16 = 96 MHz,
  M7=5 = 307.2; DPLL_PER writes can glitch the panel), a node-aware browser
  GPU test (or keep CPU), and the reference QNX GLES A/B (not run — unit on
  Linux).

* **(7a-waydroid) Android apps through Waydroid — OPEN (session 100; follows
  the GPU question in session 102).** Kernel options enabled (binder IPC+fs, PSI, veth, pids/cpuset
  cgroups, FUSE, checksum), matching modules installed, Waydroid initialised
  with Lineage 20 images (helper `response[-1]` bug fixed); session and
  container were RUNNING (`IP UNKNOWN`), but at the final check Session was
  STOPPED during a pending `waydroid app install` (NewPipe) with binder
  `cannot find target node`; at the session-101 close Session was STOPPED,
  Vendor MAINLINE. No Android app verified end-to-end yet. **Closes when** a
  Store Android app installs and opens reliably (network and IME included).
  **Session-102 result (report 300 §5): the blocker is before install.**
  Starting the session/container via the helper + `waydroid session start`
  reaches Session RUNNING / Container RUNNING and a working
  `/dev/binderfs/binder` (chmod 666), with both `/dev/dri/renderD128` and
  `renderD129` exposed — but **`sys.boot_completed` never becomes 1**.  The
  guest uses ANGLE over **SwiftShader Vulkan** (`vulkan.pastel.so`, renderer
  `ANGLE (Google, Vulkan 1.2.0 (SwiftShader Device (LLVM 10.0.0)),
  SwiftShader driver-5.0.0)`; cfg/waydroid.prop `ro.hardware.egl=swiftshader`
  → guest `egl=angle`, `vulkan=pastel`, `gralloc=default`,
  `gralloc.gbm.device=/dev/dri/renderD128`=omapdrm), and **SurfaceFlinger
  SIGSEGVs in `sw::DrawCall::setupSolidTriangles` in a restart loop**
  (`init.svc.surfaceflinger=restarting`, `zygote=stopping`; logcat 1976 fatal
  lines).  Host PSI works; the guest's `libpsi` trigger write fails EINVAL.
  `/var/lib/cheip/android-soft` remains.  **Next:** choose a rendering route
  that can boot (a different EGL/Vulkan backend or Lineage image; SwiftShader
  is the only option if the closed DDK cannot serve Android's gralloc/EGL) —
  then the Store install/launch check.  Capture
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`.

* **(7a-port-boot) CLOSED (session 96)** — the production series
  0001-0010 boots without `0900` (0010 backend extraction + 0009 rewrite,
  trap 493). Full text in `docs/history/ROADMAP-CLOSED.md` §7a-port-boot;
  record in `docs/sessions/session-96.md`, DECISIONS §150.

* **(7a-port-clean) the split and the bindings are DONE; the DT and the boot
  above remain (session 95).**  The monolith (**67 files, +7546/−84**, now archived at
  `kernel/archive/monolith/`) is split by purpose into
  **`devices/blackberry-playbook/kernel/`** — canonical there, in the shape
  `local/work/cheip-os/docs/PORTING.md` defines, with `kernel/patches/7.3.3-series/`
  as **symlinks** to it so both the build notes and the Cheip layout resolve to
  one file.  The folder **passes Cheip's own `tools/device_check.py`**.  Every
  file is assigned and the assignments are **disjoint**:

  | patch | files | + | − | purpose |
  |---|---|---|---|---|
  | `0001-board-dts` | 6 | 1518 | 7 | board description (the real upstream vehicle) |
  | `0002-new-drivers` | 19 | 3567 | 0 | munin, wm8994, isl9519, cm3217, fan5702, pbmon |
  | `0003-generic-fixes` | 9 | 118 | 14 | u_ether, omap2430, twl6030-usb, omap-usb2, wl12xx, mcbsp, composite.h guards (session 96) |
  | `0004-display` | 4 | 1202 | 58 | dsi, pll, dss, tc358764 |
  | `0005-board-hacks` | 8 | 111 | 3 | DRAM barrier, clk32kg, watchdog, runtime-PM, hsmmc, pvrsgx |
  | `0006-vendor-prefixes` | 1 | 4 | 0 | registers `blackberry,` and `rim,` for dtbs_check |
  | `0007-decompressor-xz-lookahead` | 1 | 15 | 2 | extracted from `0900`: a real XZ over-read |
  | `0008-ti-sysc-no-idle-on-init` | 1 | 12 | 0 | extracted from `0900`: a real L4 stall workaround |
  | `0009-wdt2-pet-timer` | 1 | 135 | 0 | extracted from `0900`, rewritten session 96: polled WDT2 disable at gic init + WTGR reload (trap 493) |
  | `0010-debug-ll-backend` | 6 | 209 | 1 | extracted from `0900` session 96: DEBUG_LL ring backend + vmalloc export + McBSP fields — without it the series neither boots (config trap) nor builds the McBSP module |
  | `0900-debug` | 16 | 525 | 5 | pb_event checkpoints — **never ship**; its functional parts now live in 0007–0010 |

  Measured totals (`git apply --numstat` against the pristine tarball — trap 491):
  **72 files,
  +7416/−90** — the original was 67 files, +7546/−84.  The production series
  alone (0001–0010) is **56 files, +6891/−85** (session 96 totals).

  **The DT bindings existed nowhere and now do.**  The original patch contained
  **zero** bindings — no `Documentation/devicetree/bindings` hunk, no `.yaml` —
  and upstream does not take a driver without one.  Four are in
  `devices/blackberry-playbook/kernel/bindings/` at the paths they would be
  submitted to (`input/touchscreen`, `iio/light`, `leds`, `power/supply`), and
  they were validated with the kernel's own tooling: `dt-doc-validate` for the
  schema, `dt-validate` against the real board DTB in a full bindings tree.
  **All four validate clean and the four board nodes report no errors.**  That
  found two things: the touchscreen calibration is **four** u32 cells (the first
  draft said three), and neither `rim,` nor `blackberry,` was a registered vendor
  prefix — hence `0006`.

  **Both requirements are met** (session 96): all eleven patches apply **in order** to a genuinely pristine
  7.3.3 tree with **0 rejects**, and `0900` also applies alone.  **Use
  `local/pristine/linux-7.3.3.tar.xz`, not the `local/pristine/linux-7.3.3/`
  directory** — that directory is a *patched* tree, so checks against it are
  meaningless (trap 491); session 95 made that mistake and it hid a real
  `0900`-on-top-of-`0009` collision (trap 492, fixed in `601bcda`).  That
  took real work — `0005` originally carried 30 lines of `pb_event()` tracing
  that only `0900` defines, so the production series **did not build** without
  the debug patch.  Those lines were tracing, not behaviour, and were removed
  (verified: every board hack's functional marker is still present).
  **Later in session 95, `0005` became functional only:** — its remaining
  `PBX`/`PBIRQ`/`PBREQ`/`PBSIO`/`PBM`/`PBINI` tracing, the `pb_trace` parameter
  and `pb_mmc_state()` are gone too, taking `omap_hsmmc.c` from +141/−5 to
  +26/−3.  **The strip also fixed a real bug:** `device_link_add()` had been an argument
  *inside* a multi-line `pr_debug()`, so its side effect only happened with
  debug output enabled; it is now a statement.

  **CORRECTED (session 96): it boots without `0900`.**  The remaining pieces
  were `0010` (backend/vmalloc/McBSP) and the `0009` rewrite (WSPR enable
  *resumes*; WTGR reloads — the old "pet" was a poll-less disable, trap 493).
  0001–0010 boots to userspace verified on the unit. What this item previously
  implied, corrected:

  * **The config is part of the problem.**  `kernel/winchester-7.3.3.config`
    requires `CONFIG_DEBUG_PLAYBOOK_BC=y`, a symbol **defined only in `0900`**;
    without `0900` kconfig drops it silently and `DEBUG_LL_INCLUDE` resolves to
    `debug/8250.S`.
  * **The UART1 theory was wrong.**  A `DEBUG_LL=n`/`EARLY_PRINTK=n` build
    compiles fine and *still* fails, and with a different signature (no panel at
    all).  `DEBUG_LL=n` does not hit a missing
    `mach/debug-macro.S` either — `obj-$(CONFIG_DEBUG_LL) += debug.o` means the
    object is simply not built, and the include is guarded.  An earlier note
    here said that build "fails to compile"; it does not.  [trap 490]
  **Still open before submission, and it is more than "a boot":**
  (1) **the board DT fails `dtbs_check`** — ~273 lines from *pre-existing* issues
  (`simple-pm-bus` nodenames, `clock-output-names` without `#clock-cells`,
  several `ti,abb-v2` properties, the upstream `toshiba,tc358764` binding wanting
  three supplies the board does not model, `panel-lvds` with no panel
  compatible).  **None are from the new bindings**; fixing the DT is the next
  real upstreaming task and is larger than the split was.
  (2) **a boot of the built image** — the build proves it compiles, not that it
  boots, and that is a flash cycle.
  (3) the **wl12xx cold-boot association delay** (`7a-wifi`) if it turns out to
  be driver-side rather than NM's.
  **Closes when:** the production series is only (a)+(b)+(c)+display, **every
  binding validates and `dtbs_check` is clean on this board**, **it boots**, the
  debug patch can be dropped with no capability lost, and the operator has
  approved a from-scratch bare-7.3.3 + fresh-postmarketOS cycle (`SAFETY.md`,
  trap 353, hd3 `5d3eac8f…` as the way back).


* **(7a-cpu) attach the CPU supply, or confirm 1.35 V for all OPPs and settle the
  `twl6030_uv_to_vsel` clamp** (report 266 §2/§3).
* **(7a-affinity) a kernel-side PID-1 affinity fix** to replace the inittab line
  (report 266).
* **(7a-usb) the intermittent USB teardown** (trap 337) — capture before the drop.
* **(7a-gem) the GEM growth is unexplained** — after 5 h the tree reached 84
  objects / 166 MiB total / 25.6 MiB pinned on a fresh-boot baseline of 8 objects
  / 14.7 MiB, with six unpinned 9,707,520 B objects (`1024×2370×4`).  Source
  unknown.  *Settle with:* walk the objects with the clients stopped and compare
  against a fresh boot.  (Carried from the session-72 handoff, where it had no
  other home.)
* **(7a-dpms) the power-button DPMS binding** — the initrc binds the power
  button's *release* to a DPMS toggle, and a DPMS off can wedge the DSI (the
  first post-flash boot's black panel; trap-353 class).  Decide whether to
  neutralise it in the next image.  (Also carried from the session-72 handoff.)
* **(7a-pkg) package the libdbm pitch fix as a `pvr-dbmfix` APK** — it is
  currently loose files in `/usr/local`; the source patch is deployed as
  `/usr/lib/libdbm.so.1.17.4948957` (`fb3b3350…`), so this is now packaging only.
* **(7a-mem) memory throughput: the reference A/B is measured; the Linux
   memory-path difference is the open step** (report 263 §4b, report 301,
   session 103).  Linux (independent calibrated probe `tools/bench/membw.c`,
   CPU 1008 MHz): sequential DRAM reads **0.16 GB/s** for every load form,
   **~0.5 GB/s with software prefetch**, **writes ~2 GB/s**, dependent-load
   latency **~280 ns** at 64 MiB (L1 ~4 ns, L2 ~23–35 ns), `memcpy` 0.30 GB/s;
   1/2/4 pinned threads 0.16/0.16/0.16 GB/s.  eMMC 8-bit High-Speed: **~30
   MB/s**, **~870 random 4K IOPS**.  **Session 103 measured the 1917 reference
   with the same source:** it reads **0.32–0.44 GB/s** with **~47 ns**
   dependent-load latency (4M/64M) and scales 0.40/0.46/0.47 GB/s; eMMC
   sequential 22.8–26.3 MB/s and 812–821 4K IOPS.  The **EMIF/DDR registers are
   identical** on both (report 263 §4b's exact values; trap 531), so the
   difference is Linux's memory-path configuration.  Candidates: the PL310
   TAG/DATA latency (the DTS sets `<3 3 3>`; the reference reads `0x000`/
   `0x111`) and large pages / TLB (QNX uses variable page sizes; the Linux
   ladder steps at the L2/512-entry-TLB boundary).  **Closes when** a
   one-variable boot image (latency values first, then a large-page experiment)
   lifts the Linux probe toward the reference's numbers, measured with the same
   `membw.c`.  `/dev/mem` cannot read MMIO on r10 and the A9 PMU reads 0
   (traps 525/526).

**Closes when:** the unit boots a real rootfs from hd3 unattended, and a trivial
EGL/GLES 2.0 program runs on SGX540 — **both met since session 55/56** on the
closed stack, `GL_RENDERER = PowerVR SGX 540`.  What is genuinely open under this
item is the browser and the desktop's durability, not the GPU's existence.

## 8. A BB10 image on the PlayBook — **PARKED (operator, session 25)**

The full analysis and the built set are in
[`docs/parked/BB10-PORT.md`](../parked/BB10-PORT.md) and
[`docs/parked/BB10-IMAGE-GUIDE.md`](../parked/BB10-IMAGE-GUIDE.md); the
session-by-session record is in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md).  Reopen only
with the operator.

## 9. The device's own sensors and peripherals — **active**

**Goal.**  Bring up the board's sensors and peripherals under Linux before any
`hd3` repurpose.  Report 176 is the inventory and the bus map.

**Done.**  I²C4 motion sensors (BMA150/HMC5883L/MPU3050), TMP103, BQ27541,
FAN5702 and CM3217; the Munin touch is calibrated and has its GPIO2_3 edge IRQ
(report 198); the ISL9519 charger and the 58.6 s WDT2 policy are in the
known-good image; **the WM8994 audio plays stereo at 48 kHz on headphones and
both speakers** (sessions 46/47, reports 214/215 — the codec is on McBSP3, the
card is two ASoC links, the ABE detour is closed, and the speakers are the
codec's line outputs with `spk` active-low and GPIO1_15 as the `audio_boost`
enable; history in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md)).  Session 48
finished the audio: the `pcm:`/`live N:` diagnostics are out of the machine
driver and `omap-mcbsp`, the modules were rebuilt, region 1 was flashed on its
own (the region-0 CRC is unchanged — trap 190), and both outputs were
re-verified at DAC1 volume 40 (speakers: `jack out`, `spk` low, `boost` high;
headphones: `jack in`, `spk` high; both PCMs `RUNNING` and the full byte count
written).  The re-export is **55 files / 8 500 lines** and repairs a patch
defect as well — `sound/soc/ti/omap-mcbsp-priv.h` had been missing from every
export since session 41 (trap 211).

**Bench access — done (session 48).**  The ACM console is a debug channel at
best: 134 KB/s and it drops bytes under load (trap 51).  The gadget now carries
an **RNDIS** function beside ACM, the unit serves **dropbear** on `usb0`
(`169.254.0.1:22`, key-only), and `tools/pbssh.sh` reaches it at a measured
**2.3 MB/s** — commands *and* interactive sessions, with the console staying
bound as the recovery path.  RNDIS rather than CDC-ECM (Windows in-box support,
and it is what the reference presents); dropbear rather than OpenSSH (fit on this
BusyBox root).  An agent's shell has no tty, so it cannot exercise an
interactive session itself — test those under `script -qec` or from a real
terminal (trap 216).

**Open.**

* **The eMMC WRITE-busy stall (the "cache flush" item, closed as a flush).**
  Session 59 measured `CACHE_SIZE = 0` and `CACHE_CTRL = 0` (CMD8 read + kernel
  debugfs), so the MMC core never issues `FLUSH_CACHE` — no change is needed.
  The session-58 error is a plain WRITE (`flags 0x900000` =
  `REQ_BACKGROUND|REQ_ALLOC_CACHE`, op `0x1`, no `PREFLUSH`/`FUA`), not a flush;
  a traced `sync` showed no CMD6 and did not stall.  The intermittent
  busy-after-WRITE cause is open; `barrier=0` + write-through keep the root
  usable.  [report 250 §1, trap 300 corrected]
* **The WM8994 audio has nothing required left**, only two optional items: the
  **MCLK1 probe** (trap 165 — the working design does not need it) and
  identifying the GPIO1_15 `audio_boost` net if a schematic appears.

* **The minimal 1917 oracle is built and has been used** (session 43/44, reports
  207/208/209).  A debloated 2.1.0.1917 IFS+RCFS — services reduced to
  `filesystem pps random pty net powerman phyctrl usbmgr rimusb`, GUI/app/font/
  browser/DRM subtrees pruned (live `/base` 90.4 MiB) — boots in ~30 s with
  `qconn` on `169.254.0.1:9090` and root `sshd`; built by
  `tools/build_minimal_qnx.py`.  **It settled the MCLK1 model:** AUXCLK1 IS the
  codec's MCLK1 (gate off + codec reset + FLL power-up → no lock; restore →
  lock), and on Linux MCLK1 is measurably **absent** with identical
  AUXCLK1/pad/stream-time FLL file (codec freeze detector, validated on the
  reference).  **The power-domain/CM comparison is done and negative** (report
  209): every power *state* matches, the only difference is the
  `LASTPOWERSTATEENTERED` debug latch, and forcing Linux's CM policies on the
  working oracle leaves MCLK1 present (report 209).  **ABE path fixed:**
  `CM_ABE_PLL_REF_CLKSEL` is SYS_CLK with DPLL_ABE locked at 98.304 MHz.  **The
  reference's codec-GPIO init is implemented** (report 211): a boot-on
  `audio-ldo` on GPIO4_31 pulsed 100 ms at probe, spk high, hp input.  It does
  **not** restore MCLK1 (`FLL1 NOT locked`) but it fixes the WM8994 probe (-121
  without it).  **Session 47** used the oracle again for the speaker:
  `Headphone Select` = false routes it to the line outputs and the speaker
  sounds, which is how the missing board lines were found (report 215).
* **WL1283 WLAN — WORKING: it associates, leases and passes traffic (session
  52, report 236).**  The association blocker was the **missing `ccm`/`ctr`
  crypto modules**: `ieee80211_key_alloc()` allocates a `ccm(aes)` AEAD for
  every CCMP key, so without them the PTK install returned `-ENOENT` — which
  wpa_supplicant reports as `WRONG_KEY`, even though the 4-way handshake was
  completing all along (message 3 decrypts).  They ship in region 1 and `rcS`
  loads them before the stack.  Measured: `wpa_state=COMPLETED`, WPA2-PSK/CCMP,
  5785 MHz, −41 dBm, MCS7/65 Mbit/s, DHCP **192.168.0.212**, traffic to the
  gateway and to 1.1.1.1.  A 5 GHz AP needs `iw reg set <CC>` (the world domain
  marks 5735–5835 MHz `PASSIVE-SCAN`), and `disable_scan_offload=1` plus a
  `wpa_cli scan` nudge makes the bring-up reliable.  The **per-unit NVS** is
  shipped.  Session 51 had already fixed stability (CAM, report 232) and the
  scan (the 4-sr firmware, report 235).  **Wi-Fi is at its hardware ceiling**
  (1×1 HT20, 72 Mbit/s; TX 2.9 / RX 4.4 MB/s) — advertising HT40 makes it
  collapse to MCS0, so it stays off (trap 247).  **Open, none blocking use:**
  *why* 5-sr panics on scan (235 §3), *why* the ELP wake is not honoured
  (232 §6), and the occasional first-auth timeout.
* **WL1283 BT — the CORE WORKS; the kernel's controller open is the next step
  (session 53, report 238).**  Over a plain H4 tty the core answers
  `HCI_Reset`, reports `hci ver 6` / `lmp ver 6` / `mfr 0x002b` (TI, BT 4.0) and
  **runs a full BR/EDR inquiry that finds a peer**
  (`f0:a3:b2:bb:d1:00`, class `0x011c00`), reproducibly.  The reference's
  `WL1283.bts` replays **315/315** and moves the LMP subversion
  `0x2b0f` → `0x2b33`.  Loaded **before** the H4 attach it makes `hci0`
  **register with mgmt for the first time** (0 → 1 controller, with the
  no-pack case as the negative control), by fixing the
  `LE_Read_Supported_States` (`0x201c`) reply length.
  **Open:** opening the controller.  A stray `0x30` byte arrives ~200 ms after
  the last init reply (found with an instrumented `h4_recv()`, 6 of 6 runs) and
  the kernel's H4 receiver correctly rejects it as not-an-H4-type (`-EILSEQ`,
  `Frame reassembly failed (-84)`), so `SET_POWERED` returns `0x05`
  (`-ETIMEDOUT`).  It never appears from userspace, so **which side emits it** is
  the next experiment (trap 250).  Then ship
  `l2cap`/`sco`/`rfcomm`/`hidp` (modules; none in region 1 yet) and a stack.
  **LE is refused by the controller**, but the chip reports BT 4.0 and the
  LE-supported feature bit, so an enable sequence may exist even though the
  reference stack never had one.
  Tools in `rootfs/bt/`.  **Closes when:** `hci0` powers up and a scan through
  the stack finds a device; the operator's fuller goal (LE, HID) is recorded in
  report 238 §7 and is a separate question.
  **FM:** mainline carried `drivers/media/radio/wl128x` from 2.6.39 to 6.13 and
  removed it; bringing it back is a forward port.  **GPS:** no mainline driver;
  a 2024 LKML patch is the candidate, the reference's own path the fallback.
* **Touch — closed (session 58).**  The release, the fast-tap merge and the
  position ghost are fixed (kernels `#70`/`#73`/`#74`); typing is correct.  The
  remaining backspace/enter repeat is squeekboard's action-key repeat (trap
  299), not the touch driver.  The history is in
  [`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md),
  `## Touch — closed session 58`.  The one remaining nicety is driving
  power/reset (GPIO1_14 / GPIO4_8) for cold boots — a warm reset keeps the
  controller up (session 42).

## Out of scope for now

IVA-HD, camera and the secure-world (TrustZone) path are still disabled or
untouched in the board DTS.  They are not blocked on the panel.  Audio, touch,
the sensors, WiFi/BT/GPS and **SGX/GPU** are **no longer out of scope**: the
peripherals are item 9 (report 176), and the GPU is item 7a (operator, session
53, with the hd3 rootfs).

## Working rules that apply to every item

* One variable per boot; never mix a timing experiment with a structural change.
* `fb <rrggbb>` before judging the panel; `kmsg` before theorising.
* Read `BOOTCTR_FCTRY` as a health check; the booted OS tops it up (Linux
  `/init`, TabletOS `startup.sh`).  Leave the unit on the image the operator
  wants; no restore is required.
* **Everything that writes** — RPMB, NVRAM, the eMMC, the media region, the panel
  chain — is governed by `SAFETY.md`.  Short version: writable eMMC for **our
  own** data is allowed (session 18); NVRAM and the MCT are never written; RPMB
  is the **operator's** `0x32` top-up only (an agent never writes it); never
  `SYS_RST`, never `VAUX1`.
* **Look up every external fact; do not trust recalled knowledge.**  The
  assistant's built-in knowledge is frozen at its training date and this project
  spans months of upstream movement: kernel versions, pmaports package contents,
  `arch=` lists and driver internals all drift.  On 2026-11-07 a session
  asserted that `7.3.3` "doesn't match the 6.x series" and was wrong —
  `kernel.org/releases.json` showed 7.3.3 as the current *stable*, with mainline
  at 7.4-rc1.  **Fetch the authoritative source** (`kernel.org/releases.json`,
  the actual pmaports `APKBUILD`, the tree you are about to build) and cite it,
  rather than reasoning from memory.  The same rule applies to register maps:
  prefer a live read or the local TRM over recollection.
