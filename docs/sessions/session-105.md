# Session 105 (absolute) — the sequential-read gap is the PL310 `PREFETCH_CTRL` offset (0 vs the reference's 5); closed via the PPA L2 POR service `0x23`; QNX page size 4 KiB; hd3 restored and verified (backup restore quirk recorded)

> Numbering: absolute `105` (the project's chronological scheme — see
> `NUMBERING.md`).  The reports call it Linux-era `99`
> (`absolute = Linux-era + 6`).

Date: 2026-12-18 (device/UTC 2026-12-18)
Unit state at the end: **Linux**, region 0 = r25 `7.3.3 #26-winchester SMP`
(crc **`0x80009960`**, image `0xA34914` B, media trailer `60 99 00 80`,
sha256 `f0531002fa7c1c135fbb85e1768e7a9b0ec6c18c296db4268824a1a61b6b5ded`),
region 1 sha256
`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462` (unchanged);
hd3 = restored `cheip5` rootfs content (session-105 save, verified
file-for-file; **4.9 GB used** after removing the 2.4 GB restore tar);
`BOOTCTR_FCTRY` logged as **`0x2f`** at the last boot (`/init` tops up below
`0x1e`); battery `bq27541-0` Full 100 % (4.017 V), `isl9519` and `twl6030_usb`
both Charging/online (4.56 V); `wlan0` up (`-33 dBm`); SSH `172.16.42.1`;
panel connected, `cheip-shell` running, input `event0`–`event2` present.
**No restore is needed.**

## Goal of this session

HANDOFF §3 / DECISIONS §160: run the fixed sequential-read A/B
(`tools/bench/membw.c` with an explicit PRNG shuffle) on both OSes, and if QNX
stayed faster read the reference PL310 `PREFETCH_CTRL` (0xF60), `POWER_CTRL`
(0xF80) and Cortex-A9 ACTLR.

## Confirmed (measured, read in a file, or seen on the bench)

**The A/B shuffle is fixed and verified identical on both sides.**
`tools/bench/membw.c` now uses an explicit 32-bit xorshift32
(`seed 0x1234567`, multiply-shift uniform index) and prints an FNV-1a chain
fingerprint per size.  The QNX and Linux runs print the same fingerprints
(`fa733ebd`, `8a1ca511`, `507c7d17`, `e4817b13`, `9995a2a7`, `0a73145f`,
`01f040d1`, `f44d5a17`).  Builds: musl gcc 11.2.1 hard-float vs QNX gcc 4.7.3
softfp, both `-O2 -mcpu=cortex-a9 -mfpu=neon -marm`; the hand-written asm hot
loops are instruction-identical.

**Reference QNX run (minimal oracle via QCONN on 9090; `tools/QCL.py`).**
`membw` 64 MiB, pinned CPU0: read **0.44** (C, 8 acc), LDRD/NEON/arm/asm **0.35–0.38**,
8-stream 0.15, write 2.03, copy 0.57; prefetch sweep 0.49 flat; thread scaling
1t/2t/4t **0.44/0.55/0.55**; fair-shuffle chase **177.4 ns** at 4 MiB and
**220.8 ns** at 64 MiB.  The earlier "47 ns" is gone with the explicit PRNG,
confirming session 104's `RAND_MAX` explanation.

**QNX page size is 4096.**  `sysconf(_SC_PAGESIZE)` on the reference returns
**4096** (`/tmp/pageinfo`, `pidin mem` shows 4 KiB mappings), so the
variable-page-size/TLB hypothesis from session 103 is dead for this buffer.

**Reference PL310 registers (read-only via `memdump3`; local
`local/work/build105/pl310.hex`).**

| offset | value |
|---|---|
| `CACHE_ID` 0x000 | `0x410000c4` (PL310 r2p0) |
| `CTRL` 0x100 | `0x00000001` |
| `AUX_CTRL` 0x104 | `0x1e070000` |
| `TAG_LATENCY` 0x108 | `0x00000000` |
| `DATA_LATENCY` 0x10C | `0x00000111` |
| `PREFETCH_CTRL` 0xF60 | **`0x00000005`** |
| `POWER_CTRL` 0xF80 | `0x00000000` |

