# Handoff — session 101 (absolute) → session 102

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 102 = Linux-era 96**, written at the
session-101 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 101, one line each:** the post-flash boot stall was root-caused
> from the persistent DRAM ring: `/init`'s `/pbrpmb` top-up calls the secure
> monitor SMC unseal and **a monitor SMC from CPU 1 hangs the whole non-secure
> world** (no timers/USB; WDT2 resets ~59 s later), so the unit froze at the
> Tux logos whenever `pbrpmb` landed on CPU 1; `initramfs/rpmb.c` now pins
> `pbrpmb` to CPU 0 with `sched_setaffinity(0, {0})`; the pmbootstrap **r10**
> kernel (`#11-winchester`, crc `0x25A28CD3`) boots, loads matching modules
> and the boot-time top-up works end-to-end (read + automatic sealed write
> `0x1d -> 0x32`, `PASS`). Android Store verification was deferred to session
> 102.

> **THE ONE JOB NEXT: explain the Linux GPU/UI performance gap (operator,
> session-101 close).** The SGX540 composites a full frame in 0.4–1.4 ms, but
> the closed DDK charges ~0.16 ms per draw, the Skia shell is paced at ~32 fps,
> the browser is very slow and the SGX core clock/OPP under Linux is
> unmeasured.  Android Store verification (§3b) follows.

## 0. Documents to follow (read these first)

* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`,
  `local/work/cheip-os/docs/OTA.md`, `local/work/cheip-os/docs/DEVELOPMENT.md`;
  reference device folder `local/work/cheip-os/devices/samsung-jflte/`.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md`, `docs/sessions/session-101.md` (full evidence),
  traps **515, 518** (and 509–517), DECISIONS **§156** (plus §154–155).
  Device hardware matrix: `devices/blackberry-playbook/device.json` + README
  "Hardware status".
* Kernel build: `docs/project/KERNEL-PORT.md`, `docs/project/DEVELOPMENT.md`
  §3–4 (the build/flash loop; the unit's kernel is built from the pmbootstrap
  package, not `local/kernel-tree`), and the package in
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (`run-build-linux.sh` in `local/work/build96/`).

Our divergences from PORTING.md: no fastboot/pmbootstrap-flash (CRC
chainloader + pre-OS 0xF7 flasher, `flash_method="none"`); the kernel package
is built by pmbootstrap (`linux-blackberry-playbook`, current **r10**,
`#11-winchester`) and wrapped by `tools/build_kernel_image.py`.

