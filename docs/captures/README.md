# Captures — live text evidence

> **Archived in session 88:** the 15 `sgx540-*` captures were moved to
> `local/open_powervr_sgx/captures/` with the parked open-stack work (DECISIONS
> §140).  They are not in this tree or a fresh clone.

These are raw captures taken from the unit during bench sessions: register
dumps, DRAM ring buffers, NV/RPMB reads and console transcripts.  They are
**evidence**: do not edit them.  When a report quotes a register value, check it
here before changing the report.

Naming is `playbook-live[-spare]-<date>-<topic>.txt` (the `spare` captures are
from the unit that is now down).  `docs/reports/data/` holds the binary captures
and the larger dumps.

## WM8994 reference codec, full register file (session 41)

Two complete 1905-register dumps of the **working** WM8994 on the reference
(2.1.0.1917, `io-audio` running), read with `tools/pbi2c dump16` over the door.
**Both were taken during playback.**

| file | when |
|---|---|
| `wm8994-reference-live-2026-11-11.txt` | playback |
| `wm8994-reference-playing-2026-11-11.txt` | playback, moments later |

They differ in **only two registers** (`R0x402`/`R0x403`, DAC1 volumes
`0x007d → 0x0073`) — a volume change, not a state difference.  **Neither is an
idle capture:** the reference's idle state (`R0x200 = 0x0010`,
`R0x003 = 0x0000`, `R0x04C = 0x1F25`, `R0x732 = 0x6020`) was measured with
targeted single-register `pbi2c rd16` reads and is recorded in report 205 §5g,
not in these files.

These are the baseline for any future WM8994 comparison: **diff our live register
file against these first** before theorising (report 205 §5f).


## WM8994 oracle + Linux captures (session 43)

Taken to settle why MCLK1 does not clock under Linux (reports 207/208).

| file | when |
|---|---|
| `wm8994-oracle-live-2026-11-12.txt` | minimal 1917 oracle, `io-audio` running: codec ranges, SCRM `AUXCLK1`/pad/CM2, and the AUXCLK1 causality tests |
| `wm8994-linux-capture-2026-11-12.txt` | our Linux image: idle/stream codec, the SoC-vs-reference diff table, the codec freeze detector, the PRM/CKGEN diff, and the ruled-out list |


## WM8994 PM/CM comparison and the ABE-refclk fix (session 44)

Taken to run and close the power-domain/CM hypothesis, then to fix
`CM_ABE_PLL_REF_CLKSEL` (report 209).

| file | when |
|---|---|
| `wm8994-pm-cm-2026-11-12.txt` | both OSes: `PM_*_PWSTST` and `CM*_CLKSTCTRL`, the oracle causal test (Linux CM policy on the working reference), the Linux detector runs and the write-order replay, and the three-image DPLL_ABE comparison |
| `wm8994-e5-master-srg-2026-11-13.txt` | session 45, both E5 boots (the wrong 12.288 MHz SRG base and the correct 49.152 MHz one), the clock tree, the rate measurements, the codec reads, the PCM-ring and FIFO-status diagnostics, the pad dump, the full register diff against the reference, and E6/E9 (oracle pads during playback; the two-link build and the stalled data port) |


## WM8994 E10 — the codec is on McBSP3, and the stereo path works (session 46)

| file | when |
|---|---|
| `wm8994-e10-mcbsp3-2026-11-13.txt` | the oracle's routing log (`AIF 0 Downlink: …->MCBSP3`), the full pad range, the McBSP3 register block, the Linux two-link pads/`XCR2 = 0x8041`, the codec registers, and the operator's both-ears verdict |

This is the capture behind report 214.  Note that user-space reads of the
idle McBSP1/2 register blocks abort (`SIGBUS`); only the active McBSP3 target
reads (trap 206).

## WM8994 speaker path — line outputs, `spk` low, GPIO1_15 high (session 47)

| file | when |
|---|---|
| `wm8994-speaker-2026-11-13.txt` | (A) the minimal 1917 oracle with `Headphone Select` = false and `audio_out` playing — the full 1865-register dump that shows the speaker route (`PM3 = 0x3cf0`, `R0x01e = 0`, `R0x034/035 = 1`, `R0x036 = 0`, `R0x038 = 0x80`, `R0x039 = 0x1c8`, `R0x04c = 0x1f25`, `R0x060 = 0`); (B) our Linux image during the same speaker playback (readable registers via the regmap debugfs) |