**Linux can read PL310 MMIO via `mmap(/dev/mem)` even though `pread` fails.**
`pread(/dev/mem)` at 0x48242000 returns `EFAULT` (trap 525), but a read-only
`mmap` of the page works (`local/work/build105/l2read.c`); this is the register
readback used for every Linux row below.

**The HLOS monitor service `0x113` does not write `PREFETCH_CTRL` on this
device.**  r24 (`#25-winchester`, crc `0x3b21d3ea`) added
`arm,prefetch-offset = <5>` to `&L2`; the kernel computed `PREFETCH_CTRL =
0x10000005` (the `prefetch-data` property also sets bit 28 in that register)
and sent it via `omap4_l2c310_write_sec()` → `omap_smc1(0x113, val)`.  Readback:
`AUX 0x1e470000`, `TAG 0`, `DATA 0x111`, **`PREF 0`**, `POWER 0`; `membw` was
unchanged (64 MiB read 0.16 GB/s, prefetch sweep 0.53).  So the AUX write
(`0x109`) took effect but the `0x113` write left 0xF60 at 0, reproducing
session 104's observation.

**The reference writes `PREFETCH_CTRL` through the PPA L2 POR service `0x23`.**
In the QNX `startup-playbook` disassembly, after the `0x109` AUX write the code
loads `PREFETCH_CTRL`, masks its low 5 bits, ORs 5, and calls a small wrapper
at `0x80105374` with `r0 = 0x23` (`OMAP4_PPA_L2_POR_INDEX`) and a parameter
block `{1, value}` — the same PPA call shape as the HS resume path in
`arch/arm/mach-omap2/sleep44xx.S` (`omap_secure_dispatcher(0x23, 4, 1, …)`).
The kernel series has no HS path for `0x113`; patch `0011-l2-prefetch-ppa.patch`
routes `L310_PREFETCH_CTRL` in `omap4_l2c310_write_sec()` through
`omap_secure_dispatcher(OMAP4_PPA_L2_POR_INDEX, 4, 1, val, 0, 0, 0)`.

