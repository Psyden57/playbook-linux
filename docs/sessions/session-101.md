# Session 101 (absolute) — post-flash boot stall root-caused: monitor SMC from CPU 1 hangs; pbrpmb pinned to CPU 0; r10 top-up verified

> Numbering: absolute 101 = Linux-era 95 (see `NUMBERING.md`).

Date: 2026-12-15
Unit state at the end: **Linux** clean stack — region 0 **r10**
(`7.3.3 #11-winchester SMP`, crc **`0x25A28CD3`**, read from media
trailer `d3 8c a2 25`); region 1 sha256
**`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`**
(read from media @ raw `0x29000000`; changed from session 100's
`fe1037c2…` by the quiet readback image mounting the region-1 BusyBox
root read-write); `cheip5` hd3 rootfs with r10 modules (`/lib/modules/7.3.3`,
843 modules; old r9 tree backed up at `/root/modules-7.3.3-r9.bak`);
`/usr/bin/cheip-shell` Skia `exp9` (md5
`d041e4cc7710a59c1aad68de04e13039`); `/var/lib/cheip/shell.env`
(`91f750797bdc3d16288708e351608246`); `/usr/libexec/cheip/cheip-helper`
(`76d08652949b08b65703fe7574929525`); `wlan0` connected to TeleCentro-AW
(`192.168.0.232/24`); `BOOTCTR_FCTRY 0x31` read at this boot (the previous
boot read `0x1d`, wrote `0x32` with `PASS`, and the bootloader decremented to
`0x31`); battery Charging 93 %, 3.815 V (final read); SSH `172.16.42.1`,
gadget `1d6b:0104`, ACM `/dev/ttyACM0` present. Waydroid **Session
STOPPED**, Vendor MAINLINE (no Android app verified yet; deferred to next
session). **No restore is required.**

### Bench state at the session-101 close (measured from media/unit this session)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia OpenGL `exp9` live (`linuxkms-skia-opengl`, GPU); modules load with 0 `disagrees about version` lines |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, `0xA34B2C` = 10 701 612 B, LoadEnd `0x80B3432C`, chainloader 1000 B); media trailer last-4 `d3 8c a2 25` (LE `0x25A28CD3`); media read-back sha256 equals the host file |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`, read this session; changed from `fe1037c2…` because the quiet readback image boots mounted the region-1 BusyBox root rw) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; `/root/modules-7.3.3-r9.bak` added; r5/r8 backups still present); shell exp9, Skia `shell.env`, patched helper, hosts/apk-repositories/update.json and Waydroid Lineage 20 state from session 100 unchanged |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`, 1.748 s).  The previous boot read `0x1d` and performed the boot-time write: `writing 0x1d -> 0x32 (RPMB counter 13112)` → `PASS - BOOTCTR_FCTRY = 0x32` (1.762–1.918 s); the bootloader then decremented to `0x31`.  The boot before that read `0x1e` (no write) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net / console | SSH `172.16.42.1` (host `enp8s0f3u1i2` has `172.16.42.2/24`); gadget `1d6b:0104`; ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | Charging, 93 %, `POWER_SUPPLY_VOLTAGE_NOW=3815000` µV (3.815 V) |
| device files | `/tmp/pbrpmb` = pinned build md5 `8ecbb2ab83a240242f378b3bdf099055`; `/tmp/ringdump`; `/root/{cheip-shell.femtovg-s99.bak,cheip-shell.exp8.bak,cheip-helper.pre100.bak,cheip-helper.pre042.bak,hosts.pre100.bak,apk-repositories.pre100.bak,modules-7.3.3-r5.bak,modules-7.3.3-r8.bak,modules-7.3.3-r9.bak}`; session-100 `/etc/hosts`, `/etc/apk/repositories`, `/etc/cheip/update.json`, `/var/lib/waydroid/`, `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` unchanged |
| Waydroid | images Lineage 20 lines from session 100 remain; `waydroid status`: **Session STOPPED**, Vendor MAINLINE; `/dev/binder` absent at the wrap-up read; no Android app verified |

