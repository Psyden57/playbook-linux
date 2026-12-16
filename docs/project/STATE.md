# Current state

## Current state — 2026-12-15 (session 101 close: post-flash boot stall root-caused and fixed — CPU-1 monitor SMC hang; pbrpmb pinned to CPU 0, r10 top-up verified; GPU/UI performance investigation next)

**The post-flash boot stall is solved (session 101).** The hang at the two Tux
logos with a frozen cursor and no USB is the boot-time `/init` → `/pbrpmb`
top-up calling the secure-monitor SMC transform (`/dev/pbunseal`) on CPU 1:
the monitor SMC from CPU 1 freezes the whole non-secure world (no timers/USB;
WDT2 resets it after its 58.6 s window).  The hung r9 ring log ends inside
`/pbrpmb`'s first `read_value` after `random: pbrpmb: uninitialized urandom
read` (1.759796 s; `/init` ran at 1.439 s and WDT2 was already reprogrammed at
0.444 s).  On r7, `pbrpmb blockscan` (MMC read + SMC unseal) succeeds pinned to
CPU 0 and freezes the unit pinned to CPU 1; `counter`/`read` (MMC only) succeed
on both.  QNX pins its monitor users to CPU 0 (`trustzone-omap4` decodes to
`ThreadCtl(RUNMASK, {1})`; `rpmb-omap4` carries the same runmask code), which
is why the reference never hits this.  Fix: `initramfs/rpmb.c`
now calls `sched_setaffinity(0, {0})` at the start of `main()` before any
monitor call.  R10 (`#11-winchester`, crc `0x25A28CD3`) is built with
pmbootstrap, flashed and validated: modules load (0 `disagrees about version`),
the top-up completed on every boot, and the automatic sealed write path was
exercised (`0x1d -> 0x32`, RPMB counter 13112, `PASS`), followed by a boot
reading `0x31 >= threshold 0x1e, no write`.

**The clean stack works (session 100 state).** r10 kernel + `cheip5` rootfs on
hd3; Skia OpenGL on GPU is the live renderer (`cheip-shell-exp9` md5
`d041e4cc…`, ALPHA8 workaround; operator-verified smooth, ~32 fps main /
20–28 fps Settings); `CONFIG_USER_NS=y` + `MS_MOVE` switch_root init makes
bwrap/browser work (slow); Store Linux installs fixed (`apk info -e` helper);
the OTA block was narrowed so the Store Android catalog works; Waydroid
kernel options enabled with Lineage 20 images initialised.

**The GPU/UI performance gap is the next job (operator, session-101 close).**
The SGX540 composites a full frame in 0.4–1.4 ms, but the closed DDK charges
~0.16 ms per draw, the Skia shell is paced at ~32 fps, the browser is very
slow and the SGX core clock/OPP under Linux is unmeasured; the reference UI
runs at 60 fps.  Plan: measure the SGX OPP Linux vs reference, run the same
GLES workload on both if possible, profile Cheip Web (CPU vs GPU), and check
whether the 2D game under Waydroid is GPU or SwiftShader (HANDOFF §3).
**Android verification follows (HANDOFF §3b).** `waydroid status` at the
session-101 close: **Session STOPPED**, Vendor MAINLINE (the images/init from
session 100 remain; `/dev/binder` absent at the wrap-up read).  No Android
Store app has been verified installed/launched yet.  `cheip-shell` 0.6.42-r2
apk, QNX capture (buttons/accel/magnetometer), NM autoconnect, console SIGSEGV
and upstream gaps remain queued.  A quiet-readback-image hang observed by the
operator has no CPU-1 path (`maxcpus=1`) and remains open/low priority.

**Bench at the session-101 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip` stack; shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); modules load cleanly (843 modules) |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, 10 701 612 B = `0xA34B2C`, LoadEnd `0x80B3432C`, chainloader 1000 B); media trailer last-4 `d3 8c a2 25`; media read-back sha256 equals the host file |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; changed from session 100's `fe1037c2…` by quiet readback-image boots mounting the region-1 BusyBox root rw) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9, Skia `shell.env`, patched helper, `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`).  The previous boot read `0x1d`, wrote `0x32` (`RPMB counter 13112`, `PASS`), and the bootloader decremented to `0x31`; the boot before read `0x1e` (no write) |
| `wlan0` | **connected** to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | Charging, 93 %, 3.815 V (`POWER_SUPPLY_VOLTAGE_NOW=3815000`, final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak`, `/root/cheip-helper.pre042.bak`); `/etc/hosts` / `/etc/apk/repositories` backups `/root/hosts.pre100.bak`, `/root/apk-repositories.pre100.bak`; `/etc/cheip/update.json` manifest dead localhost; FPS pref `"fps":"0"`; `/tmp/pbrpmb` pinned build md5 `8ecbb2ab83a240242f378b3bdf099055`; `/tmp/ringdump`; test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |
| Waydroid | Lineage 20 images (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B; session 100); at the close `waydroid status`: **Session STOPPED**, Vendor MAINLINE; `/dev/binder` absent at the wrap-up read; **no Android app verified installed/launched yet** |

**No restore is needed.** The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8/kernel.img` (`0xC124A125`); r5
`imgpmb5/kernel.img` (`0x8A551A42`); quiet readback
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`); FemtoVG backups above.

**Next step:** verify an Android Store app install/launch end-to-end on
Waydroid (start session/container, `waydroid status`, `lxc-attach getprop
sys.boot_completed`, Store Android install/launch, network + IME, GPU vs
SwiftShader), then the carried queue (`cheip-shell` 0.6.42-r2 apk, QNX capture,
NM autoconnect, console SIGSEGV, browser speed, 60 fps, upstream gaps).

> **Session 101 update (2026-12-15):** post-flash boot stall root-caused to the
> monitor SMC from CPU 1 hanging `/init`'s `pbrpmb` top-up; `pbrpmb` now pins
> itself to CPU 0; r10 built and validated with top-up read + sealed write
> PASS.  Android Store verification deferred to session 102.  Details:
> `docs/sessions/session-101.md`, trap 518, DECISIONS §156,
> `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`.