## 1. Bench state at the session-101 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip` stack; shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); modules load cleanly (843 modules, 0 `disagrees about version` lines) |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, `0xA34B2C` = 10 701 612 B, LoadEnd `0x80B3432C`, chainloader 1000 B; media trailer last-4 `d3 8c a2 25` read from media; media read-back sha256 matches the host file). Fallbacks: `imgpmb9/kernel.img` (`0x7D4912E9`, r9 `#10`), `imgpmb8/kernel.img` (`0xC124A125`), `imgpmb5/kernel.img` (`0x8A551A42`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** — 64 MiB @ raw `0x29000000` read this session; changed from session 100's `fe1037c2…` because quiet readback-image boots mounted the region-1 BusyBox root rw |
| hd3 | `cheip5` rootfs: r10 modules (`/lib/modules/7.3.3`, 843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`), shell exp9, Skia `shell.env`, patched helper, `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`).  The previous boot read `0x1d`, wrote `0x32` (`RPMB counter 13112`, `PASS`), and the bootloader decremented to `0x31`; the boot before read `0x1e` (no write) |
| `wlan0` | **connected** to TeleCentro-AW, `192.168.0.232/24`; manual `nmcli con up TeleCentro-AW` after a directed scan is 1–2 s |
| net | **SSH `172.16.42.1`** (host `enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | Charging, 93 %, 3.815 V (`POWER_SUPPLY_VOLTAGE_NOW=3815000`, final read) |
| device files | `/tmp/pbrpmb` = pinned build md5 `8ecbb2ab83a240242f378b3bdf099055`; `/tmp/ringdump`; `/root/{cheip-shell.femtovg-s99.bak,cheip-shell.exp8.bak,cheip-helper.pre100.bak,cheip-helper.pre042.bak,hosts.pre100.bak,apk-repositories.pre100.bak,modules-7.3.3-r5.bak,modules-7.3.3-r8.bak,modules-7.3.3-r9.bak}`; `/usr/bin/cheip-shell` = `d041e4cc…`, `/var/lib/cheip/shell.env` = `91f75079…`, `/usr/libexec/cheip/cheip-helper` = `76d08652…`; `/etc/cheip/update.json` manifest dead localhost; Waydroid Lineage 20 images (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B); test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |
| Waydroid | at the close `waydroid status`: **Session STOPPED**, Vendor MAINLINE; `/dev/binder` absent at the wrap-up read; images/init from session 100 remain; **no Android app verified installed/launched yet** |

**No restore is needed.** The unit is on the r10 + Skia stack and boots.
Fallbacks above; FemtoVG backups as listed; quiet readback
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`).

## 2. What session 101 established (do not re-derive)

* **The post-flash boot stall is the CPU-1 monitor SMC hang in `/pbrpmb`.**
  The hung r9 boot's log was recovered from the persistent DEBUG_LL ring
  (`0x90000000`, `RHND` handoff) after flashing the quiet readback image:
  `/init` ran at 1.439 s, gadget bound at 1.448 s, `PlayBook WDT2: pet every
  10s (58.6 s window)` was already logged at 0.444 s, and the log stops after
  the first `random: pbrpmb: uninitialized urandom read` at 1.759796 s
  (r8 stops after the second at 1.732452 s).  `/pbrpmb`'s `read_value` calls
  `/dev/pbunseal` (the monitor SMC transform).  On r7, `pbrpmb blockscan
  0x3a 0x3a` (RPMB read + SMC) succeeds pinned to CPU 0 and **freezes the
  whole non-secure world pinned to CPU 1** (no USB/ACM/timers; WDT2 resets
  ~59 s later); `counter`/`read` (MMC RPMB only, no SMC) succeed on both CPUs.
  The stall is not flash-specific (plain `reboot -f` reproduced it) and not
  r8/r9-config-specific (r7 hung on a flash boot too; r7's live config differs
  from r9 by the eight session-100 options, apart from compiler/path
  metadata).  QNX pins its monitor users to CPU 0: `trustzone-omap4` decodes
  as `ThreadCtl(RUNMASK, {1})` (report 107 §2) and `rpmb-omap4` carries the
  same runmask code.
* **Decompression/WDT2 was not the cause.** The loader's 7.8125 s window is
  not reached because the kernel already disabled WDT2 at gic init and
  reprogrammed it to the 58.6 s window at 0.444 s; the later freeze stops the
  pet timer/IRQs, so WDT2 reset is recovery.  Do not write WDT2 from the
  chainloader (trap 322).
* **The fix is userspace-only in `pbrpmb`:** `initramfs/rpmb.c` `pin_cpu0()`
  calls `sched_setaffinity(0, {0})` at the start of `main()` before any
  command/monitor call.  Rebuilt static `pbrpmb` md5 `8ecbb2ab…` is in
  `initramfs/root/pbrpmb` (gitignored) and repacked into pmaports
  `initramfs-root.tar.xz` (sha512 `b3292b71…`); `APKBUILD` `pkgrel=10` and
  updated sha512.
* **Validation:** topup-disabled local r9-config build (`0x1D16EF5E`) booted
  **6/6** plain `reboot -f` cycles; topup re-enabled + pinned (`0x7D4AFF4E`)
  booted **6/6** with `pbrpmb` topup each boot and `taskset -c 1 /tmp/pbrpmb
  pairtest`/`blockscan` completing (the pin moves them to CPU 0).  The proper
  pmbootstrap **r10** (`linux-blackberry-playbook-7.3.3-r10.apk` sha256
  `042715db…`) was flashed: `#11-winchester`, modules match 0 mismatches,
  topup read runs, and the automatic write path was exercised (`0x1d -> 0x32`,
  `PASS`), followed by a boot reading `0x31 >= threshold 0x1e, no write`.
* **A local Buildroot-gcc kernel build is not drop-in for the unit** — even
  with the same config, genksyms CRCs differed (`disagrees about version of
  symbol ...`), so hd3's pmbootstrap modules failed.  Use pmbootstrap for the
  unit's kernels.
* **The quiet readback image** (`local/work/kernel-readback-quiet.img`
  `0x5BBCD22E`, kernel `#79`, `maxcpus=1` UP) boots and runs our `pbrpmb` at
  boot; it mounts the region-1 BusyBox root at `0x29000000` rw.  The operator
  reports it also hangs sometimes, which the CPU-1 path cannot explain
  (`maxcpus=1`, CPU 1 offline); this stays open/low priority.
* **Ring capture is a working early-capture path:** `0x90000000` survives
  warm resets and the chainloader keeps `RHND`/prev/prevprev pointers; dump it
  with `/tmp/ringdump 90000000 8000 /tmp/ring.bin` and reconstruct the previous
  boot's log from the character store (see `docs/sessions/session-101.md` and
  `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`).  The
  `0x88000000` mirror may be overwritten by the readback kernel's own `rlog`.

