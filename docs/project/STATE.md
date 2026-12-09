# Current state

## Current state — 2026-12-08 (session 95 close: stack restored, Wi-Fi fixed, renderer measured, port split — and the split does not yet boot)

**The split kernel series does NOT boot without `0900`, and that is the top open
item.**  `0001–0006` + `0900` **boots and runs** — that is what is on the unit
(`7.3.3 #2 SMP`, region 0 crc `0xD68C2EF8`, panel correct, desktop up, 0
`PVR_K:(Error)`).  `0001–0006` — and `0001–0009` — **without** `0900` resets 1–2 s
after SMP: panel lights, both Tux, then reset.  `panic=0`, so it is the WDT2
window, not a panic.  Three functional pieces were found inside `0900` and
extracted — **`0007`** XZ decompressor over-read, **`0008`** `ti-sysc`
no-idle-on-init, **`0009`** WDT2 pet timer — and it **still fails**, so `0900`
holds at least one more functional dependency.  **Also:** the tracked config
`kernel/winchester-7.3.3.config` requires `CONFIG_DEBUG_PLAYBOOK_BC=y`, a symbol
**defined only in `0900`**; remove it and kconfig silently falls back to 8250
early printk.  Full record: `docs/sessions/session-95-boot-investigation.md`.
**Next step:** read a failed boot's ring log — the breadcrumb ring **is** readable
from the running kernel (trap 489) — to find the remaining piece.

**The unit is whole, online, and healthy.**  Session 94's `apk del` had purged 215
packages; session 95 **restored them offline** from
`local/work/nura/work/cache_apk_armv7/` and then online, and the recipe's
missing piece is now documented (trap 483): **`dbus-daemon-launch-helper`** —
without it every D-Bus *activation* fails with ENOENT and `wlan0` never leaves
`unavailable`, even with `wpa_supplicant` installed and running.  Verified from a
**cold boot with no manual steps**: `nmcli -t -f RUNNING,STATE general` answers,
the system bus exists, `wlan0` reaches `connected`, DNS resolves, and
`apk update` reaches all four mirrors.  Audio (`aplay -l` shows the WM8994),
Bluetooth, polkit, elogind, chrony and plymouth are installed and start.

**Wi-Fi is now FIXED, and the cause was userspace, not the firmware (trap 487).**
The symptom was an intermittent association failure — NM looping
`authenticating -> disconnected` in ~20 ms and ending in
`failed (reason 'ssid-not-found')` even with the AP listed at signal 97–100.
The cause: **NetworkManager defaulted to `wifi.scan-rand-mac-address=yes`** and
the unit had no `NetworkManager.conf`, so it set a **new Wi-Fi MAC for every
scan**; on `wl12xx` a MAC change is a firmware operation, and the firmware then
tripped **its own watchdog** (`ERROR HW watchdog interrupt received!` → the
`pc: 0xc0011d80` recovery → firmware reload), which killed whatever association
was in flight.  **Fixed with one config file**, deployed and tracked as
`rootfs/cheip/99-playbook-wifi.conf` (`wifi.scan-rand-mac-address=no`,
`wifi.cloned-mac-address=permanent`).  **Measured, five-plus cycles per arm:**
default **2/5 connected, 7 panics**; fixed **11/11 connected, 1 panic**, and a
rescan no longer changes the MAC.  A mid-flight `disconnect`/`up` wedge also
**recovers without `reboot -f`** now.  **RESIDUAL, and a different fault:** a
cold boot can still take **~2 minutes** to associate unattended (four
`authenticating -> disconnected` attempts before one succeeds), and the single
remaining firmware panic on such a boot happens **after** an auth timeout, so it
is a consequence, not the cause — see trap 487.  **Still true:** 5 GHz is
unusable — channels 149–153 are `NO_IR` under `country=00` with no
`regulatory.db` — so only the 2.4 GHz `TeleCentro-AW` (channel 11) associates.