This is the capture behind report 215.  Read it with the caveat that the regmap
debugfs side (B) is the driver's cached/intended state, not a silicon read
(trap 207).  The decisive board facts are the GPIO states recorded in the report
(`spk` out lo, `boost` out hi while playing).

## WL1283 session-50 probes (reports 228/229)

| file | what |
|---|---|
| `wl1283-bt-probe-2026-11-14.txt` | the BT-core liveness probe on Linux `0xBAFD9B3B`: baseline (no `BT_EN`) and three pulses, with the pad/GPIO2/UART2 evidence (`pad 0x4A10007C = 0x00030003`, `DATAOUT` bit 23 0→1, `LSR = 0x60`) — silent |
| `wl1283-slow-clock-2026-11-14.txt` | full `dmesg` of image `0x91E22899` (kernel #58): the identification ladder at 400/300/200/100 kHz and the decoded `CTO`-only `STAT` at 100 kHz |

Read them with report 229's caveat: the `PBC: mmc4 try …` lines come from a
pre-existing trace, `PBX: … CMD…`/`PBIRQ`/`PBCMD` from the archived 66-line
instrumentation, and the experiment was reverted afterwards.

## WL1283 bring-up (reports 230/231)

| file | what |
|---|---|
| `wl1283-enumerate-2026-11-14.txt` | the card enumerating after `CLK32KG` is enabled: `CLK32KG = 07/01/55`, `mmc4: new high speed SDIO card`, `0x0097:0x4076`, two functions (image `0x69CDAC94`) |
| `wl1283-wlan-up-2026-11-14.txt` | the full WLAN bring-up: `wlcore: loaded`, `firmware booted (Rev 7.3.10.0.142)`, `wlan0` link/ether, the modules (image `0x9712A086`) — **and the `sdio read failed (-110)` / hardware-recovery loop** (report 231 §6) |

The raw capture is `dmesg`; the `PBR:`/`PBSIO:`/`PBC:` lines are the project's
own driver-binding/bus traces.

## WL1283 stability — the `-110` is ELP (report 232, session 51)

| file | what |
|---|---|
| `wl1283-elp-2026-11-14.txt` | the causal toggle on a working `wlan0`: `echo 2 > …/wlcore/sleep_auth` (ELP) and the `-110` + `wlcore_irq` recovery loop that follows, on the final image (`0x9712A086` + rootfs `7e067560…`).  The header quotes the instrumented run that located the failing transfer (`PBRD addr 0x1efc0 len 84 fixed 0 blksz 256`), which a `dump=1` trace cannot show — it hides the failure (trap 239) |

**It is not a fault capture**: the failure is induced on purpose, in one
variable, to prove the mechanism.  With the driver's CAM default the same read
succeeds and the interface stays up.

## WL1283 scan — accepted, never completed (report 233, session 51)

| file | what |
|---|---|
| `wl1283-scan-2026-11-14.txt` | `iw dev wlan0 scan` with the interface stable: power save, the failed scan, the `wl12xx` IRQ count and the `wlcore: Scan completed due to error.` at the driver's 30 s timeout, which then queues the unintended recovery |

The 30 s gap is the driver's `WL1271_SCAN_TIMEOUT`, not a hang (trap 240).

## hd3/Nura first boot — the eMMC write stall (report 241, session 54)

| file | what |
|---|---|
| `playbook-live-2026-11-15-hd3-nura-boot.txt` | the full first Nura boot `dmesg` from hd3 (image `0x060B25F2`, hd3 at 0x4915): the ext4 mount, `BOOTCTR_FCTRY = 0x1e`, `omapdrm`/Munin readiness, the `mmc1: Card stuck being busy! __mmc_poll_for_busy` at 21.376 s, the journal abort/`emergency_ro`, the second stall at 45.756 s, the `wl128x-fw-4-sr.bin`/`wl128x-nvs.bin` `-2` errors, and the unconditional `PBC`/`PBSIO`/`PBINI`/`PBX`/`PBM`/`PBG`/`PBS`/`PB:` traces (now `pr_debug`) |

**Read the eMMC lines as the failure and the `PB*` lines as instrumentation.**
The stall precedes the `mmc1` rescan/prints; the trigger is the first rewrite of
the bootrom-written NAND, not the logging (report 241 §3).  The `PB*` prints are
now `pr_debug` (dynamic debug); `PBREQ`/`PBIRQ` stay behind `pb_trace` (§6).

## Munin touch — evdev, raw report and driver trace (session 57)

| file | what |
|---|---|
| `touch-munin-2026-11-16.txt` | the chip's raw report stream with the driver unbound (a stable hold, a smooth drag, and five fast double-taps giving 14 contacts with 76–118 ms lift gaps); the `PBTS` driver trace showing **2 reads across a 480 ms contact** while the chip's counter advanced 40 samples; the evdev+character alignment for a slow `hello` (8–33 ms end-to-end); and the position-ghost example (`h,e,h,h` plus an in-contact move).  This is the evidence behind report 247 and traps 296/297.  The tools (`evcap.py`, `keylog.py`, `muninraw`) lived in `/tmp` and are not tracked. |
| `touch-munin-2026-11-16-session58.txt` | the fixes on kernel `#74`: the clean `a,b,c,BackSpace` run (four contacts, each one down and one up), the `keylog.py` proof that **one backspace contact becomes three `0x7f`** while one `a` tap is one `0x61` and a 1.3 s `a` hold is still one `0x61`, and the DPMS-off observation (taps reach the kernel, `bl_power` stays 4).  Evidence behind report 248 and traps 298/299.  The tools are now tracked in `tools/bench/`. |
| `playbook-boot-2026-11-16-rw-barrier0-grow-dmesg.txt` | the full 696-line dmesg of the first working read-write boot (**kernel `#76`**): `EXT4-fs (loop0): barriers disabled`, the `Card stuck being busy!` / `sector 0` flush at 43 s (the grow's start), and `resized filesystem to 15273984`.  Evidence for report 249 §2–§3. |
| `playbook-boot-2026-11-16-rw-writethrough-dmesg.txt` | the full 694-line dmesg of the final boot (**kernel `#77`**, region 0 `0x294F8E36`): the write-through setting, the one `sync` stall at 45.8 s (`flags 0x900000`), and the complete error review in report 249 §5. |

## Nura on the ARMv7 kernel — boot log and a 4-minute kmsg stream (session 65)

| file | what |
|---|---|
| `playbook-live-2026-11-18-nura-armv7-boot.txt` | the full 707-line `dmesg` of the first Nura boot on `0xC9FEE2D1` (`#105 SMP`, ARMv7, region 0): the `smp: Brought up 1 node, 2 CPUs`, the early WDT `KICK FAILED` followed by the successful `ldr fffc1800->ffe2b400, pet 10s`, the `twl6030_uv_to_vsel: OUT OF RANGE` ×7, the initramfs handoff and `resize2fs` (`152832 → 15273984`), the `mmc1: Card stuck being busy` + lost async WRITE at 27 s, `audio-ldo: disabling` at 31.8 s, and the DSI/TCON timing.  It was taken before the ARMv7 modules were installed, so the `.gnu.linkonce.this_module … must match` lines are the **old** modules (0 after the install + reboot).  Report 263 §3. |
| `playbook-live-2026-11-18-nura-kmsg-stream.txt` | 72,992 bytes of `/dev/kmsg` (records 0–722) streamed to the ACM and captured host-side for 240 s with **no disconnect**, followed by 90 s idle with the port closed (still up at uptime 376 s, no `VUSB` line).  The capture is the evidence that the USB teardown is intermittent, not an idle timer (report 263 §4a; trap 337; `docs/contradictions/usb-vusb-drop-idle-vs-intermittent.md`).  It also shows `twl6030_charger … battery with vmax -22 imax: -22` and `thermal thermal_zone2: Unable to get temperature, disabling!`. |

## MUSB mailbox fault — DRAM ring with `PBMBX` markers (session 66)

| file | what |
|---|---|
| `musb-mailbox-fault-2026-11-19.txt` | decoded DEBUG_LL ring from two hung boots of the instrumented stock-mailbox kernel on dual-core (`0xF1AA4568`: entry marker only; `0x405E8997`: + per-branch markers), recovered via warm reset + the quiet read-back image.  Shows valid entry pointers (`status=4`, `otg->set_vbus = 0xc0729b94` = `omap_usb_set_vbus` text), `sv` still valid immediately before `otg_set_vbus()`, and the Oops at `PC = 0xc2c05800` (`kmalloc-1k` slab), `LR = omap_musb_set_mailbox+0x1e0`.  Some bytes are corrupted by the shared dual-core `printascii` ring (trap 332).  Report 264 §2; raw dumps under gitignored `local/work/r2-session66{,-m2}.bin` (sha256 in the capture header). |

## Exact duplicates

These pairs are byte-identical; keep one of each when pruning.

| file | duplicate of |
|---|---|
| `oracle-live-2026-11-16-ring-and-cpu.txt` | session 61: the DEBUG_LL ring read *after* a QNX boot (both rings and the pbmon shadow are `0xAA` fill, no printable run in 64 KiB, while the IFS region keeps data); `pidin info` from the live oracle (`Processor1` **and** `Processor2`, both `Cortex A9 MPCore 1008MHz`); the user-space `mmap_device_memory` accessibility table for the SCU/WUGEN/SAR/DPLL/PRM ranges; the SMC probe (`SIGILL` for `0x102`–`0x105`); and the SMP kernel's own tail from the zero + silent-read-back capture (`SLUB … CPUs=2`, then the RCU geometry line).  Report 254 |
| `playbook-live-spare-2026-10-26-clean-mmc2-noidle-ring2.txt` | `…-clean-mmc2-noidle-ring.txt` |
| `docs/reports/data/live-info-2026-11-01/dsp_os_metrics.bin` | `…/installer_metrics.bin` (the DSP metrics read is a stub; both are zero) |
| `playbook-live-2026-10-21-after-0x2004.txt` | `playbook-live-2026-10-21-nv-0x2004.txt` |
| `playbook-live-2026-10-21-after-0x2040.txt` | `playbook-live-2026-10-21-nv-0x2040.txt` |
| `playbook-live-2026-10-21-after-0x2801.txt` | `playbook-live-2026-10-21-nv-0x2801.txt` |
| `playbook-live-2026-10-21-after-0x2802.txt` | `playbook-live-2026-10-21-nv-0x2802.txt` |

## Near-duplicates

These are distinct captures but differ only in one or a few bytes; keep the
pair only when a report needs a before/after comparison.

* `after-0x2074` vs `nv-0x2074`: 1 byte.
* The 13 `…-ring.txt` files of 648 bytes are distinct captures that differ by
  up to 4 bytes (the ring header/count).
* The 19 `…-ring.txt` files of 32,549 bytes are **distinct** captures from
  different experiments, not copies.
* The 8 `…-ring-*.txt` files of 6,080 bytes are the four breadcrumb rings from
  two sessions (distinct contents).

## What proves what

| capture group | used by |
|---|---|
| `playbook-live-2026-10-20-*` | boot ROM / IRAM mapping (reports 65, 152) |
| `playbook-live-2026-10-21-*` | NVRAM records `0x2002`/`0x2004`/`0x2040`/`0x2074`/`0x2801`/`0x2802` (reports 74–79) |
| `playbook-live-2026-10-25-*` | spare-unit RPMB/NVRAM read-only sweep and the `TEST_PAD` rehearsal (reports 92, 95) |
| `playbook-live-spare-2026-10-26-clean-*` | the clean-kernel boot captures, ring buffers and per-experiment event logs (reports 103–109) |
| `playbook-live-spare-2026-10-27-*` | live QNX display/register captures (reports 118, 121) |
| `twl6030-{linux,qnx}-2026-11-08.txt` | the both-OS TWL comparison (report 192) |
| `wlan-oracle-up-2026-11-14.txt` | the oracle's whole-session slog, including the reference's live WLAN bring-up (`sdioAdapt_ConnectBus: Send commands sequence: 0, 5, 3, 7` → firmware `Rev 7.1.4.10.77`); report 217 |
| `wlan-qnx-state-2026-11-14.txt` | stock TabletOS with `ti0` RUNNING: CORE/WKUP pads, GPIO1/2, `CM_PER`/`CM2`/`PRM`, TWL `0x80`–`0xB5`; report 218 |
| `wlan-linux-state-2026-11-14.txt` | the same ranges on our Linux boot, for the report-218 diff; report 225 reads its `CM2` domain modes |
| `ring-handoff-2026-11-16.txt` | the DEBUG_LL ring hand-off: the proof that `+0x1000` is the character array at #3840, the per-boot segmentation of one ring (3208/3943/4211 characters), the recovered `rcu2` log showing **`rcu_init()` completes**, the watchdog timing decode (kernel entry at 7.450 s of 7.812 s) and the first SMP boot to userspace; report 255 |

## GPU client presentation (session 68)

`grim` captures of the catacomb compositor (1024x600) after the PRIME-only
`wl_drm` patch (catacomb `1.5.0-r10002`).  They are **PNG screencopies**, not
register dumps.

| file | what it shows |
|---|---|
| `session68-screen-black.png` | the compositor frame with **only its gesture bar**: the pvr dmabuf client surfaces (`epitaph` bar, `tabula` wallpaper) are missing — the presentation failure |
| `session68-screen-restored.png` | the safe state after `/etc/catacomb/initrc` unsets `MESA_LOADER_DRIVER_OVERRIDE` for the clients: wallpaper, status bar and keyboard display (clients on `wl_shm`, compositor still on the SGX) |

Report 269 §4e–§4f; traps 345/346.

## GPU buffer accounting and the pitch fix (session 70)

Text captures from the shell probes in `tools/bench/gpu/` (Python `ctypes`, so
they run on the unit without a compiler).  Each records the **kernel's** view
(`/sys/kernel/debug/dri/omapdrm.0/gem`), not a userspace guess.

| file | what it shows |
|---|---|
| `gpu-tiler-exhaustion-2026-11-24.txt` | the trap-349 mechanism: node map, the `-12 (3)` / `dma_buf_map_attachment` chain, the 10/10 threshold (59.4 MiB clean vs 112.3 MiB fail), and the `WARN_ON(pin_cnt > 0)`; report 270 |
| `gpu-8x-allocation-multiplier-2026-11-24.txt` | the 8× measured three ways — `libgbm` on `renderD128`, the DDK's own `PVRDRIBufferCreate`, and the faithful raw `CREATE_DUMB` baseline; report 270 §0.2 |
| `gpu-pitch-fix-2026-11-24.txt` | the root cause and the fix: the logged `CREATE_DUMB 1x<bytes>` arguments, the pitch-alignment effect, and the 1.00× result after re-expressing as `width=<bytes>, height=1`; report 271 |
| `gpu-pitch-fix-desktop-2026-11-24.txt` | the deployment: the wrapper/`.desktop` form, a clean boot with zero DSI errors, the idle 14.0 MiB tree, and 8/8 clean client runs; report 271 §5 |

## hd3 rebake: the first post-flash boot (session 71)

| file | what it shows |
|---|---|
| `rebake-2026-11-25-boot1-evidence.txt` | the first boot after flashing the rebaked hd3 image: the DSI wedge at boot+37 s (`dsi_if_enable to 0`, `NO PACKET_SENT`), the compositor alive and `dpms on` (so it is not a dead process), the healthy touch IRQ (118: 20,126 events), the GEM tree, and the clean second boot (0 DSI errors) |

Report 272 §4; `reboot -f` cleared it.  **Session 73 retired the "power-button
release → DPMS binding" explanation**: the OS registers **no** hardware buttons at
all, so those initrc bindings are dead code.  The wedge is the boot-time DSI fault
of trap 377 (`NO_PACKET_SENT` with `polls=2000`, where a healthy boot returns
`polls=1`).

## Kumo / WPE WebKit GBM export (session 72)

| file | what it shows |
|---|---|
| `kumo-gbm-export-2026-11-26.txt` | the live re-run of the GBM/PRIME probes (`gbmplane.py`, `gbmprime.c`, `gbmprime2.c`) on `renderD129`/`card1`/`card0`, and the two Kumo logs.  **The pvr node gives a rendering buffer `plane_count=1` but no fd and no GEM handle** (`gbm_bo_get_fd` = -1, `handle_for_plane` = `0xffffffff`, `drmPrimeHandleToFD` = -1), while omapdrm exports; `card1` is already DRM-master (`EBUSY`); there is no `CREATE_DUMB` (a real DRI image).  Plus `Failed to extract DMA-buf attributes from GBM buffer` and the `SGXKickSubmit`/`FreeResourceByPtr` lines |

This is the evidence behind report 275: WebKit's `AcceleratedSurface` needs a GBM
dmabuf and the closed pvr DDK cannot export the buffer it allocates.  The probes
are tracked at `tools/bench/gpu/`.  The probe output is reproducible; the `dmesg`
chain was measured live during the runs and is gone after the reboots (§E).


## SGX540 open-stack port (session 73)

Three captures from the first hardware work on the open `powervr_sgx` port:

| file | what it shows |
|---|---|

The probes are tracked at `tools/bench/gpu/sgxcoreid.py` (safe) and
`sgxusecodebase.py` (**DO NOT RUN** — trap 376).  The fact sheet
and traps 368-382 are the operational record for session 73.

## SGX540 open microkernel, first run (session 74)

Three captures from the session that got the microkernel running:

| file | what it shows |
|---|---|

Session **75** added one more, and it answers the question the three above left
open:

| file | what it shows |
|---|---|


operator-supplied GPL-2 DDK 1.8 drop; traps 384-404 are the operational record
for sessions 74-76, and reports 277-279 are the reports.

`docs/reports/data/` is indexed by the reports that produced it; the report
INDEX (`docs/reports/INDEX.md`) says which report is current for a topic.

Session **76** added two, and the first is the one to read before quoting
anything the earlier captures say about *entry counts*:

| file | what it shows |
|---|---|

citing any dispatch number from sessions 74–76: the register readings in the
earlier captures stand, but their *entry counts* do not.

Session **77-78** added one, and it covers sixteen boots across two sessions —
the tick fix, the instrument corrections, and the dispatch fix:

| file | what it shows |
|---|---|

Session **79** added one, covering the first render campaign (boots 1-7):

| file | what it shows |
|---|---|

Session **90** added one — the first run of Kumo against the fixed render node:

| file | what it shows |
|---|---|
| `kumo-render-node-2026-11-30.txt` | `WPEWebProcess` on dev 129 and **no** "Failed to extract DMA-buf attributes" (the buffer path works), but the page stays gray: a one-shot `GetHandleStructure: Handle type mismatch (6 != 5)` / `(6 != 4)` at the first composite, where 5 = `PVR_HANDLE_TYPE_MEM_INFO` and 6 = `SYNC_INFO`. |

Session **91** added one — the same stack, run again, and the mismatch does not
reproduce deterministically:

| file | what it shows |
|---|---|
| `kumo-handle-errors-2026-12-06.txt` | Three runs of the same stack failed with **three different** `GetHandleStructure` refusals, all one-shot at the first composite: session 90's `type mismatch (6 != 5)` (ordinal 151), run 2's `Handle index out of range (4294967295)` (149, i.e. handle **0**), run 3's `Handle not allocated (index: 317)` (150, i.e. handle 318).  Ordinals read from `servicesext.h` — they agree with the message, so session 90's "coincidence of numbering" was over-cautious.  `HANDLE_TO_INDEX(0) == 0xFFFFFFFF` and `HANDLE_TO_INDEX(318) == 317` confirm the indices arithmetically.  The client logged `SGXKickSubmit: failed call to SGXDoKick (149/150)`.  Every run wedged `catacomb` in `LinuxEventObjectWait` with **0** `HWRecoveryResetSGX` / **0** extra `PVR_K` / **0** DSI errors — a blocked fence, not trap 472's recovery loop.  The `PVR_ABI_COMPAT` struct fork is **eliminated**: the shipped UM header has only the 32 arm. |

Session **91** added a second, from the instrumented KM that named the field:

| file | what it shows |
|---|---|
| `kumo-kick-field-2026-12-06.txt` | A `PVR_DPF` in `SGXDoKickBW` dumping every handle per kick, tagged with the PID.  **Control:** `catacomb`/`tabula`/`epitaph` kick cleanly and *do* carry source syncs (38 kicks, `numSrc` 1–4, 0 failures in 96 kicks).  **Result:** `WPEWebProcess` (pid 1796) fails at **`ahSrcKernelSyncInfo[0]`** with `e=149` — the kick's first *source sync*, i.e. a fence — while `hDevCookie`/`hCCBKernelMemInfo`/`hTA3DSyncInfo`/`h3DSyncInfo` all pass on the same kick.  **Consequence:** forcing WPE to `RenderTargetSHMImage` would NOT fix it, because `RenderTargetShareableBuffer::sync()` still creates/imports fences (`eglCreateSyncKHR` → a PVR sync object), which is the failing handle.  Module reverted and proven (`1b561565…`, 0 `S91KICK` lines).  **CAVEAT: its handle VALUES are `%p` hashes and worthless — see the next row.** |

Session **91**, instrument 2 — the same field, with real values:

| file | what it shows |
|---|---|
| `kumo-kick-values-2026-12-06.txt` | `%lx` instead of `%p` (the DDK formats through `vsnprintf`, so `%p` is hashed — instrument 1 printed `hCCB=9dd237b3` for all 226 kicks from 8 processes).  Real values are **small integers**: `hDev=1 hCCB=15 hTA3D=18 h3D=24`, so `HANDLE_TO_INDEX(h) = h−1` **does** hold (the earlier withdrawal of that arithmetic was the error).  The failure is **`ahSrcKernelSyncInfo[0] (h=222, e=150)`** — handle 0x222 = **546**, index 545 **inside** the table but `HANDLE_NOT_ALLOCATED`: a **stale** handle, and the next kick (`s0=200`) succeeds.  **1 failure in 556 kicks.**  New this run: `catacomb` did **not** wedge (0 threads in `LinuxEventObjectWait`, IPC responsive) — it is **`ThreadedCompositor` inside the web process** that blocks on the refused fence, which is why the desktop stayed healthy and the page is still gray. |

Session **91**, instrument 3 — the handle's lifetime (`handle.c` SYNC_INFO
alloc/free + the kick):

| file | what it shows |
|---|---|
| `kumo-null-srcsync-2026-12-06.txt` | **The decisive result.** `WPEWebProcess` (pid 1818) submits a kick with **`ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] = 0`** — a **NULL** handle — and **no `ALLOC` in the whole log ever hands out `h=0`**.  `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒ `e=149 INDEX_OUT_OF_RANGE`.  4 such kicks, 4 failures; every `nsrc=0` kick passed.  `catacomb` (pid 1553) kicks with real source syncs (`0x122`–`0x13a`, `nsrc` 1–2) and never fails, so the **KM's handle machinery is correct and the bug is userspace**.  The three observed errors (149/150/151) are the same defect with whatever value happened to be in that slot. |

Session **92** added one capture, for the patched run (the evidence is a log
this time, because the patched library was actually deployed):

| file | what it shows |
|---|---|
| `kumo-srcsync-guard-run-2026-12-07.txt` | The **zero-handle guard** (report 298 §10, `tools/bench/gpu/gles2-srcsync-guard.py`) applied to `libGLESv2_PVR_MESA` at `0xba88` — `ldr r6,[r1,#20]` + `cbz r6, baa4` — stock `ce00fb37…` → patched **`5727eaa7…`**.  **Result: not one handle error of any kind** across two full Kumo runs (no 149/150/151, no `SGXKickSubmit` failure), and the desktop unregressed (SGX540, 0 `PVR_K`).  **But the page still does not composite, and the wedge changed:** `catacomb` now *spins* (`wchan` 0, ~39 % of a core) in `ioctl` on fd 27 (`/dev/dri/renderD129`), command `0x401c6440` = `DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`, returning `0xb` EAGAIN; `epitaph` freezes; `grim` hangs.  0 `PVR_K:(Error)`, 0 DSI, no `HWRecoveryResetSGX`.  Also records the two patch drafts that were rejected (deleting the loop's `cmp`/`beq`; dropping `cbz r5, bac6`) and why. |

The source read itself is in report 298: the shipped `libGLESv2_PVR_MESA`
producer, the shipped `libsrv_um` consumer, and the shipped KM source in
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`.  The three
`kumo-*-2026-12-06.txt` captures above remain the *symptom*; report 298 is the
*cause*.

Session **93** added one, which **names the remaining wedge and corrects the
"busy retry with EAGAIN"**:

| file | what it shows |
|---|---|
| `kumo-wedge-eventobjectwait-2026-12-08.txt` | Kumo fetched the page and then `catacomb` **blocked** in `LinuxEventObjectWait` (`state=S`, **0** CPU ticks over seconds), all six kumo/WPE processes frozen, 0 `PVR_K:(Error)`, 0 `HWRecoveryResetSGX`, 0 DSI errors, every DRM handle still held (18 rows — a stalled fence, not a leak).  The in-flight `PVRSRV_BRIDGE_PACKAGE` (`ui32BridgeID = 0xc01c6749`) decodes to **`PVRSRV_BRIDGE_EVENT_OBJECT_WAIT` (index 73)** with OUT `eError` = **9 (`PVRSRV_ERROR_TIMEOUT`)** — a retry on a GPU fence the kick never signals.  Also records that the bridge ioctl **cannot** return `0xb`/EAGAIN (`BridgedDispatchKM` forces `err = 0` and puts the failure in `eError`; a healthy client's 1081 calls were all `ret=0`; enum 11 is `INVALID_SWAPINTERVAL`, not RETRY = 24; `/proc/PID/syscall` shows arguments only), that this run was the **blocked** form rather than session 92's **spin**, and that a mid-flight OUT read is the previous call's result. |

Session **101** added one — the post-flash boot stall ring capture and the
CPU-1 monitor SMC reproduction:

| file | what it shows |
|---|---|
| `playbook-live-2026-12-15-boot-stall-smc-cpu1.txt` | Hung r9 and r8 boot logs recovered from the persistent DEBUG_LL ring in DRAM (`0x90000000`, `RHND` handoff): r9 stops after the first `random: pbrpmb: uninitialized urandom read` at 1.759796 s (WDT2 already reprogrammed to 58.6 s at 0.444 s; `/init` ran at 1.439 s); r8 stops after the second nonce read at 1.732452 s.  Also the r7 `taskset` matrix: `counter`/`read` (MMC only) succeed on CPU 0 and CPU 1, `blockscan` (adds `/dev/pbunseal` SMC) succeeds on CPU 0 and **freezes the unit from CPU 1**.  QNX `rpmb-omap4` carries the same `can't set runmask` string.  Validation builds: topup-off 6/6 reboots, pinned+topup 6/6 reboots, r10 automatic top-up write `0x1d -> 0x32 PASS`, then `0x31` no-write. |

Session **102** added one — the Android/Waydroid boot-loop evidence (Section
§3b of the session):

| file | what it shows |
|---|---|
| `playbook-live-2026-12-16-waydroid-swiftshader-crash.txt` | Waydroid/Lineage 20 ARM started via the Cheip helper + `waydroid session start`: Session/Container RUNNING, `/dev/binderfs/binder` mounted, both `/dev/dri/renderD128` (omapdrm) and `renderD129` (pvr) exposed, yet **`sys.boot_completed` never 1** (>10 min).  Guest RenderEngine = `ANGLE (Google, Vulkan 1.2.0 (SwiftShader Device (LLVM 10.0.0)), SwiftShader driver-5.0.0)`; **SurfaceFlinger loops with `signal 0 (SIGSEGV), code 2 (SEGV_ACCERR)` in `/vendor/lib/hw/vulkan.pastel.so sw::DrawCall::setupSolidTriangles+84`** (logcat 1976 `F DEBUG`/`Fatal signal` lines; `init.svc.surfaceflinger=restarting`, `zygote=stopping`).  Guest props `ro.hardware.egl=angle`, `ro.hardware.vulkan=pastel`, `ro.hardware.gralloc=default`, `gralloc.gbm.device=/dev/dri/renderD128` (omapdrm) while `waydroid.cfg`/`waydroid.prop` say `ro.hardware.egl=swiftshader`.  Host PSI readable (`some avg10=51.85`); guest `libpsi: /proc/pressure/memory write failed ... errno=22` and `LowMemDetector: Failed to register psi trigger`.  Container/session stopped again; no Android app installed/launched. |

Session **103** added three — the 1917 reference TabletOS A/B (same probes on
QNX and Linux):

| file | what it shows |
|---|---|
| `playbook-live-2026-12-16-qnx-clocks-and-memory.txt` | Live `memdump3` reads on the reference: DPLL_PER block (`CLKSEL 0x2801` = 768 MHz, `M7 0x25` = ÷5 = 307.2 MHz, `M2 0x808`, `M5 0x329`…), `CM_SGX_SGX_CLKCTRL 0x01070000`, `CM_CLKSEL_DPLL_CORE 0x7D05` (800 MHz), CM1/CM2 windows, **EMIF1/EMIF2 `SDRAM_CONFIG 0x80001AB9`, `REFRESH 0x00000618`, `TIM1 0x10EB0662`, `PWR_MGMT 0`, `L3_CONFIG 0x070700FF`** (identical to report 263 §4b's Linux values), DMM `LISA_MAP_0 0x80640300`, and PL310 `AUX_CTRL 0x1E070000`, `TAG_LATENCY 0`, `DATA_LATENCY 0x111`.  Then the same `tools/bench/membw.c` on QNX (read 0.32–0.44 GB/s at 64 MiB, prefetch 0.45, threads 0.40/0.46/0.47, chase 4M/64M **47.2 ns**) and on Linux (0.16 GB/s, chase **197.3/291.8 ns**) at 1008 MHz. |
| `playbook-live-2026-12-16-gles-sensors-and-buttons.txt` | The reference GLES benchmark (`EGL 1.4 build 1.7@788837`, `PowerVR SGX 540`, `OpenGL ES 2.0 build 1.7@788837`): femtovg sequence 0.073 ms/path = 29.1 ms/frame, batched 3.27 ms/frame, fill 25.0 ms, barrier 21.0 ms.  Live `/dev/sensor/*` samples (accel m/s², mag µT, gravity, gyro, orientation FACE_UP), the `/pps/services/{input,accelerometer,sensor}`, `/pps/system/{buttons,keyboard}` objects, and the live button monitor: GPIO1 bit 20 low = `bid_minus`, bit 21 = `bid_playpause`, bit 22 = `bid_plus`, active-low, with the operator's presses. |
| `playbook-live-2026-12-16-qnx-platform-and-storage.txt` | Reference identity (`QNX 6.6.0`, 2× Cortex-A9 1008 MHz), the full `pidin arg`, `/dev` and `/pps` listings, and the read-only eMMC probe: sequential 22.8–26.3 MB/s, random 4 KiB **821.5/816.0/812.5 IOPS** at 1/2/4 threads, with offset peeks proving `pread64` reads past 2 GiB are real. |