**No restore is needed.** Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img`
(crc `0x7D4912E9`) with `/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`);
r5 `imgpmb5` (`0x8A551A42`); the quiet readback image
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`).

## Goal of this session

HANDOFF §3: capture and explain the post-flash boot stall (plain reboot A/B,
controlled flash capture, bisect, early breadcrumb), then verify an Android
Store app install/launch end-to-end.  The operator deferred the Android check
to the next session and asked for the top-up fix to be rebuilt with pmbootstrap
and verified.

## Confirmed (measured, read in a file, or seen on the bench)

* **Plain `reboot -f` reproduced the stall with no flash (r9).** After a long
  running r9 boot (uptime 4809 s) a plain `reboot -f` froze at the two Tux
  logos; the unit self-reset and looped.  The USB timeline showed only
  `0fca:0001` bootrom windows, no gadget, for the hang cycles.  So the stall
  is not flash-specific.  (Session bench; `local/work/build96/session101/`.)
* **The hung r9 boot's log was recovered from the persistent DEBUG_LL ring
  (0x90000000) after flashing the quiet readback image.** It reached `/init`
  at 1.439 s, `gadget_setup` bound ACM+RNDIS at 1.448–1.450 s, then stopped at
  `random: pbrpmb: uninitialized urandom read (16 bytes read)` at 1.759796 s —
  inside `/pbrpmb`'s first `read_value` (the second nonce read never came).  The
  kernel had already logged `PlayBook WDT2: pet every 10s (58.6 s window)` at
  0.444122 s.  (Capture `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`;
  raw ring dumps `local/work/build96/session101/`; quiet ring header
  `count=46581 index=14069 prev=(46531,14019) prevprev=(46481,13969)`.)
* **A hung r8 boot's log (`#9-winchester`) ends after the second nonce read** at
  1.732452 s (r8 log length 46 690 chars; ring header `count=255824
  index=28240 prev=(255774,28190) prevprev=(209084,14012)`), i.e. both
  `read_value` calls end at the same RPMB-read + monitor-unseal sequence.
  (`r8_prev_tail.log` in `local/work/build96/session101/`.)
* **The stall is intermittent and not tied to the r8/r9 config additions.**
  r7 (`#8-winchester`) booted cleanly on one flash, hung at the Tux logos on a
  second flash, and booted again after the self-reset.  r8 reached the rootfs
  gadget (`1d6b:0104`) on one flash then reset, and later hung at pbrpmb.  The
  Kconfig *option* delta r7→r9 from r7's live `/proc/config.gz` is the eight
  session-100 options (`PSI`, `CGROUP_PIDS`, `CPUSETS`, `VETH`,
  `ANDROID_BINDER_IPC`, `ANDROID_BINDERFS`, `FUSE_FS`,
  `NETFILTER_XT_TARGET_CHECKSUM`); `USER_NS=y` is already in r7; the rest of
  the two configs' diff is compiler/version and build-path metadata.
  (`local/work/build96/session101/config_r7.txt`.)
* **CPU-1 monitor SMC hang reproduced on demand (r7).** With the old
  initramfs `pbrpmb` pushed to `/tmp`, `taskset -c 0 /tmp/pbrpmb blockscan 0x3a
  0x3a` succeeded (`HIT block 0x3a 'BOOTCTR_FCTRY'@196 data=2100000000000000`),
  while `taskset -c 1 /tmp/pbrpmb blockscan 0x3a 0x3a` froze the whole unit
  (no USB/ACM/timers, WDT2 reset).  `counter` and `read 0x3a` (MMC RPMB only,
  no `/dev/pbunseal`) succeeded on **both** CPU 0 and CPU 1.  So the trigger is
  the secure-monitor SMC call (`pb_smc`, via `/dev/pbseal`/`/dev/pbunseal`)
  from CPU 1, not the MMC RPMB read and not the gadget bind.  (Same capture.)
