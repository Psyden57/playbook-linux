# 301 — Core memory and storage speed: DRAM reads ~0.16 GB/s and ~280 ns latency (shared, non-scaling), writes ~2 GB/s; eMMC 8-bit HS ~30 MB/s read, ~870 random IOPS

**Session 102 (absolute; Linux-era 96), continued at the operator's request.  2026-12-16.**
Bench: the unit on the clean r10 Linux stack (`7.3.3 #11-winchester SMP`),
shell running, no media write.  Region 0 `0x25A28CD3`, region 1 `3662f262…`
(unchanged).  `BOOTCTR_FCTRY` read `0x31` at the session's first boot and `0x30`
after the operator's own host+tablet reboot (the counter decrements per boot;
the Linux `/init` tops it up below `0x1e`).

## 0. Answer

Session 65 measured the DDR configuration as intended (400 MHz
LPDDR2-800, 32-bit, CL 6, both EMIFs identical, L3/EMIF port 200 MHz) but
reads 3–8× below what that implies.  This session reproduced it with an
independent, calibrated benchmark and answered the "is it the benchmark?"
question:

* **Sequential DRAM reads: ~0.16 GB/s** (0.16–0.17 for every load form: C
  scalar, LDRD, NEON, LDM into 8 registers, 12 distinct NEON quads).
* **With software prefetch: ~0.5 GB/s** (saturates by 128 B lookahead, no
  further gain to 8 KiB).
* **Writes: ~1.9–2.3 GB/s** (posted stores) — **~12× the read rate**.
* **Copy (`memcpy`): ~0.30 GB/s** (read-limited).
* **Dependent-load latency: ~280 ns at 64 MiB, ~204 ns at 4 MiB** (L1 ~4 ns,
  L2 ~23–35 ns).
* **No multi-core scaling: 1 thread 0.16, 2 threads 0.18, 4 threads 0.18
  GB/s** (threads pinned to CPU0/CPU1 explicitly).

So this is not a compiler or benchmark artifact: the OMAP4 read path is a
**shared, serialized resource** that delivers ~5 % of the 3.2 GB/s the
LPDDR2-800 configuration implies, with a DRAM latency ~3.4× the host
reference's.  Writes are pipelined and fine.  The unit's "awful speeds" for
anything that streams from DRAM (WebKit page data, Skia raster, memcpy,
dex2oat under Waydroid) are consistent with this.

## 1. Method and calibration

`tools/bench/membw.c` (new, tracked), built with the musl toolchain and the
build99 sysroot for `-mcpu=cortex-a9 -mfpu=neon-vfpv3 -mfloat-abi=hard -marm
-O2`, run pinned to CPU0 with `cpufreq` at performance (both cores 1008 MHz).
Arms per size: 8-accumulator scalar reads, 64-bit (`LDRD`) reads, compiler
NEON, eight interleaved streams, hand-written `LDMIA` into 8 distinct
registers, hand-written 4-quad NEON, hand-written 12-quad NEON, `memset`,
`memcpy`, and a two-thread read.

The same source was run on the x86 host as a calibration: DRAM-sized reads
are 21 GB/s there and the pointer chase is 82 ns.  On the unit the same arms
give the numbers above, so the ~100× read gap is a property of the unit's
memory system, not of the test program.

Measurement hygiene learned here (keep):
* GCC loads eight words through **one** temp register on the C loop
  (`read_sum`), which serialises loads on the in-order A9; the hand-written
  asm with distinct registers was added to rule that out.  It gave the same
  0.16 GB/s, so the serialisation is in the memory system, not the code.
* 64-bit accumulators spill on 32-bit ARM; 32-bit accumulators were used.
* Buffers are pre-faulted and each point times several repetitions; best-of
  was replaced by aggregate timing because cpufreq transitions gave inflated
  outliers.
* `p[i] % n` in a chase compiles to a software divide and dominated the first
  latency readings; the chase now walks the links directly.

## 2. Numbers (64 MiB working set unless noted; GB/s)

| arm | 16K | 128K | 512K | 1M | 4M | 16M | 64M |
|---|---|---|---|---|---|---|---|
| read (C, 8 acc) | 3.26 | 0.88 | 0.82 | 0.37 | 0.16 | 0.16 | 0.16 |
| read (NEON) | 10.42 | 1.15 | 0.98 | 0.39 | 0.16 | 0.16 | 0.16 |
| read (asm 12 quads) | — | — | — | — | 0.16 | 0.16 | 0.16 |
| write (`memset`) | 3.71 | 5.50 | 6.23 | 2.57 | 2.29 | 1.93 | 1.69 |
| copy (`memcpy`, 2× counted) | 6.27 | 1.78 | 0.79 | 0.32 | 0.29 | 0.29 | 0.28 |
| 2-thread read (pinned) | — | — | — | 1.04 | 0.20 | 0.20 | 0.18 |

Prefetch lookahead sweep at 64 MiB (NEON + PLD): 64 B 0.38, **128 B 0.53**,
256 B 0.51, 512 B 0.51, 1 KiB 0.52, 2 KiB 0.51, 4 KiB 0.52, 8 KiB 0.49 GB/s.

Dependent-load ladder (pointer chase, average over 8 Mi/2 Mi steps):

