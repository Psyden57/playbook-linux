# Handoff — session 100 (absolute) → session 101

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 101 = Linux-era 95**, written at
the session-100 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 100, one line each:** Skia OpenGL is live and smooth — the
> PowerVR54x R8→ALPHA8 workaround (`GrGLCaps.cpp`) made atlas uploads ~0–0.3 ms
> (from ~50 ms), operator-verified, `cheip-shell-exp9` md5 `d041e4cc…`;
> `CONFIG_USER_NS=y` plus a switch_root init (`MS_MOVE`, because
> `current_chrooted()` blocks user namespaces) made bwrap/browser work (slow);
> Store installs fixed (apk exits 2 on 2 errors; helper checks `apk info -e`);
> the OTA hosts pin was narrowed so the Store Android catalog works; Waydroid
> kernel options enabled (binder/binderfs, PSI, veth, pids/cpuset cgroups,
> FUSE) with matching modules installed, Waydroid initialised with Lineage 20
> images and session/container **RUNNING**. **Top open issue: a post-flash boot
> stall at the two Tux logos (USB absent) that self-resets then boots — three
> times this session.**

> **THE ONE JOB NEXT: capture and explain the post-flash boot stall (operator:
> top priority).** Then verify an Android Store app install end-to-end on the
> now-running Waydroid session.

## 0. Documents to follow (read these first)

* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`,
  `local/work/cheip-os/docs/OTA.md`, `local/work/cheip-os/docs/DEVELOPMENT.md`;
  reference device folder `local/work/cheip-os/devices/samsung-jflte/`.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md`, `docs/sessions/session-100.md` (full evidence),
  traps **509–517**, DECISIONS **§154–155**. Device hardware matrix:
  `devices/blackberry-playbook/device.json` + README "Hardware status".
* Kernel build: `docs/project/KERNEL-PORT.md`, `docs/project/DEVELOPMENT.md`
  §3–4 (the build/flash loop; note the unit's kernel is built from the
  pmbootstrap package, not `local/kernel-tree`), and the package in
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (`run-build-linux.sh` in `local/work/build96/`).

Our divergences from PORTING.md: no fastboot/pmbootstrap-flash (CRC
chainloader + pre-OS 0xF7 flasher, `flash_method="none"`); the kernel package
is built by pmbootstrap (`linux-blackberry-playbook`, current **r9**,
`#10-winchester`) and wrapped by `tools/build_kernel_image.py`.