**r25 closes the gap.**  r25 (`#26-winchester`, crc `0x80009960`) has
`prefetch-offset = <5>` plus patch 0011:
* Readback: `AUX 0x1e470000`, `TAG 0`, `DATA 0x111`, **`PREF 0x00000005`**,
  `POWER 0` (matches the reference's `PREFETCH_CTRL`); dmesg
  `L2C-310 D prefetch enabled, offset 6 lines`.
* `membw` 64 MiB at 1008 MHz, pinned CPU0: read **0.36** (C), LDRD 0.34, NEON
  0.35, 8-stream 0.18, arm 0.31, asm-NEON 0.26, nv12 0.34, write 1.70,
  copy 0.58, 2-thread 0.35; prefetch sweep 0.45–0.48; chase **200.5 ns** at
  4 MiB, **272.2 ns** at 64 MiB.  The 64 MiB read arm moved **0.16 → 0.35**
  and now matches the reference's 0.35–0.44; the software-PLD sweep is also
  the same class (0.48 vs 0.49).
* i.e. the sequential-read A/B difference is the PL310 prefetch offset (Linux
  offset 0 = next line; reference offset 5 = 6 lines ahead), not a DDR/EMIF
  or page-size difference.

**Reference oracle boot.**  The oracle image (`local/work/build103/
oracle-set.signed`) is the minimal 1917 image: it serves unauthenticated
`QCONN` on 169.254.0.1:9090 (`tools/QCL.py`), not SSH (port 22 refused).
`QCL.py put/exec/get` was used to push `membw-qnx`, `memdump3`, `pageinfo` and
read the answers back.  The boot ran QNX 6.6.0 (2014/03/19), `pidin info`:
Cortex-A9 MPCore 1008 MHz x2, 615 Mb free.

**hd3 restore and its quirks (record for the next restore).**  After the
oracle boot, `restore-linux.signed` restored the r10 image + base
`rootfs-cheip5.img`; the unit booted the base rootfs (ACM console `playbook:~#`
because the saved root was not there), the project SSH key was installed via
the ACM console, and the session-105 hd3 save
(`local/work/build105/hd3-root-s105.tar.gz`, 2,386,805,789 B, sha256
`df1b7f30…`, taken before the oracle boot) was streamed over a raw TCP socket
at ~8.7 MB/s and extracted on the unit with its BusyBox 1.38 `tar -xzf -C /`.
After extraction every **regular file and directory** verified against the
archive (25,749 entries, 0 missing, 0 size/type mismatches), but **435
symlinks and 557 of 558 hardlinks were missing**.  The skipped symlinks were
all at uncompressed archive offsets ≥ 2,793,165,824 B (the tail after the big
waydroid images; the archive carries 2,317 old-GNU `LongLink` headers) and the
skipped entries were recreated from the archive's own link table
(`/tmp/syms.tsv`, `/tmp/hards.tsv`; `fixlinks.py`); the final verify is 1541
symlinks and 558 hardlinks OK.  The restore tar itself raised `df` to 7.2 GB;
deleting it (and the temporary scripts) left **4.9 GB**, matching session 104 —
no significant stale base-image files remain.  **Operator direction: do not
rely on an hd3 backup; rebuild the hd3 rootfs image correctly instead**
(DECISIONS §162, ROADMAP 7a-hd3-image).  The only bench file left on the unit
is `/root/membw-linux` (the fixed benchmark binary).

**Targeted log ring buffer.**  The kernel `CONFIG_LOG_BUF_SHIFT=16` (64 KiB).
On a noisy boot (gadget/wlcore logs) early boot lines including the L2C
messages are overwritten; on r25's clean boot the L2C lines survived
(`L2C-310 D prefetch enabled, offset 6 lines`).  `mmap /dev/mem` is the
reliable register readback.

**Unit health at the close.**  Panel connected, `cheip-shell` running, input
`event0`–`event2`, `wlan0` up; `BOOTCTR_FCTRY` logged as `0x2f`; battery
`bq27541-0` Full 100 % (4.017 V), `isl9519` + `twl6030_usb` Charging/online
(4.56 V); region 0 trailer `60 99 00 80` = `0x80009960`; region 1 unchanged.
The temporary restore tar and test scripts were removed from the unit; only
`/root/membw-linux` remains.  Raw evidence lives in `local/work/build105/`.

**SSH address follow-up (post-wrap, same session).**  The operator rebooted the
host and unit and found `tools/pbssh.sh` failing.  Cause: Cheip's `cheip-usb`
service binds its own NCM gadget (`usb1`) and **unbinds the initramfs RNDIS
gadget** (`g1`, `usb0`); `pb-ssh.start` had put `169.254.0.1/16` and dropbear on
`usb0`, which is then `NO-CARRIER`.  `172.16.42.1` is Cheip's own USB link
(`ncm.cheip`, DHCP to the PC), not the project's bench address.  Fix: move
`169.254.0.1/16` from `usb0` to the live NCM interface (`usb1`) and keep
dropbear bound to it; patched `/usr/libexec/cheip/cheip-usb` (backup
`local/work/build105/cheip-usb.orig`) to do this in both its normal and `files`
rebind paths.  Verified after a full unit reboot:
`tools/pbssh.sh` connects to `169.254.0.1`, and `usb1` carries both
`172.16.42.1/24` and `169.254.0.1/16`.  Separately, the browser's memory
pressure had OOM-killed dropbear (`Out of memory: Killed process ... dropbear`);
a dead SSH can also be that, not the address.  The host interface is
`enp8s0f3u1i2` with `169.254.0.2/16` + `172.16.42.2/24`.

## Inferred (reasoning from evidence, not directly measured)

* **The sequential-read question is closed**: the PL310 `PREFETCH_CTRL` offset
  (0 on Linux vs 5 on the reference) accounts for the 0.16 vs 0.35–0.44 GB/s
  read arm; the fix is the reference's PPA `0x23` path plus
  `arm,prefetch-offset = <5>`.  Strength: high (measured register readback and
  the same `membw` after the one change).
* **Residual small differences** (QNX C read 0.44 vs Linux 0.36; QNX thread
  scaling 0.55 vs Linux 0.35; chase 177/221 vs Linux 200/272 ns) remain after
  the prefetch fix and are likely codegen/toolchain/scheduling, not the
  memory path; the hand-written asm arms agree (0.31–0.38 vs 0.34–0.35).
* **Linux ACTLR was not measured.**  `l2c310_starting_cpu` is only registered
  when AUX `FULL_LINE_ZERO` (bit 0) is set; AUX reads `0x1e470000` (bit 0
  clear), so Linux likely runs with the `__v7_ca9mp_setup` bits (0 and 6) and
  not the 1/2/3 bits QNX's startup sets (static disassembly shows QNX's
  `ACTLR = (ACTLR & ~0x10) | 0x2f`).  Unverified; not needed to explain the
  read gap (the prefetch offset closed it).
