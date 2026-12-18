# Roadmap history — closed and parked items

Archived from `docs/project/ROADMAP.md`.  The canonical roadmap keeps only the
open items, the parked pointer and the rules.

## 7a-mem — CLOSED (session 105)

* **(7a-mem) memory throughput: the latency "gap" was a benchmark artifact; the
  sequential-read A/B was the open question** (report 263 §4b, report 301,
  sessions 103/104).  Linux (`tools/bench/membw.c`, 1008 MHz) read 0.16 GB/s
  for every load form (0.5 with software prefetch), wrote ~2 GB/s, and had a
  fair-shuffle dependent-load latency of ~280 ns at 64 MiB; the reference QNX
  read 0.32–0.44 GB/s.  Session 104 showed the session-103 "47 ns" was QNX's
  `RAND_MAX = 32767` shuffle bias (trap 532); EMIF/DDR registers are identical
  (trap 531).

**Closed by (session 105):** the sequential-read difference is the PL310
`PREFETCH_CTRL` offset — the reference has `0x5` (6 lines ahead), Linux had
`0x0` (next line).  The HLOS monitor service `0x113` leaves `0xF60=0` on this
device; the reference writes it through the **PPA L2 POR service `0x23`**
(`OMAP4_PPA_L2_POR_INDEX`).  Patch `0011` routes `L310_PREFETCH_CTRL` through
`omap_secure_dispatcher(0x23, …)` and the DTS sets `arm,prefetch-offset = <5>`;
r25 reads back `PREF=0x5` and the 64 MiB read arm moves 0.16 → 0.35–0.36 GB/s,
matching QNX (0.35–0.44).  QNX page size is 4096 (TLB hypothesis dead);
Cortex-A9 ACTLR was not captured and not needed.  Details:
`docs/sessions/session-105.md`, DECISIONS §161, traps 533–535.

## Closed items 1–6

## 1. Force the complete QNX timing set as ONE experiment — **DONE, negative**