**NEXT (96): finish `7a-port-clean` and decide the renderer on a Ganesh
prototype.**  Brief: this file's open items and `ROADMAP` `7a-port-clean` /
`7a-cheip-renderer`.

**STEP 0 ANSWERED — the GPU cost is per draw/state, so batching is the cure, and
the desktop stays on software until a Ganesh prototype is measured (DECISIONS
§148).**  Session 94's numbers had to be redone: **`glFinish` is not a barrier for
FBO work on this DDK** (12.3 Mpix "finished" in 0.0 ms — trap 486), so every
batched figure was a lower bound in the direction that would have blessed Skia
unexamined.  With a `glReadPixels` barrier, median of 5 runs, same 400 quads and
same VBO:

| arm | per frame | per element |
|---|---|---|
| femtovg's real `concave_fill` sequence | **427 ms** | **0.133 ms/path** |
| batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
| fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

`0.133 ms/path × ~2 500 paths ≈ 3 fps` reproduces session 94 from first
principles.  But ~5 ms/frame is a floor for *400 same-paint rects*; a real UI has
many paint classes and text, and Skia still pays C++ prep on a 2-core 1 GHz A9.
**So the next step is a prototype measurement, not a build.**

**STEP 1 DONE — the kernel patch is split by purpose into
`devices/blackberry-playbook/`** (67 files, all assigned, **disjoint**), in the
shape `local/work/cheip-os/docs/PORTING.md` defines: `0001-board-dts`
(+1518/−7), `0002-new-drivers` (+3567/−0), `0003-generic-fixes` (+101/−9),
`0004-display` (+1202/−58), `0005-board-hacks` (+226/−5) and
`0900-debug-instrumentation` (+904/−8, **never ship**).  **The production series
(0001–0005) applies to pristine 7.3.3 with no `0900`** and contains no
`pb_event` reference, and `0900` still layers on top — that required removing 30
lines of `pb_event()` tracing from `0005`, which only `0900` defines and which
had made the production series unbuildable without it.  **Still open:** move
`0005`'s ordinary `pr_debug()` tracing into `0900`; fix the wl12xx recovery loop.