* **AUX shared-override bit 22 differs** (Linux `0x1e470000` vs reference
  `0x1e070000`); left alone in this session and not implicated by the A/B.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"QNX uses large/variable pages for the benchmark buffer."**  QNX
  `sysconf(_SC_PAGESIZE)` is 4096; the page-size hypothesis from session 103
  is dead.
* **"The OMAP monitor service `0x113` can set the PL310 prefetch offset."**  On
  this ES2.2 (HS) device `omap_smc1(0x113, val)` leaves `0xF60` at 0; the
  reference uses the **PPA L2 POR service `0x23`** with a `{1, value}` param
  block instead.
* **"`pread(/dev/mem)` is the way to read the PL310."**  It returns `EFAULT`
  (trap 525); `mmap(/dev/mem, PROT_READ, 0x48242000)` works.
* **"A BusyBox-tar restore of the hd3 save is complete once the files are
  there."**  435 symlinks and almost all hardlinks were silently dropped; a
  link-by-link verification against the archive is required if a backup
  restore is ever used again.
* **"A plain `ssh` to the minimal oracle works."**  Port 22 is refused on the
  minimal 1917 image; `QCL.py` on QCONN 9090 is the path.

## Unknown / open questions

* **Cortex-A9 ACTLR values on both OSes** — no userspace read path on the
  minimal oracle; not needed since the prefetch offset closed the gap.
* **AUX shared-override bit 22** difference — untested one-variable experiment.
* **hd3 image rebuild** — the restored root is verified and back to 4.9 GB
  after removing the restore tar, but the operator direction is to rebuild the
  flasher-restorable hd3 image from the recipe rather than rely on a backup
  restore (ROADMAP `7a-hd3-image`).
* **Residual C-read / thread-scaling / latency differences** between QNX and
  Linux after the prefetch fix (small; codegen/scheduling suspected).

## Superseded / uncertain

* Session 104's statement that `PREFETCH_CTRL` "cannot be set" is superseded
  for the **value**: it can be set through the PPA `0x23` service; the HLOS
  `0x113` call specifically leaves it unchanged.
* ROADMAP `7a-mem` as an open item is closed by this session.
* Session 103's variable-page-size candidate is superseded (4 KiB pages on the
  reference).
* The running r25 image predates the wrap-up canonical `0001` DTS-comment-only
  sync (DTB/kernel unchanged); `0011` in the canonical series is byte-identical
  to the one r25 was built with.

## Artefacts produced

* `docs/sessions/session-105.md`.
* Tracked: `tools/bench/membw.c` (xorshift32 shuffle + chain fingerprint),
  `tools/bench/chasebias.c` (was referenced as tracked but absent; restored),
  `devices/blackberry-playbook/kernel/0001-board-dts.patch` and
  `kernel/source/omap4-winchester.dts` (`arm,prefetch-offset = <5>`),
  `devices/blackberry-playbook/kernel/0011-l2-prefetch-ppa.patch` (new; PPA
  `0x23`), docs (`STATE`, `HANDOFF`, `ROADMAP`, `KNOWN-ISSUES`, `DECISIONS`,
  `KERNEL-PORT`, `DEVELOPMENT`).
* Local (gitignored, `local/work/build105/`): `membw-linux`, `membw-qnx`
  (fixed), `membw-linux-r23.txt`, `membw-qnx-ref.txt`,
  `membw-linux-r24-prefetch.txt`, `membw-linux-r25-prefetch5.txt`,
  `memdump3`, `pl310.hex`, `l2read.c`, `pageinfo.c`, `pageinfo.txt`,
  `hd3-root-s105.tar.gz` + its manifest/link tables, `r24/`, `r25/`
  (`kernel.img` crc `0x80009960`), all flash logs.
* QNX reference readings: `local/work/build105/{pl310.hex, pd_info.txt,
  membw-qnx-ref.txt, pageinfo.txt}`.