## 1. Bench state at the session-100 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #10-winchester SMP`** (pmbootstrap r9), clean `ui=cheip` stack; shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x7D4912E9`** — r9 image `local/work/build96/imgpmb9/kernel.img` (sha256 `6f6c6d35…`, `0xA33504` B; media trailer last-4 `e912497d` — read from media). Fallbacks: `imgpmb8/kernel.img` (`0xC124A125`), `imgpmb5/kernel.img` (`0x8A551A42`) |
| region 1 | sha256 **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** — read from media @ raw `0x29000000` this session; unchanged |
| hd3 | `cheip5` rootfs modified in place: shell exp9, Skia `shell.env`, patched helper, r9 modules (`/lib/modules/7.3.3`, 843 modules; backups `/root/modules-7.3.3-{r5,r8}.bak`), `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`). The reset loop crossed below `0x1e`, so `/init`'s top-up wrote `0x32` (one sealed write) and this boot decremented to `0x31` — the write is inferred from the counter sequence, the `0x31` read is measured. **dmesg has since wrapped (binder spam, uptime > 19 min), so it is UNREAD now; re-read next boot.** |
| `wlan0` | **connected** to TeleCentro-AW (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100`; manual `nmcli con up TeleCentro-AW` after a directed scan is 1–2 s |
| net | **SSH `172.16.42.1`** (host `enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Charging, 35 %, 3.879 V (`POWER_SUPPLY_VOLTAGE_NOW=3879000`, final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak`, `/root/cheip-helper.pre042.bak`); `/etc/hosts` backup `/root/hosts.pre100.bak`; `/etc/apk/repositories` backup `/root/apk-repositories.pre100.bak`; `/etc/cheip/update.json` manifest `http://127.0.0.1:9/manifest.json`; FPS pref `"fps":"0"`; test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |
| Waydroid | images Lineage 20 (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B); **Session and Container were RUNNING at the wrap-up read** (Vendor MAINLINE, **IP UNKNOWN**, user `playbook`, display `wayland-1`); at the final check **Session STOPPED** while an operator `waydroid app install` (NewPipe) was still running, container manager up, binder logging `cannot find target node`; `/dev/binder` → `/dev/binderfs/binder`; **no Android app verified installed/launched yet** |

**No restore is needed.** The unit is on the r9 + Skia stack and boots.
Older image fallbacks above; FemtoVG backups as listed.

## 2. What session 100 established (do not re-derive)

* **The SGX540 R8 penalty is the whole fix area.** Updating an already-drawn
  512² GL_R8/GL_RED texture cost **50 ms + 15 ms draw**; ALPHA8
  (`ifmt=0x803c`, `fmt=0x1906`) **0.2–0.5 ms + 0.1 ms**; `glTexStorage2DEXT
  (GL_ALPHA8)` works (`uploadtime13/14.c`). Skia's workaround
  (`fDisallowR8ForPowerVRSGX54x`, `kPowerVR54x`) was Android-only; removed
  the `#ifdef` (`GrGLCaps.cpp`) → A8 masks use ALPHA8. `cheip-shell-exp9`
  (md5 `d041e4cc…`) + `shell.env` live. TEXLOG: glyph `512x512 ifmt=0x803c`,
  uploads 0.0–0.3 ms; 0 frames ≥0.5 s (max non-boot flush 118 ms); render
  20.2 / worst 41.4 / interval 34.5 ms. Operator: smooth, usable.
* **The A8 atlas minimum is 512²** (`GrDrawOpAtlasConfig`: ARGB floor 256², A8
  = 2×); `CHEIP_SKIA_GLYPH_KB=128` still 512². SmallPathRenderer re-enabled was
  slower than `CHEIP_SKIA_NO_SMALL_PATHS=1` (render 42.6 vs 20.2 ms).
* **Partial/tile-band off:** `SLINT_SKIA_FORCE_PARTIAL=1` regressed the shade
  (~90 `glBindFramebuffer`, 22 `glTexStorage2D`, 70–90 ms frames);
  `SLINT_SKIA_TILE_BANDS=8` gave 66–144 ms per-band flushes and severe banding
  (operator: unusable). Keep both off.
* **The ~30 fps ceiling:** render ~18.4 ms just over 16.6 ms vblank;
  `renderer/skia.rs:183` waits for the previous page flip before presenting;
  `FramePacer::defer` adds a half-refresh (8.3 ms) wait after `frame_drawn`.
  Settings scroll flush 30–40 ms from 50–90 `glDrawArrays`. FPS overlay:
  Settings → About phone tap Build number 7× → System → Developer options →
  Show frame rate (pref `fps`); reads `/run/user/10000/cheip-frames.txt`.
* **Browser needs more than `CONFIG_USER_NS=y`.** `create_user_ns()` refuses
  `current_chrooted()` (`fs/namespace.c:6556`); the initramfs chrooted into
  hd3. `initramfs/init.c` now does `MS_MOVE` root to `/` + `chroot(".")`;
  `unshare -Ur id`, plain and nested bwrap all pass as playbook; browser opens
  (very slow).
* **Store false failure:** `apk add` exits 2 with two persistent errors even
  when installed (`--no-scripts --no-commit-hooks` too). Helper now runs apk
  with `|| true` (`set -eu`) and decides on `apk info -e` for `app add` and
  `linux add`; Linux-tab installs confirmed working.
* **OTA pin vs Store catalog:** both on `cheipstudio-cmyk.github.io`; hosts pin
  broke the Android catalog. Narrowed to OTA-only: hosts pin removed, OTA line
  removed from `/etc/apk/repositories`, `/etc/cheip/update.json` manifest dead
  localhost (`http://127.0.0.1:9/manifest.json`); Android tab confirmed working.
* **Waydroid kernel/config:** enabled `ANDROID_BINDER_IPC`, `ANDROID_BINDERFS`,
  `PSI`, `CGROUP_PIDS`, `CPUSETS`, `VETH`, `FUSE_FS`,
  `NETFILTER_XT_TARGET_CHECKSUM`; a config change changes `module_layout`, so
  install the matching `/lib/modules/7.3.3` from the kernel apk every time.
  Helper's OTA image pick used `response[-1]` (oldest = Lineage 17.1, verified
  `ro.build.version.release=10`); fixed to `max(datetime)` → Lineage 20
  downloaded and installed; waydroid init done. Session/container were
  RUNNING at the wrap-up read (IP UNKNOWN); at the final check Session was
  STOPPED while a `waydroid app install` (NewPipe) still ran, with binder
  `cannot find target node` in dmesg.
* **Post-flash boot stall (OPEN):** after the r8 and r9 region-0 flashes the
  unit sat at the two Tux logos with a frozen cursor, USB absent (one check saw
  `0fca:0001` bootrom, another no device), then reset itself and booted
  (three occurrences; operator). The reset loop took `BOOTCTR_FCTRY` below
  `0x1e`; `/init` topped up to `0x32`, read `0x31` at the boot.
* **BOOTCTR top-up path exercised:** the reset loop triggered `/init`'s top-up
  (one sealed write) and the boot decremented to `0x31`.
* **Console intermittent segfault:** `linux.gnome-console closed at start`;
  manual launches SIGSEGV (exit 139) ~1 in 2 runs; operator later opened it.
* **Settings > System "Graphics: not reported"** is the shell's clock probe
  (devfreq/kgsl only), not a GPU failure.

## 3. THE ONE JOB — capture and explain the post-flash boot stall

**Symptom (operator, three times).** After a region-0 flash (r8 and r9 at
least), the panel shows the two Tux logos with a frozen cursor; USB does not
enumerate (`0fca:0001` once, no device another time), SSH times out; after a
while the unit resets itself and then boots normally. Every occurrence spent a
`BOOTCTR_FCTRY` unit (self-replenished by `/init` when below `0x1e`).

**What to do (one variable at a time; `SAFETY.md`: no RPMB/NVRAM/MCT write).**

1. **First, no flash:** on the running r8/r9 stack, do several plain
   `reboot -f` cycles and record whether the stall happens without a flash.
   Log wall-clock from reboot to SSH and `dmesg | grep pbrpmb` each boot
   (count the decrements). This separates **flash-specific** from
   **any-boot**.
2. **Controlled flash capture:** start `tools/bbusb.py flash --component
   boot/chainloader/kernel.img --dest-block 0x825 --from-bootrom --password
   0000 --apply` with a log; poll `lsusb` every 0.5 s and record the device id
   timeline (`0fca:0001` bootrom ↔ `1d6b:0104` gadget); record load time to
   SSH. The stall has no gadget, so capture at boot needs an early path — try
   the ACM if it appears, or add an initramfs breadcrumb (e.g. a tiny write to
   `/dev/kmsg` plus a persistent counter on the FAT/ext4 root, or pstore if
   configured) **before** changing anything else.
3. **Bisect if it is kernel/config-side:** r6 (`#7-winchester`,
   `imgpmb6`, `0x29EF6F00`; `USER_NS=y`, old chroot init) vs r7 (`#8`,
   `imgpmb7`, `0x5DBB0F73`; adds the `MS_MOVE` init) vs r8 (`#9`, `imgpmb8`,
   `0xC124A125`; adds PSI/CGROUP_PIDS/CPUSETS/VETH/BINDER_IPC/FS) vs r9
   (`#10`, `imgpmb9`, `0x7D4912E9`; adds FUSE_FS/XT_CHECKSUM). Flash r8 and r5
   `imgpmb5` (`0x8A551A42`) through the same flasher to see whether **any**
   flash from the same host stalls while r7/r6 did not. If r5 also stalls,
   suspect the flasher/bootrom transition (loader reset / bootrom window /
   USB state), not the kernel.
4. **Check the failure signature:** if the hang is before initramfs
   `gadget_setup` (no USB gadget at all), it is kernel or PID 1 before
   `gadget_setup`; if USB gadget exists but SSH is not, it is rootfs/mount/
   init; if `0fca:0001` keeps re-appearing, it is reset-looping at the
   bootloader (count `BOOTCTR_FCTRY` decrements). Compare `dmesg` of the
   successful boot after a stall for skipped drivers/errors (e.g. eMMC I/O
   error `mmcblk1` sector 0 op 0x1 appeared on r8).

**What each result means:**

* Stall on plain `reboot -f`, no flash → kernel/rootfs/initramfs hang; use the
  breadcrumb and r7/r8/r9 bisect.
* Stall only after flash → the flash/loader transition (bootrom→loader reset,
  eMMC write completion, or USB state); reproduce with r5 `imgpmb5` through
  the same flasher and inspect `bbusb.py` leave/reset path.
* Stall only with r8/r9, not r7 → one of the added config options (binder/PSI/
  veth/FUSE/checksum) or the module-tree swap; bisect the config.
* The stall disappears when the module tree is installed **before** the flash
  or when flashing from a quiesced boot (no writes just before) → chase the
  eMMC write-busy/`mmcblk1` path.
* A reliable recovery documented (self-reset after ~N s, or a specific button
  sequence) with the cause understood → close `7a-boot-stall`.

**Do not** leave a reset loop running: each boot spends a counter unit and
`/init` tops up below `0x1e`; read `dmesg | grep pbrpmb` after every boot.
**Never** write RPMB/NVRAM/MCT by hand; no `sync` on the eMMC.

## 3b. Full TO-DO list (carried from session 99, updated)

**A. Boot / kernel stability**
1. **Post-flash boot stall** (§3) — OPEN, **top priority**; operator-observed
   3×; cause unknown.
2. `CONFIG_USER_NS=y` + switch_root — **DONE (session 100)**; browser opens
   (slow).
3. HW buttons DTS node — QNX live capture (C-session) for GPIOs/matrix, then
   `ti,twl4030-keypad`/`omap4-keypad`/`gpio-keys`; verify
   `KEY_POWER/VOLUME*` reach Cheip `keys.rs` (trap 377).

**B. Android / Waydroid (session 100)**
4. **Verify Android app install/launch end-to-end** with the now-RUNNING
   session/container and Lineage 20 images: operator Store install, app
   launch, `waydroid status` (currently IP UNKNOWN), `lxc-attach getprop
   sys.boot_completed`, IME. Compare GPU (`ro.hardware.egl = mesa`) vs the
   helper's SwiftShader fallback (`/var/lib/cheip/android-soft`) on this
   SGX540/1 GB device.
5. Console intermittent `SIGSEGV` at start (trap 516) and browser speed
   (Cheip Web works but very slow).

**C. GPU / desktop (session 100 state)**
6. **Skia OpenGL live with ALPHA8** (`exp9`, DECISIONS §154) — smoke passed;
   remaining: **60 fps** pacing (vblank serialisation + pacer half-refresh,
   render ~18.4 ms > 16.6 ms; shell change), 7a-cheip-gl lockscreen reproducer,
   browser GPU/CPU path, heavy-redraw measurement.
7. Packaging of the Skia patch/shell branch (`rootfs/cheip/patches/`,
   `rootfs/cheip/README.md`) into the **cheip-shell 0.6.42-r2 apk**.

**D. Cheip-detection gaps**
8. Battery freeze (`smooth_battery` 2%/min + 2220 mAh Nokia profile over
   bq27541+isl9519).
9. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
10. Accel/rotate (BMA150 `3-0038` unbound; no IIO accel).
11. Magnetometer calibration (HMC5883L raw-only; capture in QNX session).

**E. Sensors/peripherals still missing**
12. Bluetooth controller open (no `hci0`; stray H4 `0x30`, trap 250).
13. Camera front+back, GPS, FM radio; suspend; smooth video.

**F. Wi-Fi**
14. **7a-wifi** NM autoconnect delay/offline tuning (manual 1–2 s;
    unattended 101 s/timeout = backoff; trap 504). Wi-Fi works today after
    a manual connect; full-band scan erratic.
15. Bad-window association soak.

**G. Packaging / upstreaming**
16. Device-folder upstream gaps: `install.json` (0xF7/CRC),
    `site/devices.json` (`0fca:8010/8012`), `kernel/*.config`, WM8994 `ucm/`.
    PR = `devices/blackberry-playbook/` + site only.
17. **7a-port-clean** remainder: `dtbs_check` (~273 pre-existing lines);
    **7a-cpu** supply/clamp (G19).
18. **7a-pkg** `pvr-dbmfix` APK for libdbm pitch fix.

**H. Kernel/platform debt**
19. **7a-cpu** CPU supply / 1.35V OPPs + `twl6030_uv_to_vsel` clamp.
20. **7a-affinity** kernel PID-1 affinity fix.
21. **7a-usb** intermittent USB teardown (trap 337).
22. **7a-gem** GEM growth unexplained.
23. **7a-dpms** power-button DPMS binding decision.
24. **7a-mem** memory throughput re-measure.
25. eMMC WRITE-busy stall cause.
26. Touch power/reset GPIOs for cold boots.

**I. Planned QNX reflash session (operator-gated flash)**
27. Live TabletOS capture: buttons (process/GPIOs), BMA150 accel ACK/
    registers, HMC5883L calibration → DTS/drivers from evidence.

**J. Parked (do not start without operator)**
28. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx`
    stack (DECISIONS §140).

## 4. Useful local extracts

* Cheip checkout: `local/work/cheip-os`, branch `playbook-0.6.42` (7 local
  commits, unpushed): `b246eca` (Skia atlas instrumentation/fixes), plus
  session-100 commits for `system/cheip-helper` (Store DB check, Waydroid
  newest-image fix). Tracked export:
  `rootfs/cheip/patches/cheip-shell/0001..0007-*.patch`;
  `rootfs/cheip/patches/skia-0001-powerpvr54x-alpha8.patch`,
  `skia-0002-atlas-env.patch`.
* Skia rebuild recipe: `rootfs/cheip/README.md` "Patches" (apply to
  `~/.cargo/registry/src/index.crates.io-*/skia-bindings-0.157.0/skia/`, ninja
  with `local/work/bin/ninja` and `local/work/build99/skiabin` wrappers that
  must exec `/usr/bin/clang{,++}`, replace `gpu.GrGLCaps.o`,
  `gpu.SmallPathAtlasMgr.o` and `gpu.PathRendererChain.o` in
  `libskia_bindings-46d849f8d4f80db0.rlib`, touch `shell/src/main.rs`, build
  `local/work/build96/build-shell-skia.sh`).
* Kernel build: pmbootstrap package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (`APKBUILD`, `config-winchester.armv7`, `initramfs-root.tar.xz`, patches).
  `local/work/build96/run-build-linux.sh` (via `pkexec`) builds the apk; the
  tracked config is `kernel/winchester-7.3.3.config` (copy into the pmaports
  mirror and update `sha512sums` + `pkgrel` → `KBUILD_BUILD_VERSION=pkgrel+1`).
  `initramfs/root/init` is built by `arm-linux-gcc -static -O2 -Wall -o
  initramfs/root/init initramfs/init.c` (`tools/env.sh`) and packed as
  `initramfs-root.tar.xz` (`tar -C initramfs -cJf … root`). Extract the apk
  (tar) for `boot/vmlinuz` + `boot/dtbs/…dtb`, wrap with
  `ZIMAGE=… DTB=… python3 tools/build_kernel_image.py`, save/compare CRC;
  install the apk's `lib/modules/7.3.3` on hd3 and `depmod -a 7.3.3` because
  module_layout CRC changes with config.
* Flash/existing images: `local/work/build96/imgpmb{5,6,7,8,9}/kernel.img`
  (r9 in use); `local/work/build99/cheip-shell-exp9` (md5 `d041e4cc…`);
  `uploadtime13/14.c` microbenchmarks; unit backups listed in §1.
* Unit media read used at wrap-up: `/dev/mmcblk1` raw (region 1 @
  `0x29000000`, 64 MiB sha256; region-0 trailer last-4 at
  `0x8100000+0xA33504-4` = `e912497d`).

## 5. What could not be verified

* **Post-flash boot stall cause / fix:** *settle with* §3.
* **Android app install/launch end-to-end** with Waydroid running + Lineage
  20 (IP UNKNOWN): *settle with* operator install + logs.
* **Console intermittent segfault** and **browser speed**: open.
* **60 fps** Skia pacing: operator stopped; pacer/render change not made.
* **QNX capture** (buttons, accel, magnetometer), **0.6.42-r2 apk**,
  **NM autoconnect**, **upstream gaps**: carried open.
* **Exact hardware/software cause of the r8/r9 module_layout change** is
  understood (config change) but the specific option has not been bisected.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 101 (absolute; Linux-era 95)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, docs/project/SAFETY.md,
docs/project/STATE.md, docs/sessions/session-100.md, traps 509-517,
DECISIONS 154-155, and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack r9 kernel 7.3.3 #10-winchester (crc
0x7D4912E9, image local/work/build96/imgpmb9/kernel.img) + cheip5 hd3;
Linux, Skia OpenGL live (cheip-shell-exp9 d041e4cc, ALPHA8 atlas fix,
smooth, ~32 fps main / 20-28 Settings); USER_NS + switch_root init so
bwrap/browser works (slow); Store Linux installs fixed; OTA hosts pin
narrowed so Android Store tab works; Waydroid kernel options enabled,
Lineage 20 images, session/container were RUNNING (IP UNKNOWN; final check
Session STOPPED during a pending app install). BOOTCTR_FCTRY 0x31 (read at
boot; dmesg since wrapped); battery 35% 3.879V; wlan0 connected; SSH 172.16.42.1, ACM
/dev/ttyACM0.  TOP ISSUE: after r8/r9 region-0 flashes the unit hangs at
the two Tux logos + frozen cursor (USB absent) for a while, resets
itself and boots (3x this session).

THE ONE JOB: capture and explain the post-flash boot stall (HANDOFF §3):
plain reboot A/B (no flash), controlled flash with USB/device timeline,
bisect r5/r7/r8/r9 and the added config options, add an early
breadcrumb/capture path if possible.  Then verify an Android Store app
install/launch end-to-end on the running Waydroid session.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666.
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); re-enable
SLINT_SKIA_FORCE_PARTIAL or SLINT_SKIA_TILE_BANDS (regress shade); stop
tinydm-equivalents without asking; unbind pvrsrvkm live; use /tmp for
build trees; judge Wi-Fi in seconds.

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