**Bench at the session-95 close — read on the unit after a cold boot.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `Nura edge`.  **No restore required** |
| region 0 | **`0xD68C2EF8`** — **measured from media at the session-95 close**: `LoadEnd` at image `+0x08` → `0x9F7814` bytes read from raw `0x8100000`; `end-8` magic `0xD7C82D1F`; CRC recomputes to `0xD68C2EF8`; sha256 `ec4dc7a2…`.  This is the `0001–0006` + `0900` build (the split series plus the debug patch) |
| region 1 | **`20a5edd3a791…`** — **measured from media at the session-95 close**: 64 MiB at raw `0x29000000`.  Unchanged (no region-1 write) |
| hd3 | ext4 magic **`53 ef`** at raw `0x49000000 + 1024 + 0x38` (**measured** at the close); root `/dev/loop0` ext4, `LABEL="pmOS_root"`, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213`.  The hd3 **image** sha256 `5d3eac8f…` was not re-read (no media write) |
| `BOOTCTR_FCTRY` | **`0x30`** at the close (`pbrpmb: topup: … = 30000000`, `>= threshold 0x1e, no write`).  The boot experiments took it `0x31 → 0x16`; the image's `/init` then **topped it up** (`writing 0x16 -> 0x32`, `PASS`), which is the self-healing path working.  Health check, not a budget — but a boot loop does spend real units |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = the closed pvr driver; **0 `PVR_K:(Error)`** through the whole session, including the five bench runs |
| module | **vendor-stock `56eac1ba…`** (unchanged this session — no module swap).  Restore `…ko.keep-s94-gem` (`1b561565…`) before any Kumo work |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = `5727eaa7…` (the guard); stock `ce00fb37…`.  Unchanged |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…` (the session-90 patched pair).  Unchanged |
| libdbm | `fb3b3350…` (the patched build).  Unchanged |
| **session** | **Cheip OS** via tinydm — up from a cold boot with no manual steps (`cheip-shell` holding `card0`) |
| renderer | **`linuxkms-software`**, `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1`.  **Unchanged** — step 0 says a Ganesh prototype comes first |
| **kernel** | **`7.3.3 #2 SMP Tue Dec 8 21:08:38` — built from the SPLIT SERIES (0001–0006) + `0900`**, region 0 crc **`0xD68C2EF8`**.  **This is the first kernel built from the split, and it boots and runs** (panel correct, desktop up, 0 PVR errors).  It is *not* a production build: it needs `0900` (see the `config` row) |
| **net** | **RESTORED.**  `usb0` `169.254.0.1/16` UP, dropbear; **`wlan0` connected** at `192.168.0.232/24` on **`TeleCentro-AW`** (2.4 GHz, ch 11) with a default route and working DNS; `apk update` reaches 4 mirrors.  **Restored packages:** dbus (+`-openrc`, +`dbus-daemon-launch-helper`), NetworkManager (+wifi/cli/tui/wwan/openrc), wpa_supplicant (+openrc), iproute2\*, util-linux\* (+findmnt/flock/hexdump/lsblk/dmesg/setpriv/shadow/sfdisk/wipefs/partx/cfdisk/fstrim/logger/lscpu/mcookie), chrony, pulseaudio, pipewire, wireplumber, bluez, alsa-utils, polkit, elogind, plymouth, haveged, iio-sensor-proxy, sleep-inhibitor, routewrangler |
| **Wi-Fi** | **FIXED — trap 487.**  The intermittent association failure was NM's `wifi.scan-rand-mac-address=yes` (no `NetworkManager.conf` existed), which set a new MAC per scan; on wl12xx that restarts the firmware, which trips its own watchdog (`pc: 0xc0011d80`) and reloads.  Fixed by `rootfs/cheip/99-playbook-wifi.conf` → `wifi.scan-rand-mac-address=no` + `cloned-mac-address=permanent`.  Measured 2/5 → **11/11** associations.  5 GHz remains unusable (`NO_IR`, `country=00`) |
| removed | `catacomb`, `epitaph`, `tabula` (session 94; APKs in `/root/retired-s94/`).  **Not reverted** |
| rfkill | `/etc/runlevels/default/rfkill` **deleted** — the kernel has **no `CONFIG_RFKILL`**, so no service can satisfy it and `wpa_supplicant`'s `Cannot open RFKILL control device` is expected and harmless |
| panel | `card0-LVDS-1` connected, `1024x600`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.146 V** at the close |

**Device-side changes in session 95:** package installs (the list in the `net`
row, plus `dbus-daemon-launch-helper` from the host cache); the
`/etc/runlevels/default/rfkill` link removed; the NetworkManager connection
profiles given the correct PSK with the 5 GHz profile set `autoconnect no`; and
**`/etc/NetworkManager/conf.d/99-playbook-wifi.conf` added** (the Wi-Fi fix).
**No flash, no module change, no RPMB/NVRAM/MCT write, no renderer change.**

**Superseded — session-94 close, kept below as the record.**

**Superseded — session-94 close: the desktop UI became Cheip OS; software
renderer; GPU measured slower.**  Session 94 did what session 93 directed: built
`cheip-shell` for `armv7-unknown-linux-musleabihf` on the host, ran it
out-of-session, installed it as the tinydm session, and **removed catacomb**
(with `tabula` and `epitaph`, its only clients).  It draws through Slint's
`i-slint-backend-linuxkms` — **direct DRM/KMS, no compositor** — so the
Wayland/`wl_drm`/PRIME client path that carried every fault since session 88 is
not entered.  **That removal purged 215 packages** — see the `net` row above and
trap 483; session 95 restored them.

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