## 3. THE ONE JOB — explain the Linux GPU/UI performance gap

**Question (operator).** On the reference OS the UI is a locked 60 fps and
2011-era 2D/3D games (Angry Birds, GTA 3) run well; on Linux a simple 2D game
can sit at ~15 fps and the browser is very slow.  Split the gap into
(a) GPU clock/throughput, (b) CPU/WebKit/Android work, (c) frame pacing, and
(d) what the reference does natively that we do not.

**Already measured (do not re-derive).**
- The SGX540 composites a full 1024×585 frame in **0.4–1.4 ms render /
  0.1–3 ms swap** (session 89).
- Per-draw cost in the closed DDK is **~0.16 ms** (400 draws over one VBO =
  63 ms; the same geometry as one indexed draw = 0.1 ms), while fill rate is
  fine (12.3 Mpix blended overdraw = 30–40 ms).  Batching is the cure
  (DECISIONS §148, trap 485).
- Skia OpenGL is live and smooth; **~32 fps main / 20–28 fps Settings is
  pacing**: render ~18.4 ms is just over the 16.6 ms vblank, `renderer/skia.rs`
  waits for the previous page flip and the pacer adds a half-refresh wait
  (trap 510).  The panel is 1024×600 @ 60 Hz.
- The reference uses RIM's own QNX graphics stack (`winmgr`/`displayHAL`) and
  the DISPC GFX overlay scans our buffer (reports 118/124), so composition does
  not need a GPU draw per layer.
- Cheip Web "opens but is very slow": **no profile yet** of WebKit CPU vs GPU.
- **The SGX core clock/OPP under Linux is unknown.**  The vendor `pvrsrvkm`
  owns it; there is no GPU devfreq, and `clk_summary` shows no `sgx` clock
  (only `l3-gfx-clkctrl` at 192 MHz).  This is the biggest unmeasured
  hardware-side variable.

**Experiments, in order (one variable per boot).**
1. **SGX clock/OPP: Linux vs reference.**  Find the clock the vendor driver
   programs (source in `local/kernel-tree/drivers/gpu/drm/pvrsgx/…`; PVR
   debugfs counters, or `devmem` the CM/DPLL registers) and read the same
   state on the 1917 oracle (`qconn`/ssh, `/pps`, or its HAL logs).  If Linux
   runs the SGX at a lower OPP, that is the first fix; if they match, the gap
   is software.
2. **Same-workload GPU A/B.**  The existing `tools/bench/gpu/pvr-gles-bench.c`
   gives Linux per-draw vs batched and fill numbers.  If time allows, build the
   same GLES2 client with the QNX 6.6 toolchain
   (`local/toolchains/qnx660-master`) and run it on the minimal 1917 oracle
   (report 207).  A matching per-draw cost on QNX means the DDK/hardware; a
   much lower one implicates our driver/DDK bridge.
3. **Browser profile.**  Run Cheip Web on a fixed local page and on
   google.com; record per-process CPU (`/proc/<pid>/stat`, `top`), WebKit
   thread activity, and whether the GPU is idle-waiting or saturated.  Split
   layout/paint/JS CPU from GPU time.  CPU-bound → WebKit/CPU problem;
   GPU-bound → count draws per frame.
4. **The 2D game.**  Identify it and where it runs.  Under Waydroid, check
   `getprop ro.hardware.egl`/`gralloc` and whether the helper selected
   SwiftShader (`/var/lib/cheip/android-soft`); software rendering would
   explain ~15 fps directly.  As a native GL client, count its draws per frame
   (0.16 ms each).
5. **Frame pacing.**  Only after 1–4: if render is under 16.6 ms, the pacer /
   page-flip serialisation is the 60 fps blocker (trap 510).

**What each outcome means.**  Low SGX OPP under Linux → fix clock/OPP.
Per-draw cost much worse than QNX → driver/bridge overhead.  GPU idle while a
core is busy → CPU-bound (WebKit/Android), optimise there.  Android on
SwiftShader → fix GPU selection before judging the app.  Deliverable: a short
report with the numbers and which of these is true.

## 3b. AFTER THE GPU QUESTION — verify Android Store app install/launch end-to-end

