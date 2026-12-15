# Current state

## Current state — 2026-12-14 (session 99 close: Skia freeze root-caused to SGX540 whole-texture DDK cost; FemtoVG live; see session-99 update below the table)

**The clean stack works. Wi-Fi associates.** r5 on region 0 + the cheip5
rootfs on hd3: NetworkManager needs **1–5 minutes and several activation
attempts** (`nmcli`/the UI "Connecting…"). The first auth exchanges time
out and the firmware watchdog (`pc 0xc0011d80`) restarts the firmware; a
later attempt lands (`authenticated` → `associated` → `wlcore: Association
completed.`). Measured: DHCP `192.168.0.232/24`, pings to `192.168.0.1`
and `192.168.0.9` 10–17 ms. The session-96 "Wi-Fi broken in the clean
stack" was a **5-second measurement window**, not a build defect: the same
multi-minute behaviour reproduces on the catacomb hand stack, and the
compiler/module/config/NVS/regulatory/PS/governor hypotheses are excluded
(`docs/sessions/session-97.md`).

**Robustness fixes deployed**: `cheip-device-blackberry-playbook` **r3**
(its post-install/post-upgrade remove the Lumia `cheip-firmware` service
from the default runlevel; `99-playbook-wifi.conf` overrides the Lumia
`wifi.powersave=2` with `0`), and a **patched `cheip-shell`** whose
`wifi_connect` retries `nmcli connection up` for up to 300 s with
`autoconnect-retries=0` (binary md5 `fe2e9dca…`, A9 flags; source +
`0001-wifi-retry.patch` in pmaports, 0.6.34-r2 staged). The rootfs was on
`cheip-shell` **0.6.40** (source not established — install-time repo vs
OTA; no retry, not our A9 0.6.34 build), so the Cheip OTA host
(`cheipstudio-cmyk.github.io`) is pinned to `127.0.0.1` in `/etc/hosts`.
Open: full-band scans are erratic (0–29 BSS, the AP vanishes for minutes);
directed scans are reliable.

**Bench at the session-97 close — measured from media this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #6-winchester SMP`** (pmbootstrap r5), clean `ui=cheip` stack; Cheip shell patched 0.6.34 (`fe2e9dca…`) on **FemtoVG GPU** (`linuxkms-femtovg`) — laggy, dev target (session 99: Skia freeze root-caused, fix patch host-side; no-flush = black panel) |
| region 0 | crc **`0x8A551A42`** (LoadEnd `0x80B16654`, trailer magic `0xD7C82D1F`, read at raw `0x8100000`); image `local/work/build96/imgpmb5/kernel.img` |
| region 1 | sha256 **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** (64 MiB @ raw `0x29000000`, measured; unchanged) |
| hd3 | `cheip5` rootfs, sha256 **`ce71f4fe4b917d4c…`** at loader block `0x4915`; ext4 magic `53ef` at raw `0x49000438`; way back `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) |
| `BOOTCTR_FCTRY` | **`0x25`** (`pbrpmb: topup: 0x25 >= threshold 0x1e, no write`, session-99 boot) |
| `wlan0` | **connected** to `TeleCentro-AW` (`58:90:43:66:e8:77`, ch11/2462, -34 dBm), `192.168.0.232/24`; AP visibility intermittent |
| net | **SSH `172.16.42.1`** — a dropbear that `cheip-remote` launches (no runlevel service); the host adds `172.16.42.2/24` to `enp8s0f3u1i2`; ACM shell on ttyGS1; no QNX door (Linux) |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Full, 100 %, ~4.15 V (4.150 V at session-99 close) |
| device files | `/usr/bin/cheip-shell` = FemtoVG `fe2e9dca…` (restored; backup `/root/cheip-shell.femtovg-s99.bak`); `/usr/libexec/cheip/cheip-helper` = 0.6.42-rebased (backup `/root/cheip-helper.pre042.bak`); shell.env = FemtoVG (restored; backups `/root/shell.env.femtovg-s99.bak`, `/root/shell.env.femtovg-s98.bak`, `/root/shell.env.software-s98.bak`); `/root/gpu-backup-s98/` gallium libs; `/etc/hosts` OTA pin; `AW` NM profile (operator PSK); cheip-device r3; SSH keys in `/root/.ssh/authorized_keys`; test binaries in `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |

**No restore is needed.** To return to the catacomb hand stack, flash
`local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` at
`0x4915` and a matching region-0 kernel (e.g. `local/work/build96/img99`);
or simply leave the clean stack (recommended).

**Next step:** deploy/verify the SmallPathAtlas shrink + glyph-atlas budget
(HANDOFF §3); then `CONFIG_USER_NS=y` kernel, 0.6.42 apk, QNX capture
session. Wi-Fi/`7a-wifi` secondary.

> **Session 99 update (2026-12-14):** the Skia transition freeze was
> root-caused on the unit: the SGX540 DDK charges a **whole-texture-size**
> cost on every `glTexSubImage2D` to an already-drawn texture and on the
> next draw afterwards (512² ~125 ms, 2048² ~1.2 s). Skia's glyph atlas
> (default 2048²) and its **SmallPathAtlas** (hard-coded 2048²) are the
> two culprits. `CHEIP_SKIA_GLYPH_KB=256` (512² glyph page) cut glyph
> uploads from ~850 ms to ~50 ms measured on unit; the SmallPathAtlas
> patch (`CHEIP_SKIA_SMALL_PATH_KB` / `CHEIP_SKIA_NO_SMALL_PATHS`) is
> built into `cheip-shell-exp8` (host `local/work/build99/`, md5
> `abf2b508…`) and still to be deployed/verified on the unit. Also found:
> the shell's rendering notifier makes Slint partial rendering `None`
> (session-98 `use_partial_rendering` was inert); env
> `SLINT_SKIA_FORCE_PARTIAL` keeps it on. Cheip branch
> `playbook-0.6.42` commit `b246eca`. FemtoVG restored live; no flash.
> `BOOTCTR_FCTRY 0x25`; battery 100 %, 4.150 V.

> **Session 98 update (2026-12-12):** the clean stack's GPU was bare
> drivers (gallium mesa, llvmpipe) — the closed pvrports userspace
> (fresh r2 build + mesa-pvr+0002) is installed, `sgx-ddk-um` runs at
> boot, `GL_RENDERER: PowerVR SGX 540` verified cold. FemtoVG is the
> live renderer (laggy, operator dev target). Skia was profiled:
> components cheap (7–27 ms), per-frame `ctx.flush()` 126–2900 ms =
> the freezes; skipping flush = black panel (unsubmitted work).
> Paced-flush fix owed (DECISIONS §152, traps 503–505 + session note).
> Wi-Fi: manual 1–2 s both arms; autoconnect ~100 s+ is NM backoff.
> Browser broken: `CONFIG_USER_NS` unset → bwrap fails (kernel fix owed).
> Cheip rebased to 0.6.42 locally (unpushed). `BOOTCTR_FCTRY 0x26`.

## SUPERSEDED — the session-94 close, kept as the record

> **Everything below this line is the session-94 snapshot and is NO LONGER the
> current state.**  It is kept because the device-side change list and the
> renderer reasoning are still useful history.  Where it disagrees with the
> session-95 table above, **the session-95 table wins** — in particular the
> `net` row below (which says `wlan0` is DOWN and the stack is purged) was
> **fixed in session 95** (see the `net` row above and trap 483), and the
> renderer numbers below are the `glFinish`-timed set that trap 486/485a
> supersedes.