* **QNX pins its monitor users to CPU 0.** `trustzone-omap4` decodes to
  `ThreadCtl(_NTO_TCTL_RUNMASK = 6, {1})` pinning to CPU 0 (report 107 §2);
  `local/proprietary/dumped4869ifs/proc/boot/rpmb-omap4` carries the same
  runmask code (`"RPMB resmgr: can't set runmask, err %d"`) though its mask
  argument was not decoded.
* **Disabling the topup confirms it is the boot-stall path.** A local
  r9-equivalent build (pristine 7.3.3 + patches 0001–0010 + r9 config;
  `arm-linux-gcc` Buildroot 14.3) with `topup_try()` replaced by a kmsg marker
  (`local/work/build101/img/kernel.img`, CRC `0x1D16EF5E`) completed **6/6**
  plain `reboot -f` cycles to SSH in 31–33 s, with no `pbrpmb` log.
  (`reboot_cycles_test2.log`.)
* **Pinning `pbrpmb` to CPU 0 fixes it while the top-up stays enabled.** Added
  `pin_cpu0()` to tracked `initramfs/rpmb.c` (`#include <sched.h>`;
  `sched_setaffinity(0, {0})` at the start of `main()` before any command/SMC).
  Rebuilt `initramfs/root/pbrpmb` static (md5
  `8ecbb2ab83a240242f378b3bdf099055`, +140 B).  The local test image
  (`local/work/build101/img2/kernel.img`, CRC `0x7D4AFF4E`, topup re-enabled)
  completed **6/6** plain reboots in 32–33 s, with `pbrpmb: topup: BOOTCTR_FCTRY
  ... = 24/23/22/21/20/1f000000` each boot (`0x1f` no write);
  `taskset -c 1 /tmp/pbrpmb pairtest` and `taskset -c 1 /tmp/pbrpmb blockscan
  0x3a 0x3a` both completed with no hang and no `sched_setaffinity` klog
  warning (launching from CPU 1 was moved to CPU 0 by the pin).  (`reboot_cycles_fix.log`.)
* **Proper pmbootstrap r10 built and validated.** Repacked
  `initramfs-root.tar.xz` (sha512
  `b3292b71d55987f4c4534718736ac547489d4ee7f299ec3819fedeb03c965db63cca004cb22cd8b397a61048f196368e35f89d9a5ed06aeaf81b93f685470297`),
  bumped `APKBUILD` `pkgrel=9→10` and its sha512sums, ran
  `run-build-linux.sh` → `linux-blackberry-playbook-7.3.3-r10.apk` (sha256
  `042715db3774c98214c9d6e2cbd855fe9840193de99aed1594a1f7149b32bc8b`);
  wrapped `local/work/build96/imgpmb10/kernel.img` (CRC `0x25A28CD3`, sha256
  `7d07111f…`, 10 701 612 B); installed the r10 module tree (843 modules,
  `depmod -a 7.3.3`) and flashed region 0 at block `0x825` (one bootrom
  attempt).  Boot `#11-winchester`: zero `disagrees about version` lines,
  `pvrsrvkm_omap4_sgx540_120`, `wlcore`, `snd_soc_wm8994` loaded; pbrpmb topup
  logged.  Reboot 1 read `0x1e` (no write); reboot 2 read `0x1d` → wrote
  `0x32` at RPMB counter 13112 → `PASS - BOOTCTR_FCTRY = 0x32`; reboot 3 read
  `0x31` (no write).  The full boot-time top-up read + sealed write path now
  works on CPU 0.
* **Media readback at the close:** region-0 trailer at raw `0x8B34B28` =
  `d3 8c a2 25` (`0x25A28CD3`); 10 701 612 B sha256 `7d07111f…` matches the host
  image; region-1 64 MiB @ `0x29000000` sha256 `3662f262…`.