**Start state (session-101 close).** `waydroid status` shows Session STOPPED,
Vendor MAINLINE; the container supervisor may be running
(`supervise-daemon waydroid-container`); the Lineage 20 images and Waydroid
config from session 100 are on hd3; `CONFIG_ANDROID_BINDER_IPC/BINDERFS`, PSI,
CGROUP_PIDS, CPUSETS, VETH, FUSE_FS and NETFILTER_XT_TARGET_CHECKSUM are in
r10; `/dev/binder` was absent at the close (only when the container is up).
No Android Store app has been verified.

**Steps (one variable at a time; record outputs):**

1. On the unit (SSH `172.16.42.1`): check `waydroid status`; if not running,
   start it with the Cheip helper (`cheip-helper android start`, per session
   100; not run in session 101 — verify the helper syntax) or `waydroid
   container start` + `waydroid session start`; watch
   `/var/lib/waydroid/waydroid.log` and `dmesg | tail` for binder errors.
   Confirm `waydroid status` shows Session RUNNING and Container RUNNING;
   record the guest IP (`waydroid status` shows IP) and the guest's
   `getprop sys.boot_completed` (wait for `1`), `getprop ro.hardware.egl` and
   `getprop ro.hardware.gralloc` (via `waydroid shell` or `lxc-attach`; not
   run in session 101 — verify the exact invocation).