| working set | 8K | 32K | 128K | 256K | 512K | 1M | 4M | 64M |
|---|---|---|---|---|---|---|---|---|
| ns/access | 3.7 | 7.3 | 23.0 | 28.4 | 34.8 | 66.3 | 204.4 | 280.7 |

L1 (~4 ns), L2 (~23–35 ns) are in a normal range; the L2-miss/DRAM step
(204–281 ns) is the outlier, and the read stream's ~0.16 GB/s is about one
32 B line per 200 ns × a small prefetch credit.

Other measured facts: ALU dependent chain 249 Mops/s (4.0 ns/op, i.e. the CPU
really is at ~1 GHz); `ddrphy_ck` 400 MHz, `l3-emif-clkctrl` 400 MHz, L3
`l3_div_ck` 200 MHz in `clk_summary`; power domain `prm_core` on; L2 AUX_CTRL
`0x7e470000` (16-way, 1 MiB, data/instruction prefetch, early BRESP, shared
override set) from the boot log.

## 3. Storage (eMMC `mmcblk1`, "MCGAFA" 59.4 GiB)

| test | result |
|---|---|
| bus | 8-bit, push-pull, **High-Speed 52 MHz** (`/sys/kernel/debug/mmc1/ios`), timing spec 1 |
| raw sequential read (cold) | **30 MB/s** (64 MiB, first read) |
| raw sequential read (O_DIRECT) | 27.7 / 37.8 / 37.9 MB/s |
| raw read again (no drop_caches; card cache) | 236 MB/s |
| file read from hd3 after drop_caches | 30.1 MB/s |
| O_DIRECT sequential write (32 MiB) | **61.6 MB/s** |
| O_DIRECT read-back of that file (cold) | 118.6 MB/s |
| normal cached file read | 176.7 MB/s |
| random 4 KiB O_DIRECT reads | **~870–890 IOPS (3.5 MB/s)** at 1, 2 and 4 threads (no queue-depth gain) |

The 52 MHz 8-bit bus is ~52 MB/s theoretical, so 30–38 MB/s sequential and
~2× that from the card's cache are the expected class.  Random 4K is
latency-bound and does not improve with queue depth.  dmesg still shows the
known `mmc1: Card stuck being busy` WRITE stall plus a lost async write.

## 4. What is ruled out, and what is still open

Ruled out as the explanation of the read anomaly: the benchmark's code
generation (asm/NEON forms agree), per-core MLP limits (2–4 threads pinned to
both CPUs do not scale), and the DRAM clock/configuration being unset (writes
prove the DDR is running; session 65 read the EMIF config).

Still open: **whether the 1917 reference OS has the same read behaviour on the
same hardware.**  The EMIF/DDR configuration comes from the shared bootloader,
so the reference is expected to inherit it, but it was not measured: the unit
runs Linux and the reference oracle needs its region-0 image.  If the reference
reads at the same ~0.16 GB/s, this is a platform characteristic (and the
reference's 60 fps comes from staying in cache / overlay composition, not from
memory bandwidth); if it reads several GB/s, the difference is in the SoC
memory-path configuration and would be a real fix target.

Other open leads:
* `/dev/mem` can read RAM but refuses MMIO (`EFAULT`) in this kernel
  (`STRICT_DEVMEM`/`IO_STRICT_DEVMEM` are set in the r10 config), so the EMIF
  registers could not be re-read live.  `/proc/vmallocinfo` shows 0x4e000000
  (DMM) mapped by the kernel.
* The Cortex-A9 PMU is exposed by the kernel but unusable from userspace here
  (raw events open but read 0; generic events `EINVAL`) so TLB-refill vs
  cache-refill could not be counted.  The kernel has no THP support, so every
  4 KiB page is a separate TLB entry.
* Our DTS deliberately sets conservative 3-cycle L2 tag/data latencies; the
  reference uses 1-cycle.  The L2 latency-control registers are not exposed
  for a live A/B.
* A candidate software mitigation (not a fix): deeper prefetch in hot copy
  paths, and keeping working sets under the 1 MiB L2.

**Session-105 update (answered):** the reference reads 0.35–0.44 GB/s with
PL310 `PREFETCH_CTRL = 0x5` (6 lines ahead); Linux read 0.16 GB/s with `0`.
The HLOS monitor service `0x113` leaves `0xF60` unchanged; the reference sets
it through the PPA L2 POR service `0x23`.  Patch `0011` +
`arm,prefetch-offset = <5>` gives Linux `PREFETCH_CTRL = 0x5` and 0.35–0.36
GB/s.  The DTS `<3 3 3>` latency-register claim was already superseded in
session 104 (hardware read `0x000`/`0x111`).  Traps 533–535; DECISIONS §161;
`docs/sessions/session-105.md`.

## 5. Artefacts

* `tools/bench/membw.c` (tracked), `tools/bench/pmu.c` (tracked; the PMU probe
  that failed).
* Host builds: `local/work/build102/{membw,membw-host,pmu,pmutest}`.
* Unit `/tmp`: `membw`, `pmu`, `pmutest`.
* No media, rootfs, kernel or config change; the eMMC bench file
  `/var/tmp/iobench.dat` was removed.
