# Session 100 (absolute) — Skia ALPHA8 fix verified and Skia live; USER_NS/MS_MOVE, Store, OTA pin and Waydroid kernel bring-up; post-flash boot stalls tracked

> Numbering: absolute 100 = Linux-era 94 (see `NUMBERING.md`).

Date: 2026-12-15
Unit state at the end: **Linux** clean stack — region 0 **r9**
(`7.3.3 #10-winchester SMP`, crc **`0x7D4912E9`**, read from media
trailer `e912497d`); region 1 sha256 **`fe1037c2…`** (verified read from
media this session); `cheip5` hd3 rootfs (session-100 changes, see
below); `/usr/bin/cheip-shell` = Skia `exp9` (md5
`d041e4cc7710a59c1aad68de04e13039`); `/var/lib/cheip/shell.env` =
Skia/ALPHA8 (md5 `91f750797bdc3d16288708e351608246`);
`/usr/libexec/cheip/cheip-helper` patched (md5
`76d08652949b08b65703fe7574929525`); `wlan0` connected
(`192.168.0.232/24`, `GENERAL.STATE:100`); `BOOTCTR_FCTRY 0x31` (the
reset loop crossed below `0x1e` and `/init` topped up to `0x32`, then
this boot decremented to `0x31`, log `0x31 >= threshold 0x1e, no write`);
battery Charging 35 %, 3.879 V (final read). SSH `172.16.42.1` and ACM
`/dev/ttyACM0` up. Waydroid session/container were **RUNNING** (IP UNKNOWN);
at the final check Session was **STOPPED** while an operator
`waydroid app install` (NewPipe) was pending (binder `cannot find target
node`; no app verified). **No restore required.**