**Renderer: SOFTWARE — and that is a measurement, not a fallback.**  On the
SGX540 the GL path (FemtoVG) renders this UI at **3 fps** using ~12 % of one core,
i.e. it is *waiting* on the driver; the software renderer of the same scene does
**30 fps** at ~83 %.  Cause, measured (`tools/bench/gpu/pvr-gles-bench.c`):
per-draw-call cost in the closed DDK is ~0.16 ms — 400 draws over a VBO take
63 ms where the same geometry in **one** draw takes 0.1 ms — and fill rate is
fine (12.3 Mpix of blended overdraw in 5 ms).  FemtoVG emits one draw per path
(and two for every antialiased path), so a few hundred elements cost ~0.3 s per
frame.  The GPU path stays available (`SLINT_BACKEND=linuxkms-femtovg`) and a
**batching** GL renderer (Skia, `--features device-skia`) is the way back to the
GPU.  See ROADMAP **7a-cheip-renderer**.

**Bench at the session-94 close — read on the unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `PRETTY_NAME="Nura edge"` — **not** TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — **verified at the wrap-up** from the image FILE: `boot/chainloader/kernel.img` (10 450 520 B = `0x9F7658`), sha256 **`70474c01…`**, its own trailer CRC recomputes to `0x02C1DDC2`.  **Not re-read from media** (no flash, no media write this session) |
| region 1 | **`20a5edd3…`** — **not re-read in session 94** (no flash, no media write) |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G.  **Freshly verified at the wrap-up**: the raw ext4 superblock magic `53 ef` is at `0x49000000 + 1024` (`/dev/mmcblk1` bs=4096 skip=299008, `od -j 1024`), and the mounted root is `/dev/loop0` ext4 rw, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213` (`blkid`).  The hd3 **image** sha256 was not re-read (no media write) |
| `BOOTCTR_FCTRY` | **`0x27`** logged at the session-94 start (`pbrpmb: topup: 0x27 >= threshold 0x1e, no write`); several `reboot -f` were spent through the session.  **NOT readable at the wrap-up** — dmesg had wrapped (uptime 2:39) — so **read it fresh next boot** (`dmesg | grep pbrpmb`) rather than inheriting a value; if the ring has wrapped it is UNREAD.  Health check, not a budget; the Linux `/init` tops it up below `0x1e` |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card0`/`renderD128` = **omapdrm** (scanout, LVDS-1 1024x600), `card1`/`renderD129` = the closed pvr driver (**no connector**); **0 `PVR_K:(Error)`** |
| module | **vendor-stock `56eac1ba…` at the close** — the GEM build (`1b561565…`) was swapped out to test whether our kernel patch caused the glyph damage (it did not) and Cheip does not need it; **restore `…ko.keep-s94-gem` before any Kumo work** |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa7…`** (the zero-handle guard).  **Stock** kept as `…stock-s92` = **`ce00fb37…`** |
| Mesa | `libgbm.so.1.0.0` **`3b95d1b8…`** (the session-90 patched pair) |
| libdbm | **`fb3b3350…`** (the patched build); A/B with vendor stock **`9a496937…`** was **neutral** on the GL glitch, and the patched build is restored |
| **session** | **Cheip OS** via tinydm: `/var/lib/tinydm/default-session.desktop` → `/usr/share/wayland-sessions/cheip.desktop` → `/usr/local/bin/cheip-playbook-session` → `/usr/bin/cheip-shell` (the cross-built binary), holding `card0` as master |
| renderer | **software** (`linuxkms-software`), `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1`; **30 fps** on a redraw, ~1 % of one core idle.  The GL path (`linuxkms-femtovg`) does **3 fps** here — see the renderer note above |
| removed | `catacomb`, `epitaph`, `tabula`, `postmarketos-ui-catacomb(-openrc)`.  APKs kept in `/root/retired-s94/` and in `local/work/nura/work/packages/edge/armv7/`.  **This removal purged 215 packages in total** — see the `net` row and trap 483 |
| net | `usb0` `169.254.0.1/16` **UP**, dropbear up.  **`wlan0` DOWN**, and it cannot be brought up: **`NetworkManager`, `wpa_supplicant`, `dbus`, `polkit`, `elogind`, `pipewire`, `pulseaudio` and `alsa-utils` were purged with the catacomb removal** (trap 483).  `nmcli`/`nm` do not exist and there is no `/run/dbus/system_bus_socket`, so Cheip's Wi-Fi page scans forever and finds nothing.  Audio, Bluetooth and the boot splash are gone the same way.  **The purge is the unit's biggest regression and is DEFERRED by operator decision** — recovery recipe in trap 483; every purged package's exact version is in the host cache `local/work/nura/work/cache_apk_armv7/`, and the unit has no DNS to fetch anything |
| panel | `card0-LVDS-1` `connected`, `1024x600`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.135 V** at the wrap-up read (mid-session it was `Charging`, 74 %, 3.725 V) |

**No restore is required.**  The unit is on the image the project wants; the
factory counter is above threshold and self-replenishes.

**Device-side changes in session 94 (no flash, no module change, no
RPMB/NVRAM/MCT write):** `/usr/bin/cheip-shell`; `/usr/local/bin/cheip-playbook-session`;
`/usr/share/wayland-sessions/cheip.desktop` and the tinydm default-session link;
`/etc/udev/rules.d/99-playbook-tty.rules` (tty 0660, group `tty`; `playbook`
added to `tty`); `/etc/init.d/cheip-runtime-dir` (creates `/run/user/10000`);
`/etc/conf.d/tinydm` `AUTOLOGIN_UID=10000`; `~playbook/.local/share/cheip/data.json`
`screen_timeout=5` (never blank — this unit has **no power key**, trap 480);
`MESA_LOADER_DRIVER_OVERRIDE=pvr` kept in `env-wayland.d/60-pvr.sh` (it is what
puts Mesa on the DDK).
**Deployed binaries:** `/usr/bin/cheip-shell` md5 **`8124437987d68a1df61035b844fe374f`**
(the stencil-request rebuild), `/usr/local/bin/cheip-playbook-session` md5
**`744eb559a6888a7d4b03e90fcfb87d2d`** (software renderer, scale 1.0).
**The kernel module IS a device-side change this session:** the vendor-stock
`pvrsrvkm_omap4_sgx540_120.ko` (`56eac1ba…`) replaced the GEM build for the glyph
test — see the module row.

**Superseded — session-93 close, the Kumo/SGX line (PARKED; kept below as the record).**

**`local/work/nura/work/chroot_rootfs_blackberry-playbook/` matches the unit's
Alpine release** (`/etc/alpine-release` is `3.25.0_alpha20260805` in **both**), so
it is a usable stand-in for the unit's userland when a fact is version-shaped.
It is a *build* tree, though — still compare the files that matter
(`/lib/ld-musl-armhf.so.1` md5 `4ae6780857d487dcd9e3e80a60ff09e3` on the unit,
`libdrm 2.134.0`, `libinput 10.13.0`, `libxkbcommon 0.13.2`) before relying on an
ABI match, which is what the session-94 Cheip sysroot check did and passed.

**No restore is required.**  The unit is on the image the project wants; the
factory counter is above threshold and self-replenishes.

**The one device-side file this session changed** is
`/usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957` (`ce00fb37…` → `5727eaa7…`), with
the stock copy preserved beside it.  Nothing else is modified: **no flash, no
module change, no RPMB/NVRAM/MCT write.**

**THE pvr RENDER NODE NOW EXPORTS — the buffer wall is gone; the browser is not
yet** (session 90).  `gbm_bo_create(GBM_BO_USE_RENDERING)` on `renderD129`
returns `fd_for_plane0=6, gbm_bo_get_fd=7`, exactly 1.000× at 1024×600
(2 457 600 B) and 1024×515 (2 109 440 B).  The full WebKit sequence —
GBM BO → `gbm_bo_get_fd_for_plane` → `eglCreateImage(EGL_LINUX_DMA_BUF_EXT)` →
`glEGLImageTargetTexture2DOES` → complete FBO → clear — passes 3/3 with the
**installed** libraries (no `LD_LIBRARY_PATH`).  **Kumo has since been run** and
the page is still gray, on a different fault (§ NEXT, below).

How it was done, and what each layer was:

1. **Mesa `gbm_dri`** (`0002-gbm-dumb-buffer-on-render-node.patch`): opens the
   matching **primary** node once, allocates dumb buffers through it (DRM core
   refuses `CREATE_DUMB` to any render client with `EACCES`), skips `map_dumb`
   on that path, and PRIME-exports the handle through the fd that owns it.  A
   `RENDERING`-only request is diverted there; `SCANOUT`/`CURSOR`/
   `RENDERING|SCANOUT` keep the DRI-image path, so the compositor is untouched.
2. **`libdbm`** (`kernel/vendor/dbm-1.17.4948957/dbm.c`): it accepted only the
   `omapdrm` driver name; now also `pvr`.  It also asked for `bpp=8`, which the
   pvr `dumb_create` refuses — now `bpp=32, width=bytes/4`.  And
   `cpu_access_prepare` now uses `get_primary_fd()` like `buffer_get_fd` does.
   Measured: exact 1.000× allocations on both pvr nodes.
3. **The DDK userspace was NOT the lever for the *render node*.**  `PVRDRIGetDeviceTypeFromFd`
   returns **3** for a pvr render node (`strcmp(name,"pvr")==0` ⇒ 3, else 2) and
   the type-3 branch deliberately skips `dbm_device_create`, so its screen has no
   dbm device there.  Forcing it to 2 collapses both arms and **breaks `card1`**
   (measured).  **But this does not make the userspace untouchable** — session 91
   found a genuine defect *in* the userspace (see NEXT), and DECISIONS §141
   permits patching the 1.17 pvrports userspace.  Keep the two findings apart:
   the type-3 gate is vendor design and must not be forced; the source-sync
   handle is a bug and should be fixed.

**`libgbm` and `libEGL_amber` are a matched pair.**  The EGL platform code
compiles `struct gbm_dri_device`/`gbm_dri_bo`, so installing one without the
other segfaults in `eglInitialize`.  Both ship in the same APK; install the
package, not individual files.

**The desktop is unregressed:** `catacomb`/`tabula`/`epitaph` on dev 129, panel
`On`, `bl_power` 0, 0 `PVR_K` errors, and a fresh client still renders
(CPU-verified dumb-buffer readback).

**NEXT: the wedge is NAMED — the compositor is in `EVENT_OBJECT_WAIT` (bridge
id 73) on a GPU fence that is never signalled; the `EAGAIN` was not a bridge
return.**  The history in one line: session 91 found the symptom
(`WPEWebProcess` kicks with `ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] =
0` → `e=149`); session 92 read the source, patched the **unvalidated sync-info
handle** in the DDK userspace (the guard, `5727eaa7…`) and deployed it; session
93 named the remaining fault.

* **The guard is deployed and works.**  No handle error of any kind (no 149,
  150, 151) and the desktop is unregressed (SGX540, 0 `PVR_K:(Error)`).
* **The remaining fault, instrumented (session 93, a boot-time post-return
  logger in catacomb — see the capture).**  The compositor stops inside
  **`EVENT_OBJECT_WAIT` (bridge 73)** and the desktop/page freeze; 0
  `PVR_K:(Error)`, 0 `HWRecoveryResetSGX`, 0 DSI errors, every DRM handle still
  held.  Crucially, **its `SGX_DOKICK` (90) is NEVER refused** — every kick
  returned `eError=0 (OK)` on every instrumented run.  The wait itself returns
  both `eError=0 (OK)` and `eError=9 (PVRSRV_ERROR_TIMEOUT)`; the timeouts are
  the "fence never advanced", measured directly.
* **The wedge has THREE states** (all with the arms in place); tell them apart
  by CPU ticks and `grep 147 /proc/interrupts`, **not** by `wchan` alone (the
  first and third both report `LinuxEventObjectWait`):
  * **healthy, no Kumo** — `catacomb` idle-blocked, IRQ 147 ~13/s;
  * **blocked fence** — `state=S`, 0 % CPU, **IRQ 147 0/s**, waits return
    `TIMEOUT`; the last kick was ~150 s earlier and no new one is issued;
  * **interrupt storm** — `state=R`, ~49 % CPU, **IRQ 147 13 000–26 000/s**,
    waits return `OK` instantly (the MISR signals the global event object on
    every interrupt, so the wait never blocks).  This is the form that matches
    session 92's "spins in ioctl".  Trap-423/424 class, but **sustained** — the
    kernel did not disable IRQ 147 here.
* **The `EAGAIN` is corrected, twice over.**  The bridge ioctl **cannot** return
  a positive `0xb`: `BridgedDispatchKM` forces `err = 0` for a completed
  dispatch and puts the failure in `eError`; every instrumented call returned
  `ret=0`; the only `-EAGAIN` in the KM is `PVRMMap` (`.mmap`); enum 11 is
  `INVALID_SWAPINTERVAL`, not RETRY (24).  Trap 479.  The earlier
  `eError=6 (INVALID_DEVICE)` on a kick was a **mid-flight** OUT read (the
  previous call's result) and is withdrawn.

**So the next question is:** with the kick returning OK and the wait timing out,
the fence is **not being advanced by a kick that succeeded** — so the fault is on
the *consume/target* side, not a rejected submit.  Cheapest: one boot that first
`grep 147 /proc/interrupts` (which form) and then a **pid-gated `PVR_DPF` in
`SGXDoKickBW`** printing `hDevCookie` and the kick's `sCCBKick` target handles,
paired with a `PVR_DPF` in `LinuxEventObjectWait` printing `(handle, timestamp,
timeout)` to show the same object never advancing.  Tools:
`tools/bench/gpu/pvr-bridge-probe.py`, `pvr-bridge-ids.sh`,
`pvrbridgelog.c`, `pvrclear.c`.

**The wedge victim and form vary.**  Before the session-92 patch it was a
*blocked* fence in `LinuxEventObjectWait` (system compositor usually, the web
process's `ThreadedCompositor` once); with it, session 92 saw the *spin* above,
and session 93 saw the *blocked* form again in the tokened wait.  Both have
**0** `HWRecoveryResetSGX` and **0** DSI errors, and `reboot -f` clears both;
closing Kumo is never needed.  Tell them apart by `catacomb`'s `wchan` (a
pathname = blocked; `0` = spinning) and by `/proc/PID/syscall`.

Captures: `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt` (session
93: the blocked form, the named bridge command and the event-object path),
`kumo-srcsync-guard-run-2026-12-07.txt` (the patched runs),
`kumo-null-srcsync-2026-12-06.txt` (the symptom), `kumo-kick-values-2026-12-06.txt`,
`kumo-kick-field-2026-12-06.txt` (values are `%p` hashes; trap 475).  Analysis:
report 298 (session 92) and `docs/contradictions/kumo-handle-type-mismatch.md`.

**And closing Kumo wedges the GPU** (trap 472): the operator swiped the window
away and `HWRecoveryResetSGX` looped with `SGXInitialise failed (24)` =
`DEVICE_REGISTER_FAILED`, with no panic escape compiled in for omap4.  Only
`reboot -f` clears it.  Capture: `docs/captures/kumo-render-node-2026-11-30.txt`.

**Device-side files deployed in session 91 — both reverted.**  Two instrumented
`pvrsrvkm` modules were installed for one boot each (`04d4f4ac…` and
`aa9db39a…`) and the working build restored (`1b561565…`), `depmod -a 7.3.3`
re-run.  The tree's `bridged_sgx_bridge.c` and `handle.c` are byte-identical to
their pristine copies (`79cc8c7e…`, `677c8fe7…`) with 0 instrument strings —
**verified by grepping the tree at wrap-up, because the first revert restored
only the module.**  The working module is kept on the unit as
`…pvrsrvkm_omap4_sgx540_120.ko.work-s91`.  Session 90's
`mesa-pvr-dri-classic` replacement and its stock-`libgbm` backup remain in place.