2. From the Store Android tab (or operator install of a known APK), install a
   simple app (the operator's pending NewPipe is the example).  Record:
   install UI result, `waydroid app list` / package presence, any binder/LXC
   errors, and whether the guest stays running.
3. Launch the app from the Android tab/launcher; verify it renders on the
   panel, input/IME works, and network (Wi-Fi/radio in Android) reaches the
   outside.  Check GUI backend: `ro.hardware.egl = mesa` vs the helper's
   SwiftShader fallback (`/var/lib/cheip/android-soft`) on this SGX540/1 GB
   device; capture logcat/`waydroid.log`/dmesg (binder `cannot find target
   node`, surface/EGL errors, low-memory kills).
4. Record the final `waydroid status`, `BOOTCTR_FCTRY` from dmesg, and any
   Waydroid state changes in STATE/HANDOFF.

**What each failure means:** if the session does not start, check
`/dev/binder` → `/dev/binderfs/binder`, `lsmod | grep binder`, `dmesg` binder
lines, and `/var/lib/waydroid/waydroid.log`; if install fails, check free
space on hd3 and the guest log; if it launches but the panel is blank, check
the EGL/gralloc props, `/dev/dri` nodes, and whether the helper selected
SwiftShader; if there is no network, check veth/bridge/NAT and the guest
interface; if IME is missing, check the guest input service.  The goal closes
`ROADMAP 7a-waydroid` when a Store Android app installs and opens reliably
(network and IME included).

## 4. Useful build / capture / bench notes

* Unit access: host `ip addr add 172.16.42.2/24 dev enp8s0f3u1i2` if missing;
  `ssh root@172.16.42.1` (RNDIS/Cheip), ACM `/dev/ttyACM0` after
  `pkexec chmod 666 /dev/ttyACM0` (no QNX door on Linux).
* Flashing (pre-OS `0xF7` loop; region 0 at loader block `0x825`):
  arm `local/work/flash825.sh <image>` (or `tools/bbusb.py flash --component
  <image> --dest-block 0x825 --from-bootrom --password 0000 --apply`) and
  `busybox reboot -f` from the running OS; wait for `FLASH_OK`/`COMPLETE
  0x40C0`; poll `lsusb` (`0fca:0001` bootrom ↔ `0fca:8010` initramfs gadget ↔
  `1d6b:0104` Cheip gadget) and SSH.  `local/work/flash825.sh` retries up to
  12 attempts, catching the bootrom window.
* Kernel rebuild (pmbootstrap path): edit tracked source, rebuild the affected
  initramfs binary (`arm-linux-gcc -static -O2 -Wall`, `tools/env.sh`), repack
  `tar -C initramfs -cJf local/work/nura/pmaports/device/community/linux-blackberry-playbook/initramfs-root.tar.xz root`,
  copy `kernel/winchester-7.3.3.config` to `config-winchester.armv7`, bump
  `pkgrel` and update `sha512sums` in the pmaports `APKBUILD`, run
  `pkexec local/work/build96/run-build-linux.sh` (~6 min on the cache), extract
  the rN apk (it is a tar) for `boot/vmlinuz` + `boot/dtbs/ti/omap/omap4-winchester.dtb`
  and `lib/modules/7.3.3`, wrap with `ZIMAGE=... DTB=... OUTDIR=local/work/build96/imgpmbN
  python3 tools/build_kernel_image.py`, install modules with a compressed
  stream (`tar -C <root>/lib/modules -czf - 7.3.3 | ssh root@172.16.42.1
  'rm -rf /lib/modules/7.3.3; mkdir -p /lib/modules; tar -xzf - -C /lib/modules;
  depmod -a 7.3.3'`) and flash.
* Counter: `dmesg | grep pbrpmb` reads `BOOTCTR_FCTRY`; `/init` writes `0x32`
  automatically when the value is `< 0x1e` (one sealed frame, read-back);
  each boot decrements by one.  Do not leave a reset loop running.
* Ring/readback: flash `local/work/kernel-readback-quiet.img` (`0x5BBCD22E`)
  during a bootrom window, SSH `169.254.0.1`, push `local/work/ringdump`, dump
  `0x90000000 0x8000`; the previous boot's log is delimited by `RHND`/prev
  pointers in the ring header.  Quiet boots overwrite the `0x88000000` mirror.
* Session-101 artefacts: `local/work/build96/imgpmb10/kernel.img`;
  `local/work/build101/{img,img2,r10root,linux-7.3.3}`; `local/work/build96/session101/`
  (raw ring dumps, decoded logs, r7 config, reboot/flash logs); capture
  `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`.

## 5. What could not be verified

* **Android Store app install/launch end-to-end** on Waydroid/Lineage 20:
  Session was STOPPED at the close; *settle with* §3b.
* **Quiet readback image's occasional hang:** UP (`maxcpus=1`), not the CPU-1
  SMC path; reproduce/capture if it matters.
* **Kernel-side CPU-0 enforcement for monitor SMC users:** only `pbrpmb` pins
  itself now; any future `/dev/pbseal`/`/dev/pbunseal` caller or kernel SMC
  path from CPU 1 could still hang.
* **Carried open:** console intermittent SIGSEGV (trap 516); browser speed;
  60 fps Skia pacing; `cheip-shell` 0.6.42-r2 apk; QNX capture
  (buttons/accel/magnetometer); NM autoconnect; upstream gaps (`dtbs_check`,
  `site/devices.json`, `install.json`, WM8994 `ucm/`); `7a-cpu`,
  `7a-affinity`, `7a-usb`, `7a-gem`, `7a-dpms`, `7a-mem`; eMMC WRITE-busy
  stall (the 32 s rootfs boot still logs `mmc1: Card stuck being busy!` with
  a WRITE I/O error; barrier=0 + write-through keep it usable).

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 102 (absolute; Linux-era 96)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, docs/project/SAFETY.md,
docs/project/STATE.md, docs/sessions/session-101.md, traps 515 and 518
(and 509-517), DECISIONS 156 (plus 154-155), and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack r10 kernel 7.3.3 #11-winchester (crc
0x25A28CD3, image local/work/build96/imgpmb10/kernel.img) + cheip5 hd3;
Linux, Skia OpenGL live (cheip-shell-exp9 d041e4cc, ALPHA8 atlas fix,
smooth ~32 fps main / 20-28 Settings); USER_NS + switch_root init so
bwrap/browser works (slow); Store Linux installs fixed; OTA hosts pin
narrowed so Android Store tab works; r10 modules installed (843, matching);
BOOTCTR_FCTRY 0x31 read at boot (previous boot auto-topped up
0x1d -> 0x32 PASS); battery 93% 3.815V; wlan0 connected 192.168.0.232;
SSH 172.16.42.1, ACM /dev/ttyACM0.  The post-flash boot stall is FIXED:
the monitor SMC from CPU 1 hung /init's pbrpmb top-up; pbrpmb now pins
itself to CPU 0 (initramfs/rpmb.c).  Waydroid status at the close:
Session STOPPED, Vendor MAINLINE; /dev/binder absent; no Android app
verified yet.

THE ONE JOB: explain the Linux GPU/UI performance gap (HANDOFF §3)
before anything else: measure the SGX clock/OPP under Linux vs the 1917
reference, run the same GLES workload on both if possible, profile Cheip
Web (CPU vs GPU), and check whether the 2D game under Waydroid is on the
GPU or SwiftShader.  Do not re-derive the boot-stall fix.  Android Store
verification is HANDOFF §3b, after the GPU question.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666.
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC.  Never run the monitor SMC (/dev/pbseal, /dev/pbunseal,
pbrpmb) on CPU 1 — it hangs the unit.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); re-enable
SLINT_SKIA_FORCE_PARTIAL or SLINT_SKIA_TILE_BANDS (regress shade); stop
tinydm-equivalents without asking; unbind pvrsrvkm live; use /tmp for
build trees; judge Wi-Fi in seconds; write WDT2 from the chainloader.

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
