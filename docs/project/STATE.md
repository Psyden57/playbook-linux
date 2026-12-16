# Current state

## Current state — 2026-12-16 (session 102 close: GPU/UI performance gap measured — SGX 192 vs 307.2 MHz, browser CPU-bound with the GPU option mis-wired to renderD128, Tower is the shell's Skia game; Waydroid blocked in SwiftShader Vulkan)

**The GPU/UI performance gap is explained (session 102, report 300).**
The SGX540 runs at **192 MHz** under Linux (`/sys/kernel/debug/clk/clk_summary`:
`dpll_per_ck` 192 MHz, `dpll_per_m7x2_ck` 192 MHz, `l3-gfx-clkctrl:0000:24`
`sgx_clk_mux` 192 MHz) vs **307.2 MHz** on the 1917 reference (DPLL_PER
768 MHz, M7 ÷5; reports 185/118/223).  The DT's 307.2 MHz `&sgx_module` rate
is lost because `dpll_per` is shared with DSS (`dpll_per_m5x2_ck` 96 MHz) and
the closed `pvrsrvkm` never sets a rate.  The closed DDK still charges a
per-draw/state round trip (`pvr-gles-bench` at 192 MHz: femtovg-like 400 paths
**0.115 ms/path = 46.0 ms/frame**; batched 1.94 ms/frame; fill 13.4 ms), so
the clock is not the whole gap.  **Cheip Web is CPU-bound and never gets GL:**
its GPU path gates on `/dev/dri/renderD128` (omapdrm on this board; the SGX is
`renderD129`) in both `cheip-web` and the shell's linux-dmabuf feedback; the
GPU start failed, `~/.local/share/cheip-web/gpu` is `0`, and the CPU path
forces `GSK_RENDERER=cairo`, `GDK_DISABLE=gl,vulkan`, WebKit
`HardwareAccelerationPolicy.NEVER`.  Profile: WebKit's single main thread
93 % of one core (animated 260-card JS page), 96 % (CSS-only), 18 % (google
idle), GTK 10–20 %, shell 10–20 %, both cores 73–75 % busy.  **"Tower" is the
shell's built-in Slint/Skia game on the SGX** (not Waydroid/SwiftShader); its
~15 fps is the Skia render/page-flip pacing (cap pref `frame_rate`, absent ⇒
panel 60 fixed; the `fps` pref is the overlay).  **Waydroid / Android (§3b):
does not boot** — Session/Container RUN and binder works, but
`sys.boot_completed` never becomes 1; SurfaceFlinger SIGSEGV-loops in
SwiftShader Vulkan (`/vendor/lib/hw/vulkan.pastel.so
sw::DrawCall::setupSolidTriangles`).  No Android app installed/launched.
Report 300, session-102 note, capture
`docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`.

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
| region 0 | crc **`0x25A28CD3`** (re-read from `/dev/mmcblk1` read-only this session: image at raw `0x8100000`, 10 701 612 B = `0xA34B2C`, sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, trailer last-4 `d3 8c a2 25` at raw `0x8B34B28`) — unchanged from session 101 |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` (`a5d6753f…`); patched helper (`76d08652…`); `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json`; Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31`** read at this boot (dmesg at session start: `pbrpmb: topup: 0x31 >= threshold 0x1e, no write`; dmesg wrapped later in the session — no boot since) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | **Full, 100 %, 4.141 V** at the close (was Charging 93 % / 3.815 V at session start) |
| SGX | `pvrsrvkm` 1.17@4948957 (`/proc/pvr/version` `SGX_DDK sgxddk 1.17@4948957 (release) omap_sgx`, `SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `renderD129` |
| DRM | `card0`/`renderD128` = **omapdrm**; `card1`/`renderD129` = **pvrsrvkm** |
| browser | operator's Cheip Web closed by the operator at the close; `~/.local/share/cheip-web/gpu` = `0` (CPU path); test pages/scripts only in unit `/tmp` (`bench-*.html`, `prof.py`, `sample.py`, `pvr-gles-bench`) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present (mtime Dec 15 14:31); cfg `gralloc=default, egl=swiftshader`; **no Android app verified** |
| device files | `/usr/bin/cheip-shell` = `d041e4cc7710a59c1aad68de04e13039`; `/var/lib/cheip/shell.env` = `91f750797bdc3d16288708e351608246`; `/usr/bin/cheip-web` = `a5d6753f2006ae3509ef62e75c5f4e2c`; helper = `76d08652949b08b65703fe7574929525`; `/tmp/pbrpmb` pinned (`8ecbb2ab…`); `/tmp/ringdump`; shell data.json has `tower_best` 17, prefs `fps=0` (overlay), no `frame_rate` |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`); FemtoVG backups above.

**Next step (open, operator to pick):** (1) the SGX clock experiment — DPLL_PER
768 MHz in a one-variable boot image (M5=16 → 96 MHz DSS, M2=8 → 192 MHz
func_96m, M7=5 → 307.2 MHz SGX; DPLL_PER writes can glitch the panel), then
re-run `pvr-gles-bench`;
(2) the Android rendering route — SwiftShader Vulkan crashes SurfaceFlinger
before `sys.boot_completed`; find a route that boots (different EGL/Vulkan
backend or image) before the Store install/launch check; (3) browser: fix the
renderD128→renderD129 node wiring before judging a GPU browser, or keep CPU
(the decision in DECISIONS §157); (4) carried queue: reference QNX GLES A/B,
`cheip-shell` 0.6.42-r2 apk, QNX capture, NM autoconnect, console SIGSEGV,
60 fps pacing, upstream gaps, quiet-readback-image hang.
