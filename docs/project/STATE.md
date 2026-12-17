# Current state

## Current state — 2026-12-16 (session 102 close: GPU/UI gap and core memory/storage speeds measured on Linux; next reference-TabletOS session will compare them)

**The Linux GPU/UI performance gap is explained (session 102, report 300).**
The SGX540 runs at **192 MHz** under Linux (`dpll_per_ck` 192, `dpll_per_m7x2_ck`
192, `l3-gfx-clkctrl:0000:24` `sgx_clk_mux` 192) vs **307.2 MHz** on the 1917
reference (DPLL_PER 768 MHz, M7 ÷5); the DT's 307.2 MHz `&sgx_module` rate is
lost because `dpll_per` is shared with DSS and the closed `pvrsrvkm` never sets
a rate.  The closed DDK's per-draw/state round trip is the renderer wall
(`pvr-gles-bench` at 192 MHz: femtovg-like 400 paths 0.115 ms/path = 46.0
ms/frame; batched 1.94 ms/frame; fill 13.4 ms).  **Cheip Web is CPU-bound and
never gets GL:** its GPU option (and the shell's linux-dmabuf feedback) gates
on `/dev/dri/renderD128`, which is **omapdrm** here (the SGX is `renderD129`);
the GPU start failed and the CPU path forces cairo/no-GL/WebKit
`HardwareAccelerationPolicy.NEVER`.  Profile: WebKit's single main thread
93 % of one core (animated JS page), 96 % (CSS-only), 18 % (google idle); both
cores 73–75 % busy.  **"Tower" is the shell's built-in Slint/Skia game on the
SGX** (not Waydroid/SwiftShader); its ~15 fps is the Skia render/page-flip
pacing (the cap pref is `frame_rate`, absent ⇒ panel 60 fixed; `fps` is the
overlay).  **Waydroid/Android does not boot:** the container/session run and
binder works, but `sys.boot_completed` never becomes 1; SurfaceFlinger
SIGSEGV-loops in SwiftShader Vulkan (`vulkan.pastel.so
sw::DrawCall::setupSolidTriangles`).  No Android app verified.

**Core memory and storage speeds measured (session 102, report 301).**  DRAM
**reads ~0.16 GB/s** (every load form; **~0.5 GB/s** with software prefetch),
**writes ~2 GB/s**, `memcpy` 0.30 GB/s, dependent-load latency **~280 ns** at
64 MiB (204 ns at 4 MiB; L1 ~4 ns, L2 ~23–35 ns), and **no scaling with
1/2/4 pinned threads** (0.16/0.18/0.18 GB/s) → the read path is shared and
serialised.  The x86 host runs the same code at 21 GB/s / 82 ns.  DDR is running
(400 MHz LPDDR2-800; writes prove it), so this is not "DDR off".  eMMC is 8-bit
High-Speed: **~30 MB/s** sequential read, **~870 random 4K IOPS** flat with
queue depth.  **Whether the 1917 reference OS behaves the same is unmeasured**;
it is the next reference session's job (DECISIONS §158).

**No media/rootfs/kernel change was made in session 102.**  The clean stack is
unchanged: r10 kernel + `cheip5` hd3 rootfs; `cheip-shell` Skia `exp9`
(`d041e4cc…`) on `linuxkms-skia-opengl` (GPU, ~32 fps main / 20–28 Settings);
`USER_NS` + switch_root init (bwrap/browser works, slow); Store Linux installs;
OTA hosts pin narrowed; Waydroid Lineage 20 images + init from session 100.
`cheip-shell` 0.6.42-r2 apk, QNX capture (buttons/accel/magnetometer), NM
autoconnect, console SIGSEGV and upstream gaps remain queued.

**Bench at the session-102 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** (re-read from `/dev/mmcblk1` read-only: image at raw `0x8100000`, 10 701 612 B = `0xA34B2C`, sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, trailer last-4 `d3 8c a2 25` at raw `0x8B34B28`) — unchanged from session 101 |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` (`a5d6753f…`); patched helper (`76d08652…`); `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json`; Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x30`** read at this boot (`0x31` at the session's first boot; the operator rebooted host+tablet and this boot read `0x30`; each boot decrements, `/init` tops up below `0x1e`) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | **Full, 100 %, 4.147 V** at the close |
| SGX/DRM | `pvrsrvkm` 1.17@4948957 (`/proc/pvr/version` `SGX_DDK sgxddk 1.17@4948957 (release) omap_sgx`, `SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = **pvrsrvkm** |
| memory | `ddrphy_ck` 400 MHz, `l3-emif-clkctrl` 400, L3 `l3_div_ck` 200; reads ~0.16 GB/s, writes ~2 GB/s, latency ~280 ns, no thread scaling |
| storage | eMMC `mmcblk1` (MCGAFA 59.4 GiB), 8-bit High-Speed 52 MHz: ~30 MB/s sequential read, ~870 random 4K IOPS |
| browser | operator's Cheip Web closed at the close; `~/.local/share/cheip-web/gpu` = `1` (operator toggled the GPU option; it was `0`, the CPU fallback, earlier); test pages/scripts only in unit `/tmp` (`bench-*.html`, `prof.py`, `sample.py`, `pvr-gles-bench`, `membw`, `pmu`, `pmutest`) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present; cfg `gralloc=default, egl=swiftshader`; **no Android app verified** |
| device files | `/usr/bin/cheip-shell` = `d041e4cc7710a59c1aad68de04e13039`; `/var/lib/cheip/shell.env` = `91f750797bdc3d16288708e351608246`; `/usr/bin/cheip-web` = `a5d6753f2006ae3509ef62e75c5f4e2c`; helper = `76d08652949b08b65703fe7574929525`; `/tmp/pbrpmb` pinned (`8ecbb2ab…`); `/tmp/ringdump`; shell data.json `tower_best` 17, `fps=0` (overlay), no `frame_rate` |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`); FemtoVG backups above.

**Next step (operator direction, session-102 close): when the unit next runs the
1917 reference TabletOS, run the memory/storage probes and read the SGX clock on
it first** (DECISIONS §158): `tools/bench/membw.c` (reads, latency, thread
scaling), the eMMC throughput/IOPS, and `sgx_clk_mux`.  If the reference reads
like Linux, the memory anomaly is platform-intrinsic and the "RAM is broken"
question closes; if it reads at GB/s, the memory-path configuration is the fix
target (and the EMIF/L3/DMM registers can be read live there).  After that:
the SGX clock experiment (DPLL_PER 768 MHz in a one-variable boot image), the
Android rendering route (SwiftShader Vulkan crashes SurfaceFlinger), and the
browser renderD128→renderD129 wiring (DECISIONS §157), plus the carried queue.