* **Cleaned quiet-image state:** the quiet readback image `#79` booted with
  `maxcpus=1` (UP) and its `pbrpmb` top-up succeeded (`4.881 s`, `0x31 >=
  threshold`); `/tmp/ringdump` was pushed there and it mounts the region-1
  BusyBox root at `0x29000000` rw (which changed region 1's hash).

## Inferred (reasoning from evidence, not directly measured)

* **The post-flash stall is the same CPU-1 SMC hang in `/pbrpmb`.** The hung
  boot log stops inside `pbrpmb`'s `read_value`; the topup path is the only
  SMC user in the initramfs userspace; disabling topup gives 6/6 boots;
  pinning pbrpmb gives 6/6
  boots with topup working.  Strength: high (measured at each link).
* **Why it looked intermittent on r7/r8 and repeatable on r9:** the scheduler
  decides whether PID 1's forked `pbrpmb` lands on CPU 0 or CPU 1; boot timing
  and load (and the session-100 config changes) shift that.  When it lands on
  CPU 1, the monitor SMC hangs; the next boot usually lands on CPU 0.  Strength:
  moderate (matches all observed runs; the exact scheduler cause was not
  instrumented).
* **The WDT2 reset is recovery, not cause.** The hung kernel already disabled
  WDT2 at gic init and reprogrammed it to the 58.6 s window at 0.444 s; the
  freeze stops the pet timer/IRQs, so WDT2 resets at ~59 s and the unit loops
  until a boot lands on CPU 0 or `/init` tops up.  Strength: high (the ring log
  shows the 0.444 s reprogram; the observed reset period is ~60 s).
* **The monitor is CPU-0-only (or at least not safe from CPU 1).** QNX's
  `trustzone-omap4` pins to CPU 0 (`ThreadCtl RUNMASK {1}`) and `rpmb-omap4`
  carries the same runmask code; our direct measurement is CPU 0 works /
  CPU 1 hangs.  Strength: high empirically; the secure-world mechanism
  (monitor per-core state/stack) is not otherwise probed.
* **The quiet image's occasional hang (operator observation) is not the CPU-1
  path** — it runs with `maxcpus=1` and `/sys/devices/system/cpu/online = 0`
  (`nproc` 1), so CPU 1 cannot execute user code.  It may be a different
  intermittent fault (e.g. the eMMC busy/stall or its old kernel) and remains
  open.  Strength: the online-cpu fact is measured; the attribution is open.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"The stall is the 7.8125 s bootloader WDT2 window / decompression is too
  slow."** Disproved by the ring: the kernel logged the WDT2 reprogram to the
  58.6 s window at 0.444 s and reached `/init` at 1.439 s; the freeze is at
  1.759 s.  A chainloader WDT2 write is also forbidden by trap 322; the kernel
  patch 0009 already handles disabling/reprogramming.
* **"It started with the r8/r9 Waydroid config options."** Disproved by r7
  hanging on a flash boot too (r7 has none of the eight options; its live
  `/proc/config.gz` diff is exactly those eight).  The options may change the
  probability, not the mechanism.
* **"The hang is the eMMC RPMB read, or the gadget/MUSB bind."** Disproved by
  the CPU matrix: `counter`/`read` (MMC) work on CPU 0 and CPU 1; `blockscan`
  (adds monitor unseal) works on CPU 0 and freezes from CPU 1.  r9's log also
  shows `twl6030_usb` deferring at 0.784 s and succeeding at 0.967 s
  (`Initialized TWL6030 USB module`), so the old dangling-comparator mechanism
  is not active here.
* **"Disable the top-up as the fix."** It does make boots reliable (6/6), but
  loses the counter top-up; the fix is the CPU-0 pin with top-up enabled.
* **"A direct local kernel build with `arm-linux-gcc` is drop-in for the
  unit."** The local Buildroot-gcc r9-config image (`build101`, #1/#2) booted
  and ran the test, but hd3's pmbootstrap r9 modules failed with `disagrees
  about version of symbol ...` (different compiler/preprocessor → different
  genksyms CRCs; also `olddefconfig` resolved some new Kconfig lines).  Use
  pmbootstrap for the unit's kernel.
* **"The persistent ring is only the current/previous boot's header."** The
  ring page `0x90000000` holds the real hung boot log (reconstructed from the
  `RHND` handoff backwards), while the `0x88000000` mirror was overwritten by
  the quiet image's own `rlog`/chainloader and must not be read as the hung
  boot's log.

## Unknown / open questions

* **Quiet readback image occasionally hangs (operator).** It runs UP
  (`maxcpus=1`), so the CPU-1 SMC path cannot explain it.  Settle with: a
  reproduction and capture (quiet has no printk-to-ring; use ACM/console or a
  modified quiet kernel), then check whether it is the eMMC busy stall, its old
  `pbrpmb` path on CPU 0, or something else.
* **Should the kernel/pbmon enforce the CPU-0 rule rather than userspace?**
  Currently only `pbrpmb` pins itself (`sched_setaffinity`).  A future caller of
  `/dev/pbseal`/`/dev/pbunseal` (or a kernel-side SMC user scheduled on CPU 1)
  could still hang.  Settle with: a kernel-side check/affinity in `pbmon` or an
  `omap_smc` wrapper, plus a decision on whether any other SMC path can run on
  CPU 1.
* **Android Store app install/launch end-to-end** with Waydroid and Lineage 20
  (Session STOPPED, IP UNKNOWN at the session-101 close): next session's one
  job.  Settle with: start session/container, `waydroid status`,
  `lxc-attach getprop sys.boot_completed`, Store Android app install and
  launch, network + IME check, and the GPU (`ro.hardware.egl = mesa` vs the
  helper's SwiftShader fallback `/var/lib/cheip/android-soft`).
* **Carried open:** `cheip-shell` 0.6.42-r2 apk; console intermittent SIGSEGV
  (trap 516); browser speed; 60 fps pacing; QNX capture (buttons/accel/mag);
  NM autoconnect; upstream gaps (`dtbs_check`, `site/devices.json`,
  `install.json`, WM8994 `ucm/`); `7a-cpu`, `7a-affinity`, `7a-usb`, `7a-gem`,
  `7a-dpms`, `7a-mem`.

## Superseded / uncertain

* **Session-100 "post-flash boot stall cause unknown (bootloader/USB/eMMC/
  driver)"** — superseded: the stall is the monitor SMC hang in `/init`'s
  `pbrpmb` top-up, fixed by pinning `pbrpmb` to CPU 0 in r10 (trap 515 closed;
  new trap 518).
* **Session-100/r8-r9 "the stall started with the r8/r9 config"** — not the
  cause: r7 (no Waydroid options) hangs too; the config delta only shifts timing
  probability.
* **Operator's decompression/WDT2 hypothesis** — disproved by the ring timing
  above; WDT2 is the reset recovery.
* **Session-100 `region 1` sha256 `fe1037c2…`** — updated this session to
  `3662f262…` (the quiet readback boots mounted region 1 rw); not a regression.

## Artefacts produced

* Tracked: `initramfs/rpmb.c` (`pin_cpu0()` + `<sched.h>`); capture
  `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`;
  `docs/captures/README.md` entry; pmaports
  `linux-blackberry-playbook` `APKBUILD` (`pkgrel=10`, new initramfs sha512) and
  repacked `initramfs-root.tar.xz` (gitignored); `initramfs/root/pbrpmb`
  rebuilt (gitignored, md5 `8ecbb2ab…`).
* Local (gitignored): `local/work/build96/imgpmb10/kernel.img` (CRC
  `0x25A28CD3`, sha256 `7d07111f…`); `local/work/nura/work/packages/edge/armv7/linux-blackberry-playbook-7.3.3-r10.apk`
  (sha256 `042715db…`); `local/work/build101/` (local test tree, `img/kernel.img`
  CRC `0x1D16EF5E` topup-off, `img2/kernel.img` CRC `0x7D4AFF4E` pinned,
  `r10root/` extracted apk); `local/work/build96/session101/` (raw ring dumps
  `ring_quiet.bin`, `ring_after_r8.bin`, `ring_after_cpu1.bin`, decoded logs
  `r9_hung.log`, `r8_prev_tail.log`, `config_r7.txt`, flash/reboot logs).
* Unit: `/lib/modules/7.3.3` = r10 modules (843); `/root/modules-7.3.3-r9.bak`;
  `/tmp/pbrpmb` pinned (`8ecbb2ab…`); `/tmp/ringdump`.
