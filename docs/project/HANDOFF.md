# Handoff — session 105 (absolute) → session 106

Self-contained.  **A paste-ready kickoff prompt is at the end (§8).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 106 = Linux-era 100**, written at the
session-105 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 105, one line each:** the sequential-read A/B is done — the gap is
> the PL310 `PREFETCH_CTRL` offset (reference **5** vs Linux **0**); QNX sets
> it through the **PPA L2 POR service `0x23`** (the HLOS `0x113` call leaves
> `0xF60` at 0); patch `0011` reproduces it on Linux and the 64 MiB read arm
> moves 0.16 → **0.35–0.36 GB/s** (matching QNX 0.35–0.44); QNX page size is
> 4096 (TLB/page-size hypothesis dead); hd3 was restored and verified
> file-for-file.

> **NEXT DIRECTION (operator, session-105 close): do not rely on an hd3 backup;
> rebuild the hd3 rootfs image correctly instead.**  The restored tree verifies
> file-for-file and is back to 4.9 GB after removing the 2.4 GB restore tar, but
> it came from a tar restore whose BusyBox extraction dropped symlinks/hardlinks
> until repaired.  See §3 and DECISIONS §162.

## 0. Documents to follow (read these first)

* This repo: `docs/project/STATE.md`, `docs/project/SAFETY.md`,
  `docs/project/ROADMAP.md` (item `7a-hd3-image` and the open 7a items),
  `docs/project/KNOWN-ISSUES.md` traps 523–535,
  `docs/project/DECISIONS.md` §159–162,
  `docs/sessions/session-105.md` (this session's evidence) and
  `docs/sessions/session-104.md` (the prior state and the shuffle-bias fix).
* Reports: `300` (GPU/UI), `301` (memory/storage), `263` §4b (EMIF/DDR values).
* Device matrix: `devices/blackberry-playbook/device.json`.
* Kernel build/flash: `docs/project/KERNEL-PORT.md`,
  `docs/project/DEVELOPMENT.md` §3–4; kernel package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`;
  session build runner `local/work/build105/run-build-linux.sh`.
* Reference-oracle procedure: session 105 note "Reference oracle boot" and
  `docs/project/DEVELOPMENT.md` §2/§7 (minimal oracle is QCONN-on-9090, not SSH).

## 1. Bench state at the session-105 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #26-winchester SMP`** (r25), `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) (UI renderer carried from session 104, not re-checked here) |
| region 0 | crc **`0x80009960`** (r25 image `0xA34914` B; media trailer `60 99 00 80`; sha256 `f0531002fa7c1c135fbb85e1768e7a9b0ec6c18c296db4268824a1a61b6b5ded`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (unchanged) |
| hd3 | restored session-105 `cheip5` content (all 25,749 files/dirs + 1541 symlinks + 558 hardlinks verified); **4.9 GB used**; modules = r13 tree + r14 `twl4030-pwrbutton.ko`; only `/root/membw-linux` added as a bench file |
| `BOOTCTR_FCTRY` | **`0x2f`** at the last boot (`/init` tops up below `0x1e`) |
| `wlan0` | up, `192.168.0.232/24`, `-33 dBm` |
| net / console | **SSH `169.254.0.1`** (`tools/pbssh.sh`; dropbear on the live NCM `usb1`), host `169.254.0.2/16` + `172.16.42.2/24` on `enp8s0f3u1i2`; Cheip's own USB link is `172.16.42.1/24`; gadget `1d6b:0104`; ACM `/dev/ttyACM0` |
| panel / touch | panel connected; `cheip-shell` running; input `event0`–`event2` |
| battery | `bq27541-0` Full, 100 %, 4.017 V; `isl9519` + `twl6030_usb` Charging/online (4.56 V) |
| SGX/DRM | `dpll_per_ck` 768, `sgx_clk_mux` **307.2 MHz**; `pvrsrvkm` 1.17@4948957 |
| memory | `ddrphy_ck` 400, L3 200; PL310 `PREFETCH_CTRL` **`0x5`**, `AUX_CTRL 0x1e470000`; 64 MiB read **0.35–0.36 GB/s** (was 0.16), PLD sweep 0.45–0.48; chase ~272 ns (64 MiB, fair shuffle) |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s sequential, ~870 random 4K IOPS |
| buttons | `gpio-keys` event1 (`KEY_VOLUMEDOWN/PLAYPAUSE/VOLUMEUP`), `twl4030_pwrbutton` event2 (`KEY_POWER`) |
| sensors | `bma150` IIO (`-45, 1, 233`, scale 0.002452), `mpu3050`, `hmc5883l` (`-x,-y,z`), `cm3217` |

**No restore is needed.**  The unit is on the r25 Linux image and boots.
Fallbacks (gitignored): `local/work/build105/r25/kernel.img` (`0x80009960`,
current), `local/work/build105/r24/kernel.img` (`0x3B21D3EA`), and
`local/work/build104/r23/kernel.img` (`0x655B2CCA`), r21 `0x3C311F04`, r20
`0xF0BC74AF`, r19 `0x214AE209`, r18 `0x609A85B8`, r16 `0x90D7E705`, r15
`0x31ED58E4`, r14 `0x3D374560`, r13 `0x6FCB616C`, r12 `0x35930518`, r11
`0xE7BCDFF2`, `kernel-r10-prev.img` (`0x25A28CD3`).

## 2. What session 105 established (do not re-derive)

* **The sequential-read gap is the PL310 prefetch offset.**  Reference QNX:
  `PREFETCH_CTRL 0x5` (6 lines ahead), `AUX 0x1e070000`, `TAG 0`, `DATA 0x111`,
  `POWER 0`, `CACHE_ID 0x410000c4`; 64 MiB read 0.35–0.44 GB/s; fair-shuffle
  chase 177/221 ns (4M/64M); pagesize 4096.  Linux before the fix: `PREFETCH_CTRL
  0`, read 0.16, chase 201/278 ns.  After the fix on Linux: `PREFETCH_CTRL 5`,
  read 0.35–0.36, PLD sweep 0.45–0.48, chase 200/272 ns.  **7a-mem closed.**
* **The HLOS monitor service `0x113` does not stick** on this device (it leaves
  `0xF60` at 0); the reference writes `PREFETCH_CTRL` through the **PPA L2 POR
  service `0x23`** (`OMAP4_PPA_L2_POR_INDEX`, param block `{1, value}`; the
  same shape as the HS path in `sleep44xx.S`).  Patch
  `0011-l2-prefetch-ppa.patch` routes `L310_PREFETCH_CTRL` through
  `omap_secure_dispatcher(0x23, 4, 1, val, 0, 0, 0)`; `&L2` sets
  `arm,prefetch-offset = <5>`.  **Never** write the PL310 directly from
  non-secure Linux (session 104 wedged the unit).
* **`pread(/dev/mem)` still returns `EFAULT` for MMIO, but `mmap(/dev/mem,
  PROT_READ, 0x48242000)` works** and reads the PL310 (`l2read.c`).  Use that
  for readback.
* **The kernel log ring buffer is 64 KiB (`CONFIG_LOG_BUF_SHIFT=16`)**; a noisy
  boot (gadget/wlcore) drops early L2C lines from `dmesg`.  A clean boot keeps
  them (`L2C-310 D prefetch enabled, offset 6 lines`).
* **The minimal 1917 oracle is QCONN on `169.254.0.1:9090`, not SSH** (port 22
  refused).  `tools/QCL.py put/exec/get` drives it; `/proc/boot` has
  `procnto-smp-instr`, `/accounts/devuser` has no `memdump3` (build
  `tools/memdump3.c` with the QNX toolchain and push it).
* **hd3 restore quirk:** BusyBox 1.38 `tar -xzf` on the 5.2 GB old-GNU archive
  left 435 symlinks (all at uncompressed offset ≥ 2,793,165,824 B) and 557/558
  hardlinks uncreated while extracting all regular files/dirs; recreate from
  the archive's link table and verify links.  The 2.4 GB restore tar raised
  `df` to 7.2 GB; deleting it left 4.9 GB, matching session 104.
* **Bench SSH is `169.254.0.1`, not `172.16.42.1`.**  Cheip's `cheip-usb`
  binds its own NCM gadget (`usb1`) and unbinds the initramfs RNDIS gadget
  (`usb0`), so dropbear bound by `pb-ssh.start` to `169.254.0.1` on `usb0`
  becomes unreachable; `172.16.42.1` is Cheip's own link.  The live root has
  `/usr/libexec/cheip/cheip-usb` patched to move `169.254.0.1/16` to the NCM
  interface (both normal and `files` rebind paths), verified across a reboot
  with `tools/pbssh.sh`.  A browser-driven OOM can also kill dropbear
  (`Out of memory: Killed process ... dropbear`); restart it from the ACM
  console or reboot.  Original script saved at
  `local/work/build105/cheip-usb.orig`; re-apply the delta if the Cheip
  package is upgraded or the image rebuilt (trap 536).

## 3. Next job — rebuild the hd3 rootfs image properly (operator direction)

Do **not** rely on an hd3 backup/restore (the restored tree is verified and
back to 4.9 GB, but a tar restore already dropped links once).  Build a fresh,
flasher-restorable ext4 rootfs image from the recipe (DECISIONS §74 for the
hd3 root design, §162 for this direction;
`rootfs-cheip5.img` was built by pmbootstrap from the pmaports device package
and the cheip packages, then modified live in sessions 100/104).  The existing
`tools/rebake_hd3.py` is a delta-on-old-base tool (session 71), not this
rebuild.  Capture the current intended content in the package config rather
than a tar overlay:

* base postmarketOS device package `devices/blackberry-playbook/APKBUILD` +
  `files/` (session 96), and the kernel package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (r25: 0001–0011, pkgrel 25, `#26-winchester`);
* cheip packages / shell: Skia `exp9` build, `shell.env`, the patched helper,
  `cheip-web` and the Waydroid Lineage 20 state (sessions 100–102; see
  `docs/sessions/session-100.md`…`session-104.md`);
* `/lib/modules/7.3.3` = the r13 module tree + r14 `twl4030-pwrbutton.ko`
  (or rebuild from the r25 apk; no config change since session 104, so
  `module_layout` is unchanged);
* the session-105 saved root is available locally
  (`local/work/build105/hd3-root-s105.tar.gz`) for content comparison, not as
  the way back.
Flash the resulting image to hd3 at loader block `0x4915` (raw `0x49000000`,
`SAFETY.md` §4); the way back is the pre-OS reflash.  Confirm the new image
carries only packaged content (the earlier 7.2 GB reading was the restore tar
itself, removed; the restored tree is 4.9 GB).

## 4. Full TO-DO list (operator-reviewed; updated session 105)

**A. GPU / desktop**
1. Paced Skia flushing — success: live panel, no ≥0.5 s transition freeze.
2. **7a-cheip-gl** glyph reproducer.
3. **7a-browser (Kumo/WebKit)** end-to-end (needs B5).
4. **7a-a2** heavy-redraw/frame-latency measurement; re-measure the GPU/UI
   gain at the 307.2 MHz SGX clock (session 104).

**B. Kernel / browser unblock**
5. **`CONFIG_USER_NS=y`** is done (session 100); browser opens but is slow.
6. **HW buttons DTS node** — DONE (session 104).
7. **`7a-hd3-image` — rebuild the hd3 rootfs image from the recipe** (operator,
   session 105; do not restore from a tar backup).  Replaces the session-105
   restore with a clean image carrying the current cheip/package/module set
   and no stale base files.  **Closes when** the rebuilt image boots from hd3
   unattended and `df` matches the package set.
8. **7a-mem — CLOSED (session 105)**: the sequential-read gap was the PL310
   `PREFETCH_CTRL` offset (0 vs 5), fixed via PPA `0x23` + patch `0011`;
   Linux now reads 0.35–0.36 GB/s.  Full record in `session-105.md`,
   DECISIONS §161, traps 533–535.

**C. Cheip-detection gaps**
9. Battery freeze (`smooth_battery` 2%/min + 2220 mAh Nokia profile).
10. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
11. Accel/rotate (BMA150 is now an IIO device, session 104; verify Cheip's
    auto-rotate end-to-end).
12. Magnetometer calibration (HMC5883L; reference config `-x,-y,z` now in the
    DTS, DSP cal record absent; BMA150 cal is NVRAM `0x282F`).

**D. Sensors/peripherals still missing**
13. Bluetooth controller open (stray H4 `0x30`, trap 250); ship
    l2cap/sco/rfcomm/hidp; LE enable if it exists.
14. Camera front+back, GPS, FM radio; suspend; smooth video.

**E. Wi-Fi**
15. **7a-wifi** NM autoconnect delay/offline tuning (closes <~30 s unattended).
16. Bad-window association soak.

**F. Packaging / upstreaming**
17. **cheip-shell 0.6.42 apk** from branch `playbook-0.6.42`.
18. Device-folder upstream gaps: `install.json`, `site/devices.json`,
    `kernel/*.config`, WM8994 `ucm/`.
19. **7a-port-clean** remainder: `dtbs_check`; **7a-cpu** supply/clamp (G19).
20. **7a-pkg** `pvr-dbmfix` APK.

**G. Kernel/platform debt**
21. **7a-cpu** CPU supply / 1.35 V OPPs + `twl6030_uv_to_vsel` clamp.
22. **7a-affinity** kernel PID-1 affinity fix.
23. **7a-usb** intermittent USB teardown (trap 337).
24. **7a-gem** GEM growth unexplained.
25. **7a-dpms** power-button DPMS binding decision.
26. eMMC WRITE-busy stall cause.
27. Touch power/reset GPIOs for cold boots.
28. **Graceful `reboot` is slow** on the loop root — find out why; `reboot -f`
    also hung once (session 104), use SysRq-b.
29. **Cortex-A9 ACTLR / AUX bit22 compare** (optional follow-up from session
    105): ACTLR values were not captured on the reference; Linux AUX is
    `0x1e470000` vs reference `0x1e070000` (bit 22).  The read gap is closed,
    so this is informational.
30. **`local/` cleanup** (operator, session 105): the gitignored payload is
    large and holds stale build trees/logs (`build96` etc.).

**H. Reference captures**
31. **DONE (session 103)** — the live TabletOS capture; session-105 adds the
    PL310 `PREFETCH_CTRL=5`/`POWER_CTRL=0`.  Remaining follow-ups: MPU3050
    register reads return 0; `nvram get_record_count`'s two numbers; SGX
    clkctrl module-state discrepancy.

**I. Parked (do not start without operator)**
32. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx` stack
    (DECISIONS §140).

## 5. What could not be verified

* **Cortex-A9 ACTLR was not captured on the reference.**  On Linux,
  `l2c310_starting_cpu` (which would set ACTLR bits 1–3) is registered only when
  AUX `FULL_LINE_ZERO` (bit 0) is set; AUX reads `0x1e470000` (bit 0 clear), so
  Linux likely runs with only the `__v7_ca9mp_setup` bits 0/6.  This is
  inferred, not measured, and was not needed: the prefetch offset closed the
  read gap.
* **AUX shared-override bit 22** (`0x1e470000` Linux vs `0x1e070000`
  reference): not tested; likely no effect on the read arm.
* **Residual QNX-vs-Linux differences** after the fix (C-read 0.44 vs 0.36;
  thread scaling 0.55 vs 0.35; chase 177/221 vs 200/272 ns): likely
  codegen/toolchain/scheduling; the asm arms agree.
* **hd3 restore**: the restored tree is verified and back to 4.9 GB after
  deleting the restore tar; rebuilding the image from the recipe is the next
  item (`7a-hd3-image`), not a hand cleanup.
* **Whether the r25 image rebuilds byte-identically from the canonical series**:
  the canonical 0001 patch differs from the r25 build only by a DTS comment
  (DTB comments are stripped); 0011 is byte-identical.  A final clean rebuild
  is the next session's call.
* Carried: Cheip auto-rotate end-to-end, Android Store/Waydroid crash,
  console intermittent SIGSEGV (trap 516), `l3_noc` warning from `ti_sysc_idle`,
  quiet-readback hang, 60 fps Skia pacing, `cheip-shell` 0.6.42-r2 apk, NM
  autoconnect, upstream packaging gaps.

## 6. Bench procedure (short)

* SSH `root@172.16.42.1` (project key `local/secrets/rsa`; host
  `172.16.42.2/24` on `enp8s0f3u1i2`).  ACM is `/dev/ttyACM0` (root shell;
  `chmod 666` via pkexec when needed).
* Reference oracle boot: `tools/bbusb.py flash --signed
  local/work/build103/oracle-set.signed --from-bootrom --password 0000 --apply`
  then reset; it serves **QCONN 9090** (`tools/QCL.py`), not SSH.  Reset from
  the oracle with `tools/QCL.py exec /proc/boot/shutdown -S reboot`.  Restore
  with `local/work/build103/restore-linux.signed` then the saved root **only
  if** no rebuilt hd3 image is available (prefer the rebuild; the tar restore
  loses links unless repaired).
* **Reset: `echo b > /proc/sysrq-trigger`** (plain `reboot -f` hung in session
  104).  Never `sync` on the eMMC.
* Flash region 0 (from a booted Linux image): start
  `python3 tools/bbusb.py flash --component boot/chainloader/kernel.img --dest-block 0x825 --from-bootrom --password 0000 --apply`
  in the background **immediately before** the reset; the bootrom window is
  60 s.
* Build: kernel package builds with
  `pkexec local/work/build105/run-build-linux.sh` (~5–8 min cached); extract the
  apk to a build directory, wrap with
  `ZIMAGE=…/boot/vmlinuz DTB=…/boot/dtbs/ti/omap/omap4-winchester.dtb python3 tools/build_kernel_image.py`,
  flash the component at block `0x825` (or `bbusb.py flash --component` from a
  booted image).
* Power: read **both** gauges — `bq27541-0` (`status`, `capacity`,
  `voltage_now`) and `isl9519`/`twl6030_usb` (`status`, `online`,
  `voltage_now`).
* Read media state **read-only** via Python on `/dev/mmcblk1`: region 0 at
  raw `0x8100000` (trailer at `0x8100000 + len - 4`), region 1 is 64 MiB at
  raw `0x29000000`.  PL310 readback: `mmap(/dev/mem, PROT_READ, 0x48242000)`
  (pread fails `EFAULT`).

## 7. Safety (unchanged)

Agent never writes RPMB; NVRAM read-only; one variable per boot; no `sync` on
the eMMC; never run the monitor SMC on CPU 1; never write EMIF/DMM/DPLL
registers on the reference (read only); **never write PL310 registers directly
from non-secure Linux** (session 104 wedged the unit) — use the PPA `0x23` path
through the kernel.  Read `SAFETY.md` before any write.

## 8. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 106 (absolute; Linux-era 100)

Workspace: this repository (git checkout).  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, SAFETY.md, STATE.md,
docs/sessions/session-105.md and session-104.md, traps 523-535,
DECISIONS 159-162, reports 300/301/263 section 4b, devices/blackberry-playbook/
device.json.

WHERE IT STANDS.  Linux 7.3.3 #26-winchester (r25, crc 0x80009960) on
region 0, region 1 3662f262..., hd3 restored cheip5 content (4.9 GB used),
BOOTCTR 0x2f, battery Full 100%, WiFi 192.168.0.232, SSH 172.16.42.1.  Session
105 closed 7a-mem: QNX reads 0.35-0.44 GB/s with PL310 PREFETCH_CTRL=5
(written via the PPA L2 POR service 0x23, not the HLOS 0x113 service, which
leaves 0xF60=0); patch 0011 + arm,prefetch-offset=<5> reproduces it on Linux
and Linux now reads 0.35-0.36 GB/s.  QNX pagesize is 4096.  The shuffle is
fixed (xorshift32; fingerprints match both OSes).

THE NEXT JOB (operator direction): rebuild the hd3 rootfs image correctly
instead of relying on a tar backup restore (ROADMAP 7a-hd3-image, DECISIONS
162).  Then continue the open 7a items.

BENCH: SSH root@172.16.42.1 (host 172.16.42.2/24 on enp8s0f3u1i2); reset
with SysRq-b (reboot -f hung); flash region 0 at block 0x825 via
tools/bbusb.py --from-bootrom --password 0000.  Reference oracle is minimal
1917 QCONN on 9090 (tools/QCL.py), not SSH.

SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC; never run the monitor SMC on CPU 1; never write
EMIF/DMM/DPLL on the reference; never write PL310 registers directly from
Linux.

DO NOT: deploy SLINT_SKIA_NO_FLUSH; re-enable SLINT_SKIA_FORCE_PARTIAL or
SLINT_SKIA_TILE_BANDS; stop tinydm-equivalents/shell without asking;
unbind pvrsrvkm live; use /tmp for build trees; judge Wi-Fi in seconds;
write WDT2 from the chainloader; flip the browser GPU pref (DECISIONS 157);
rely on an hd3 tar backup.

WRAP-UP: operator decides stop; record bench state from media, write the
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS, verify
tools/docs_audit.py + tools/tests/test_offline.py, commit privately and
publish the snapshot (REPO-MANAGEMENT.md).
```