### Bench state at the session-100 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #10-winchester SMP`)**, clean `ui=cheip`; shell Skia OpenGL `exp9` live (`linuxkms-skia-opengl`, GPU) |
| region 0 | crc **`0x7D4912E9`** — flashed r9; media trailer last-4 read `e912497d` (LE = `0x7D4912E9`); image `local/work/build96/imgpmb9/kernel.img` (sha256 `6f6c6d35…`), chainloader `0xA33504` B, LoadEnd `0x80B32D04`, signed container 10 813 472 B |
| region 1 | sha256 **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** — read from media this session (64 MiB @ raw `0x29000000`); unchanged |
| hd3 | `cheip5` rootfs, modified in place this session: shell exp9, Skia `shell.env`, patched helper, r9 modules (`/lib/modules/7.3.3`, 843 modules; backups `/root/modules-7.3.3-r5.bak`, `-r8.bak`), hosts/apk-repositories edits, `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31`** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`); the session's repeated post-flash resets took it below `0x1e`, and `/init`'s top-up rewrote `0x32` (one sealed write), then the next boot decremented to `0x31` |
| `wlan0` | connected to TeleCentro-AW (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100` |
| net / console | SSH `172.16.42.1` works (host `enp8s0f3u1i2` has `172.16.42.2/24`); gadget `1d6b:0104`; ACM `/dev/ttyACM0` present |
| panel | connected (`card0-LVDS-1`), `bl_power` 0 |
| battery | Charging, 35 %, `POWER_SUPPLY_VOLTAGE_NOW=3879000` µV (3.879 V, final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak` `55315` B pre-fix, `/root/cheip-helper.pre042.bak`); `/etc/hosts` pin removed (backup `/root/hosts.pre100.bak`); `/etc/apk/repositories` OTA line removed (backup `/root/apk-repositories.pre100.bak`); `/etc/cheip/update.json` manifest → `http://127.0.0.1:9/manifest.json`; FPS overlay pref `"fps":"0"` (operator toggled off); `/root/modules-7.3.3-{r5,r8}.bak`; `/var/lib/waydroid/` initialised (Lineage 20 images, lxc/overlay/config, `waydroid.log`); test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |
| Waydroid | images Lineage 20 (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B; OTA datetimes `system=1790463651`, `vendor=1792663109`); at the wrap-up read `waydroid status`: **Session RUNNING, Container RUNNING, Vendor MAINLINE, IP UNKNOWN**, user `playbook`, display `wayland-1`; at the final check **Session STOPPED** while an operator `waydroid app install` (NewPipe) was still running; `waydroid-container` service running; `/dev/binder` symlink present; binder logged `cannot find target node`; **no Android app verified installed/launched yet** |

**No restore is needed.** To return to the older stack, flash
`local/work/build96/imgpmb8/kernel.img` (r8) or
`local/work/build96/imgpmb5/kernel.img` (the session-96 r5 kernel
`0x8A551A42`) with the matching modules backup; or leave the r9 stack.
FemtoVG binary backup `/root/cheip-shell.femtovg-s99.bak`.

## Goal of this session

HANDOFF §3 (session 99): deploy `cheip-shell-exp8` (SmallPathAtlas patch +
glyph budget), verify the shade/app transition, choose the atlas config,
and test forced partial rendering. Then the carried queue: browser
(`CONFIG_USER_NS=y`), 0.6.42-r2 apk, QNX capture, NM autoconnect,
upstream gaps. The operator extended it to browser, Store installs,
Android Store and a top-priority post-flash boot stall.

## Confirmed (measured, read in a file, or seen on the bench)

* **`exp8` deployed and the SmallPathAtlas shrink worked as predicted**
  (`SKIA_SMALL_PATH_KB=512` → `1024x512` A8, `SKIA_GLYPH_KB=256` →
  `512x512` A8). Operator: much better, but the shade still dropped at the
  bottom (~5–7 fps) and the Settings first scroll was slow (~20–25 fps
  steady). `glprof` showed the SmallPathAtlas (`tex=2590037`,
  1024×512 R8) still updated every frame during the shade: 98–120 ms
  early, up to 267–298 ms with the atlas filling; glyph updates 47–52 ms.
* **`CHEIP_SKIA_NO_SMALL_PATHS=1` removed the SmallPathAtlas entirely:**
  operator confirmed the quick-settings pulldown had no freeze or FPS
  drop; the Settings first scroll was still limited by 512² glyph atlas
  uploads (~47–52 ms per frame).
* **The A8 atlas cannot shrink below 512²:** `GrDrawOpAtlasConfig` floors
  ARGB at 256² and A8 = 2× ARGB; `CHEIP_SKIA_GLYPH_KB=128` was read but
  still allocated 512×512.
* **The remaining upload cost is a GL_R8 (GL_RED) DDK defect, not texture
  size.** Unit microbenchmark `local/work/build99/uploadtime13.c`
  (512×512 already-drawn texture, 28×15 patch + first draw):
  R8 (`ifmt=0x8229`, `fmt=0x1903`): update **50 ms**, draw **15 ms**;
  ALPHA8 (`ifmt=0x803c`, `fmt=0x1906`): update **0.2–0.5 ms**, draw
  **0.1 ms** (~100×); `GL_ALPHA` likewise 0.2–0.4 / 0.1 ms.
  `uploadtime14.c`: `glTexStorage2DEXT(..., GL_ALPHA8, 512, 512)` err=0,
  update 0.4 ms, draw 0.0 ms (`EXT_texture_storage` present).
* **Skia carries this exact workaround Android-only:**
  `GrGLCaps.cpp` sets `fDisallowR8ForPowerVRSGX54x` when renderer ==
  `kPowerVR54x` under `#ifdef SK_BUILD_FOR_ANDROID`; `PowerVR SGX 540`
  matches `kPowerVR54x`. Removing the `#ifdef` makes A8 masks fall back
  to ALPHA8.
* **`cheip-shell-exp9` built and deployed** (host `local/work/build99/`,
  md5 `d041e4cc7710a59c1aad68de04e13039`, 62 260 236 B): rebuilt
  `gpu.GrGLCaps.o`, replaced that member in
  `libskia_bindings-46d849f8d4f80db0.rlib` (backup `.bak-s100-pre`),
  relinked/stripped. Unit TEXLOG: glyph atlas `ifmt=0x803c fmt=0x1906`,
  upload **0.0–0.3 ms**; 0 PVR_K errors; DDK match OK.
* **Operator verdict on exp9: everything smooth, usable.** Telemetry:
  0 frames ≥0.5 s (only boot frame 330 ms, shader compiles), max non-boot
  flush 118 ms; frame stats render 20.2 ms / worst 41.4 ms / interval
  34.5 ms (vs session-99 31.5 / 76.7 / 43.1).
* **SmallPathRenderer re-enabled with ALPHA8** (1024×512 ALPHA8, uploads
  ~0 ms): operator could not tell; telemetry worse (render 42.6 ms, worst
  79.1, interval 54.7 vs 20.2 / 41.4 / 34.5) → reverted to
  `CHEIP_SKIA_NO_SMALL_PATHS=1`.
* **Forced partial rendering (`SLINT_SKIA_FORCE_PARTIAL=1`) regressed the
  shade** (frames ~70–90 ms, ~90 `glBindFramebuffer` and 22
  `glTexStorage2D` per frame; repainting 27–40 %, some >100 % overlap)
  while helping Settings steady redraw; operator: shade bad again →
  **partial stays off**.
* **Forced partial + `SLINT_SKIA_TILE_BANDS=8` is unusable:** banded
  offscreen 1024×600 render target; each band flush 66–144 ms and a
  present per band; operator saw severe banding/lag (nominal ~40 fps
  main / 30 Settings, visuals behind). Reverted.
* **FPS overlay:** Settings → About phone → tap Build number 7× →
  Settings → System → Developer options → **Show frame rate** (pref
  `fps`); shows fps + renderer + cpu from `/run/user/10000/cheip-frames.txt`
  (`controller.rs`). Operator's numbers on the smooth config: **main /
  quick settings ~32 fps, Settings app 20–28 fps**.
* **Why ~30 fps instead of 60 (diagnosed, not changed):** render is
  ~18.4 ms, just over the 60 Hz period (16.6 ms);
  `renderer/skia.rs:183` calls `drm_output.wait_for_page_flip()` before
  presenting, so a frame past one vblank lands two vblanks later (~33 ms).
  The backend's `FramePacer::defer` enforces a minimum of half a refresh
  (8.3 ms) after `frame_drawn` (after present), a fixed wait per frame.
  During the Settings scroll the full redraw issues ~50–90
  `glDrawArrays` (~0.3–0.5 ms each on this DDK), flush 30–40 ms.
* **Browser exit root cause:** `/run/user/10000/cheip-app-browser.log`:
  `bwrap: Creating new namespace failed, likely because the kernel does
  not support user namespaces.` and `Failed to fully launch dbus-proxy`.
  Running `/proc/config.gz`: `CONFIG_USER_NS` unset. After enabling it,
  `bwrap` still failed (`Operation not permitted`): `current_chrooted()`
  is true because `initramfs/init.c` `chroot`ed into hd3 without making it
  the mount-namespace root. `fs/namespace.c:6556` compares `fs_root.mnt`
  with the namespace root. **`init.c` changed to the switch_root pattern
  (`MS_MOVE` `NEW_ROOT` mount to `/`, then `chroot(".")`)**: then
  `unshare -Ur id`, plain bwrap and nested bwrap all return 0 as
  `playbook`. Operator: **browser opens and works** (very slow).
* **Store false "install failed":** `apk add` exits **2** with two
  persistent errors on this unit even when the package installs
  (`apk add gnome-console` → `2 errors; ...` rc=2; also with
  `--no-scripts --no-commit-hooks`). `cheip-helper`'s `linux add`
  `&&` chain required apk's exit 0. Fixed `system/cheip-helper`: both
  `app add` and `linux add` run apk (with `|| true` because `set -eu`)
  then decide on `apk info -e "$3"`. Operator confirmed **installs from
  the Store Linux tab succeed without errors**; helper returns 0.
* **Console intermittent at-start exit:** `wayland: linux.gnome-console
  closed at start` (`ctl_wl.rs`); manual launches under the shell env
  produced an intermittent SIGSEGV (exit 139 after ~2–3 s, ~1 in 2 runs)
  with empty stderr; operator later opened Console successfully once.
* **Settings > System "Graphics: not reported by the driver" is a shell
  probe limit, not a GPU failure:** `system::clock_info()` only reads
  `/sys/class/devfreq/*{gpu,kgsl,adreno}*` or Qualcomm
  `/sys/class/kgsl/kgsl-3d0`; the PlayBook has neither.
* **Store Android tab "Connect to Wi-Fi and open the Store again":**
  the Android catalog is fetched from
  `https://cheipstudio-cmyk.github.io/cheip-os/store/catalog.json`, and
  the OTA pin in `/etc/hosts` pointed that whole host at 127.0.0.1 (to
  protect the A9-patched shell). Narrowed the OTA block: removed the
  hosts pin (backup `/root/hosts.pre100.bak`), removed the
  `cheip-os/ota` line from `/etc/apk/repositories` (backup
  `/root/apk-repositories.pre100.bak`; `apk policy cheip-shell` then
  lists only the installed copy), and set `/etc/cheip/update.json`
  manifest to `http://127.0.0.1:9/manifest.json`. `wget` from the unit
  returned the catalog JSON; **operator confirmed the Android tab works**.
* **Waydroid setup needs kernel options that were missing:**
  `waydroid init` failed `Failed to load binder driver` /
  `modprobe: Module binder_linux not found` with
  `# CONFIG_ANDROID_BINDER_IPC is not set`. Enabled in
  `kernel/winchester-7.3.3.config` (and pmaports mirror):
  `CONFIG_ANDROID_BINDER_IPC=y`, `CONFIG_ANDROID_BINDERFS=y`,
  `CONFIG_PSI=y`, `CONFIG_CGROUP_PIDS=y`, `CONFIG_CPUSETS=y`,
  `CONFIG_VETH=y`, then `CONFIG_FUSE_FS=y` (waydroid-container's
  `start_pre` requires `/sys/fs/fuse/connections`) and
  `CONFIG_NETFILTER_XT_TARGET_CHECKSUM=y` (resolved `=m`).
  `binderfs` works (`/dev/binder` → `/dev/binderfs/binder`,
  `hwbinder`/`vndbinder`, `/proc/filesystems: binder`); bridge module
  loads and `ip link add type bridge` succeeds; nftables modules present,
  `iptables` is 1.8.13 nf_tables.
* **r8 `#9-winchester` module_layout mismatch:** after the r8 config
  changed, hd3's r5 modules failed (`disagrees about version of symbol
  module_layout`); pvr/wlcore/battery did not load. Installed the r8
  modules from the apk (`/root/modules-7.3.3-r5.bak` preserved), and the
  r9 modules after the next config change (`/root/modules-7.3.3-r8.bak`).
* **Helper image-selection bug:** the Waydroid OTA JSON is newest-first;
  helper used `response[-1]`, downloading the **oldest** image (Lineage
  17.1 / Android 10 / SDK 29 / 2021, verified from mounted `system.img`
  `ro.build.version.release=10`, `ro.lineage.version=17.1-20210831`).
  Fixed in `system/cheip-helper` to pick `max(datetime)`; deleted the old
  images and ran the helper setup — downloaded **Lineage 20** images
  (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B), `cheip-exit
  0`, `waydroid init` done, properties (multi_windows, egl=mesa/gralloc=gbm,
  low_ram, LMK PSI, no boot animation) applied. After the r9 boot and
  `cheip-helper android start`, **`waydroid status` showed Session RUNNING,
  Container RUNNING** (IP UNKNOWN); app install not yet verified.
* **Post-flash boot stall (operator: top priority):** after the r8 and r9
  region-0 flashes (and at least once more), the unit sat at the two Tux
  logos with a frozen cursor; USB did not enumerate (`0fca:0001` at one
  check, no device at another); after a while the unit reset itself and
  then booted. Observed three times this session ("when it freezes/hangs
  on the cursors, it eventually reboots"); the reset loop crossed the
  `BOOTCTR_FCTRY` threshold and `/init` topped it up to `0x32` (one
  sealed write), read `0x31` at this boot. Cause not yet determined.
* **BOOTCTR_FCTRY path exercised end to end:** the top-up ran during the
  reset loop (below `0x1e` → `0x32`), then the bootloader decrement left
  `0x31`, logged `0x31 >= threshold 0x1e, no write`. No manual RPMB write.

## Inferred (reasoning from evidence, not directly measured)

* ALPHA8 makes both A8 atlas update paths effectively free (≤0.3 ms), so
  the session-99 freeze mechanism is removed; the remaining ~20–32 fps
  is frame pacing / GL draw-call cost, not texture upload.
* The ~30 fps ceiling comes from render just over one 16.6 ms vblank plus
  the half-refresh pacer wait; reaching 60 fps needs a shell change and
  render under ~16.6 ms.
* The Store false failure is entirely due to `apk`'s nonzero exit on this
  unit's two persistent errors; checking `apk info -e` fixes it (operator
  confirmed Linux-tab installs now succeed).
* The post-flash stall is a transient first-boot state after the flash
  reboot (same signature on r8 and r9; the unit recovers via its own
  reset and boots); whether it is the bootloader, USB/gadget, eMMC or a
  driver probe is unresolved. Strength: weak until a controlled capture
  (serial/ACM or kmsg/ramoops) is obtained.
* `current_chrooted()` was the second user-namespace blocker after
  `CONFIG_USER_NS=y`; the `MS_MOVE` switch_root fixes it (all four bwrap
  tests pass). Strength: high (measured).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Smaller glyph budget (128 KiB) shrinks the glyph atlas."** No —
  `GrDrawOpAtlasConfig` floors A8 at 512×512.
* **"ALPHA8 vs R8 was already excluded."** Session 99 tested R8 only;
  `uploadtime13.c` shows ALPHA8 is ~100× faster for updates and draws.
* **"Forced partial helps overall."** With the shell notifier, partial
  made the shade much worse; tile-band progressive rendering produced
  banding and per-band flush/present cost — both off.
* **"Re-enabling the small-path renderer now that its atlas is ALPHA8 is
  better."** Measured worse than NO_SMALL_PATHS (render 42.6 vs 20.2 ms).
* **"Settings > System Graphics『not reported』means the GPU is
  unsupported."** It is only the shell's Adreno/devfreq clock probe.
* **"CONFIG_USER_NS=y is enough for bwrap."** No — the chrooted init
  makes `current_chrooted()` true; `MS_MOVE` + `chroot(".")` is needed.
* **"apk returning nonzero means the package failed to install."** No —
  it exits 2 on two persistent errors; the package is installed.
* **"The OTA pin only blocks OTA."** It blocked the whole
  `cheipstudio-cmyk.github.io` host, including the Store catalog.
* **"Waydroid has one kernel requirement (binder)."** It also needed
  binderfs, PSI, veth, pids/cpuset cgroups, FUSE, and checksum target;
  each was discovered by a failing step.
* **"The helper downloads the newest Waydroid image."** It used
  `response[-1]` on a newest-first list → Lineage 17.1 (2021).

## Unknown / open questions

* **Post-flash boot stall** (top priority): what hangs after the flash
  reboot (bootrom/loader, kernel initcall, initramfs, gadget, or eMMC),
  and whether it is first-boot-only or random. *Settle with* a
  controlled flash with an early capture path (ACM/serial or persistent
  kmsg/pstore), compare r7 vs r8/r9, and test a plain `reboot -f` on each
  kernel. See HANDOFF §3.
* **Android app install end-to-end:** Waydroid session/container now RUN
  with Lineage 20, IP UNKNOWN; installing/launching a Store Android app
  not yet verified (operator's earlier attempt times out in "Starting
  Android"). *Settle with* operator install + `waydroid status` +
  `lxc-attach getprop sys.boot_completed` + logs.
* **Console intermittent SIGSEGV** (~1 in 2 manual launches; later
  opened): *settle with* repeated runs and coredump/dmesg or GTK debug.
* **Browser speed** (works, very slow): *settle with* renderer path check
  (`CHEIP_WL_GPU`, WebKit CPU/GPU), profiling.
* **60 fps**: pacer half-refresh defer + render < 16.6 ms (needs shell
  rebuild; Settings scroll draw-call count).
* **Session-99 queue unchanged:** `cheip-shell` 0.6.42-r2 apk, QNX capture
  (buttons/accel/magnetometer), NM autoconnect, upstream gaps
  (`dtbs_check`, `site/devices.json`, `install.json`, WM8994 `ucm/`).

## Superseded / uncertain

* Session-99 "smaller textures are the fix" was half right: the
  whole-texture cost was real, but the cheaper route is **format**
  (ALPHA8); the glyph page bottom is 512².
* Session-99 "cheip-shell-exp8 not yet verified": verified this session
  and superseded by exp9's ALPHA8 patch.
* Session-98/STATE "FemtoVG remains live": **superseded** — the operator
  accepted Skia OpenGL (`linuxkms-skia-opengl`, ALPHA8) as smooth and
  the live renderer; FemtoVG stays only as a backed-up fallback.
* Session-97/STATE "OTA host pinned to 127.0.0.1": **superseded** by the
  narrower block (hosts pin removed, OTA apk repo removed, update.json
  manifest dead), so the Store catalog works while OTA stays off.
* Session-99 "fix = shrink atlas": the Skia ALPHA8 workaround (enabled
  for `kPowerVR54x` on every platform) is the actual fix.

## Artefacts produced

* Host: `local/work/build99/uploadtime13.c`, `uploadtime14.c` (+ compiled),
  `skia-powerpvr-alpha8.patch`, `cheip-shell-exp9` (md5
  `d041e4cc7710a59c1aad68de04e13039`, 62 260 236 B); rlib backup
  `.../deps/libskia_bindings-46d849f8d4f80db0.rlib.bak-s100-pre`;
  wrappers `local/work/build99/wrap/{cc-armv7,cxx-armv7}` now exec
  `/usr/bin/clang{,++}`.
* Tracked in this repo: `rootfs/cheip/patches/skia-0001-powerpvr54x-alpha8.patch`,
  `rootfs/cheip/patches/skia-0002-atlas-env.patch`,
  `rootfs/cheip/patches/cheip-shell/0001..0007-*.patch` (git
  format-patch of `playbook-0.6.42`); `rootfs/cheip/README.md`,
  `rootfs/cheip/build-shell.sh` (`device-skia`), 
  `devices/blackberry-playbook/files/shell.env` (Skia),
  `devices/blackberry-playbook/APKBUILD` (pkgrel 4, sha512),
  `initramfs/init.c` (switch_root `MS_MOVE`),
  `kernel/winchester-7.3.3.config` (USER_NS + Waydroid options).
* Kernel packages (gitignored pmaports): r6–r9 built under
  `local/work/nura/work/packages/edge/armv7/linux-blackberry-playbook-7.3.3-r{6,7,8,9}.apk`;
  images `local/work/build96/imgpmb{6,7,8,9}/kernel.img`
  (crc `0x29EF6F00`, `0x5DBB0F73`, `0xC124A125`, **`0x7D4912E9`**).
* Unit: `/usr/bin/cheip-shell` exp9; `/var/lib/cheip/shell.env`
  (`91f75079…`); `/usr/libexec/cheip/cheip-helper` patched
  (`76d08652…`); `/root/{cheip-shell.exp8.bak,cheip-helper.pre100.bak,hosts.pre100.bak,apk-repositories.pre100.bak,modules-7.3.3-r5.bak,modules-7.3.3-r8.bak}`;
  `/etc/hosts`, `/etc/apk/repositories`, `/etc/cheip/update.json`; r9
  modules `/lib/modules/7.3.3`; `/var/lib/waydroid/` init + Lineage 20
  images; `"fps"` pref set 1 then 0 by operator; no manual RPMB/NVRAM/MCT
  write (the `/init` top-up did one sealed write).