Forced together and read back: `DISPC_TIMING_H = 0x0890A113`,
`DISPC_DIVISOR = 0x00010002`, `DSI_VM_TIMING1 = 0x01079074`,
`DSI_CLK_CTRL = 0xA0346005` (the divisor/LP divisor required selecting the
reference's HSDIV mX = 6 as well, so the set stayed coherent).  Panel still
black.  Closed by report 124.

## 2. Compare and force the DSI PHY and PLL words — **DONE, byte-identical**

Only `CFG0/1/2` differed; substituted with QNX's `0B190D13`/`42040A22`/`B8800009`.
The PLL was then made exact too (`CFG1 = 0x14A5E8BE`, `CFG2 = 0x00056000`, REGM
756 / REGN 96 / mX 6, `PLL_STOPMODE` and CFG2 3:1 clear).  Closed by reports
124/127.

## 3. Question the LVDS mapping — **CLOSED, not a variable**

The reference *does* program the bridge (report 125), and its `LV_MX0003` …
`LV_MX2427` words are **identical to upstream's VESA-24 table**.  The mapping is
therefore not the difference between the reference and us.

## 3a. Confirm the bridge writes land — **DONE, and it was the HS clock**

The blocker was not the transport: the **DSI HS clock was never started**.  The
reference starts it with a null packet on **VC0 in command mode with
`MODE_SPEED = 1`** (`L1DSS_DSI1_lp_mode_start_DSI_QNX`, report 128); mainline
only ever sends that packet on VC1 in LP.  With it, `IDREG` reads
`0x00006500` over DSI and the reference's GPIO36 test passes 1/0/1/0.  Closed by
report 131, image `0x49A770D3`.

## 3b. ~~Get a clean frame on the panel~~ — **ACHIEVED 2026-10-29**

The panel shows a clean, stable image (solid colours, kernel console as text) on
image `0x8C146805` (the same source as `0x068C867F`, rebuilt from the moved
workspace).  Three defects, each necessary and each found by diffing
against a working TabletOS rather than by reasoning about undecoded registers:

1. **bridge delivery** — the DSI HS clock was never started (report 131);
2. **LVDS porches + TCON table at bring-up** — `VP_HTIM1/2` had the porches in
   the reserved top byte, and the Hitachi table was only sent by hand
   (report 132);
3. **the DISPC core clock** — the DSS functional clock was 48 MHz against a
   50.4 MHz pixel clock, so the controller could not service the stream
   (report 133).

**Follow-up (not blocking):** the rate-mismatch WARN is fixed and the real
96 MHz is recorded (report 142); making the DSS clock a clock-initialisation
property rather than a probe-time `clk_set_rate` remains optional polish
(report 133 §6, trap 45).

## 3c. ~~Settle the Hitachi TCON byte order~~ — **settled 2026-10-29**

High byte first (the reference's, `winch_lcdctl 0x1c51c`).  With the bridge
correctly programmed **both** orders drive the panel; low-first swaps
magenta↔green and inverts black↔white.  Recorded in
`docs/contradictions/111-vs-123-tcon-byte-order.md` (report 132 §8).

## 3d. ~~Fix the horizontal timing~~ — **the real bug was ours, 2026-10-29**

The session-13 "half frame" was withdrawn long ago.  The genuine horizontal
faults were the zeroed LVDS porches in our own bridge constants (report 132 §5)
and the DISPC core clock below the pixel clock (report 133).  Both fixed.

---

## 4. Userspace brightness control — **CLOSED 2026-11-06**

**Measured (session 27):** `write /sys/class/backlight/backlight/brightness 64`
moves LM3532 register **`0x74` from `0xFF` to `0x40`** — read back with `bl rd
0x74` — and back to `0xFF` at 255, and the panel visibly follows (operator).
The attribute is there from the initramfs, so the acceptance criterion is met
with no code change.

The path is `led-backlight` (`/sys/class/backlight/backlight`) over the LM3532
LED, which is why `/sys/class/leds/lm3532::backlight/brightness` returns
**`EBUSY`**: the LED core sets `LED_SYSFS_DISABLE` when a backlight consumer
owns it.  Correct behaviour, not a fault — use the backlight attribute.

**Left open (policy, not mechanism):** the default level (255, the boot state)
and whether `/init` should set one.

## 5. A root filesystem — **CLOSED 2026-11-06 (session 28)**

**Closed.**  The initramfs now mounts the region-1 ext4 **read-write**,
bind-mounts /dev//proc//sys, chroots and execs BusyBox `/sbin/init`; the unit
boots to a `sh -l` shell on `/dev/ttyGS0` from the eMMC root, `insmod`/
`modprobe` load a module from `/lib/modules/6.15.11`, and the way back to the
sealed 1917 IFS was flashed and verified (`BOOTCTR_FCTRY = 0x32`).  The image is
`local/images/rootfs-region1.ext4` (sha256 `e1ec2bf3…`) with kernel image
`0xAEDF68D0`; tools `tools/build_rootfs.py` + `rootfs/`.  The `hd3` cut-over is
**parked by the operator** (session 28), so this item closes on the region-1
root; the `hd3` repurpose, when it resumes, is a separate deliberate step.

Userspace in our own image is an initramfs, so every driver must be `=y` and
nothing can be tried without a rebuild (report 118 §11).
**Session 18 — region 1 is done.**  A 32 MiB ext4 root was written to **region
1** at raw `0x29000000` through the pre-OS `0xF7` loop (2055 frames), read back
byte-exactly, mounted read-only through a loop, and its `/init` ran (reports
139/140; image `0xFB3A9F5D`, root `0b87c29f…`).  The loader container trap is
55.  The next steps are a **real userland** in that root and the **hd3
cut-over**: overwrite `hd3` (the MCT type-`0x1C` partition, raw `0x49000000`,
~58 GiB) with our own ext4 — **no MCT edit is needed**; the loop exposes the full
~58.76 GiB (trap 58) — gated on the Linux `BOOTCTR_FCTRY` top-up (item 6).
`DECISIONS.md` §18 records the writable-eMMC decision.

**Status after session 17 (reports 134/135/136/138):** eMMC **reads** are proven
(an 11 MB image read back byte-exact), and the **write path is healthy** — an
`O_DIRECT` write gives 256 KiB multi-block `CMD25`s at 5.5–7.0 MB/s; trap 49's
"single 512-byte CMD25, 17–32 KB/s" was the console's tiny buffered writes plus
per-request printk to fbcon (report 136).  The remaining transport problem is
that the **ACM console** drains at ~134 KB/s and drops bytes when blasted, so it
cannot supply a multi-MB image; bulk images must go through the pre-OS `0xF7`
loop or QNX over the door (~4 MB/s).  The hd3 **FS-level shrink is dead**: a
smaller filesystem in the 58 GB partition is reformatted and reseeded at boot
(report 138; `rootfs.sh`'s format+seed path, and the base seed is unprovisioned),
so region 1 is the no-MCT home for a Linux root.  The read-only-mount policy is
resolved (operator-approved).  The free-space facts are unchanged:

* **region 0 is tight, but the 11.25 MB figure is unverified** — the Linux
  images built in session 27 are 11 505 896 B and flash and boot, and the
  flasher's gate only checks the MCT type-`0x1B` extents.
  **A compression path now exists for a QNX IFS** (`tools/bb10_ifs.py splice` +
  reseal; a booting 3.47 MB 1917 IFS, session 27 / report 175) — it does **not**
  apply to our chainloader image, which is not a QNX imagefs and would need a
  decompressing entry path.  Session 28 restored the **uncompressed** 1917 IFS
  (`b52195bb…`, 7.9 MB) as the media asset; the compressed one (`f14db207…`,
  3.47 MB) is the session-27 alternative.  Reclaiming the ~11 MB region-0
  budget for the Linux image therefore needs a decompressing entry path, not
  just `splice`;
* **region 1** — raw `0x28000000`, 512 MB, already partitioned and empty,
  inside the loader's allowed OS range, so an `0xF7` write at loader block
  `0x2815` needs **no MCT edit**;
* **`hd3`** — 58 GB, 2.3 GB used; shrinking it frees 50+ GB, but an FS-only
  shrink is **rejected** (a smaller FS is reformatted and reseeded at boot,
  report 138), so it needs an MCT/partition change and a backup of the live
  TabletOS root, which the sealed IFS does not provide.

The root-location decision is settled by the evidence: **region 1** (no MCT
edit).  The mount decision is **resolved and extended**: the operator approved
read-only eMMC/QNX6 mounts (session 17), and writable eMMC for **our own** data
(session 18) — so a read-only loop root at region 1 is allowed, and so is a
writable mount of our own ext4; a writable mount of QNX's filesystem is only for
the deliberate `hd3` repurpose (`SAFETY.md` §4/§6, `DECISIONS.md` §17/§18,
`docs/contradictions/safety-no-emmc-mount-vs-readonly-root.md`).

**Closes when:** the kernel mounts a real root filesystem from the eMMC
(region 1 first, at a Python-derived offset) and boots to a shell with modules
loadable, with the recovery path back to the sealed IFS verified.

## 6. RPMB / `BOOTCTR_FCTRY` from Linux — **CLOSED 2026-11-06**

Every factory/CRC boot spends one unit of budget, and today only a **booted
TabletOS** puts it back (the operator's startup script writes `0x32` and verifies it
by readback each time the reference OS starts). Once Linux is the normal OS,
nothing repairs it — and a wedged image reset-looping every ~7.8 s spends units
fast (`KNOWN-ISSUES.md` trap 33).

**Status after session 27: CLOSED — the top-up was performed from Linux.**
The operator ran the prepared frame (`pbrpmb write 0x3a yes`) on image
`0x2238D00A`: the block was unsealed, the four bytes patched to `0x32`,
re-sealed by the monitor, the seal round-trip checked, one type-3 frame sent,
the result read, and the read-back unsealed and printed `32 00 00 00`.  A full
read-only scan after the write still showed 512/512 frames authenticating and
107/107 blocks unsealing, and the restore boot to 2.1.0.1917 left
`BOOTCTR_FCTRY` reading `0x32` — the bootloader read and decremented that very
record on the way in, so both readers accept it.  Report 175 addendum.

The research half:  `pbmon` runs
`0x33` → `0x2F` (**the cipher**, 224 in/out, `dir 1` seals) → `0x33` → `0x2E`
(**the digest**, 224 → 32, tag gate) with digest key `seed[0:16]`, cipher key
the `0x33` preload `page+0x20` (16 bytes), and **no `0x31(id 1)`** (that call
breaks it — trap 89).  The captured block-0x3B pair round-trips exactly in both
directions and live block 0x43 satisfies `seal(P) == block`.  `blockscan` reads
the store from Linux: 512/512 frames authenticate, 107 blocks carry a valid tag
and all 107 unseal, and `BOOTCTR_FCTRY` is found at block `0x3A` (len 4; the
value read `0x2B` after seven factory boots).  Report 175, session-27 note.
The write itself is the operator's (`SAFETY.md` §6) and was executed the same
day; the CRNG has a seeding path for it (the console's `entropy` command,
trap 87).

**Status after session 26: the address map is corrected, and the
chainloader-reuses-the-bootloader route is out.**  Reports 150/151's code
addresses are `0x9000` too high (the arm9000 section is loaded at `0x80000000`
from media `0x9000`); the bootloader wipes its RPMB store state before the OS
jump (`[0x80025E78, 0x800517C4)`); and calling its mount from the chainloader
reset-loops the unit.  The next experiment is to re-open the Linux `pbmon` seal
with the corrected evidence — **domain 5** and the exact order
`0x31 -> 0x33 -> 0x2F -> 0x33 -> 0x2E` (report 173).

**Status after session 20: BLOCKED, and one unit was lost.**  The caller is solved
(identity physical addresses below `0xB0000000`; report 147) and the whole seal ABI
is accepted from Linux, but the transform does not reproduce the device's pair
(148), and the first write-back — a *captured, genuine* block, accepted by the
device — left the spare in the `0x5B` LED loop with no USB (149/153).  **No agent
writes RPMB** (`SAFETY.md` §6).  The reference was armed by the operator in
session 21 and now runs the sealed IFS; the open problem is the `0x2F` transform,
not the arming (`BOOT-CHAIN.md`, reports 147–157).

**Status after session 18 (superseded): feasible, and the read path is proven.**  Report 141
shows the RPMB key is **not** secure-world-only — the monitor receives the key
bytes by pointer, and the key is `f(seed)` of an in-image literal (or the CID) —
and `/dev/mmcblk1rpmb` is a pure 512-byte frame relay with no kernel keying.
`pbrpmb` proved the Linux read path (GET_WRITE_COUNTER = 4179, authenticated
READ_DATA, zero writes).  The last unknown is `f`; the next step is one read-only
extraction from a live QNX page (seed at `page+0x440`, key at `page+0x460`) or
the recovered `smc #1` ABI, then one verified `0x32` write.  The operator has
chosen Linux-only independence (`DECISIONS.md` §19).

**Status after session 19: the key is pinned, and the store is sealed.**  `f` is
known (frame key `dfeec0ce…2274`, block key `seed[0:16]`; report 143), so the
authenticated read path is understood.  But the 224-byte record block is
**encrypted on media by the secure monitor** (`0x2F`, reports 144), and a
plaintext patch is invalid (`DECISIONS.md` §20).  The monitor call from Linux was
implemented (`drivers/misc/pbmon.c`): the first hang was the monitor's DRAM bias
(`phys - 0x10000000`), and with it the call returns, but **every service
(`0x12`, `0x31`, `0x33`) answers `0xFF05`** — a global refusal (report 145).
Static RE (report 146) ruled out a registration/handshake, the domain `r2`, the
`op=1` derivation and `devb … crypto=enable`; the leading suspect is the
**command-page physical address (`r3`)**.  The next experiment is the `0x12`
address oracle.  Until the seal is reproduced, QNX's `/dev/rpmb` remains the only
proven writer.  Item 5's hd3 cut-over is therefore blocked behind item 6.

**Closed when (met):** a Linux boot cycle left `BOOTCTR_FCTRY` reading `0x32`
afterwards, with the verified one-write/readback shape (exactly 4 bytes, value
`0x32`, read first, write only on a mismatch, verify by readback).  The one
addition the transform work forced: the patched plaintext is **re-sealed by the
monitor**, never patched in ciphertext.

**Read first:** `SAFETY.md` §2. The accepted range is `1..0x32`; `0` and `> 0x32`
are a hard lock ("expired factory mode") with physical recovery only, not a
fallback to the product path; `0x32` is both ceiling and target; the write is
exactly 4 bytes at offset 0; and nothing is ever tested on the working unit.


## Parked item 8 (full notes)

## 8. A BB10 image on the PlayBook — **PARKED (operator, session 25 end)**

**Goal: boot BB10 on the PlayBook.**  Target: **Z10 10.3.03.2049 STL100-1**
(OMAP4470), supplied as components; the known-running
`10.0.09.1103-ROOT-winchester.signed` set is also in hand.  Session 25 analysed
both **read-only** (`BB10-PORT.md` §4b).  What that settled:

* both BB10 IFS images are plain **QNX imagefs** and the QNX 6.6 `dumpifs`
  reads them; both are `os_type = 4` (**product/ECDSA**, not CRC-sealed), so a
  PlayBook experiment needs our reseal to `os_type = 6` + CRC;
* the BB10 `/base` is the **`r-c-f-s` RCFS** container, not QNX6;
  `tools/rcfs_extract.py` now reads both images fully (11,911 files on the Z10);
* **the port is a platform-support problem**: the 10.3 IFS has only
  `*London*`/MSM branches, while 10.0.9.1103 still has **`*Winchester*`**
  (OMAP4430/4460, `graphics/omap4430`, `devpm-omap4.so`, `displayHAL-winchester`)
  — that branch is how BB10 ran on the PlayBook;
* containers differ: 10.0.9.1103 uses the **PlayBook deltas** (16/192/16640/…),
  the Z10 set is **V2-only**, which this loader rejects (trap 55);
* `/base` is gated by `rfs_validator` and mounted through `fs-rcfs.so` — the
  PlayBook shim has a direct BB10 analogue to prove later.

**Route chosen (operator, session 25): backport into 10.3** (`DECISIONS.md`
§22).  The surface is small and dependency-clean — the Manifest is
`local/work/bb10/backport-manifest.txt`; the IFS set is ~21 files plus
`librocket.so.1`, and the omap4430 graphics stack (26 files, carried in the IFS
so `/base` stays stock) — and every binary resolves against the 10.3 IFS
libraries.  The plan:

1. graft the 10.0.9.1103 `*Winchester*` block into 10.3's `ifs_variables.sh`,
   adapted to the variable names 10.3's scripts consume and with paths pointing
   into `/proc/boot` (the IFS), not `/base`;
2. add the manifest files to the 10.3 IFS (`tools/ifs_build.py --add`) and keep
   `/base` stock by putting the omap4430 graphics stack in the IFS too, with
   `DCONF_GRAPHICS_ROOT` pointing at it (no RCFS writer needed);
3. store the IFS compressed (13.7 MB imagefs vs an 11.0 MiB slot).  **Solved
   in session 25** (reports 171/172, `BB10-PORT.md` §4b): `tools/ifs_build.py`
   emits the uncompressed imagefs, `tools/ucl_nrv2b.py` is the host NRV2B
   encoder (QNX's own `libucl` decodes its output), `tools/bb10_ifs.py splice`
   puts it into RIM's preamble/header/stub and patches the fields, and
   `89-crc_tool.py reseal` gives a `VERIFIED (CRC path)` image.  The unmodified
   10.3 tree round-trips through the whole chain (`dumpifs` lists the same 339
   entries).  Then reseal and pack V1+V2 with the PlayBook deltas
   (16/192/16640) — the Z10 container is V2-only and is rejected (trap 55);
4. craft the actual Winchester branch: add the manifest's winchester/colt
   binaries and configs plus the omap4430 graphics stack to the IFS (keeping
   `/base` stock), graft `ifs_variables.sh` with values that 10.3's scripts
   consume, and build/splice/verify/reseal the real image;
5. only with the operator's approval, flash and read the first boot.

Repacking an RCFS needs a writer that emits this format; the QNX 8.0.0
`mkrcfs` is still being located (the 6.6 one is not trusted), so RCFS edits
are the gated step.

The PlayBook image chain is ready (IFS/RCFS/UFS, container/flash, the
`rfs_validator` shim; reports 169/170, `IMAGE-REBUILD-GUIDE.md`).  The facts,
the open questions, the tool surface and the intake procedure are in
**`BB10-PORT.md`** (§3, §4a, §4b).

**Result (session 25):** the first BB10 10.3.03.2049 set was built, packed and
flashed.  **The loader verified it and jumped five times** (`factory_count`
50 → 45, read with `bbusb.py info`), but **BB10 did not run** — no splash, no
USB, and the unit re-entered the bootrom on each reset.  So the container / IFS
/ RCFS chain is sound and the gap is inside BB10 (kernel/board support for the
OMAP4430).  The unit is held in the ramloader; the way back
(`local/work/back-1917.signed`) is packed and not flashed.  The repeatable
procedure is **`BB10-IMAGE-GUIDE.md`**.

**Next:** restore the 1917 way back (tops `BOOTCTR_FCTRY` to `0x32`), then run
the **10.0.9.1103 winchester set**, resealed to `os_type 6` + CRC, as a
compatibility control.  If it also fails to run, diff its IFS/`proc/boot` and
`/base` against the 10.3 set for what the 10.3 branch backport did not cover.

**Closes when:** BB10 boots on the PlayBook, or the first hard blocker is
proven and recorded with its evidence.

---


## Item 9 — full session-by-session record

## 9. The device's own sensors and peripherals — **next (operator, session 28)**

**Goal:** bring up the sensors and the rest of the board under Linux, before any
`hd3` repurpose.  Report **176** is the inventory and the bus map.

**Measured (read-only, on TabletOS):** the sensor cluster is on OMAP **I²C4
`0x48350000`** (QNX `/dev/i2c3`), which the board DTS currently **disables**:
BMA150 accelerometer `0x38`, HMC5883L magnetometer `0x1E`, MPU-3050 gyroscope
`0x68`, CM3217 ambient light `0x10`/`0x11`, FAN5702 LED driver `0x36`; the
WM8994 codec is also on that bus at `0x1a`.  The BQ27541 gauge `0x55` and TMP103
`0x77` are on I²C1 (with the LM3532 `0x38` and the TWL6030 `0x48`–`0x4a`).  The
TI **WL1283** combo (WiFi/BT/**GPS+AGPS**) is SDIO/UART on `mmc1`/UART3.

**Step 1 — DONE (session 28, report 177).**  `&i2c4` is enabled and the three
motion sensors work: BMA150 `3-0038` (`input0`, live evdev events), HMC5883L
`3-001e` (IIO raw values), MPU3050 `3-0068` (IIO, die ID `0E9E`).  Images:
region-0 `0x3E479F6F`, region-1 `6aa322bd…`.  The IRQ GPIOs are still not
described (polling/direct reads); that is the next variable if triggered
sampling is wanted.

**Step 2 — TMP103 + BQ27541 DONE, CM3217 open (report 178).**  The BQ27541
gauge (`bq27541-0`: 100 %, 4.093 V, 28.8 °C, 5.307 Ah, cycle 5) and the TMP103
(`hwmon0`, 37.0 °C) work; the TMP103 needs `hwmon.ko` (trap 94).  The CM3217
light sensor is **open**: 0x10/0x11 ACK but read all-zero and the mainline
`cm32181` accepts only IDs 0x18/0x81/0x82 — it needs the `ls-cm3217` RE
(trap 95).  Images: region-0 `0x1D9159E0`, region-1 `c689ca9e…`.

**Step 3 — DONE (report 179).**  A mainline `leds-fan5702` driver probes
`3-0036`; the red/green/blue channels work via `/sys/class/leds`.  EN =
GPIO1_13 (pad `0x1b0`, safe mode at boot) is driven by the driver's pinctrl +
`enable-gpios`.  Images: region-0 `0xB759C3A2`, region-1 `0a55a170…`.

**Step 4 — the WL1283: bus and wiring MEASURED; the FREF request input is unused and the FREF2 output matched (session 32); the QNX power manager and the electrical comparison are closed (session 33); the chip is alive under QNX and not under Linux, and the remaining evidence needs a schematic/analyser (reports 184/185/187/188).**
The combo is on **MMC5 (`0x480D5000`)**, not MMC1 — QNX's `pidin mem` shows
`devnp-ti1283.so` holding that block and attaching GIC SPI 59, and the `sdmmc5`
pads are the only sdmmc pads muxed on the reference.  **WL_EN = GPIO2_22
(gpio 54)**, **WL_IRQ = GPIO2_21 (gpio 53, input, falling, active low)**; both
are now in the DTS, and `&mmc5` probes and clocks.  **The card still does not
answer CMD5** — enable line, pads, IRQ pin, every PMIC rail, `CLK32KG`, the OCR
window and a power cycle are all eliminated (report 180 §4), and the chip scans
fine under TabletOS.  Also eliminated: a 12 MHz init clock, WL_EN driven at MMC
power-up, `ti,no-reset-on-init`, and 5 s of EN settling.  **The loader leaves
WL_EN low and the QNX driver owns it**; with EN high our chip still does not
drive its IRQ.  Images: region-0 `0xFC32F008`, region-1 `0faeadff…` (6.15.11;
on 7.3.3 the base is `0x0F6AC47F`).

**FREF reference-clock parent — TESTED, NEGATIVE; route closed (session 31).**
The vendor config says the chip wants a 38.4 MHz reference clock with a CLK_REQ
handshake.  Session 31 forced the pad mux (`0x4A10019C = 0x41000000`) and
`CM_DIV_M5_DPLL_PER` to the reference's `0x329`, with WL_EN verified high:
MMC5 still did not answer CMD5 and UART2 HCI still got nothing.  The write also
**changed the DSS clock** (`dpll_per_m5x2_ck` is the DSS parent) and glitched
the panel; a clean boot restored `0x204` and the display.  Trap 116, report 180
§8.  **Do not retry this write.**  The WL1283 now needs the chip datasheet /
board schematic or a bus capture of CLK/CMD/DAT/EN (report 180 §6); it is
blocked on external evidence, not on another register diff.

**Session-32 second opinion — the request input is eliminated; the FREF2
output was matched and is not causal (report 185).**  A fresh QNX read with
WLAN up gives `0x4A31E058 = 0x000B0003`: pad0 is **mux 3 `gpio_wk31`** with
the input buffer off, not mux 1 (`fref_clk2_req`).  The one real SoC-side
difference is the SCRM **`AUXCLK1` / `fref_clk2_out`** generator: QNX
`0x4A30A314 = 0x00020100` (SYS_CLK/3 = **12.8 MHz**) and pad `0x4A10019C`
mux 0; Linux had both off.  Reproduced exactly on Linux (images `0xF521AB06`
and `0x18D49C22`, `auxclk1_ck` 12.8 MHz/enabled) and CMD5 still does not
answer.  The QNX driver enumerates at **24 MHz** with **CMD5 arg
`0x00FFFF00`** (static RE); Linux at 400 kHz/arg 0, a runtime 24 MHz test, and
a host quirk with arg `0x00FFFF00` all time out (`err=-110`, no response).
The BT driver is not the enable (its GPIO2_23 `BT_EN` is low in both captures;
its GPIO4_28 force-RTS high matches).  The second-opinion audit (report 186)
then showed the default Linux attempt is **one 400 kHz try** with **CMD52 →
CMD0 → CMD8 → CMD5(arg 0)**, and the card times out from CMD52 onward — it
never responds to any command.  The first FREF2 test was invalid (the enable
was a `late_initcall` **after** the MMC5 probe); the corrected in-probe test
(image `0xF38CF87E`) is negative, as is the boot-time WL_EN 0/500 ms/1 reset
pulse (image `0xAF4FC103`).  **The remaining unexamined software layer is the
QNX power manager:** `bin/powerman` runs with `winchester.pm`
(`use_preset_config winchester`), and its strings include
`activity/wifi_driver`, `air_needs_wifi`, `wlan_needs_dma`,
`ldo_vaux3`/`ldo_vaux1`; RE it + `devpm-omap4.so` for a WLAN rail/clock
outside the driver.  The chip-side candidate remains the **26 MHz TCXO /
power**.  No logic analyser is available, so after the RE the next step is
the multimeter checks (VBAT/VIO/WL_EN/WL_IRQ/SLOW_CLK; the Motorola 148603
guide puts the 26 MHz TCXO on the chip's internal 1.8 V).

**Session-33 powerman RE and electrical comparison — both closed (reports
187/188).**  The `winchester` preset has **no WLAN rail or clock**: its WLAN
authorities only gate the standby shutdown/OSWR decision, and
`ldo_vaux1`/`ldo_vaux3` are the display/backlight rails (VAUX3 → LM3532,
REGEN1/2 → panel).  `devpm-omap4.so` is the PRCM/voltage/DVFS plugin;
`winchester_phy_ctrl` is the **USB** PHY.  On the bare board the chip is
**alive under QNX** (`ti0` UP; `GPIO2_DATAIN = 0x08221018`, WL_IRQ bit 21 = 1)
and **not under Linux** with WL_EN high (`DATAIN = 0x01000010`): the rightmost
front pad follows `ti0` down/up (1.8 V ↔ 0 V), so it is the chip's IRQ, not a
rail.  WL_EN is not brought out (toggled 90 s low, 5 s/5 s and 2 s/2 s; no
point moved).  All WLAN pads match QNX, VIO is 1.8 V, and no 3.3 V chip rail
is exposed (the ~4.7 V point is a VBUS-side resistor).  A **200 ms MMC5
post-power-on settle** (image `0x0B38612D`) and a **CMD52 skip** (image
`0xAC98BCAD`, CMD0 → CMD8 → CMD5) are both negative.  The remaining
difference is at the chip's non-exposed power/clock pins or in OMAP HSMMC
sampling — a schematic/board view or logic analyser is required.  Do not
re-run the closed experiments (traps 116–120, 124, 126–130).  The final image
`0x0353A241` has the FREF2 enable and the WL_EN reset pulse removed; it
enumerates by itself on a warm reboot (the pulse was the USB regression, trap
130).  The patch is **7 258 lines / 47 files**, sha256 `e7b7fc2e…`.

**Session-34 QNX-side RE — complete, negative (report 189).**  Every target
HANDOFF §1.4 listed was read statically:

* `hw_info_pps` publishes only `/pps/services/hw_info/inventory`, built at
  runtime from `confstr(_CS_MACHINE)`, `/dev/hd0` devctls, `/proc` and ALSA;
  it has **no WLAN node and no HWI library**, and there is no static hwinfo
  database in the 1917 trees.  The `WLAN` node is in the **syspage**, consumed
  by `devnp-ti1283.so`'s own `hwi_find`/`hwi_tag_find`; `tools/qnx-hwi.c`
  (new, built static) dumped it live: `WLAN_EN_GPIO=54,WLAN_INT_GPIO=53`, an
  empty `location` tag, and nothing else.
* `hwio-config-winchester.so` (`pad_config` 248 × 20 B, `gpio_config`
  72 × 32 B; resolver in `hwio-omap4.so`) contains the six WLAN lines and
  nothing else WLAN-specific: sdmmc5 pads at mux 0 (signals `0x52`–`0x57`),
  WL_IRQ `0x07A` mux 3/signal `0x59`, WL_EN `0x07C` mux 3/signal `0x58`,
  0x07E mux 3/signal `0x5D`, FREF2_OUT `0x19C` mux 0, and WKUP `0x4A31E058`
  **mux 3 on both halves** (static corroboration of trap 117).  GPIO 53 is
  input/pull/falling, GPIO 54 output/no-pull, and no other GPIO maps to a
  WLAN signal.
* `devb-mmcsd-winchester` has a powerman client, but it registers only a
  binary `-power on/off` mode (cost 3) and requests **no voltage, clock rate
  or bus power**.  Its init sets `SDBP = 1`/`SDVS18`, enables the
  `CM2_L3INIT` MMC1/2 module clocks and clears `PRM_L3INIT` `LOSTCONTEXT`; it
  writes no CM divider/DPLL and touches no regulator.  Its base constants are
  MMC1/MMC2 only, and the WL1283 is on MMC5 (owned by `devnp-ti1283.so`).
* `devpm-omap4.so` registers exactly one powerman device, `iva_opp`; it has no
  `system/power/dev` literal, no MMCHS5/`CM_L4PER_HSMMC5` write and no WLAN
  rail.  The `sdmmc5_*`/`gpmc_*` names are mmap-only globals, never read; the
  OSWR wake table (Winchester2) uses the WL_IRQ pad only on OSWR entry/exit.
* `tiwlan_winchester.ini`'s clock/power fields are all firmware-time:
  `TCXO_Clk = 1` (26 MHz), `STRFRefClock = 2` (38.4 MHz wired-OR), settling
  5 ms, `ClockValidOnWakeup = 0`, `TCXO_LDO_Voltage = 0` (2.5 V internal LDO),
  `Platform_configuration = 2` (4 mA SDIO drive, no level shifter/EEPROM).

**So no QNX software layer names a WLAN rail, clock or extra pad.  The
remaining difference is the chip's non-exposed power/clock pins or OMAP HSMMC
sampling; a schematic/board view or logic analyser is required.**

**Session-35 software close — S1/S2/S3/H1 all negative (report 192, traps
135–137).**  `startup-playbook` is the source of the QNX-only GPIOs; all eight
released to input on the live 1917 leave the chip up; `CLK32KG` is base `0x8C`
and APP-ON in both; and H1 (CMD0 → CMD5 only, 24 MHz, arg `0x00FFFF00`) still
times out (`HCTL=0x00000b00`, `CAPA=0x04e10080`).  **Only the chip-side
measurements remain** (VBAT/TCXO/SLOW_CLK, MMC5_CLK/CMD/DAT0).  **The operator
formally stopped this item at the start of session 36; do not re-open traps
116–137.**

**Re-opened (operator, session 36 end) — a 1917-truth DTS audit and a
from-basics restart.**  The WL1283 is the priority.  The next session (1)
archives the WL1283-specific instrumentation from the tree/patch into
`kernel/archive/wl1283/`, (2) re-derives the board DTS node by node from
**2.1.0.1917** (the live oracle, its `/base`, the 1917 IFS tree) instead of the
2.0.0.4869 header, and (3) brings `&mmc5` up again from a minimal 1917-truth
host (pads, WL_EN/WL_IRQ), one variable per boot.  This is a new derivation,
not a re-run: the negative results of reports 180–192 stand, and traps 116–137
are not to be repeated as-is.  DECISIONS §46.  The WM8994 audio experiment
follows.  **Session 37: Task 1 (the archive) is done** — the WL1283 code is in
`kernel/archive/wl1283/`, the base patch is 46 files (sha256 `d0d00009…`), and
the re-derived `&mmc5` is `status = "okay"` (the 1917-truth minimal host).
**Task 2 (the 1917-truth DTS
audit) is done: report 195** (node-by-node provenance + the `&mmc5`
re-derivation, header corrected).  **Task 3 is done and negative: report 196.**
The minimal 1917-truth `&mmc5` host (image `0x0DC36A11`) boots and probes but
**CMD5 still does not answer** (`attach_sdio no` at 2.829 s, no voltage
warning); the DT model is not the missing piece, and the redo reproduced the
old state.  The remaining evidence is chip-side (VBAT/TCXO/SLOW_CLK, MMC5
CLK/CMD/DAT0) — a board view or logic analyser.  **Calibration/NVS lead
CHECKED (report 197):** QNX `hd5` (512 KiB) is the factory/calibration
partition — unit serials + 2011-04 factory timestamps, a 19 118-byte TI WL128x
radio-parameters INI (TxPower, XTAL trim, TX BiP reference, FEM/trace
insertion loss, 2.4/5 GHz TXPD tables) and a 44 405-byte binary blob; the
assigned WLAN MAC is in NVRAM `deviceinfo` (`1474118f9cc3`).  It is the source
for `wl128x-nvs.bin` after enumeration (it cannot fix CMD5).  Media at session
end: region 0 = the 1917 IFS (TabletOS running, `ti0` UP); the Linux Task-3
image is `0x0DC36A11`.

**Plan (one variable per boot):**
0. **Power/charging — CLOSED 2026-11-08 (session 31).**  The board's charger
   is the **Intersil ISL9519 at I²C1 `0x48070000`, slave `0x09`** (VendorID
   `0x0049`, DeviceID `0x0003`), not the TWL6030 BCI (report 183).  A minimal
   Linux driver (`drivers/power/supply/isl9519.c`, built-in,
   `CONFIG_CHARGER_ISL9519=y`, DTS `charger@9`) sets the four registers in
   RIM's order with the masked field steps (charge/input 128 mA/LSB, max
   system 16 mV/LSB, min system 256 mV/LSB) and refreshes every 5 s for the
   part's 175 s watchdog (AN1570; traps 113/114).  Image `0xA0B75C43`:
   **BQ27541 `CURRENT_NOW` +358 → +397 mA**, voltage 3.775 → 3.794 V,
   capacity 8 → 9 %, still charging at 197 s.  The BCI node/modules remain but
   are inert.
1. ~~enable `&i2c4`, add the BMA150/HMC5883L/MPU3050 nodes and their IRQ GPIOs;
   enable `INPUT_BMA150` and HMC5843, keep `MPU3050=m`; read via IIO.~~
   **DONE** (session 28).
2. ~~add the CM3217, TMP103 and BQ27541 (I²C4/I²C1) and enable their drivers.~~
   **ALL DONE — the CM3217 WORKS (report 182):** `cm3217.ko` probes `3-0010`
   and `in_illuminance_input` reads **32-37 lux (lights off) / 191 (lights on)**.
   The two things that mattered: there is **no settle delay** (poll for the
   first nonzero pair — every wait from 1 ms up reads zero), and the part must
   be returned to its **idle** state or the panel's automatic brightness wedges.
   Earlier QNX-side readings were race artefacts (trap 103).
3. ~~the FAN5702 LED driver (no mainline driver; RE `led-fan5702.so`).~~
   **DONE** (report 179: `leds-fan5702`, EN = GPIO1_13).
4. **WL1283 — session 32: SoC-side exhausted; the chip-side checks are next
   (reports 184/185/186).**  The `FREF_CLK2_REQ` input is unused by the
   reference (`0x4A31E058 = 0x000B0003`, pad0 `gpio_wk31`); the reference's
   `fref_clk2_out` (`AUXCLK1 = 0x00020100`, 12.8 MHz, pad `0x19C` mux 0) is
   negative in the corrected in-probe test (the first test enabled it after
   the MMC5 probe).  The audit shows the default Linux attempt is one 400 kHz
   try with CMD52 → CMD0 → CMD8 → CMD5(arg 0), and the card times out from
   CMD52.  The boot-time WL_EN 0/500 ms/1 reset pulse is also negative.
   Next: RE `bin/powerman` + `devpm-omap4.so` for the `winchester` preset's
   `activity/wifi_driver` / `air_needs_wifi` / `ldo_vaux3`/`ldo_vaux1` entries
   (a WLAN rail/clock outside the driver), then multimeter
   VBAT/VIO/WL_EN/WL_IRQ/SLOW_CLK at the chip (the Motorola 148603 guide:
   VBAT 3.3 V, VIO 1.8 V, TCXO from the internal 1.8 V).  Do not repeat the
   `CM_DIV_M5` write (trap 116) or a runtime MMC5 `unbind`/`bind` (it wedges
   the console).  When the
   bus answers, the rest is `wl12xx` + the firmware/NVS
   (`wl128x-fw-5-sr.bin`, `wl128x-nvs.bin`, both in the host's linux-firmware;
   `build_rootfs.py --firmware DIR` installs them), then BT
   (`hci_ll`/TI ST on UART2 `0x4806c000`) and GPS/AGPS.
5. **Step 5 has started (session 36, report 193): the touch bus is solved.**
   The Cypress touch is on **OMAP I²C2 `0x48072000` = Linux `i2c-1`** (QNX
   `/dev/i2c1`) at `0x65`: 1917 `graphics.conf` selects `driver = munin`, and
   `libmtouch-munin` opens `/dev/i2c1` (the Pegasus `/dev/i2c2` string is the
   unused driver).  Linux never muxed i2c2's pads (`0x4A100126`/`0x4A100128` =
   `0x011F` safe mode, so every transfer timed out); writing them to `0x0110`
   made `0x65` ACK at once, and the DTS now carries `i2c2_pins` (DECISIONS §44,
   trap 138).  **The test image `0x307615B3` is on media and proves it on a
   plain boot:** pads `0x0110`, `i2cdetect -y -r 1 0x65 0x65` shows `65`,
   registers `0x00`/`0x01` read `0x00`/`0x09`.  **The protocol is decoded
   (report 194, DECISIONS §45):** the chip boots into its Munin bootloader; the
   driver runs `reg0=0x81` → 21-byte block → `reg0=0x80` → `reg0=0x02` →
   `reg 0x1D/0x1F`, then reads the 18-byte report (4 × 12-bit contacts).  No
   firmware upload is needed (app/build match `Pegasus_50.hex`).  **The small
   input driver WORKS** (`drivers/input/touchscreen/playbook-munin.c`,
   `CONFIG_TOUCHSCREEN_PLAYBOOK_MUNIN=y`): on the media image `0x04AF1433` the
   controller boots to app mode and `input0`/`event0` reports touches
   (`ABS_MT_SLOT`, `ABS_MT_POSITION_X/Y`).  The probe must not block (trap 141).
   **Touch calibration and IRQ are DONE (session 38, report 198).**  The
   report's 12-bit coordinates go through the 1917 `scaling.conf`
   `1024x600:mode=calib` map (raw x 172→1108 → display 102→922, raw y 110→658 →
   display 60→540, clamped to 1024×600); the IRQ is gpio 35 = GPIO2_3, CORE pad
   `0x056` (`gpmc_ad11`), `IRQ_TYPE_EDGE_FALLING`, and image `0x82FC0D35`
   reports `Munin touchscreen ready (irq 110)`.  The IRQ rate is the
   controller's active report rate (~330–380/s), not noise; the 20 ms poll
   remains the fallback.  Wiring: power GPIO1_14, reset GPIO4_8, IRQ GPIO2_3;
   the driver still relies on the post-boot high levels for power/reset.
   **Audio (WM8994) — STARTED (session 38, report 199).**  The codec ID is
   confirmed at I²C4 `0x1a` (`0x8994`), but there is no mainline OMAP4+WM8994
   machine driver and `SND_SOC_WM8994` is a hidden symbol a machine driver
   must select.  The 1917 stack is `deva-ctrl-omap4abe-wm8994` (ABE + McBSP).
   The McBSPs are in `l4_abe`, which the board disabled because **WD_TIMER3
   (0x40130000) hangs ti-sysc**.  **The segment is now DONE:** `wdt3_target` is
   labelled in `omap4-l4-abe.dtsi`, `&l4_abe` is enabled with that target
   disabled, McBSP2 is `okay` with the epson pads, and the
   `simple-audio-card` link is `0 [WM8994]: simple-card - PlayBook WM8994` on
   image `0x3B2ECFED` (report 199).  The sound stack is modules loaded from
   `rcS` after the USB gadget (trap 149).
   **Audio (WM8994) — playback path built, clock blocked (session 39, report
   200).**  A **board machine driver** (`sound/soc/ti/playbook-wm8994.c`)
   replaces simple-audio-card (`mclk-fs` passes `clk_id 0`, which the WM8994
   rejects — trap 150): it registers `0 [WM8994]: PlayBook_WM8994`, sets the
   McBSP fclk/CLKGDV (BCLK = 32 fs), clocks **FLL1 from BCLK** (the 1917
   MCLK1 path never locks — trap 151), and adds the
   `Headphone`/`Speaker` DAPM routes.  An OSS write (`pbplay`) reaches the
   PCM at 48 kHz and the DAPM path powers (`PM4=0x0300`, `PM5=0x0303`,
   `AIF1CLK_ENA=1`, `DAC1L`/`SPKL`/`HPOUT1L`/`SPKOUTLP` `On`) after `pbmix`
   sets the output mixers in `rcS`.  **Open:** the chip stops accepting
   register writes after boot, so the driver's FLL configuration stays in the
   regmap cache (trap 152) — no audible output yet.  The next experiment is
   `trigger(START)` (the first hook after DAPM power-up) plus a write-blocker
   bisect.
   **Audio (WM8994) — the write blocker is SOLVED; the blocker is the codec
   clock (session 40, reports 201/203, decision §50).**  The chip disables
   control-register access while `AIF1CLK_ENA = 1` with a stopped source
   (datasheet "Control Interface Clocking"); clearing `R0x200` bit 0 thaws it
   within one write, and a software reset does too.  The codec is frozen from
   boot because the DAPM `AIF1CLK` supply powers with the `rcS` path while
   `AIF1CLK_SRC` is still MCLK1 — so the FLL config at `hw_params` is dropped
   (traps 155–159).  The 1917 driver (`FUN_0001decc`) programs the FLL first
   and sets **AIF1CLK_ENA last**, always sourcing AIF1CLK from FLL1 with MCLK1
   as the FLL reference; replaying that exact sequence (with `FRAC` and the
   PM1/PM2 bias) still leaves `0x732` bit 5 = 0, and the datasheet's
   free-running FLL does not lock either.  **The live read is done (session 40,
   report 204):** on TabletOS FLL1 **is locked** (`0x732 = 0x6020`,
   `0x220 = 0x0005`, `0x224 = 0x0c80` = MCLK1) and `AIF1CLK_ENA` is 0 while idle
   (`0x200 = 0x0010`) — the codec clock works on this board.  Our image cannot
   lock it with the same codec bytes, the same `AUXCLK1 = 0x00020100` and pad
   `0x19C` mux 0, at any divider and with or without the analogue bias, so the
   remaining unknown is **below the visible registers** (pad drive, a supply,
   `/RESET`).  The reference's own `AUXCLK1` write is in `startup-playbook`
   (`0x80107980` → `0x00020100`; `0x80100908` → `0x00010000`), reconstructed in
   `docs/reference/startup-playbook/`.  **Next, reference-driven (no meter):**
   (1) decode the `hwio-omap4.so` pad resolver and name pads `0x19C`/`0x19E`;
   (2) decode how the reference applies the signal-group pad table
   (`pads.md`); (3) then the driver work in order — `AIF1CLK_ENA = 0` when
   idle, `AUXCLK1` 12.8 MHz first, FLL1 with `0x224` masked to bits 4:0,
   `AIF1CLK` last.  A trigger-only driver change cannot work (the DAPM stream
   event enables the codec clock before the McBSP BCLK starts); it needs the
   `AIF1CLK` supply held off until BCLK runs.

**Closes when:** each peripheral reports data under Linux (IIO/evdev/ALSA/input)
and survives a reboot; the touch and FAN5702 have a driver; WiFi/BT/GPS are
enumerated, with firmware and calibration sourced from the QNX blobs.


## Closed item 10 (full notes)

## 10. Port the patch set to linux-postmarketos-stable 7.3.3 — **CLOSED 2026-11-07 (session 30)**

**Closed.**  `local/kernel-tree` is **7.3.3**, it boots the unit to the
region-1 BusyBox userland, the operator confirmed a clean panel (console text,
solid white, console text redrawn), eMMC and the ext4 root work, and the
exported `kernel/patches/0001-playbook-winchester-7.3.3.patch` (6 648 lines /
42 files) applies to pristine 7.3.3 with **0 rejects** and reproduces all 42
files byte-identically.  Working images: region-0 **`0x0F6AC47F`**
(`local/images/kernel-0x0F6AC47F-7.3.3.img`) + region-1
`local/images/rootfs-region1-7.3.3.ext4` (sha256 `0b3b83e8…`, 15 modules,
`/lib/modules/7.3.3`).  The config is `kernel/winchester-7.3.3.config`.

The target question was settled first: current pmaports HEAD (2026-11-07) has
`linux-postmarketos-stable` at **7.3.3-r0** but still `arch="all !armhf
!s390x"`, so the base is **upstream 7.3.3** with pmOS's `config-stable.armv7`
as the config seed and `winchester.config` merged over it.  Full log:
`KERNEL-PORT.md` §7.  The 6.15.11 assets are untouched:
`local/pristine/linux-6.15.11`, `local/kernel-tree-6.15.11`, and the 6.15.11
patch file.  Two defects were found and fixed on the way (traps 106/107): the
patch export silently omitted every file added after the previous export, and
`cm3217_remove()` dereferenced NULL because probe never set the client data.

**Original goal and plan (kept for the trail):** `local/kernel-tree` builds
**`7.3.3`** instead of `6.15.11`, targeting
**`linux-postmarketos-stable-7.3.3-r0`**, with the **6.15.11 tree, tarball and
patch kept as the backup/reference**.  Six kernel series have passed since our
base; the display and irqchip work in particular is tuned to 6.15 and should not
be assumed to apply unchanged.

**Target verified:** `kernel.org/releases.json` on 2026-11-07 says stable =
**`7.3.3`**, released 2026-11-06 (mainline `7.4-rc1`).  The operator's pmaports
snapshot carries the package at `pkgver=7.2.2` with **`arch="all !armhf
!s390x"`**, so the 7.3.3-r0 package is newer than that snapshot **and may not
cover 32-bit ARM at all** — settling that is step 0 of the port.

**The work, in checkpoints** (full detail, per-file churn and risks:
`KERNEL-PORT.md`): prerequisites → config merge → the load-bearing head.S /
DEBUG_LL core → the board DTS → mmc/irq/bus → the display → the peripherals →
re-export the patch.

**Closes when:** the 7.3.3 tree boots the unit to the region-1 userland with a
clean panel and working eMMC, a patch exports cleanly against pristine 7.3.3, and
the 6.15.11 assets are still present and untouched.

---

## WM8994 audio — CLOSED (session 46, report 214)

**Closed:** `pbplay`'s 440 Hz tone is audible in **both ears at 48 kHz ±1 %**
(operator, headphones), image `0xF8BADFF3` (kernel #42) + rootfs
`c0719d28…`.

The path, for the record: the WM8994's AIF1 is on **McBSP3** (the oracle's
`AIF 0 Downlink: MM_DL_PORT->MM_EXT_OUT_PORT->MCBSP3`, the live McBSP3
registers `PCR0 = 0x3`, and the PDM pad group `0x106/0x108/0x10a/0x10c` =
`0x0109/0x0009/0x0109/0x0109`).  The card has two ASoC links: `mcbsp2 +
wm8994-aif1` (E5 clocks/codec, `CBC_CFC`) and `mcbsp3 + wm8994-aif2` (data,
`CBP_CFP`, consumer).  The right channel was silent until `omap-mcbsp`'s
`hw_params` guard also compared the channel layout (`XPHASE`): the OSS first
opens mono at 48 kHz/S16, and the old guard skipped the 2-channel call, so
`XCR2 = 0x0041`; with the fix it is `0x8041` and both slots play.  Full
history: reports 199–214 and
`docs/captures/wm8994-e10-mcbsp3-2026-11-13.txt`.

Still open (not the audio goal): the speaker path (`SPKMIX`), retiring the
`pcm:`/`live N:` diagnostics, and the optional MCLK1 probe.

## Touch — closed session 58 (kernels `#70`/`#73`/`#74`)

The Munin touch is finished.  The release/merge bug was the lost release: the
controller holds its IRQ line through the whole contact, so a falling-edge IRQ
never read the lift; the fix is falling edge plus a poll while a contact is
down (kernel `#73`), and a both-edge request delivers no interrupts (trap 297).
The position ghost (a fast tap reported at the previous contact's coordinates)
was fixed on kernel `#74`: the poll stays armed while the controller asserts
its line and for 200 ms after it, and a new down that repeats the slot's
previous coordinates within 300 ms is held back one sample and reported with
the fresh position.  Typing is correct.  The remaining backspace/enter repeat
is squeekboard's action-key repeat, not the driver (trap 299, report 248).
Reports 247 and 248.  That repeat was then closed in session 59 (below).

## OSK repeat and the eMMC cache item — closed session 59

The backspace/enter repeat was fixed by **installing wvkbd on catacomb 1.5.0**
(no 1.7.x move or GLES2-shim rebase): catacomb 1.5.0 already implements
`zwp_virtual_keyboard_v1`, so `wvkbd-mobintl` plus DejaVu Sans replaced
squeekboard in the UI initrc; one tap is now one `0x7f`.  The missing OSK glyphs
were a font fallback issue; the app-drawer icons were a missing
`default/index.theme` chain.  The eMMC "cache flush" item was closed by
measurement: the card has no cache (`CACHE_SIZE = 0`, `CACHE_CTRL = 0` from CMD8
and the kernel's debugfs EXT_CSD), so no `FLUSH_CACHE` is issued, and the
session-58 stall is a plain WRITE (`flags 0x900000`).  DPMS auto-blank was
removed because repeated resume wedges the DSI link.  Report 250 §1–§2b,
DECISIONS §85, traps 298/299/300.

## 7a-cheip — switch the desktop UI from catacomb to Cheip OS — **CLOSED 2026-12-08 (session 94)**

Archived from `docs/project/ROADMAP.md` when the item closed.  Its two surviving
open threads stay in the canonical roadmap as `7a-cheip-renderer` and
`7a-cheip-gl`.

**Operator direction, session 93** (report 299); executed in session 94.
Cheip OS ([`cheipstudio-cmyk/cheip-os`](https://github.com/cheipstudio-cmyk/cheip-os),
GPL-3.0) is a Rust + Slint 1.19 shell on mainline Linux + Nura/postmarketOS,
shipped as `cheip-shell` + `postmarketos-ui-cheip` in pmaports and cross-built for
`armv7-unknown-linux-musleabihf`.

**Why it was expected to work where catacomb did not:** it draws through Slint's
`i-slint-backend-linuxkms` — direct DRM/KMS, no compositor — with FemtoVG then
software fallbacks, so the Wayland/`wl_drm`/PRIME path that carries every fault
since session 88 (the type-3 render node, `gbm_bo_get_fd_for_plane` −1,
`EVENT_OBJECT_WAIT`, the SGX IRQ storm) is never entered; and `card0`/`renderD128`
here is omapdrm, which already does dumb buffers.  It is **not** an msm8x26-only
project: `devices/` has the Galaxy S4 (APQ8064, plain KMS, explicitly not the
Lumia MDP backend), the Yoga Tab 3 (MSM8909 on stock
`linux-postmarketos-qcom-msm8916`) and the Motorola Backflip (ARMv6, 256 MB, no
KMS, no GPU).  The shell has no device checks; device differences live in
`devices/<codename>/`.

**What was done.**  Read the vendored linuxkms backend against omapdrm before
building; cross-built the shell on the host (Alpine-edge armv7 sysroot built
unprivileged, host clang — `rootfs/cheip/build-shell.sh`); ran it out-of-session
with `tinydm` stopped; installed it as the tinydm session and **removed
catacomb** (with `tabula` and `epitaph`, its only clients).  Files and rationale
in `rootfs/cheip/` and its `README.md`; DECISIONS §146; record
`docs/sessions/session-94.md`.

**Settings the launcher pins, and why:**
* `SLINT_BACKEND=linuxkms-software` — see `7a-cheip-renderer`; the GL path is
  10x slower here.
* `SLINT_DRM_FLIP=1` — omapdrm implements `drm_framebuffer_funcs.dirty`, so
  DIRTYFB succeeds and the software path would render in place into the
  scan-out buffer and tear.
* `SLINT_SCALE_FACTOR=1.0` — the full 1024x600 logical screen; a fractional
  scale also gives femtovg a `ceil()`ed dpi (`7a-cheip-gl`).

**Close test — MET:** the shell comes up on the panel from a normal boot, driven
by `tinydm` as the session, with touch working, and catacomb is no longer the
session.  Kumo was **out of scope** (a Wayland client would run in Cheip's own
compositor — a different path, report 299 §6).

**Traps this item produced:** 480 (no power key, so a screen timeout is
permanent), 481 (a measurement under another DRM master proves nothing), 482
(the SGX EGL offers a stencil only with depth), 483 (removing a UI meta-package
removed the session manager), 484 (a probe that fails uniformly is the probe),
485/485a (an intermittent artifact cannot be judged from one run per arm; the
GPU is slower than the CPU for a per-path renderer here).


## 7a-port-boot — CLOSED (session 96)

* **(7a-port-boot) THE PRODUCTION SERIES DOES NOT BOOT — the split's blocking
  item (session 95, measured).**  `0001–0006` **+ `0900`** boots and runs
  (`7.3.3 #2 SMP`, panel correct, desktop up, 0 `PVR_K:(Error)`); `0001–0006`
  **without** `0900` (and `0001–0009` without it) resets **1–2 s after SMP** —
  panel lights, both Tux, then reset, in a loop.  `panic=0` is in the bootargs,
  so it is not a panic: the board is being reset by **WDT2**, whose loader window
  is 7.812 s (`WLDR = 0xfffc1800` at 32.768 kHz) and which nothing in mainline
  pets.  Three functional pieces were already found inside `0900` and extracted —
  `0007` (XZ decompressor over-read), `0008` (`ti-sysc`
  `SYSC_QUIRK_NO_IDLE_ON_INIT`), `0009` (WDT2 pet timer) — **and it still
  fails**, so `0900` holds at least one more functional dependency.  Also, the
  tracked config `kernel/winchester-7.3.3.config` requires
  `CONFIG_DEBUG_PLAYBOOK_BC=y`, **defined only in `0900`**.
  **Closes when** `0001–0006` + a production config builds **and boots** with no
  `0900`, verified on the unit.  **The one experiment that settles it** is in
  `HANDOFF.md` §3: read the failed boot's breadcrumb ring (trap 489 — it is
  readable from the running kernel, no readback image needed).  Full record:
  `docs/sessions/session-95-boot-investigation.md`.

**Closed by:** `0010-debug-ll-backend` (the DEBUG_LL backend + vmalloc export +
McBSP fields) and the rewritten `0009` (WSPR enable resumes; WTGR reloads —
trap 493). 0001-0010 with no 0900 boots to userspace (candidates H and
pmbootstrap r5). `docs/sessions/session-96.md`, DECISIONS §150.

## 7a-boot-stall — CLOSED (session 101)

* **(7a-boot-stall) post-flash boot stall — OPEN, top priority (session 100).**
  After the r8 and r9 region-0 flashes the unit sat at the two Tux logos with
  a frozen cursor, USB absent, then reset itself and booted (three times;
  trap 515).  Cause unknown; **closes when** caught with an early capture and
  explained/removed, or shown to be a harmless bootloader state with a
  documented recovery.

**Closed by (session 101):** the stall is the CPU-1 secure-monitor SMC hang
inside `/init`'s `pbrpmb` top-up.  The persistent DRAM ring log of a hung r9
boot ends after the first `random: pbrpmb: uninitialized urandom read`
(1.759796 s; `/init` ran at 1.439 s, gadget bound at 1.448 s, WDT2 already
reprogrammed to 58.6 s at 0.444 s; the r8 log ends after the second read at
1.732452 s).  On r7, `pbrpmb blockscan` (adds `/dev/pbunseal` SMC) succeeds
pinned to CPU 0 and freezes the whole unit pinned to CPU 1, while MMC-only
`counter`/`read` succeed on both; QNX pins its monitor users to CPU 0
(`trustzone-omap4`: `ThreadCtl(RUNMASK, {1})`; `rpmb-omap4` carries the same
runmask code).  Fix: `initramfs/rpmb.c` `pin_cpu0()` pins
`pbrpmb` to CPU 0; r10 (`#11-winchester`, crc `0x25A28CD3`) boots, tops up
(`0x1d -> 0x32 PASS`) and validates 6/6 plain reboots.  Full detail:
`docs/sessions/session-101.md`, trap 518, DECISIONS §156,
`docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`.
