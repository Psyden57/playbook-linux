# Decisions

Each entry records a decision, why it was taken, and the evidence that forced it.
Where a decision was taken for a weaker reason than evidence (timing, cost, or
"it cannot hurt"), that is stated.

## 1. Four DSI data lanes

**Decision.** The DSI host endpoint lists five lane pairs
(`lanes = <0 1 2 3 4 5 6 7 8 9>` = clock + 4 data) and the bridge node says
`lanes = <4>`.

**Why.** The reference uses four data lanes. Two lanes force a 75.6 MHz byte
clock; four give the reference's 37.8 MHz.

**Evidence.** `DSI_COMPLEXIO_CFG1` reads `0x2A054321` on QNX (CLK=1, DATA1..4 =
2,3,4,5) versus `0x2A000321` for a two-lane build. The arithmetic agrees:
1024x600 at 60 Hz RGB888 is 50.4 Mpixel/s x 24 bpp = 1.2096 Gbps; over 4 lanes
that is 302.4 Mbps/lane = 37.8 MHz byte clock = QNX's `DSI_VM_TIMING3`
`TL = 1008` (1008 x 625 x 60). After the change `COMPLEXIO_CFG1`,
`VM_TIMING3` (`0x03F00258`), `DSI_IRQSTATUS` (`0x80`) and
`VC_IRQSTATUS(0)` (`0x4`) all became byte-identical to the reference
(report 121 §11, §11.1). `DSI_GNQ[11:9]` reset value 4 means 1+4 = 5 lanes are
supported, so a five-pair list is legal (report 118 §8.2). Reports 111 and 118
§8.1 assumed two lanes and 118 §8.2 called the resulting 2x rate "benign"; both
are superseded (`KNOWN-ISSUES.md` §3.1).

## 2. Match `DSI_CTRL` to the reference

**Decision.** Two bits of the video-mode `DSI_CTRL` setup in
`drivers/gpu/drm/omapdrm/dss/dsi.c` are overridden for this board:
`CS_RX_EN = 0` and `VP_CLK_POL = 1`, with a comment.

**Why.** It was the only remaining difference in the stream configuration, and
one of the two bits has a real effect on the video port.

**Evidence.** Decoded from TRM Table 10-530 (report 121 §11.2): upstream sets
`CS_RX_EN` (bit 1, receive-path checksum, irrelevant to a transmit-only link)
and clears `VP_CLK_POL` (bit 8, video-port sampling edge); QNX has the opposite
of both. After the change `DSI_CTRL` reads `0x00EAEF9D`, byte-identical to the
reference. This did **not** make the panel show an image.

## 3. Program the TC358764 with the reference's own sequence — and never write `SYS_RST <- 0x1f`

**Decision (supersedes the earlier "do not program it" decision).** The
bridge is programmed with the exact register sequence recovered from
`winch_lcdctl` (report 125), at the reference's point: inside
`dsi_init_dsi()`, after `dsi_proto_config()` and before
`dsi_setup_dsi_vcs()`, with the RESX pulse there, `DSI_VC_CTRL(1) = 0x20009D81`
(HS), and a TX-FIFO drain between packets.  The node still carries
`reset-gpios = <&gpio2 24 GPIO_ACTIVE_LOW>`; **whether `GPIO2_24` really is the
bridge's RESX is open** (`docs/contradictions/gpio2-24-resx-vs-datasheet.md`) —
the pulse is kept because it is in the reference's own sequence.

**Why.** The reference *does* program it.  `winch_lcdctl` calls a full bridge
programmer at vaddr `0x13e50` from `0x1938c`, unconditionally, between the DSI
PHY/PLL programming and the DSI VC enable.  Leaving it unprogrammed left the
panel black; with the sequence the panel first produced a partial image — which
report 129 §5 later withdrew as a panel/TCON transient, not our content; the
real display fix came in sessions 14/15 (reports 131–133).

**Evidence.** (a) The call site and the complete sequence, disassembled
instruction by instruction (report 125 §1–2).  (b) The datasheet names
`LV_CFG[0]` (`0x049C`) as the LVDS enable and `0x04A0[8]` as the PLL
power-down.  (c) QNX's own `-t/-T` self-test proves the reference's writes land
(`GPIO2_DATAIN` bit 4 toggles, report 127 §2).  (d) The earlier "nothing
programs it" evidence (the boot ROM cannot; the second-stage loader has no
display constants; the IFS "only has winch_lcdctl") is consistent — the IFS's
`winch_lcdctl` *is* the programmer, and the call was already printed in report
122 §7.1.  (e) `SYS_RST <- 0x1f` left faint vertical artifacts on the reference
until a battery pull (report 121 §7.6, trap 28); the reference writes
`SYS_RST_LCD` (4).

**Retired variable.** A failed BTA only proves the bridge does not answer
*reads*, not that writes did not land.  The command VC must be in the
reference's state (HS, `0x20009D81`) for the writes to land; mainline's LP/no-DMA
state did not deliver them (report 127 §3).

## 3a. Use the reference's exact DSI PLL words

**Decision.** For this board the PLL is programmed with REGM = 756, REGN = 96,
mX = 6 for both HSDIVs, `PLL_STOPMODE` (CFG1 bit 0) clear, and CFG2 bits 3:1
clear — `CFG1 = 0x14A5E8BE`, `CFG2 = 0x00056000`, byte-identical to QNX.

**Why.** The earlier relay warning "do not force the PLL words" was about the
2× lane-count confusion, which is resolved; with the lanes/timings matched, the
PLL's reference-divider/jitter was the remaining encoding difference, and a
one-frame-then-black symptom is consistent with the PLL stopping.

**Evidence.** Measured: `clkin = 38400000`, `fint = 400000`,
`clkdco = 604800000`, `CFG1 = 0x14A5E8BE`, `CFG2 = 0x00056000` (report 127 §4).
**Honest caveat:** making the PLL exact did **not** by itself produce a held
image; it is kept because it is the reference's state and removes a variable.

## 4. Keep BURST video mode

**Decision.** `MIPI_DSI_MODE_VIDEO_BURST` stays; non-burst is not an option to
try. **Why.** It does not work at this pixel clock, and it fails *early* — the
mode is rejected, so there is no partial state to learn from.

**Evidence.** A non-burst build produced `[drm] Cannot find any crtc or sizes`,
no `/dev/fb0`, and the DSS stayed in standby (trap 31; image `0x5E40C5C1`, which
also had two lanes, must not be used as a reference). The subtype mismatch
between `VP_CTRL_EVTMODE` and QNX's `DSI_CTRL` bit pattern remains an open
question in report 121 §7.3 item 3, but burst is the mode the reference runs.

## 5. gpio-hog rather than a `regulator-fixed` GPIO for pre-probe enables

**Decision.** Every display enable line that must be true before a device probes
is a `gpio-hog` on `&gpio2`, `&gpio1` (line 16 for the gate, plus 9/12/13/28/29
and GPIO1 2/6/14).

**Why.** A `regulator-fixed`'s GPIO is only driven when the regulator is enabled,
i.e. from `regulator_init_complete()` at `late_initcall_sync`, which races async
device probing. A gpio-hog is applied at gpiochip registration — early and
deterministic.

**Evidence.** Same image, two boots: one bound `lm3532-led`, the next did not,
and an I²C probe that NAKs is never retried. With the hog, every boot since has
bound (report 120 §1.1, trap 22). `GPIO2_16` is the LM3532's I²C gate, proven
causally (line low → `0x38` NAKs; high → ACKs; low again → NAK again, report 120
§0.3).

## 6. VAUX1/2/3 held at 2.8 V with `min == max`

**Decision.** `&vaux1`, `&vaux2`, `&vaux3` carry
`regulator-min-microvolt = regulator-max-microvolt = <2800000>` plus
`always-on`/`boot-on`.

**Why.** That is the reference's own state, and Linux had the rails "enabled"
with no voltage programmed. `min == max` makes the regulator core apply the
voltage at registration (`apply_uV`), which is the only way to force a rail from
the DT without writing a consumer driver.

**Evidence.** `pmic-twl6030-ctl get_state/get_vout` on the reference shows
vaux1/2/3 ON at 2800 mV; Linux exposed `VAUX3_6030` with no `microvolt` at all,
and forcing it removed a real fault — before VAUX3, any transfer to `0x38` hung
the I²C bus and reset the unit; after it, the client enumerated and simply
deferred (report 118 §9.2, §9.6.1; report 120 §0.2).

**Honest caveat.** Forcing the rails did **not** make `0x38` answer; the actual
gate turned out to be `GPIO2_16` (decision 5). The rails are kept because they
match the reference and cost nothing, not because they fixed the backlight.

## 7. initramfs-only userspace

**Decision.** Userspace would be an initramfs only: no separate root filesystem,
no modules, no busybox, no shell. PID 1 plus a
purpose-built console, everything static, every relevant config `=y`.

**Why.** A missing root filesystem is what killed the first bring-ups (the kernel
panicked in `prepare_namespace()` and the panic looked like a hardware freeze),
and an initramfs removes the block layer, the filesystem and the media writes
from the experiment. It also makes every boot cheap and reversible.

**Evidence.** Report 109 §8: a static initramfs `/init` as PID 1 avoids
`prepare_namespace()` entirely, and the "global CPU halt at ~1.5 s" turned out to
be that VFS panic with IRQs disabled. Report 118 §11: several DT nodes have
drivers built as `=m` and this kernel cannot load modules, so they silently never
bind — hence `PWM_TWL=y`, `PWM_TWL_LED=y`, `SPI_SPIDEV=y`, `LEDS_LM3532=y`,
`DRM_OMAP=y`, and `TWL6030_GPADC` left as `=m` only because its parent `IIO` is
`=m`.

**Cost.** Every config change is a rebuild plus a flash cycle; no module can be
tried on the running unit.

## 8. The agent must not write RPMB (or the eMMC, or the NVRAM) — superseded in part (session 18)

**Session 18 update.** The operator dropped the blanket eMMC prohibition:
writable eMMC for **our own** data is allowed (§18).  The RPMB rule is also
moving — the goal is for Linux to perform the `BOOTCTR_FCTRY = 0x32` top-up
itself so the unit is independent of QNX.  That is gated on the static-RE
verdict (report 141): if the key is accessible to Linux, the verified
one-write/readback shape is the only RPMB write permitted; if not, the top-up
stays a QNX/operator action.  **NVRAM remains read-only.**  The reasoning below
is the history, and it still governs the *form* of any RPMB write.

**Session 20 correction (the rule is absolute again).**  The first Linux
write-back — a *captured, genuine* `BOOTCTR_FCTRY = 0x32` block with a verified
frame MAC — was accepted by the device (`result=0`, read-back identical) and the
spare then stopped booting (report 149).  So the "Linux performs the top-up"
goal is **not** a licence for an agent to write RPMB: `SAFETY.md` §6 now says an
agent never writes RPMB, at all, and any top-up is the operator's, from a booted
OS, with a readback.  The transform is still unreproduced (reports 148/156).

**Decision (as originally taken).** `BOOTCTR_FCTRY` maintenance is out of bounds for automated work.
It is done by the operator's startup script (`top_up_bootctr`; a source copy at `local/work/devuser-startup.sh`) on the unit, or by the
operator by hand.

**Why.** The record lives in RPMB behind an authenticated write path (nonce +
secure-monitor MAC + monotonic write counter, key KEK-derived). `0` and `> 0x32`
are **not** a fallback: the bootloader refuses to boot at all — "expired factory
mode" — and recovery is physical (desolder the eMMC, clear the record, resolder).
One unit is in that state. Report 116 §2.2.

**What "must not write" does not mean.** Writing exactly `0x32` is the normal,
intended top-up — it is how the current state was reached, from QNX, once per
TabletOS boot. The rule is narrower and harder: **no write is ever tested on the
working unit**, every write is exactly 4 bytes at offset 0 and is verified by
readback, and `>`/`>>`/`O_TRUNC` are brick operations. `SAFETY.md` §2 has the
full set; report 92 §5.2 is the write recipe.

**Evidence.** Report 116 §1–§2: RPMB, not NVRAM; every factory/CRC boot
decrements the counter (measured 50 → 49 on the 5-byte reseal, report 95 §4);
the reference implementation is `/accounts/devuser/startup.sh`, which verifies
its own write by readback. Report 116 §2.1 records the trap that a *static*
reading of `0x32` was only static because that script repairs it every boot —
and session 10 later showed the script had been writing the brick value
`0x00000000` while logging "ok"
(`docs/contradictions/bootctr-drain-vs-session10-readings.md`).

## 10. Region 0 only — no A/B staging for our image

**Decision.** Our image is written to region 0 and verified there. Region 1 is
not prepared as a fallback, and the NVRAM A/B record `0x2074` is not used to
point a factory boot at a region.

**Why.** The factory path hardcodes region 0, verifies it *once*, and never reads
`0x2074`; only the product/ECDSA path has the requested/actual-region fallback.
A "fallback image" would have to occupy region 0 too, so the real fallback is the
pre-OS `0xF7` reflash.

**Evidence.** `0x800142B0` reads the RPMB selector and does `region := 0; bl
0x80014148; return` on a nonzero value (reports 89 §3.5, 94 §0, 97 §0); the
5-byte reseal booted with `0x2074` and `0x2801` byte-identical, i.e. nothing read
region 1 (report 95 §5). The earlier plan in report 85 §1–§3 assumed a global
selector and A/B fallback and was wrong — see
`docs/contradictions/85-ab-fallback-vs-factory-region0.md`.

## 11. The pristine 6.15.11 tarball is part of the repository payload

> **Superseded in part by §33 (session 30):** the current diff baseline is
> **7.3.3**, with `local/pristine/linux-7.3.3.tar.xz`.  The 6.15.11 tarball
> remains in the payload as the reference and is still never removed.

**Decision.** `local/pristine/linux-6.15.11.tar.xz` (151 MB, gitignored like the
rest of `local/`) is the canonical copy of the diff baseline.  The pre-extracted
tree under the wsl-migration directory is a convenience, not a dependency.

**Why.** The kernel patch is only trustworthy if it can be *re-verified*, and
until session 14 the only pristine 6.15.11 tree lived outside the repository.  A
single external clean-up would have destroyed the ability to check the patch.

**Evidence.** The tarball extracts to a tree that is **byte-identical** to the
pre-extracted pristine tree (`diff -rq`, 0 differences), and the patch as
regenerated at that time (`4 003` lines, 31 files) applies to it and reproduces
`local/kernel-tree`'s 31 changed files byte-identically.  **The current patch is
`5 137` lines / 34 files** (re-exported in session 20; `SETUP.md` §3,
`kernel/patches/README.md`).  sha256 of the tarball:
`89ab469fc35bd9cbc6c5bf4e5cb802581806d5cbc14fb47e5c9edcc477e65d93`.

**Honest caveat.** 151 MB is large for a payload the previous session had just
pruned to ~35 MB (`local/images`).  It is kept outside `local/images`
deliberately: that directory is a cache, this is a reproducibility baseline.

## 12. Keep a register-access hook for the TC358764 in the board kernel

**Decision.** `dsi.c` exposes `/sys/bus/platform/devices/58004000.encoder/pb_reg`
(`w<addr>:<val>`, `r<addr>`, `v`), compiled in only for
`blackberry,omap4-winchester`.

**Why.** Every bridge hypothesis used to cost a flash plus a boot (~4 minutes).
Once the bridge answered, a single console command proved the whole path:
`w0524:0` dropped GPIO36 from 1 to 0.  It also allows reading state *during*
video, which no earlier build could do.

**Evidence.** Reports 131 §4a/§4c: `r0214`, `r0218`, `r0500`, the D-PHY dump and
the `v` (video-activity) op were all used to characterise the remaining fault
without a single reboot.

**Honest caveat.** It is a debug surface that writes a DSS-owned bridge from a
sysfs attribute.  It takes `dsi_bus_lock()` and only runs while the interface is
enabled, and it is gated to this board — but it should not ship in a general
kernel.  Session 15 extended the op set to `t<addr>` (16 reads, re-arming the
VC), `u<addr>` (16 reads, no re-arm), `d<from>:<to>` (range dump) and made the
documented `v` reachable; see report 132 §10.

## 13. No automatic reboot timer in PID 1

**Decision.** `/init` no longer reboots the unit after 180 s. <!-- audit-ok: the decision records the removed timer -->
It reboots only
when the console asks (`reboot` → the pipe → `shutdown_now`).  The operator holds
the power button if a boot is wedged.

**Why.** The timer was written when there was no USB console: a warm reboot was
the only way to read the log back out of the DRAM rings, so the unit had to come
back to the boot ROM by itself.  Two things then made it a liability rather than
a safety net: the ACM console works, and every reboot spends one
`BOOTCTR_FCTRY` unit — a wedged image could spend several a minute (trap 33).
The operator asked for it to be removed (report 132 §10).

**Evidence.** Session 15 ran four flashes and two IFS restores; the timer cost
nothing this session only because each boot was productive.  Earlier sessions
lost units to reset loops (`SAFETY.md` §2, session-10 §3).

**Honest caveat.** Without the timer a wedged image stays powered until someone
acts.  That is the intended trade: a boot is now a deliberate act, and the
factory counter is a finite resource.

## 14. `PPI_TX_RX_TA = 0x00040006` in the bridge sequence

**Decision.** `pb_bridge_seq` writes `0x00040006` to `PPI_TX_RX_TA (0x013C)`
instead of the reference's `4`.

**Why.** It is the difference between bridge reads answering half the time and
answering always, and reads are the project's main diagnostic.

**Evidence.** Report 132 §3: boot with `4` → boot-time sampling 4/8 and console
samples 8/16; boot with `0x00040006` → 8/8 and 16/16, in two separate boots.  The
value is latched at `PPI_STARTPPI`, so live writes change nothing (that is why
the first A/B looked like "no effect").  The VC re-arm does not affect the rate.

**Honest caveat.** It is a deliberate deviation from the reference.  It is safe
because the reference's own value differs only in the bus turn-around window and
QNX never reads the bridge, but it should be revisited if a clean
reference-identical build is ever wanted for a side-by-side.

## 15. Raise the DSS functional clock at probe time (it is the DISPC core clock)

**Decision.** For `blackberry,omap4-winchester`, `dss_probe()` asks the DSS fck's
parent for `100800000` (the reference's rate).  The clock tree rounds it to
**96 MHz**.

**Why.** The DSS functional clock *is* the DISPC's core clock, and the boot chain
leaves it at 48 MHz while the pixel clock is 50.4 MHz.  That is the last display
defect: the picture was correct at the left of every line and failed across it,
with a black framebuffer still producing white lines and coloured dots.

**Evidence.** `dss_setup_default_clock()`'s `clk rate mismatch: 48000000 !=
128000000` had been in every log and never acted on.  `/sys/kernel/debug/omapdss/clk`
on `0x01F0F890`: `FCK = 48000000`, `DISPC-CORE-CLK lck 48000000`, `LCD pck
50400000`.  After the change: `pb dss: parent want 100800000 rr 0 -> 96000000, fck
96000000`, and the panel shows solid white, solid red and the kernel console as
text.  The PER PLL core did not change (`4A008140 = 7`); only its output dividers
moved (M5 `0x23 → 0x03`).  Report 133 §2/§3.

**Honest caveat.** It runs at probe time, so any driver that computed a divider
from the PER-PLL rate *before* the DSS probed is now wrong; eMMC is on M2 (which
did not move) and the backlight I²C and TCON SPI still work, but this should
become a clock-initialisation property (DT `assigned-clock-rates`, or a board
initcall that runs before the consumers).  Trap 45, report 133 §6.

## 16. An FS-level hd3 shrink is rejected; a smaller FS is reseeded at boot

**Decision.** Do not attempt an FS-only shrink of `hd3` (the 58 GB TabletOS
root).  A smaller hd3 root needs an **MCT/partition change** (operator-only, a
documented brick path); otherwise the Linux root goes to **region 1** (512 MB,
no MCT edit).  The UFS recovery procedure is `bb10mt` (split → unpack → UFS-only
pack → flash at the bootrom; this bench unit's password is `0000`, passed
explicitly — `DEVELOPMENT.md` §9).

**Why.** A 1 GiB QNX6 FS built from the UFS factory tree (10.0.4.197), written
to hd3 and booted, came up at setup; the read-only inspection then showed the
boot had **reformatted hd3 to 58 GB and reseeded it from `/base`**
(`num_blocks` 15,273,980, inodes 238,656, `/.rootfs.os.version` = 2.0.0.4869,
`var/pps` without `system@`).  That is `rootfs.sh`'s format+seed path; the
smaller FS was not accepted as the seeded R/W root (QNX can mount a smaller FS,
so the rejection is in the boot/root-selection path), and the base seed is
unprovisioned — hence setup.  The earlier 2 GiB attempt (report 135) had the same
symptom and is presumed to be the same mechanism (it was not re-inspected).  Separately, the Linux initramfs cannot be the offline writer *through
the console*: the ACM link drains at ~134 KB/s and drops bytes when blasted
(report 136 §3.3).  The media itself writes at 5.5–7.0 MB/s with 256 KiB
`O_DIRECT` requests; the old "single 512-byte `CMD25`" figure was the console's
tiny buffered writes plus per-request printk to fbcon (report 136).

**Evidence.** Report 138 §2: the post-boot hd3 superblock and store listing, the
migrate log, and the 1 GiB build/boot; report 137 §3a: the UFS is a 10.0.4.197
factory root and its mounted tree is 298 MB; report 136 and
`docs/reports/data/mmc-write-0xEB617C60-2026-10-30.txt` for the write path; the
recovery and its hashes are in report 135 §4–§5.

**Honest caveat.** The exact acceptance check for the R/W root is not identified
(no serial console), and a **full-partition** freshly built FS from the same
tree has not been boot-tested; the vendor UFS restore does exactly that and
works.

---

## 17. Read-only eMMC/QNX6 mounts from Linux are allowed; writable ones are not — superseded in part by §18

**Decision.** A **read-only** mount of the eMMC (or a QNX6 partition) from the
Linux bring-up console is allowed, with the operator's approval; writable mounts
remain forbidden.  The verified mechanism is the console's `qnx6 [off-hex]`
(read-only loop over `/dev/mmcblk1`, `LO_FLAGS_READ_ONLY`, `MS_RDONLY`).

**Why.** The operator explicitly approved it ("I approve of the read-only mount
on linux"), and it was used to diagnose the hd3 reseed: hd3 was mounted
read-only at raw `0x49000000` and the navigator store, versions and logs were
read.  No write was made through the mount.

**Evidence.** Report 138 §2; the operator's approval in the session-17
continuation; `docs/contradictions/safety-no-emmc-mount-vs-readonly-root.md`
(resolved).

---

## 18. Writable eMMC for our own data; hd3 becomes the Linux root (session 18)

**Decision.** The old blanket "never write the eMMC" is dropped.  We may write
the eMMC for **our own** data: region 1 holds the read-only Linux root, and
`hd3` (the MCT type-`0x1C` partition, raw `0x49000000`) will be repurposed as a
Linux/postmarketOS root, overwriting QNX's filesystem.  Still forbidden: NVRAM
(always read-only), the MCT (`0xE0`/`0xF1`/`0xF2`/`0xF3`), and any RPMB change
other than the verified `BOOTCTR_FCTRY = 0x32` top-up (pending report 141).

**Why.** Once postmarketOS boots, QNX has no runtime role; keeping a 58 GB QNX
filesystem is wasted space.  The MCT already defines the partition, so **no MCT
edit is needed** — we overwrite its contents.  The operator wants the unit to be
independent of QNX, including the boot-counter top-up.

**Constraint.** QNX remains recoverable, not dual-bootable: the factory path
boots region 0 only, so running QNX again means restoring the sealed IFS/RCFS
and the vendor UFS (bb10mt).  Those, and the `hd3` tar, are preserved on the
host.  The RPMB top-up is the gating item: if Linux cannot write it, the counter
has a finite budget — the operator's choice is to solve it from Linux, not with
periodic QNX restores.

**Evidence.** Reports 139/140 (region-1 root, the loader write path); 138 (the
FS-level shrink is dead); 141 (RPMB top-up feasibility, in progress); the
operator's decision in session 18.

---

## 19. The `BOOTCTR_FCTRY` top-up must be done from Linux (session 18)

**Decision.** The unit must be independent of QNX for the factory-counter
top-up: our Linux kernel/userspace performs the `BOOTCTR_FCTRY = 0x32` write.
The operator explicitly rejected periodic QNX restores as the mechanism.

**Why.** Once `hd3` is repurposed as the Linux root, TabletOS is gone; the
counter would otherwise run out.  Report 141 shows this is feasible: the RPMB
key is **not** secure-world-only (the monitor receives the key bytes by
pointer), the key is `f(seed)` of an in-image literal (or the CID), and
`/dev/mmcblk1rpmb` is a pure 512-byte frame relay with no kernel keying.  The
Linux **read** path is proven (counter and authenticated read, zero writes);
the remaining unknown is `f`, settable by one read-only extraction from a live
QNX page or by calling the recovered `smc #1` ABI from Linux.

**Constraint.** Only the verified one-write/readback shape is permitted
(`SAFETY.md` §2/§4): exactly 4 bytes, value `0x32`, read first, write only on a
mismatch, verify by readback, never a loop.  NVRAM and the MCT remain forbidden.

**Evidence.** Report 141 (feasibility), report 142 (the Linux read path and the
clean boot); the operator's session-18 direction ("i'd prefer that we do it all
from linux, be independent").

**Executed (session 27).**  The top-up was performed from Linux: `pbrpmb prep
0x3a` unseals the record block, patches the four bytes to `0x32`, **re-seals it
with the monitor**, checks the seal round-trips, and builds one type-3 frame;
the operator's `pbrpmb write 0x3a yes` sent it, the card accepted it, the
read-back unsealed to `32 00 00 00`, and the restore boot's bootloader consumed
that very record.  Report 175 and its addendum.  The constraint below held and
is what made it safe.

---

## 20. The RPMB record block is sealed; a plaintext patch is forbidden (session 19)

**Decision.** The `BOOTCTR_FCTRY` top-up is a **sealed** write.  The 224-byte
record block is encrypted on media by the secure monitor (`0x2F`); both HMACs
cover the ciphertext.  A Linux top-up must reproduce the seal (or call the
monitor); **patching the received block in plaintext is forbidden** — the unseal
would produce a damaged record or a wrong value, which is the brick path.  The
monitor-call route is the chosen path, and it may only be exercised after the
command-page physical address is pinned and the block-0x43 known pair is
reproduced.  Until then QNX's `/dev/rpmb` is the only proven writer.

**Why.** Session 19 pinned the frame key (`dfeec0ce…2274`) and the block key
(`seed[0:16]`), then found that all 512 blocks authenticate but none is
plaintext; the resmgr unseals with `smc` `0x2F` and the write path seals with it.
A known block-0x43 pair (live page buffer vs media) confirms the seal, and no
standard AES mode with any known key reproduces it.  The first hang of the
implemented monitor call was the monitor's DRAM bias (`phys - 0x10000000`); with
it the call returns, but every service answers `0xFF05` — **that reading is
superseded by report 147: `0xFF05` was a page-validation error, not a caller
refusal; the address rule is identity physical pages below `0xB0000000`.**

**Constraint.** No RPMB write until a seal reproduces the media bytes; then
exactly one `0x32` write with readback (`SAFETY.md` §2/§4).  **Met and
executed in session 27** (report 175 addendum).  Do not send a seal
with a guessed physical address — the monitor writes 224 bytes where told.
NVRAM and the MCT remain forbidden.

**Evidence.** Reports 143 (keys), 144 (sealed store + known pair), 145 (the
monitor call and `0xFF05`), 146 (static RE: no handshake; `r3` suspect);
`KNOWN-ISSUES.md` traps 59–61.

---

## 21. The reference unit may be armed, gated on RE and on the preconditions (session 20)

**Decision (operator, 2026-10-31).** The last working unit is the **reference
(`0x50175127`)**.  The operator authorises putting it on the factory/CRC path
despite the standing "reference is read-only" rule, **provided** that the RE is
finished first and every precondition below is verified read-only before the
record is created.  The procedure is `ARMING-TUTORIAL.md`; **an agent still never
writes RPMB** (`SAFETY.md` §6) — the operator runs the write.

**Executed.**  The operator created the record during session 21, and the sealed
`os_type` 6 IFS was flashed on 2026-11-01; the unit is **armed and sealed** and
boots.  Current state: `STATE.md`.

**Why this is a real decision and not a formality.** Session 20 wrote a
*captured, genuine* record block to the spare with a correct frame, the device
accepted it (`result=0`) and the read-back matched, and the unit is now
permanently in the LED error loop **1-2-2 = `0x5B` (NV-record / RPMB subsystem
unusable)** with no USB path at all (reports 149/153).  There is one unit left,
so the cost of a second mistake is the whole project.

**Preconditions to verify read-only before arming** (report 154 §Q5):
1. The record will be **exactly 4 bytes**, value in **`1..0x32`**.
2. NVRAM `0x2040` on media must read **`1..8`** — `0` and `≥9` route to the nuke
   path (`0x800156E8`).
3. The block the record lands in must keep its co-resident record budget
   (**`L ≤ 172`** for a record sharing `BOOTCTR_FCTRY`'s block).
4. The store must be fully readable (the mount reads **every** block).
5. The unit must be able to boot a rooted OS afterwards, or the rollback window
   (`rm /dev/rpmb/BOOTCTR_FCTRY`) is closed.

**A failed write is not survivable**: the bootloader's write paths blink `0x2F`
and never return (`KNOWN-ISSUES.md` trap 65).  So "we can always retry" is false.

## 22. BB10: backport the Winchester platform support into 10.3 (session 25)

**Decision (operator, 2026-11-03).** The first BB10 attempt targets **Z10
10.3.03.2049 STL100-1**, with the **Winchester (PlayBook) platform support
backported from the known-running `10.0.09.1103-ROOT-winchester` set** — route B
of the three in `BB10-PORT.md` §4b.  It is not a "boot 10.0.9.1103 first"
experiment (route A), and not a wholesale display-stack replacement (route C).

**Why.** The operator wants 10.3 as the target, and the analysis shows the port
is a *platform-support* problem, not a container one: the 10.3 IFS has only
`*London*` and MSM branches in `ifs_variables.sh` while 10.0.9.1103 still has
the full `*Winchester*` branch (OMAP4430/4460, `graphics/omap4430`,
`devpm-omap4.so`, `thermal_win.conf`).  The 10.3 `/base` also still carries
partial winchester support (deckard platform, `devu-ehci-omap4430-winchester.so`,
a 1024x600 `splash_winchester.conf`), so the board was not fully removed.

**Evidence.** `BB10-PORT.md` §4b: both IFS images are plain QNX imagefs read by
`dumpifs`; both are `os_type = 4`; `/base` is the `r-c-f-s` RCFS and
`tools/rcfs_extract.py` reads both fully; the branch tables differ as above.
Dependency check (session 25): every winchester/colt binary from 10.0.9.1103
resolves against the **10.3** IFS libraries (`libhwio-gen`, `libhwio-omap4`,
`libcsm`, `libcam`, `libpps`, `libslog2`, `libforensics`, libc/m); only
`librocket.so.1` is absent and is carried along.  Three plugins
(`cpuTemp_omap4430.so`, `cpuTemp_omap4460.so`, `led-led_rocket.so`) reference
symbols (`slog2*`, `thermalVerbose`, `pps_*`) they do not link, i.e. they rely
on the dlopen/process namespace — to verify at run time.

**Constraint.** Route A would not even boot the armed reference: the
10.0.9.1103 IFS is `os_type = 4` (product/ECDSA), and the operator confirms
that run was on an **unarmed** unit; the reference is armed, so only the
factory/CRC path is available until the set is resealed.  Whatever is built
must therefore be resealed (`os_type = 6` + CRC) and packed V1+V2 with the
PlayBook deltas (the Z10 container is V2-only, trap 55).  One variable per
flash; the way back is the working 2.1.0.1917 set.

**Open.** Whether 10.3's winmgr accepts the 10.0 `graphics.conf` dialect and
`displayHAL-winchester.so`; whether the 10.3 `rfs_validator` mounts the RCFS at
the PlayBook's device path (`/dev/emmc/os%ut179` vs the TabletOS `hd1t179`);
whether the 10.3 UFS works in the PlayBook's `hd3`.

---

## 23. BB10: disable the deckard OS-blocklist NVRAM writer (session 25)

**Decision (operator, 2026-11-03).** The BB10 `/base` is edited so the
OS-blocklist record (`NV_OSSTORE_NotSupportedOS`, NVRAM `0x2819`) can no longer
be written by the OS: `deckard/platform/blacklist.pyc`'s `update`, `write` and
`_write` are no-ops.

**Why.**  The bootloader verifier reads `0x2819`; if BB10 writes our image's
version range into it as unsupported, the unit can stop booting.  The operator
identified the mechanism and asked for it to be invalidated.

**Evidence.**  `uncompyle6` of the 10.3.03.2049 `/base` module: the class holds
`NV_OSSTORE_NotSupportedOS_NUM = 10265` and `_write` opens `/dev/nvram`
`O_WRONLY` and `pwrite`s the `OSRangeAndType` records; `read` is the harmless
consumer.  The edit was compiled with a portable CPython 3.2.6 and spliced into
the RCFS in place (inode 12,015, LZO recompressed 2,957 B, `inode.size` 7,849,
byte-identical readback).  `sbin/blupdater` is a separate, native, update-time
writer and is recorded, not edited.

**Constraint.**  Any `/base` edit invalidates the RCFS verifier hash/signature,
so the stock `rfs_validator` must be replaced by `tools/rfs_rcfs_shim.c`, which
mounts the RCFS through `fs-rcfs.so` without verification.  The reference stays
recoverable only through the pre-OS `0xF7`/`bbusb.py flash` path with the
working 2.1.0.1917 set.

---

## 24. BB10 10.3 verified but does not run; use 10.0.9.1103 as the control (session 25)

**Decision.** The first BB10 10.3.03.2049 set is **not** to be iterated on the
unit for now.  Restore the working 2.1.0.1917 set, then test the
**10.0.9.1103 winchester set** (resealed to `os_type 6` + CRC) as a
compatibility control before any further 10.3 work.

**Why.** The 10.3 image is structurally correct — the loader's CRC path
accepted it and jumped (`factory_count` 50 → 45), but BB10 never brought up a
display or USB and the unit re-entered the bootrom on each reset.  With one
working unit and a finite factory counter, the cheapest next fact is whether a
BB10 image that is *reported to run* on the PlayBook behaves differently.  If
it runs, the 10.3 gap is something the Winchester backport did not cover; if it
also fails, the gap is the kernel/board support and 10.3 iteration is pointless
without a different route (for example a PlayBook-native BB10 image or RIM's
own TabletOS-era platform code).

**Evidence.** `BB10-PORT.md` §4b/§4c and report 171/172 (the format/toolchain);
the loader `info` output (`os_address 0x800FF800-0x80928247`, `0x06001A06`,
`factory_count 45`); the session-25 flash log (2,964,324,384/2,964,324,384
bytes, signature, COMPLETE).

**Constraint.** The counter only refills on a TabletOS boot; the way back
(`local/work/back-1917.signed`) is packed and must be flashed from the
ramloader.  An agent never writes RPMB; no flash without the operator.

**Parked (operator, session 25 end).**  The BB10 port and the PlayBook OS image
(IFS/RCFS) work are set aside for someone else to follow; `HANDOFF.md` returns
to the Linux bring-up.  When BB10 resumes, this control is the first step; its
documents (`BB10-PORT.md`, `BB10-IMAGE-GUIDE.md`, reports 171/172) stay.

---

## 25. The bootloader's load base is `0x80000000` at media `0x9000`; do not reuse its RPMB writer from the chainloader (session 26)

**Decision.**  Treat the code addresses in reports 150/151 as `0x9000` too high
(`real DRAM = quoted - 0x9000`).  Do not pursue the
"call the bootloader's `record_read`/`record_write`/`mount` from our
chainloader" top-up route.  Continue item 6 on the Linux `pbmon` path,
re-checking the seal with the bootloader's own sequence — **domain 5** and
`0x31 -> 0x33 -> 0x2F -> 0x33 -> 0x2E`.

**Why.**  A chainloader dump proved the arm9000 section is loaded at
`0x80000000` from media `0x9000` (DRAM `0x80009000` = media `0x12000`), which
also explains report 151 §Q5's "wipe table anomaly" (the table is valid at
media `0x1D31C`).  The bootloader's tail then wipes
`[0x80025E78, 0x800517C4)`, including its RPMB store state and catalogue, so a
selector call from the chainloader returns `0` (absent); calling its mount
(`0x800082DC`) to rebuild them hung and reset-looped the unit (~10 counter
units).  The data literals in those reports are correct; only code addresses
shift.

**Evidence.**  Report 173 §1–§5; the three probe images
(`0xBD8966DD` dump, `0xA051A23C` selector, `0x984267D3` mount — do not boot the
last); the restored unit (2.1.0.1917, `BOOTCTR_FCTRY = 0x32`).

**Constraint.**  No RPMB write by an agent (`SAFETY.md` §6).  The next
experiment is read-only: re-run `pbmon`'s seal against a known pair with domain
5 before any write, and only then consider the single verified `0x32` top-up.

---

## 26. The region-0 IFS is shipped compressed (session 27)

**Decision (operator, session 27).**  Compress the booting IFS with the QNX
NRV2B imagefs stream rather than leaving it uncompressed: the PlayBook IFS uses
the same `u16` length-prefixed block format as BB10, so `tools/bb10_ifs.py
splice` + `tools/89-crc_tool.py reseal` apply unchanged.  The compressed
container is what is on media now.

**Why.**  The region-0 IFS slot is finite (11.25 MB) and the image work keeps
growing; the stock IFS is compressed for the same reason.  Compression also
cuts a flash from 489 frames to 217.

**Evidence.**  `local/work/ifs-shim.ifs` (our shim imagefs, uncompressed)
spliced into the vendor 1917 container's stream: payload 3 142 560 B for a
7 619 692 B imagefs (41.2 %), `bb10_ifs.py verify` decompresses it back exactly
(117 blocks, `imagefs_ok`, `startup_sum0`), `dumpifs` lists the same 106 entries
with `proc/boot/rfs_validator 2237`, `89-crc_tool.py verify` reports
`RESULT: VERIFIED (CRC path)`, and the unit **booted TabletOS from it**
(217 frames, `/base` mounted, `BOOTCTR_FCTRY = 0x32`).  The artefact is
`local/work/ifs1917-compressed.ifs` (3 466 232 B, sha256 `f14db207…`).

**Constraint.**  The uncompressed `local/work/ifs-shim-sealed.ifs` boots too and
stays as the conservative way back.  Our **Linux** chainloader image is not a
QNX imagefs, so this does not compress it: it would need a decompressing entry
path (RIM's startup blob decompresses the stock IFS; our chainloader replaces
the OS entry), which is a design question, not a tool invocation.

---

## 27. The real root is a BusyBox userland on region 1; the initramfs chroots into it (session 28)

**Decision (operator).**  The region-1 ext4 root becomes a real userland:
BusyBox 1.36.1 (static), BusyBox `init` with `/etc/inittab`, a `rcS` that mounts
the pseudo-filesystems and runs `depmod`, the bring-up console as
`/bin/pbconsole`, `pbrpmb`, and `/lib/modules/$(uname -r)`.  The initramfs
`/init`, after the gadget and the boot-time top-up, mounts the root
**read-write**, bind-mounts /dev//proc//sys into it, `chroot`s and `exec`s
`/sbin/init`.  `PS1='pb> '` keeps `tools/pbcon.py` unchanged.

**Why.**  ROADMAP item 5 asks for "a real root filesystem ... boots to a shell
with modules loadable".  A read-only probe root could not be a userland
(`/run`, `/tmp`, module links), and it kept the initramfs as the only place to
run anything, so every driver test was a kernel rebuild.  With a writable root
and a module tree, the many `=m` drivers can be tried by `insmod`/`modprobe`.

**Evidence.**  `/dev/loop0 on / type ext4 (rw)`, `uname -a` = `6.15.11`,
`insmod`/`modprobe pbhello` and `dmesg`; the 1917 IFS was then flashed and
TabletOS/`/base`/`BOOTCTR_FCTRY = 0x32` verified.  Region 1 is our own data
(§18); the loop must be backed by an `O_RDWR` fd or the `rw` mount is `EACCES`
(trap 92).

**Constraint.**  If there is no `/sbin/init` the initramfs console comes up as
before, so a missing/half-written root never costs the debug channel.  A
`/sbin/init` that hangs is recovered with the power button and the pre-OS
flasher.  The `hd3` cut-over is **parked** (operator, session 28), not part of
this decision.

---

## 28. Peripherals first: mainline drivers where they exist, the QNX oracle for the rest (session 28)

**Decision (operator).**  Before any `hd3` repurpose, bring up the device's own
sensors and peripherals: accelerometer, magnetometer, gyroscope, touchscreen,
the FAN5702 status LED, audio, WiFi/BT/GPS and the battery/thermal parts.
Report **176** is the inventory.  Work in this order: (1) the sensor bus
(OMAP I²C4 `0x48350000`) and BMA150/HMC5883L/MPU3050; (2) CM3217/TMP103/BQ27541;
(3) FAN5702; (4) WL1283 WiFi/BT/GPS; (5) WM8994 audio and the Cypress CY8CTMA3
touch.

**Why.**  Most of these already have mainline drivers (BMA150, HMC5843,
MPU3050, CM32181, TMP103, BQ27xxx, wl12xx, WM8994 codec), so enabling them and
describing the board is cheap; the parts without a driver (FAN5702, NCP5623,
CY8CTMA3 touch, the OMAP4+WM8994 machine glue) are contained RE/driver tasks.
The sensor cluster is a single bus, and the correct one was mislabeled in the
DTS (trap 91), so this is also a necessary correction.

**Evidence.**  Live QNX over the door: `pidin ar` (`sensor-services -d
sensor-accel-bma150 …`, `winchester-lc -d led-fan5702 -d ls-cm3217`,
`io-audio -d omap4abe-wm8994`, `wpa_pps … ti0`, `devlp-ti128x`),
`/base/etc/system/config/sensor_config.xml` (board `Winchester` rev 0),
`/base/lib/dll`, and `pbi2c scan`/`rd` (chip IDs).  The RIM modules are in
`local/work/qnx-libs/` for static RE; the WL1283 firmware/NVS are in
`/base/lib/firmware/ti1283`, the touch firmware in `/base/lib/firmware/munin`,
the GPS patch in `/base/lib/firmware/gps`.

**Constraint.**  One variable per boot; no RPMB writes; the `hd3` repurpose
stays parked.  The sensor interrupt GPIOs are QNX global 34/50/59 (GPIO2
lines 2/18/27 under the Linux numbering) and must be checked against the pad
mux and the GPIO2 reset note (trap 20).

---

## 29. `tools/bbusb.py` is the flasher; the bootrom window is 60 s (session 28)

**Decision (operator).**  Use **`tools/bbusb.py`** for all pre-OS writes;
`tools/pre_os_ifs_flash.py` is the older template tool and is no longer the
runbook.  Raise the bootrom/ramloader open window from 10 s to **60 s**.

**Why.**  `bbusb.py` takes a whole `-v 1,2` container, so region 0 and region 1
can be written in **one** bootrom session (`pack` both, `flash --signed`),
instead of two reboots; it also flashes a bare component
(`flash --component FILE --dest-block N`) and reports `COMPLETE 0x40C0 ->
cmd 0x4006` on success.  The 10 s window is shorter than a graceful BusyBox
shutdown on this unit (~90 s observed), so a flasher started before a reboot
missed the bootrom and reported "No BlackBerry device found".

**Evidence.**  Session 28 wrote both regions in one session:
`pack -l both.lst -v 1,2 -s -f` → 78 709 328 B, `flash --signed --from-bootrom`
→ `COMPLETE 0x4006`, and the unit booted the new kernel + rootfs.  A single
`--component` rootfs flash also worked (`COMPLETE 0x4006`).  The window change
is in `_open_ramloader` (`timeout_ms=60000`).

**Constraint.**  From our Linux shell, `reboot -f` resets immediately and avoids
the slow shutdown (trap 93); a graceful `reboot` can exceed the flasher's
window.  The levers below `O_TRUNC`/`>` on RPMB and all `SAFETY.md` rules are
unchanged.

---

## 30. Identify a peripheral's bus from the reference OS's own process map (session 29)

**Decision.**  Before writing a DT node for a peripheral, ask the running
TabletOS which physical block its driver owns: `pidin mem` prints every
`/dev/mem` mapping of every process, and `pidin irq` prints the vectors it
attached.  The pair names the controller exactly (base address + interrupt
number), with no static RE.  It is read-only and needs no device-side tool.

**Why.**  Report 176 and the session-28 DTS both placed the WL1283 on MMC1 —
wrongly.  `pidin mem` shows `devnp-ti1283.so` holding `/dev/mem 0x480d5000`
(8 KiB) and `pidin irq` shows it attaching QNX vector `0x5b` (= GIC SPI 59,
`mmc5`) plus `0x41d` (`1000 + gpio 53`, the chip's interrupt).  Five minutes of
read-only query replaced an RE task and removed a wrong assumption that would
have cost several boots to disprove on the bench.

**Evidence.**  Report 180 §1; the full `pidin mem` dump also lists the six GPIO
banks and CM2/PRM/sDMA, which is how the WLAN enable line was then found by
diffing `GPIO2_DATAOUT` against report 118's session-5 capture (bit 22 is the
only output that changes when the WLAN driver runs).

**Constraint.**  Only the *first* question ("which block") is answered this way;
pin-level wiring still needs either the driver's static RE or a live
register/pad diff.  Addresses below `0x480d5000`-class L4PER2 targets are not
readable from user mode on either OS (Linux logs an L3 custom error, QNX takes a
SIGBUS), so `pidin mem` is the only route to them short of kernel
instrumentation.

---

## 31. Characterise a peripheral from the OS that owns it (session 29)

**Decision.**  When a peripheral is already claimed by a vendor driver on the
reference OS, **do not** characterise it from that OS: every external I2C access
races the vendor's own transaction sequence.  Characterise it from our Linux
image, where our driver is the only client on the bus, or stop the vendor driver
first if the reference must be used.

**Why.**  The CM3217 investigation produced three false conclusions in a row, all
from QNX-side readings: `Lux::0000` from `/pps/services/light_controller`, `0x6a`
plateaus with `0x00` gaps, and a "covered vs uncovered" difference.  All were
artefacts — the operator noticed the panel's automatic brightness froze *exactly
while we were probing* and recovered when we stopped, because our reads
interleaved with `ls-cm3217`'s own sequence.  Read from Linux, the same part gives
a clean, stable 32 → 191 lux (report 182).

**Evidence.**  Report 182 §2; traps 103 (the race) and 102 (the invalid
cover/uncover run that followed from it).  The complementary case is the WL1283,
where the reference *is* the right place to ask "what does the SoC map" (`pidin
mem`, DECISIONS §30) and the *wrong* place to ask "what is the controller doing"
(only io-pkt can read MMCHS5, trap 101).

**Constraint.**  Comparing register *state* between the two OSes is still valid
and is how the pads, GPIO banks, PMIC and clock manager were cleared — the rule
is about *poking or reading a device a vendor driver owns*, not about comparing
SoC-side configuration, which is inert.

---

## 32. Verify every external fact against a primary source, never recall (session 29)

**Decision.**  Any fact that lives outside this repository — kernel versions,
pmaports package contents and their `arch=` lists, upstream driver internals,
dating of releases — is **looked up at the time it is needed and cited**, never
asserted from the assistant's built-in knowledge.  Recalled facts are treated as
hypotheses, and are labelled as such if they cannot be checked.

**Why.**  The assistant's knowledge is frozen at its training date, and this
project spans months of upstream movement.  In session 29 it asserted that a
kernel version `7.3.3` "doesn't match the 6.x series I'd expect" and was wrong:
`https://www.kernel.org/releases.json` fetched the same minute shows **`stable` =
`7.3.3`, released 2026-11-06**, with mainline at `7.4-rc1` and longterm branches
at `6.18.62`, `6.12.116`, `6.6.162`, `6.1.192`, `5.15.225`, `5.10.274`.  The
operator had to correct it.  The same failure mode had already produced the
session's *other* stale reading — the pmaports snapshot's `pkgver=7.2.2`
`arch="all !armhf !s390x"` was mistaken for the current state of a package that
had moved on.

**Evidence.**  `docs/project/KERNEL-PORT.md` §0 (the fetched release list and
the APKBUILD fields, both dated); the operator's correction in session 29.
Recorded as a working rule in `ROADMAP.md` §"Working rules".

**Constraint.**  The rule is about *external* facts.  Measurements from this
unit (`devmem`, `pbmem3`, `pidin`, the TRM in `hardware/`) and statements in
`docs/` remain the authorities for the device itself — but even there, prefer a
fresh read over an older note when they disagree, and record the disagreement as
a contradiction rather than silently picking one.

---

## 33. The 7.3.3 base is upstream 7.3.3, and the zImage is XZ-compressed (session 30)

**Decision.**  Build **upstream `linux-7.3.3`**, not the
`linux-postmarketos-stable` package, and seed the config from the package's
`config-stable.armv7` with `winchester.config` merged over it.  Compress the
kernel with **`CONFIG_KERNEL_XZ`**.

**Why.**  Current pmaports HEAD (2026-11-07, commit `d58ca1a2`) carries the
package at exactly `7.3.3-r0`, but its `arch="all !armhf !s390x"` still excludes
our 32-bit ARM SoC (the APKBUILD comment: pmbootstrap cannot dynamically choose
a defconfig for armhf).  The package's `config-stable.armv7` is still the best
starting point, but it has `OMAP2_DSS_DSI` **off** and `DRM_OMAP=m`; our merged
config forces both on.  With gzip the chainloader image was **0xB8ABB4**, over
the region-0 IFS-slot bound `0xB00000` (the base container is 0x2BFE10, so the
zImage budget is ~8.6 MB); XZ took the zImage from 9 124 816 B to 6 568 696 B
and the image to **0x91AB20 (CRC `0x0F6AC47F`)**.

**Evidence.**  `git clone https://gitlab.postmarketos.org/postMarketOS/pmaports`
(blobless, depth 1) and `git show HEAD:device/main/linux-postmarketos-stable/APKBUILD`
— `pkgver=7.3.3`, `pkgrel=0`, `arch="all !armhf !s390x"`; the config checks in
`KERNEL-PORT.md` §0a; the three 7.3.3 boots and the exported 41-file patch in
§7.  `kernel.org/releases.json` on 2026-11-07: stable = 7.3.3.

**Constraint.**  Keep the 6.15.11 tree/tarball/patch untouched as the
backup/reference.  XZ is a packaging choice only: any future need to bisect a
compression-sensitive bug should re-test with gzip once the image budget allows
it.  The 1917 IFS is still not on media after this session (the operator ended on
our image), so the way back remains the documented IFS flash.

---

## 34. PlayBook hardware facts come from OS 2.x dumps, never from BB10 (session 30)

**Decision.**  Reverse-engineer the PlayBook's hardware and configuration only
from **OS 2.x** sources: the live 2.1.0.1917 oracle, the 1917 `/base` QNX6 image
(`local/work/rcfs-1917.rcfs`, mounted read-only with
`local/vendor/bb10mt/bb10mt qnx6 mount`), the 1917 IFS tree, and the 2.0.0.4869
IFS dump.  Do **not** use BB10/10.x images for PlayBook hardware facts.

**Why (operator correction, session 30).**  I cited
`local/work/bb10/win1103-base/scripts/startup-support/startup_variables` for the
audio driver argument.  BB10 is for newer devices; its Winchester branch is a
*porting target*, not the PlayBook's own shipping configuration.  The same
argument is already attested from the live 1917 oracle (report 176:
`io-audio -d omap4abe-wm8994 aif=0,secure_capture`), so nothing was lost — but
the method was wrong, and the trees differ concretely: BB10 carries
`lib/libaudio_config.so.1`, the 1917 `/base` does not.

**Constraint.**  The 1917 `.rcfs` file is a **QNX6 filesystem image**, not an
r-c-f-s container despite the name; mount it with `bb10mt qnx6 mount` and treat
it as read-only.  BB10 documents remain valid for the parked BB10 port itself,
not for PlayBook hardware.

---

## 35. Instantiate the TWL6030 BCI charger; the board had no charger node (session 30)

**Decision.**  Use the mainline **TWL6030 BCI charger** driver
(`CONFIG_CHARGER_TWL6030=m`) and instantiate it from the board DTS: a `charger`
child under `&twl` with `interrupts = <2>, <5>`,
`io-channels = <&twl_gpadc 10>`, `io-channel-names = "vusb"` and
`monitored-battery = <&battery>`.  Add the module and `twl6030-gpadc.ko` to the
region-1 rootfs and modprobe them in `rcS`.

**Why.**  The board includes `twl6030.dtsi` (regulators, USB comparator, GPADC)
but had **no charger child**, so the built driver never probed and the module
was not in the rootfs at all.  Nothing configured the BCI under Linux: the pack
ran flat on USB and the unit browned out at 2.817 V / 0 % (trap 108).  The
operator's hypothesis — power management missing in our image — was correct.

**Evidence.**  Board DTS before the change: `&twl` with no charger child;
`CONFIG_CHARGER_TWL6030=m` in `.config`; the 15-module rootfs closure had no
`twl6030_charger.ko`.  The binding
(`Documentation/devicetree/bindings/power/supply/ti,twl6030-charger.yaml`)
requires `compatible`, `interrupts` and `monitored-battery`; the driver's probe
also takes the optional `vusb` IIO channel.  GPADC channel 10 is the TWL6030
internal VBUS channel (`drivers/iio/adc/twl6030-gpadc.c`, and the TWL6032
mainline board uses it).  The DTB with the node compiles and the node is in the
blob.  Candidate images: `0x91AF34DF` + rootfs `ba275807…`.

**Constraint.**  This is **prepared and untested** as of session 30 end: the
unit must charge first, then the test is one variable (see `HANDOFF.md` §1).
If the BCI does not charge, fall back to the values the bootloader left in
`CHARGERUSB_CTRLLIMIT1/2`, and check the actual GPADC channel before changing
the node.

**Superseded in premise by §37 (session 31).**  The BCI is not the board's
charger: the stock OS leaves it disabled and charges through the ISL9519 at
I²C1 0x09.  The probe fix below is correct and harmless, but it cannot charge
this pack.

**Executed (session 31).**  The prepared node was **wrong in one detail and
the driver failed**: `monitored-battery` pointed at the bq27541 gauge node
(`compatible = "ti,bq27541"`), and `power_supply_get_battery_info()` only
accepts a node whose compatible is **`simple-battery`** (or a static Samsung
battery), so the probe returned `-ENODEV` (`Failed to get battery info`) and no
supply appeared.  The fix is a separate label-free gauge node plus
`battery { compatible = "simple-battery"; }` with **no properties**; the driver
then falls back to `CHARGERUSB_CTRLLIMIT1/2` (measured on this unit `0x21` →
4.16 V, `0x08` → 900 mA).  Image `0x306E3DA5` (sha256 `b42f9272…`) boots with
`twl6030_usb` registered: `ONLINE=1`, VBUS 4.81–4.91 V, input limit 500 mA, and
the driver sets `CONTROLLER_CTRL1=0x10` (EN_CHARGER), `VOREG=0x21`,
`VICHRG=0x08`, `CINLIMIT=0x09`.  **The pack still showed no positive charge
current** (0 mA, or −132 mA with the panel on), so the test passes on
instantiation but **not on charging**; the TabletOS cross-check is the next
measurement.  Traps 111/112.

---

## 36. Resume the WL1283 as the second task, after the charger confirmation (session 30 end)

**Decision (operator, session 30 end).**  The next session's **first** task is
to confirm the prepared TWL6030 charger support; the **second** is to resume
the **WL1283**.  Audio/touch (item 9 step 5) comes after.

**Why.**  The WL1283 work was parked in session 29 only for fresh eyes, not
because it was closed.  The single untested mechanism is the **FREF
reference-clock parent**: the pads are muxed but the CM parent/gate was never
enabled by us, and the vendor config wants a 38.4 MHz reference clock with a
CLK_REQ handshake.  Report 180 §6's CM diff suggests the output may already
run, so the experiment is cheap and a negative result closes the route rather
than leaving it open.  Doing it after the charger test means the bench can run
on a charged pack and the result is not disturbed by a brownout.

**Evidence.**  Report 180 §6 (what is falsified and what is left);
`HANDOFF.md` §1.2 (procedure, `/bin/pbhci` probe and decision table); the
operator's order at session 30 end.

**Constraint.**  One variable per boot; do not characterise the chip from
TabletOS (trap 103); a negative result must stop the hunt rather than spawn
another register diff.

**Executed (session 31) — negative, and the route is closed.**  The FREF pad
was muxed (`0x4A10019C = 0x41000000`) and `CM_DIV_M5_DPLL_PER` forced to the
reference's `0x329`, with WL_EN verified high; MMC5 still did not answer CMD5
and UART2 HCI still got nothing.  The write also **changed the DSS clock**
(`dpll_per_m5x2_ck` is the DSS parent) and glitched the panel until a clean
boot restored `0x204`.  The reference's divider value is tied to its own
DPLL_PER setup, so this is not a testable single variable and must not be
retried (trap 116, report 180 §8).  The WL1283 now needs a bus capture or the
chip datasheet, as report 180 §6 predicted.

---

## 37. The PlayBook's charger is the ISL9519; implement an ISL9519 driver (session 31)

**Decision.**  Treat the **Intersil ISL9519** at I²C1 `0x48070000`, slave
**`0x09`**, as the board's charger.  Write a minimal Linux power-supply driver
for it: verify VendorID `0x0049` / DeviceID `0x0003`, set the charge current
(`0x14`), max system voltage (`0x15`), input current limit (`0x3F`) and
control (`0x44`), and **refresh `0x14`/`0x15` at least every 175 s**.  The
TWL6030 BCI node/modules are no longer on the charge path; keep them only if
they are inert, or drop them when convenient.

**Why.**  The stock 1917 OS leaves the TWL6030 MAIN_CHARGE block at its
bootloader reset values (`CONTROLLER_CTRL1 = 0x00`, `VOREG = 0x02`,
`VICHRG = 0x04`, `CINLIMIT = 0x01`) and charges through the ISL9519: the live
registers are `0x14 = 0x0280` (640 mA), `0x15 = 0x1070` (4208 mV),
`0x3F = 0x0180` (384 mA), `0x44 = 0`, with VendorID `0x0049` and DeviceID
`0x0003`, and `/pps/services/power/charger` publishes exactly those values.
RIM's `battery_win` drives it (`isl_9519_init`).  The pack charged on the dock
(2 % → 7 %, 3.33 → 3.683 V; SoH 90), so the pack and the chip work; Linux
never configures the chip, so the output stays disabled and the pack drains
(Intersil AN1570: the output is disabled while the charge-current and
max-system-voltage registers are zero).

**Executed (session 31).**  `drivers/power/supply/isl9519.c` (built-in,
`CONFIG_CHARGER_ISL9519=y`, DTS `charger@9` under `&i2c1`) probes the part,
checks VendorID/DeviceID, writes `0x3E`, `0x15`, `0x14`, `0x3F` in RIM's order
with the masked field steps (charge/input 128 mA/LSB, max system 16 mV/LSB,
min system 256 mV/LSB), and refreshes every 5 s.  Image `0xA0B75C43` charges
the pack: `CURRENT_NOW` +358 → +397 mA, 3.775 → 3.794 V, capacity 8 → 9 %,
still charging at 197 s uptime.  Static RE of RIM's `battery_win`
(`isl_9519_init` @ 0xBB18, `isl_9519_update_regs` @ 0xB1B8) supplied the field
steps, the write order and the ~1.07 s cadence.

**Constraint.**  Words are LO-first.  The 175 s watchdog rules out a one-shot
enable.  The CC/CV/complete decisions are the ISL's own open-loop ceilings
here; a later policy layer (charge current vs temperature/source) can be added
if needed.  One variable per boot; no RPMB write; the `hd3` repurpose, BB10
and PlayBook OS work stay parked.

**Evidence.**  Report 183; the live 1917 PPS and ISL9519 register reads; the
`battery_win` strings; Intersil AN1570 and the ISL9519 data short (FN6773).
Supersedes the premise of §35 (the TWL6030 BCI is not this board's charger).

---

## 38. WDT2: reprogram to the reference's 58.6 s window and pet every 10 s (session 31)

**Decision.**  At boot the kernel reprograms the always-on WDT2 from the
loader's `WLDR = 0xFFFC1800` (7.8125 s) to the reference's `0xFFE2B400`
(58.6 s) and pets it from a 10 s `timer_list`
(`drivers/irqchip/irq-gic.c`).  If the load readback does not match, the pet
falls back to 2 s so the loader's shorter window is still covered.

**Why.**  QNX kicks WDT2 only every ~60 s because its window is 58.6 s; our
bootloader-armed 7.812 s window forced a 2 s pet.  A 10 s pet with the longer
window saves five-sixths of the wakeups and tolerates a ~48 s stall before the
watchdog fires (instead of ~5.8 s).  The load is writable only while the timer
is stopped; the `WSPR` stop/start sequence does that, and the posted writes
must be waited on via `WWPS`.

**Constraint.**  `WWPS` polling after every WDT functional-register write is
mandatory (a fixed delay silently dropped half the sequence).  The
reprogram/pet runs from the **late initcall**, not the inlined GIC probe (that
path did not execute on 7.3.3); the loader's 7.812 s window covers the gap.
The pet is a timer, not a tick (the kernel is tickless at idle).  The expected
`PLAYBOOK WDT` dmesg line is missing on 7.3.3 — verify by `WLDR`/`WCRR`.

**Evidence.**  Session 31: live `WSPR`/`WLDR` writes (with the userland
`devmem` timing) then the kernel implementation on image `0xE36C679A`;
`WCRR` sampled every second reloads every ~10 s (`0xFFE7C494 → 0xFFE328B3`
across a kick) and the unit is alive past 275 s.  Trap 115; report 109 §8.1 +
correction.

---

## 39. The WL1283 FREF request input is closed; the next step is the chip-side checks (session 32)

**Decision.**  Do not pursue the `FREF_CLK2_REQ` input (mux 1 on `0x4A31E058`)
or further SoC-side SDIO register diffs for the WL1283.  The reference leaves
that pad as **mux 3 `gpio_wk31`** (`0x4A31E058 = 0x000B0003`); the one real
SoC-side difference — the SCRM `AUXCLK1` / `fref_clk2_out` generator — was
reproduced exactly on Linux and is not causal (the first test enabled it
after the MMC5 probe; the corrected in-probe test is also negative).  The
boot-time WL_EN 0/500 ms/1 reset pulse was tested (image `0xAF4FC103`) and is
negative.  **The remaining unexamined software layer is the QNX power
manager:** `bin/powerman` runs with `winchester.pm`
(`use_preset_config winchester`), and its strings include
`activity/wifi_driver`, `air_needs_wifi`, `wlan_needs_dma` and
`ldo_vaux3`/`ldo_vaux1`; RE it + `devpm-omap4.so` for a WLAN rail/clock
before trusting the chip-only hypothesis.  Then the measurement at the chip
with the available equipment: with a **multimeter**, VBAT ≈ 3.3 V,
VIO ≈ 1.8 V, WL_EN ≈ 1.8 V, WL_IRQ and the SLOW_CLK DC average (the Motorola
148603 guide; the 26 MHz TCXO is powered from the chip's internal 1.8 V).

**Why.**  A fresh QNX read with WLAN up settles the request-input question
directly.  The first FREF2 output test (images `0xF521AB06` / `0x18D49C22`)
matched `AUXCLK1 = 0x00020100`, pad `0x19C` mux 0 and `auxclk1_ck` 12.8 MHz,
but enabled it **after** the MMC5 probe; the corrected test (image
`0xF38CF87E`) enables it before `mmc_add_host()` and CMD5 still times out.  The QNX driver's protocol differences (24 MHz, CMD5 arg
`0x00FFFF00`) were tested and are not sufficient.  The software audit (report
186) shows the default Linux attempt is one 400 kHz try with CMD52 → CMD0 →
CMD8 → CMD5(arg 0), and the card times out from CMD52 onward.  The chip does
not respond at all (`err=-110`), so the gap is at the chip, not the host.

**Constraint.**  Do not repeat the `CM_DIV_M5 = 0x329` write (trap 116).  Do
not use a runtime MMC5 `unbind`/`bind` (trap 120).  No logic analyser is
available, so the waveform comparison is out; a PMIC register read proves
programming, not the voltage at the chip.

**Evidence.**  Reports 185 and 186; the fresh QNX capture; the five test
images; the static RE of `devnp-ti1283.so` and `devc-seromap-winbt`; the
Motorola 148603 guide.

---

## 40. The powerman preset is not a WLAN power source; the WL1283 needs external evidence (session 33)

**Decision.**  Close the QNX power-manager lead for the WL1283 and do not
re-open it.  The `winchester` preset's WLAN authorities
(`activity/wifi_driver/active|idle`, `air_needs_wifi`, `wlan_needs_DMA`,
`WLAN_NEEDS_PREVENT_OSWR`) only gate the standby shutdown/OSWR decision;
`ldo_vaux1`/`ldo_vaux3` are the display/backlight rails (VAUX3 → LM3532,
REGEN1/2 → panel).  Do not repeat the closed bench experiments: the 200 ms
MMC5 post-power-on settle and the CMD52 skip are both negative (traps 128/
129), as are the earlier FREF/init-clock/reset-pulse tests (traps 116–120,
124).  The next WL1283 step needs a schematic/board view or a logic analyser
(the chip's non-exposed power/clock pins, or OMAP HSMMC sampling); if the
operator formally stops the item, item 9 step 5 (audio/touch) follows.

**Why.**  The preset is compiled into `powerman`: `winchester_environment`
resolves to 94 authorities, 47 edges, 6 dependency groups and 35 initial
states.  Only the standby groups reference the WLAN authorities, and their
action is a PPS shutdown message; `devpm-omap4.so` is the OMAP4 PRCM/voltage/
DVFS plugin and `winchester_phy_ctrl` is the USB PHY.  On the bare board the
chip is alive under QNX (`ti0` UP, `GPIO2_DATAIN` bit 21 = 1) and not under
Linux with WL_EN high (bit 21 = 0); the rightmost front pad follows the chip's
IRQ (1.8 V ↔ 0 V), WL_EN is not brought out, VIO is 1.8 V, and no 3.3 V chip
rail is exposed.  Matching the settle and the first-command sequence does not
make CMD5 answer, so the remaining difference is not host-visible.

**Constraint.**  No speculative rail or pin injection; no repeat of the closed
register experiments.  The `soft_connect` USB re-enumeration workaround is
separate (trap 130) and does not authorise touching the WLAN power path.

**Evidence.**  Reports 187 (the preset tables and authority mapping) and 188
(the QNX/Linux electrical comparison, the two test images and the USB
regression); traps 126–130.

**Addendum (session 34, report 189) — the QNX-side RE is complete, and the
software stop condition is met.**  Every file session 33 left open was read:

* `hw_info_pps` publishes only the runtime-probed
  `/pps/services/hw_info/inventory` (board/eMMC/CPU/audio); it has **no WLAN
  node**, no HWI library, and there is no static hwinfo database in the 1917
  trees.  The `WLAN` node is in the **syspage**; the live dump is
  `WLAN_EN_GPIO=54,WLAN_INT_GPIO=53` with an empty `location` (report 189 §8).
* `hwio-config-winchester.so` (`pad_config` 248 × 20 B, `gpio_config`
  72 × 32 B) contains only the six known WLAN lines (sdmmc5 pads mux 0,
  WL_EN/WL_IRQ mux 3, FREF2_OUT mux 0) and WKUP `0x4A31E058` mux 3 both
  halves; no rail/clock pad.
* `devb-mmcsd-winchester`'s powerman client registers only `-power on/off`;
  no voltage, clock rate or bus power.
* `devpm-omap4.so` registers only `iva_opp`; no MMCHS5/`CM_L4PER_HSMMC5` write
  and no WLAN rail; its `sdmmc5_*` globals are mmap-only and never read.
* `tiwlan_winchester.ini`'s clock/power fields are all firmware-time.

No QNX software layer names a WLAN rail or clock.  The remaining candidate is
the chip's non-exposed VBAT/TCXO pins or OMAP HSMMC sampling, which needs a
schematic/board view or a logic analyser (report 189 §6).  **The operator has
kept the item open (session 34); report 190 is the dossier and report 191
records two external reviews.**  The next work is the QNX
`startup-playbook`/TWL/GPIO audit, the QNX-only GPIO bisect, and H1 (CMD0 →
CMD5 only).  H2's "revert 3.3 V" is withdrawn: MMC5 has no `ti,dual-volt`, so
it always uses SDVS18; the 3.3 V `vmmc` is OCR only.  If it is later stopped,
item 9 step 5 (audio/touch) follows.

---

## 41. The WL_EN reset pulse is removed: it broke USB warm-reset enumeration (session 33)

**Decision.**  Remove the session-32 `pb_wl1283_reset_pulse()` call (and the
FREF2 `pb_enable_fref_clk2()` call) from `omap_hsmmc_probe()`; both were
negative CMD5 experiments.  Keep the functions in the tree marked
`__maybe_unused` until the next cleanup.  The final image is `0x0353A241`.

**Why.**  The pulse (GPIO2_22 low 500 ms → high, `mdelay` in the MMC5 probe)
made the USB host miss the gadget connect on a warm reboot; the host only
enumerated on a physical re-plug.  The warm-reboot A/B is one variable:
`0x90BDE221` (FREF off, pulse on) fails; `0x0353A241` (FREF off, pulse off)
enumerates by itself in 14 s (gadget configured at 5.28 s).  The known-good
`0xE36C679A` enumerates in 12–14 s.  The FREF2 enable is excluded (it is off in
the failing `0x90BDE221`) and the session-33 MMC changes are confined to
`480d5000`.

**Constraint.**  Do not re-add the WL_EN reset pulse as a CMD5 experiment; it
is negative and it disturbs the USB PHY.  A UDC `soft_connect` toggle remains
the fallback if the warm-reset state ever recurs.  The pulse is not a
substitute for the chip-side evidence (report 188).

**Evidence.**  Report 188 §3; trap 130; the five test images and the warm-reboot
A/B.

---

## 42. The QNX-only GPIO outputs are a startup-playbook action; S3 starts with gpio31 (session 35)

**Decision.**  Treat the QNX-only `GPIO1` bits 0/4/15/18/28/31 and `GPIO2`
bits 5/7 as **deliberate `startup-playbook` board outputs**, not a side effect
of FREF or the WLAN driver.  The S3 bisect therefore tests exactly those lines,
one OE bit at a time, and starts with **`gpio31`** (`gpio_wk31`, WKUP pad
`0x4A31E058`, mux 3, input buffer off).  Do not re-open the QNX-side software
inventory for a WLAN rail/clock (report 189 stands); this is a *pin-state*
difference, not a power-service one.

**Why.**  The unaudited `startup.*` (`0x44008` bytes at imagefs `0x908`, raw ARM
at `0x80100000`) applies a runtime-selected board GPIO table whose Winchester
entries mark those GPIOs `direction=1` (output), level 0 (driven low), plus
`gpio 54` (WL_EN) output-low and `gpio 53` (WL_IRQ) input/falling.  That is
byte-for-byte the live QNX OE subset report 191 computed.  Linux's chainloader
never runs startup, so the lines remain inputs/floating.  `gpio31` is the most
plausible board control (WKUP ball, input buffer off) and is the cheapest
single-line test.

**Evidence.**  Report 192; the Winchester table at image `0x80122750` (75
32-byte records); `FUN_8010cb9c` (GPIO) and `FUN_8010ccf4` (pad) decompiled;
the live `GPIO1_OE = 0x6FFB1FAA` / `GPIO2_OE = 0xCE3ECD5F` match.  Startup has
**no** `CLK32KG` write (PMIC voltage setup is the OMAP PRM VC, `FUN_80107748`).
**S3 (session 35) released all eight lines on the live 1917 and every one is
negative** (trap 136), so this is a real but non-causal board-state
difference.  Both-OS TWL reads show `CLK32KG` `CFG_STATE` (`0x8E`) APP-ON in
both (`CFG_TRANS` identical; `CFG_GRP` and the CON/MOD state bits differ;
`0xB0` is REGEN2, `0xBC` an unnamed resource), so the 32 kHz lead is closed
(`docs/contradictions/twl-clk32kg-…`).

**Constraint.**  One variable per boot; restore OE with `ifconfig ti0 down/up`
and the saved word; never leave a line driven wrong.  Do not re-add the WL_EN
reset pulse (trap 130).  The chip-side measurements still follow if the bisect is
negative.

---

## 43. H1 is negative; the WL1283 software surface is exhausted (session 35)

**Decision.**  Do not run further host-side SDIO experiments for the WL1283.
The exact reference sequence — CMD0 → CMD5 only (no CMD52, no CMD8), 24 MHz,
CMD5 arg `0x00FFFF00`, `HCTL = 0x00000B00` (SDVS18|SDBP) — still times out
(`err=-110`, no R4).  The remaining work is the chip-side measurement
(VBAT/TCXO/SLOW_CLK, MMC5_CLK/CMD/DAT0) with a board view or logic analyser; if
the item is stopped, item 9 step 5 (audio/touch) follows.

**Why.**  H1 (image `0x29784F48`) matched the reference's SDIO init in sequence
and clock, and the card is silent from CMD5 (the first response-required
command).  S3 (trap 136) and S2 (trap 135; `CLK32KG` APP-ON in both) are also
negative, so the difference is not host-visible.

**Evidence.**  Report 192 §9; log `local/logs/boot-H1-0x29784F48.log`; the four
H1 source hunks are recorded in the report and were reverted after the test;
trap 137.

**Constraint.**  The H1 image is not the known-good baseline; the unit is back on
`0xE36C679A` (region 0).  Do not repeat traps 116–137.

---

## 44. The touch is on I²C2; mux its pads before any scan or driver work (session 36)

**Decision.**  Treat the Cypress touch as **OMAP I²C2 `0x48072000`** — QNX
`/dev/i2c1`, Linux **`i2c-1`** — at slave **`0x65`**, driven by the board's
`graphics.conf` selection `driver = munin`.  Mux `i2c2_scl`/`i2c2_sda`
(pads `0x4A100126`/`0x4A100128`) to **`0x0110`** (mux 0, input, pull-up) in
`omap4-winchester.dts`; do not scan or bind a driver on `i2c-2`/`i2c-3`.

**Why.**  `graphics.conf` is explicit
(`driver = munin`, `i2c_lib=i2c-resmgr-client,tp_intr=1035,i2c_slave=0x65`);
`libmtouch-munin.so` opens `/dev/i2c1`; QNX's `pidin ar` maps `/dev/i2c1` to
`0x48072000`, and report 176's live scan found `0x65` there.  The
`libmtouch-pegasus` `/dev/i2c2` string belongs to a driver this board does not
select.  On Linux the controller was enabled but **its pads were in safe mode**
(`0x011F`), so every transaction timed out; writing them to `0x0110` (the value
the bootloader leaves on the working I²C1 pads) made `0x65` ACK at once.  This
is the same class as the QNX-only GPIO outputs: board pad setup that QNX's
`startup-playbook` performs and our chainloader does not.

**Constraint.**  The pad write is the durable fix (DTS `i2c2_pins`); the
runtime `devmem` write is volatile.  One variable per boot: `&i2c3` is left
enabled-and-unmuxed.  The part is CY8CTMA3 Gen3; mainline has Gen2/Gen5 only,
so the driver is still open.  `tp_intr = 1035 → GPIO2_3` is inferred from the
QNX `1000 + gpio` convention, not independently measured.  No RPMB, NVRAM or
MMC write is involved.

**Evidence.**  Report **193**; `graphics.conf` lines 61–65; the
`libmtouch-munin` dynamic symbols and `/dev/i2c1`; `winchester_tp_init`
(`0x9120`, GPIO1 `0x4A310000` + GPIO4 `0x48059000`) and `winchester_tp_reset`
(`0x90a0`, masks `0x4000` on GPIO1_14 and `0x100` on GPIO4_8); the live
`i2c-1` of_node, pad reads and `i2cdetect`/`i2ctransfer` result; the resolved
contradiction `docs/contradictions/touch-bus-i2c2-vs-i2c3.md`.

---

## 45. The touch is a Munin-protocol Gen3: write a small driver, not `cyttsp_core` (session 36)

**Decision.**  Write a **new small input driver** for the CY8CTMA3 (for example
`drivers/input/touchscreen/playbook-munin.c`) rather than extending mainline
`cyttsp_core` (Gen2) or `cyttsp5` (Gen5).  The driver speaks RIM's **Munin**
protocol: I²C2 `0x48072000` (Linux `i2c-1`), slave `0x65`, **1-byte register
addressing**, `reg0` = command, `reg1` = status/data.  It must run the vendor
boot: `reg0 = 0x81`, read the 21-byte bootloader block at `reg1`, require
`status & 0x09 == 0x09`, `reg0 = 0x80` (start app), `reg0 = 0x02`,
`reg 0x1D = 1`, `reg 0x1F = 1`, then read **18 bytes at `reg1`** on the IRQ.
The report is a status byte plus four 4-byte contacts:
`X = b0 | ((b2 & 0x0F) << 8)`, `Y = b1 | ((b2 & 0xF0) << 4)`, `b3` = down/id,
`0xFFF` = no contact.  **No firmware upload is needed on this unit:** the live
bootloader block (`ID 0xB0` Pegasus, app `0x020A`, build `0x3B`) matches
`Pegasus_50.hex` exactly.

**Why.**  The live chip boots into its **bootloader** (status `0x09`), not an
app.  The vendor driver's own sequence and report parser are decompiled and
reproduced; the report is structurally valid after the app start (four sentinel
`0xFFF` contacts, counter `0x86`).  Mainline has no Munin/Gen3 support, and the
Gen2/Gen5 register maps do not match.  The driver is small: reset/power GPIOs,
two commands, a fixed report, and an IRQ.

**Constraint.**  Wiring: power **GPIO1_14** (low 500 ms → high), reset
**GPIO4_8** (active low), IRQ **GPIO2_3** (`tp_intr=1035`, inferred), 400 kHz.
The firmware-upload path (`reg0` `0x84`/`0x83`, 0x80-byte blocks, Intel HEX) is
documented but not implemented unless a version check fails.  Do not probe the
whole bus (trap 138).  No RPMB/NVRAM/MCT involvement.

**Evidence.**  Report **194**; the live 21-byte block and app start; the Ghidra
decompile of `tp_reset`, `munin_panel_init`, `munin_sample_xy_data`,
`get_coords`, `tp_firmware_check`, `firmware_upload`; the three `.hex` files
(`Pegasus_50.hex` == `Pegasus2_50.hex`, build `0x3B`; `Pegasus_D4_A.hex` build
`0x35`); report 193 for the bus.

**Executed (session 36).**  `drivers/input/touchscreen/playbook-munin.c`
(input multitouch, 1-byte register I2C, the boot sequence above, the 18-byte
report parser, a 20 ms poll) with the DTS `touchscreen@65` node and
`CONFIG_TOUCHSCREEN_PLAYBOOK_MUNIN=y`.  On image **`0x04AF1433`** (on media)
the driver registers `input0`, boots the controller (`bootloader 0xb0`,
`app 0x020a`, `build 0x3b`) and reports touches on `event0`.  **The probe must
not block:** the controller is not ready while the i2c adapter is still
probing (first read `-EREMOTEIO` at ~2.7 s), and a retry inside `probe()`
delayed the boot and broke USB warm-reset enumeration (trap 141); the boot now
runs in a delayed work that retries every 500 ms.  Remaining touch work: the
axis calibration/orientation (vendor input 1280×768 → 1024×600 panel) and the
IRQ pad.

---

## 46. Re-derive the board DTS from 2.1.0.1917; archive the WL1283 code and restart it from basics (session 36 end)

**Decision (operator, session 36 end).**  The board DTS is to be **re-derived
node by node from 2.1.0.1917** (the live oracle, its `/base`, and the 1917 IFS
tree), not from the 2.0.0.4869 register map the header names.  The
WL1283-specific instrumentation is to be **moved out of the active 7.3.3 tree
and patch into an archive** and the WL1283 started again from a minimal
1917-truth `&mmc5` (pads, WL_EN/WL_IRQ), one variable per boot.  This is the
next session's **first task**; the WM8994 audio experiment follows.

**Why.**  The WL1283 is one of the device's most important parts and the
current approach has not brought it up.  The DTS header still says it was
reverse-engineered from 2.0.0.4869 and the OS 2.0 IFS buildfile, while the
WL1283, display, sensor, charger and touch nodes were later corrected from
1917; a full 1917-truth audit is the systematic way to rule out a missing or
wrong model (pads, `vmmc`/`vqmmc`, pwrseq, clocks, bus properties).  The
accumulated MMC instrumentation (`PBCMD`/`PBCLK`/`PBD`/`PBOCR`/`PBVOLT`, the
`sdio_ocr_quirk`, `pb_enable_fref_clk2`, `pb_wl1283_reset_pulse`, the
`MMC_CAP2_SDIO_OCR_PROBE_FFFF00` bit) also obscures the baseline.

**What this does not change.**  The negative results of reports 180–192 stand
(the pads/GPIOs/PMIC rails/clock manager matched; S3 and H1 were negative; the
remaining candidate was chip-side VBAT/TCXO/SLOW_CLK or OMAP HSMMC sampling).
The redo is a **new derivation**, not a re-run: do not repeat traps 116–137
as-is, and if a new test overlaps one (H1, S3), say what is different and keep
it one variable.

**Constraint.**  Archive before editing; keep the base patch (display, sensors,
charger, touch) clean; no RPMB/NVRAM/MCT writes.  The old code and its
experiment log stay in the archive as the reference.  The touch image
`0x04AF1433` is the current media and the working baseline.

**Evidence.**  `kernel/source/omap4-winchester.dts` header lines 5–6 (the 4869
provenance); the 1917 citations already in the file (the charger comment,
the MMC5 `pidin` note); the instrumentation file list
(`omap_hsmmc.c`, `mmc/core/{core,sdio,mmc_ops}.c`, `include/linux/mmc/host.h`,
the board DTS); reports 180–192; the operator's direction at session 36 end.

**Executed (session 37).**  Task 1 is done: `kernel/archive/wl1283/` holds
`wl1283-instrumentation-7.3.3.patch` (517 lines, round-trip verified) and a
`README.md`; the WL1283 code is out of the tree and the base patch, which is
now **7 305 lines / 46 files**, sha256 `d0d00009…`, verified 0 rejects /
46/46 byte-identical against pristine 7.3.3.  Scope was the **named WL1283
code only** (operator): the SDIO quirk (`sdio.c`, `host.h`), `pb_sdio_ocr_quirk`,
`pb_init_hz`, `pb_enable_fref_clk2`, `pb_wl1283_reset_pulse`, the
`PBCMD`/`PBCLK`/`PBD`/`PBOCR`/`PBVOLT` prints, the `480d5000` PBGPIO dump and
the DTS `vwl1283`/`sdmmc5_pins`/`fref*`/`wl1283_ctrl_pins`/`wl1283-en-hog`/
`&mmc5` nodes.  The general eMMC `PB*` prints and `pb_event` stay (KERNEL-PORT
§7.2's full prune remains separate).  `&mmc5` is now `status = "disabled"` in
the board DTS (the dtsi node has no status and is enabled by default).  The
build is clean and produced the first WL1283-free base image, CRC `0x05819994`
(not flashed).  Task 2 (the 1917-truth DTS audit) is **report 195**: a
node-by-node audit with provenance classes, the corrected header (the 4869
claim removed; I²C1/I²C3 comment fixes), and the `&mmc5` re-derivation (pads,
WL_EN/WL_IRQ, 4-bit, 24 MHz, 1.8 V OCR window, no `ti,dual-volt`, no pwrseq),
each value cited.  The re-derived `&mmc5` is not added to the tree yet; Task 3
is the one boot.  Patch re-exported after the comment edits: 46 files, 7 305
lines, sha256 `d0d00009…`, 0 rejects / 46/46 identical.

**Executed (session 37) — Task 3.**  The re-derived minimal `&mmc5` host was
built (image `0x0DC36A11`, kernel `7.3.3 #24`), flashed region 0 only, and
booted: `mmc4` probes (`f_max=24000000`, 400 kHz init) and **CMD5 still does
not answer** — `attach_sdio no` at 2.829 s, `Failed to initialize a
non-removable card`, no voltage warning (report 196).  The eMMC, the Munin
touch (`event0`) and the rest of the stripped base are healthy.  **The DT
model is not the missing piece; the redo reproduced the old state.**  The
remaining evidence is chip-side or host-sampling (needs a board view or logic
analyser).  A new lead from the operator: WLAN calibration/NVS data may live in
NVRAM or a QNX-exposed partition, to check on the next TabletOS boot (read-only;
it matters for the post-enumeration `wl12xx` bring-up, not CMD5).

---

## 47. The touch uses the 1917 scaling.conf calibration and the GPIO2_3 edge IRQ (session 38)

**Decision.**  Map the Munin report's 12-bit raw coordinates through the 1917
vendor calibration in `etc/system/config/scaling.conf`
(`1024x600:mode=calib`, raw `x 172→1108` → display `102→922`, raw `y 110→658`
→ display `60→540`), driven from DT properties
(`rim,x-calibration`, `rim,y-calibration`, `touchscreen-size-x/y`), and clamp
to the 1024×600 panel.  Wire the IRQ as **gpio 35 = GPIO2_3**, CORE pad
**`0x056` (`gpmc_ad11`)**, mux 3 / input / pull / falling (`0x410b`), with
`interrupts = <3 IRQ_TYPE_EDGE_FALLING>` on the `touchscreen@65` node.  Request
it as a threaded IRQ after the controller enters app mode; fall back to the
20 ms poll if the request fails.

**Why.**  `scaling.conf` is the vendor's own mapping and its first valid
`1024x600` entry is `calib`; the `disp_*` endpoints are inset calibration
targets, so stretching the raw range across the panel would shift the touch.
The IRQ number is the documented QNX `1000 + gpio` convention
(`tp_intr=1035`), and the 1917 `gpio_config` record for gpio 35 is
input/falling/pull (signal `0x16`), the same class as `WL_IRQ`.  The pad offset
is confirmed by mainline OMAP4 names (`0x054` = `gpmc_ad10` = gpio_34, `0x058`
= `gpmc_ad12` = gpio_36).

**Constraint.**  The IRQ fires at the controller's active report rate
(~330–380/s with no finger); that is the chip, not noise — unbinding the driver
freezes the count and rebinding resumes it.  The vendor library attaches an ISR
too (`tp_intr_attach`).  The power/reset lines (GPIO1_14 / GPIO4_8) are still
not driven by the driver; they read output-high after boot and the part answers
without a pulse.  No RPMB/NVRAM/MCT involvement.

**Evidence.**  Report **198**; the decoded `scaling.conf` line; the 1917
`gpio_config`/`pad_config` tables; `devmem 0x4A100056 = 0x410B`; the live
`/proc/interrupts` line and the unbind/rebind freeze; the `event0` drag capture
(left edge `X 0..7`, top edge `X 86→957` at `Y ≈ 0`).

**Executed (session 38).**  Region-0 image **`0x82FC0D35`** (`0x91A9C4`, kernel
`7.3.3 #26`) on media; `Munin touchscreen ready (irq 110)` at 3.453 s.

---

## 48. WM8994 audio: ABE + McBSP, with the WD_TIMER3 target off (session 38)

**Decision.**  Bring the WM8994 up on the 1917 layout: the codec on I²C4 `0x1a`
(16-bit registers), the CPU side on the OMAP4 **ABE/McBSP** (the 1917 driver is
`deva-ctrl-omap4abe-wm8994`, started as
`io-audio -d omap4abe-wm8994 aif=0,secure_capture`).  Use a **machine driver** —
a small board driver or `simple-audio-card` — that `select`s
`SND_SOC_WM8994` and `SND_SOC_OMAP_MCBSP`, and enable `&l4_abe` with the
**WD_TIMER3 target (`0x40130000`) disabled**, after labelling that target in
`omap4-l4-abe.dtsi`.

**Why.**  The codec answers its ID as `0x8994` (report 199).  There is no
mainline OMAP4+WM8994 machine driver, and `SND_SOC_WM8994` has no Kconfig
prompt — it is selected by a machine driver, so `scripts/config -e` alone is
dropped by `olddefconfig`.  The McBSPs are inside `l4_abe`, and the board
already documents that enabling the segment hangs on the WD_TIMER3 target in
ti-sysc; the target has no label, so the board DTS cannot disable it today.

**Constraint.**  The codec needs seven supplies
(`DBVDD/DCVDD/AVDD1/AVDD2/CPVDD/SPKVDD1/SPKVDD2`); map them provisionally to
the always-on TWL `v1v8`/`v2v1` for the probe, and refine SPKVDD when the
speaker rail is identified.  **The ABE boot is the risky one:** the loader's
WDT2 is 7.8 s until the kernel's late reprogram, so a deterministic hang can
reset-loop and drain `BOOTCTR_FCTRY`; one variable per boot, with
`0x82FC0D35`/`0xE36C679A` ready to reflash.

**Evidence.**  Report **199**; the live `0x8994` read; `scripts/startup.sh`
(`SERVICE_audio_winchester`); the 1917 driver's option strings;
`drivers/mfd/wm8994-core.c` (the supply list); `sound/soc/codecs/Kconfig`
(hidden symbol); `omap4-l4-abe.dtsi` (McBSP/WD_TIMER3); the board DTS
`&l4_abe`.

**Executed (session 38) — the ABE segment.**  `wdt3_target` labelled in
`omap4-l4-abe.dtsi`; board DTS `&l4_abe { status = "okay"; }` +
`&wdt3_target { status = "disabled"; }`.  Image **`0x50842767`** booted: the
McBSP1/2/3 targets (`4012208c/4012408c/4012608c`) probe `pm ok`, `40130000`
(WD_TIMER3) is absent from the probe list, uptime 37 s, `BOOTCTR_FCTRY = 0x30`,
no hang.

**Executed (session 38) — the machine link, as modules.**  The card is built as
**modules** (`MFD_WM8994`, `SND_SOC_WM8994`, `SND_SOC_OMAP_MCBSP`,
`SND_SIMPLE_CARD`, selected by a new `SND_SOC_PLAYBOOK_WM8994` board Kconfig)
and loaded from the region-1 `rcS` **after** the initramfs USB gadget.  Image
**`0x3B2ECFED`** + rootfs `07d4e28b…` gives
`0 [WM8994]: simple-card - PlayBook WM8994`; the unit enumerates by itself.
Building the stack into the kernel delayed `asoc-simple-card` by ~1.3 s and
broke USB self-enumeration (trap 149).

---

## 49. WM8994 playback: a board machine driver, FLL from BCLK, and the write blocker (session 39)

**Decision.**  Drive the WM8994 with a **board machine driver**
(`sound/soc/ti/playbook-wm8994.c`), not `simple-audio-card`.  Its DAI link is
`40124000.mcbsp` ↔ `wm8994-aif1` (I2S, CPU bit/frame provider); `hw_params`
sets the McBSP fclk (`12.288 MHz`) and `CLKGDV` so BCLK = 32 fs, moves
`AIF1CLK` to MCLK1, configures **FLL1 from BCLK** (BCLK is a documented
WM8994 FLL reference) at 256 fs, and switches `AIF1CLK` to FLL1.  The card
adds the `Headphone`/`Speaker` DAPM widgets/routes, and the region-1 `rcS`
sets the playback mixer switches with the new `pbmix` tool.  Do **not** clock
the FLL from MCLK1 on this unit until the pin is proven.

**Why.**  `simple-audio-card` cannot do it: its `mclk-fs` path calls
`set_sysclk(codec, 0, …)` and the WM8994 driver's `WM8994_SYSCLK_MCLK1 = 1`,
so `hw_params` fails with `AIF1CLK not configured` (trap 150).  The 1917
driver configures FLL1 from MCLK1 at 12.8 MHz, but FLL1 never reports lock on
this unit (`0x732` bit 5 = 0) although AUXCLK1 (12.8 MHz) and CORE pad `0x19c`
(`fref_clk2_out`) are configured; relocking FLL1 to BCLK locks immediately
(`0x732 = 0x6020`) (trap 151).  A second `hw_params` (`SETFMT`→`CHANNELS`→
`SPEED`) hits `FLL1 is currently providing SYSCLK`; moving `AIF1CLK` to MCLK1
first fixes it.

**Constraint.**  The codec stops accepting register writes after boot (reads
still answer): the regmap cache holds the FLL config while the chip keeps the
reset values, and `regmap_update_bits()` then skips the write (trap 152).
`cache_only` is `N`, the device is `active`, and a plain `component_write`
does not stick, so the FLL stays unconfigured and the stream runs at the OSS
default 8 kHz from the dead MCLK1 — **no audible output yet**.  Do not report
playback as working until the FLL registers are seen in hardware
(`i2ctransfer`) and `0x732` bit 5 reads 1.  The MFD gets a board quirk
(`pm_runtime_forbid`) to stop its reset-on-suspend from complicating the
audio path; it did not fix the write blocker.

**Evidence.**  Report **200**; the live `i2ctransfer`/regmap-cache pair, the
DAPM files, `PM4=0x0300`/`PM5=0x0303`, the `0x732 = 0x6020` BCLK lock, the
1917 FLL1 disassembly, and the WM8994 Rev 4.6 datasheet (AIF1CLK ≤ 12.5 MHz;
FLL reference MCLK1/2/BCLK/LRCLK; `FLL1_LOCK_STS` bit 5).  Traps 150–153.

---

## 50. The WM8994 write "blocker" is the clocking rule: never enable AIF1CLK from a stopped source (session 40)

**Decision.**  Treat report 200's "the chip stops accepting register writes" as
solved and closed: the codec disables **control-register access** while
`AIF1CLK_ENA = 1` and the selected AIF1CLK source is not running (WM8994 Rev 4.6
"Control Interface Clocking").  Do not chase `regmap`/I²C again.  When the
register map must be writable, either keep `AIF1CLK_ENA = 0` (write `R0x200 = 0`)
or have a live clock.  On this board the only live source at power-up would be
MCLK1, and MCLK1 does not clock, so **the audio path is blocked on the codec
clock, not on a write path.**

**Why.**  Measured three ways on the live codec (report 203): clearing `R0x200`
bit 0 restores writes within one write; a software reset does the same; and
`R0x200 = 0x0001` (ENA, SRC = MCLK1) from a thawed codec freezes the next write.
The codec is in that state from boot (the DAPM `AIF1CLK` supply powers with the
`rcS` path and `AIF1CLK_SRC` is still MCLK1), which is why the FLL configuration
at `hw_params` is dropped while the cache keeps it.

**The reference does it in the safe order** (static RE, report 201,
`deva-ctrl-omap4abe-wm8994.so` `FUN_0001decc`): AUXCLK1 gate on → software
reset → PM2/PM1/AntiPOP/bias → FLL1 (`0x224 = 0` MCLK1 ÷1, `0x221 = 0x0700`,
`0x223 = 0x00E0` (N=7), `0x220 |= 0x0004` (FRAC), `0x222 = 0xAE14` (K), delay,
`0x220` ENA, delay) → `0x200` SRC = FLL1 → rate/format → **`0x200` ENA last**.
AIF1CLK is always sourced from FLL1; MCLK1 is only the FLL reference.  It never
polls the lock, never uses the free-running FLL, and never touches the write
sequencer.

**Constraint (measured).**  Replaying the reference's own power-up and FLL
programme — including `FRAC` and the PM1/PM2 bias — still leaves `0x732` bit 5 =
0, and the datasheet's free-running FLL1 does not lock either.  SCRM
`AUXCLK1 = 0x00020100` (gate on, source `sys_clkin_ck`, ÷3 = 12.8 MHz) and CORE
pad `0x19C = 0x0000` (`fref_clk2_out`) match the reference's values.  So the next
evidence is the pin or the FLL's analogue supply (AVDD2), and it needs a QNX
read or a meter — not another driver change.  Also note the DTS supply mapping
is out of spec (AVDD1 mapped to 1.8 V vs a 2.4 V minimum; AVDD2/CPVDD mapped to
2.1 V vs a 2.0 V maximum) and is a guess.

**The reference read (same session, report 204).**  The 1917 IFS was booted and
the codec read live over the door (root ssh, `tools/pbi2c dump16`; the tool
gained 16-bit-register support).  The reference has **FLL1 locked**:
`0x732 = 0x6020` (bit 5 = 1) with `0x224 = 0x0c80` (`REFCLK_SRC = MCLK1`) and
`0x220 = 0x0005` (`ENA|FRAC`), and it keeps **`0x200 = 0x0010`
(`AIF1CLK_ENA = 0`)** while idle.  So MCLK1 **is** clocked on this board and the
codec clock is not a dead end; what fails is our Linux side, and it fails with a
byte-identical codec register file and identical `AUXCLK1`/pad values.  A Linux
boot can also leave `AUXCLK1 = 0x00000100` (÷1 = **38.4 MHz**, outside the
FLL's 0.032–13.5 MHz range) until the codec driver's first
`set_sysclk(MCLK1, 12800000)` calls `clk_set_rate()` (the SCRM value survives a
warm reset, so it is not deterministic); sweeping that divider
(÷1…÷8) on Linux did not lock the FLL either.  **Therefore the next step is a
meter** on pad `0x19C`/the codec's MCLK1 and on DCVDD/DBVDD/AVDD1/AVDD2/CPVDD/
`/RESET` — QNX vs Linux on the same points — not a driver change.  Trap 151 is
corrected accordingly.

**Do not** "fix" this by moving the FLL setup to `.trigger(START)` alone.  The
ASoC order is `.prepare` (all three) → DAPM stream event (sets `AIF1CLK_ENA`) →
`.trigger(START)` (starts BCLK), so the codec clock is enabled one step before
any live reference exists.  A trigger-only change would still freeze at the
DAPM event; it needs the codec's `AIF1CLK` DAPM supply held off until the McBSP
runs (trap 155, session-40 backlog).

**Evidence.**  Reports **201** and **203**; the live `i2ctransfer` pairs, the
regmap tracepoints, `devmem` of `0x4A30A314`/`0x4A10019C`, and the WM8994 Rev
4.6 datasheet ("Control Interface Clocking", "Free-Running FLL Clock", the
recommended operating conditions).  Traps 155–159.

---

## 51. The reference OS is the oracle: reconstruct it before poking the hardware (session 40)

**Decision.**  For any open question about how a device is meant to be driven,
go to the **1917 reference OS** first: static RE of its binaries (REA MCP +
Ghidra), a live read over the door, and a reconstruction committed under
`docs/reference/`.  Do not start with meter/scope work on the unit — the
operator's session-40 direction is that hardware poking is risky and
unnecessary while a working reference exists.

**Why.**  This session's bench work produced one real result (the AIF1CLK rule,
because it is a documented register-level behaviour) and several false starts,
while the reference answered the structural questions directly: the 1917
driver's exact start-up order (report 201), the live codec state with FLL1
locked (report 204), and `startup-playbook`'s own `AUXCLK1`/WDT2/GPIO data
(`docs/reference/startup-playbook/`).  The reference also settled the
`WLAN_EN_GPIO` question: 54/53 (BT 55) is correct for Winchester, and the
151/152, 151/163 and 171 sets belong to board type 4 — a question several
software sessions had left ambiguous.

**Constraint.**  The reference artifacts are proprietary and stay in the
gitignored `local/`; only our reconstruction (addresses, decoded tables,
pseudo-code we write) is committed.

**Evidence.**  Reports **201** and **204**; `docs/reference/startup-playbook/`;
the operator's session-40 correction, recorded in `docs/sessions/session-40.md`.

---

## 52. The board machine driver owns the whole codec chain, and repairs it from a delayed work (session 41)

**Decision.**  `sound/soc/ti/playbook-wm8994.c` configures and, if necessary,
re-asserts **every** WM8994 block the output path needs — word length, FLL,
AIF1CLK, PM1/PM3/PM5, the charge pump, the DAC→mixer and AIF1→DAC routing, and
the analogue output stage — rather than trusting DAPM to do it.  The repair runs
from a **delayed work scheduled at `trigger(START)`** (50 ms), and begins with
`regcache_mark_dirty()` + `regcache_sync()`.  The `.trigger` is kept only for
that scheduling.

**Why.**  DAPM's power-up writes all land *after* the DAPM stream event that
turns on `AIF1CLK_ENA`, which is exactly when the codec freezes (trap 155), so
they are silently dropped; and ASoC offers no hook after the CPU DAI starts
BCLK — the machine `.trigger` is *first* in the trigger order.  A delayed work is
therefore the only point at which the codec is both unfrozen and about to stream.
Separately, because writes were dropped while frozen, the regmap cache holds the
*intended* values and every later `update_bits()` is a no-op until the cache is
discarded (trap 162).

**Evidence.**  Measured: PM3 read `0x0000` while the driver had written
`0x00F0`, and only `regcache_mark_dirty`/`regcache_sync` made it stick; the
`AIF1CLK` re-enable fixed a bug where the driver's own thaw left the DAC without
a clock; the charge pump enable produced the first audible codec output from
this image.  Report 205 §5b/§5m.

**Constraint.**  This is a workaround for the ASoC/clock ordering, not a
correct design: the reference avoids the whole problem by keeping FLL1 locked
permanently from MCLK1 and gating only `AIF1CLK` (report 205 §5g).  If MCLK1 is
ever made reliable, the driver should adopt the reference's model and the repair
work can be retired.

**Honest caveat.**  It addresses the *codec*; it does not fix the remaining
McBSP transmit fault, which is upstream of everything listed above.

**Related: the DT clock rate must be forced, not inherited.**  `AUXCLK1` is not
reset by a warm reset and a cold boot leaves it at `0x00000100` (÷1 = 38.4 MHz,
outside the WM8994 FLL's 0.032–13.5 MHz range), so `assigned-clocks` /
`assigned-clock-rates = <12800000>` on the codec node is part of this decision —
the divider cannot be left to whatever the boot chain happened to leave.
Verified on a battery-pulled boot.

---

## 53. The codec is the AIF1 master and the McBSP is a clock consumer — the reference's roles (session 42)

**Decision.**  The DAI link format is `SND_SOC_DAIFMT_CBP_CFP` (codec
provider), `hw_params` locks **FLL1 from MCLK1** (12.8 MHz) — a BCLK-referenced
FLL is circular in master mode — and the CPU-side SRG calls
(`set_sysclk(FCLK)`, `set_clkdiv`) are dropped.  The `mcbsp2_pins` group makes
`clkx`/`fsx` `PIN_INPUT` (`0x0100`, the reference's live pad values); `dx`
stays an output because the McBSP still drives the data.  The free-running NCO
(`FRC_NCO`, `FRC_NCO_VAL = 0x19`, ±10–30 %) is the accepted **mechanism probe**
but is not a production clock and must not be shipped in the driver.

**Why.**  Experiment E1 (report 206): with these roles, `PCR0 = 0x000f`
(consumer), the SRG is never started, and with a live AIF1CLK forced from the
NCO the transmit FIFO drains — `pbplay` ran 20 s cleanly where every run in the
McBSP-master configuration died at ~1 s.  The session-41 `XRDY = 0` stall is a
property of the **master/SRG configuration**, not of the silicon's transmit
path.

**Constraint.**  The design is gated by a live AIF1CLK: FLL1 never locks from
MCLK1 (register file byte-identical to the working reference) and AIF1CLK
sourced directly from MCLK1 is dead — the pin does not clock under our image.
Everything readable matches the working reference, so the fault is below the
registers and needs the probe the operator does not have (trap 165).  Session
41's single successful MCLK1 lock keeps "marginal clock" alive.  The three
routes forward are recorded in `STATE.md` §What is next.

**Evidence.**  Report **206**; the measured `PCR0`/`SPCR2`/`R0x302` readbacks,
the byte-identical FLL file, the direct-MCLK1 discriminator, and the 20 s NCO
stream.  Traps 166–169.

---

## 54. Run the reference itself: a debloated 2.1.0.1917 image as the hardware oracle (session 43)

**Decision.**  For any behaviour the reference OS implements (clocking for the
WM8994, pads, I²C, HAL start-up), the first tool is a **minimal 1917 QNX image**
we build ourselves: the stock IFS (the session-24 `rfs_validator` shim) plus a
**copy** of the vendor `.1.rcfs` whose `startup.sh` starts only
`filesystem pps random pty net powerman phyctrl usbmgr rimusb` and whose GUI,
app, font, browser and DRM subtrees are deleted.  The image starts `qconn` on
port **9090** and root `sshd`; it is driven with `tools/QCL.py` or
`tools/pbssh.sh`.  Then the reference's own code is run (e.g. `io-audio`) and
the registers are read while it runs, instead of inferring them from Linux.

**Why.**  The MCLK1 fault is below every register Linux can read, while the
reference clocks the codec correctly.  Observing the reference directly is the
highest-yield evidence; the operator's session-43 direction was to stop
guessing and watch the reference.

**How (and the operator's rule).**  `tools/build_minimal_qnx.py` copies the
vendor `.1.rcfs`, mounts the copy read-write with `bb10mt qnx6 mount`, makes
every change **through the mount** (patch `startup.sh`, delete subtrees),
unmounts, and re-mounts to verify.  An OS 2.x `.rcfs` is a **QNX6 filesystem**;
do not use `rcfs_extract.py` (that is for BB10 `.rimf`-style images) and do not
rebuild the filesystem from a tree.  The prune is a live-filesystem win, not a
flash-byte win (the packer skips only `0xFF`).

**Constraint.**  The minimal image is **unauthenticated** (qconn on 9090, root
sshd, packet filter off): bench-only, never a product image and never on a
networked unit.  The UFS `/accounts/devuser` automation is ours; keep it to the
top-up, dev mode, qconn and sshd.

**Evidence.**  Report **207**, session-43; Stage A and Stage B both boot and
answer qconn; `pidin arg` shows the intended services; `BOOTCTR_FCTRY` = `0x32`;
`tools/pbssh.sh` gives `uid:0`.

**Update (session 43, same day).**  The oracle's first use confirmed the model:
clearing the AUXCLK1 gate on the live reference, resetting the codec and running
its FLL1 power-up leaves FLL1 **unlocked** (`R0x732 = 0x6000`); restoring
AUXCLK1 re-locks it (`0x6020`).  So **SCRM AUXCLK1 is the codec's MCLK1**
(report **208**), and the open question is why the identical AUXCLK1 value does
not produce a clock at the pin under Linux.

---

## 55. The power/CM domains are not the MCLK1 gate; the ABE-refclk fix needs parent **and** rate (session 44)

**Decision.**  Close the power-domain/CM hypothesis: do not look for the missing
MCLK1 in `PM_*_PWSTST`, the `CM*_CLKSTCTRL` policies, or the CAM/GFX/IVAHD
domain states.  The next audio work is a **design** change (the McBSP-master/SRG
permutation, one per boot, judged by `pbplay`'s survival) or a board probe —
not another register sweep.  Separately, express the reference's ABE reference
clock in the board DTS as **both** `assigned-clock-parents = <&sys_clkin_ck>`
and `assigned-clock-rates = <0>, <98304000>` on
`<&abe_dpll_refclk_mux_ck>, <&dpll_abe_ck>`.

**Why.**  Captured on the Linux image and on the live 1917 oracle with
`io-audio` running: every field that is a power *state* matches
(`POWERSTATEST`, `LOGICSTATEST`, memory-bank states), and `CM2_CORE_CLKSTCTRL` —
the domain that owns the CORE pad and the SCRM — is byte-identical
(`0x00000103`).  The only high-half difference is
`PM_*_PWSTST[25:24] = LASTPOWERSTATEENTERED`, a W1toSet debug latch (TRM Table
3-416).  Causally, setting every differing CM policy to Linux's value on the
working oracle leaves MCLK1 present (the freeze detector still writes
`R0x220 = 0x0004`).  Replaying the reference's write order on Linux (pad mux
transition, then the AUXCLK1 gate) does not restore it.  For the ABE clock,
`clk-44xx.c` forces SYS_32K and 98.304 MHz at clock init; reparenting alone
leaves the M/N for 32 kHz and DPLL_ABE never locks (7 boot errors), while
parent+rate recomputes them and the DPLL locks at 98.304 MHz from SYS_CLK with
zero failures.

**Constraint.**  This is a **negative** result about the readable state, not a
proof about the board: the remaining candidates are the pad's output path, the
board's clock net, or a PMIC/analogue condition (trap 165) — the probe the
operator does not have.  The ABE fix is an ABE-path correctness fix and must
not be reported as an MCLK1 fix (the freeze detector is unchanged).  No
RPMB/NVRAM/MCT writes; the oracle is bench-only.

**Evidence.**  Report **209** and
`docs/captures/wm8994-pm-cm-2026-11-12.txt` — both live captures, the oracle
causal test, the Linux detector runs, and the three-image DPLL_ABE comparison.
Traps 181–184.

---

## 56. Hardware tests are driver changes, rebuilt and flashed — not raw pokes (session 44)

**Decision (operator, session 44).**  A test that matters is expressed as a
change in the driver/kernel, built into the image and flashed.  Raw
`i2ctransfer`, `devmem` and sysfs pokes are for read-only inspection or a quick
confirmation, **never** the evidence behind a conclusion.  Build+flash time is
cheap compared with the cost of a flawed test.

**Why.**  The session's own history is the argument: a frozen codec silently
drops raw writes (trap 167), `i2ctransfer` arguments are decimal (trap 166),
the Linux clock-domain framework rewrites `CLKSTCTRL` after a `devmem` poke
(trap 183), and a sysfs replay of the reference's codec-GPIO sequence cannot
reproduce the driver's ordering.  Each of those can turn a real difference into
a "negative" result.

**Constraint.**  One variable per boot still applies; register *reads* are
always fine.  The correct form of the next audio experiment is therefore a
machine-driver change (the reference's `codec_gpio_init` sequence and its init
order, report 210 §3), not another hand-poked sequence.

**Evidence.**  The operator's session-44 direction; report 210 §4 records the
sysfs replay and why it is not trustworthy as the test (and trap 185: it also
drove the wrong gpio numbers); report 211 is the first test done under this
rule — implemented in the driver, rebuilt, flashed.


---

## 57. E5: the McBSP is the bit/frame provider, `CLKSM = 1` clocks the SRG, and the SRG divides the ABE interface clock (session 45)

**Decision.**  Keep the **non-reference clock design**: the McBSP is the bit
and frame provider, the codec is the AIF1 **slave**, and the codec's FLL1 is
referenced from the **BCLK we generate**.  In the CPU DAI: `set_sysclk(
OMAP_MCBSP_SYSCLK_CLK)` — i.e. **`SRGR2.CLKSM = 1`** — and
`set_clkdiv(CLKGDV, 49 152 000 / (rate × 32))`; the DAI link is
`SND_SOC_DAIFMT_CBC_CFC`.  The DTS `clkx`/`fsx` pads are `PIN_OUTPUT`.

**Why.**  This was the last software-only route to a live AIF1CLK after MCLK1
was proved dead at the pin (reports 206/208/209).  Two mechanisms had to be
right and both were measurable:

* `CLKSM = 0` derives the sample-rate generator clock from the **CLKS pad**
  (TRM Table 23-52).  This board drives no CLKS — `pad_clks_ck` is 12 MHz with
  `enable 0` and no consumer — so the session-41 master-mode build never
  produced `CLKG`, and the transmitter sat at `XRDY = 0` / `XEMPTY = 1`.  That
  is the whole of the "SRG→shifter stall".
* With `CLKSM = 1` the SRG divides the **ABE interface clock**, not the 12.288
  MHz functional clock the clock framework reports: measured 192 450 frames/s
  (4.009× the request) with `CLKGDV = 8`, and 49.152 MHz = `ocp_abe_iclk` =
  `DPLL_ABE / 2`.  `CLKGDV = 32` gives 48 096 frames/s.  This also depends on
  session 44's DPLL_ABE lock: before it `ST_DPLL_CLK = 0`.

**Constraint.**  The design is **not audibly verified**: the codec is clocked
and the DMA delivers the application's samples (verified in `runtime->dma_area`
and by `XBUFFSTAT`), but the codec decodes nothing (a start crackle, then the
noise floor).  The open question is the codec's AIF1 **data input** — which ball
carries DACDAT, and whether the reference's DSP_A format is required.  Do not
describe E5 as "audio works": it is **transport works**.

**Addendum 1 (E6).**  The codec's **DACDAT is `abe_mcbsp1_dx`** (pad `0x102`)
— read live on the oracle while it played a wav the operator confirmed audible —
and `abe_mcbsp2_dx`, which this design drives, is not connected to the codec.
McBSP1 as a clock *master* does not reach the codec (FLL unlocked).  DSP_A was
tried and is not the fault.  The follow-on design assumption — "McBSP1 as a clock
consumer on the same nets" — was tested in E9 and does **not** hold; see
Addendum 3.  Report 212 §10–11.

**Addendum 2 (E7/E8).**  Raw register programming of a McBSP is **forbidden**:
with no ASoC link holding its interconnect target active, `pm_runtime_get_sync()`
did not wake it and the first SRGR access gave `imprecise external abort` and a
warm reset (trap 193).  Both engines must therefore be driver-owned links.  E7's
probe (a consumer-configured McBSP1 "consuming a word in 5 ms") is **withdrawn**
in Addendum 3.

**Addendum 3 (E9, and the reference RE).**  The two-link build works
mechanically — `mcbsp2 + wm8994-aif1` (clocks) and `mcbsp1 + wm8994-aif2` (data),
link format `CBP_CFP` for a consumer CPU DAI, with card rate symmetry — but the
data port **does not shift**: McBSP1 gets no frame sync (`SPCR2 = 0x0235`), so it
is not clocked by McBSP2's nets.  E7 is withdrawn (trap 197).  The reference's
own driver explains how it is done there: its McBSP is a clock **consumer**
(`SRGR2 = FPER | 0x1000`; slave mode starts no SRG) clocked through the **ABE**,
which mainline `omap-mcbsp` does not implement.  The next step is therefore an
ABE feasibility question, not a McBSP one (ROADMAP item 9).

**Addendum 4 (session 46, report 213) — the ABE reading is wrong.**  The
consumer half is confirmed, but the clocks do **not** come through the ABE:
the reference's codec is the AIF1 master (`R0x302 = 0x4000`), all four McBSP
clock pads are inputs, the slave path never starts the SRG, and the driver's
`StereoAudioCodecRequestMcbspClk` is a stub.  The ABE serial port is a
firmware data path, not a clock.  E9's stall is equally explained by the
consumer's pads being left at `0x0000` (input buffer disabled) instead of the
reference's `0x0100`; E9's pad values were not recorded and its source was not
committed.  See §58 before building anything on this addendum.

**Evidence.**  Report **212**;
`docs/captures/wm8994-e5-master-srg-2026-11-13.txt`; `SRGR1 = 0x0f1f`,
`SRGR2 = 0x301f`, `PCR0 = 0x0f0f`, `R0x302 = 0x0000`, `R0x732 = 0x6020`,
`R0x224 = 0x0c83`, the 48 096/s measurement, and the PCM-ring readback.

---

## 58. The ABE is a firmware data path; do not build an ABE bring-up for the McBSP (session 46)

**Decision.**  Close the ABE bring-up project as unnecessary.  The audio path
uses mainline's `omap-mcbsp` **legacy mode** (sDMA ↔ McBSP FIFO; CPU DAI =
McBSP2, the bit/frame provider; codec AIF1 slave).  Do not port `libabe`, do
not load `abe_firmware_array`, and do not implement
`abe_connect_serial_port`/ATC in Linux.  The next audio experiment is the
**corrected two-engine build**: E5's McBSP2 clock link, plus McBSP1 as a
consumer with its clock pads **input-enabled** (`mcbsp1_pins` `clkx`/`fsx` =
`0x0100`, the reference's live values) and the second PCM at the card rate.

**Why.**  The HAL Addendum (SWPU245F) and the shipped HAL settle the
division of labour.  `abe_connect_serial_port` only writes the AE's software
port table and ATC descriptors in ABE memory; `abe_init_atc`'s serial-port
case is a no-op; `abe_load_fw` loads the firmware that consumes them.  The
McBSP clocks are separate hardware: `CLKS` is the CM1_ABE functional clock
(`MCBSPx_FCLK`) or the `abe_clks` pad, selected by
`CM1_ABE_MCBSPx_CLKCTRL[25:24]/[27:26]`, and the SRG selects
CLKS/ICLK/CLKX by `SCLKME`/`CLKSM` — all programmed by mainline.  The
reference's own playback port is a **slave**: the codec is AIF1 master
(`R0x302 = 0x4000`), all four McBSP clock pads are inputs, the slave path
sets no `GRST`/`FRST`, and `StereoAudioCodecRequestMcbspClk`/
`StereoAudioCodecRequestABEClk` are stubs (`mov r0, #1; bx lr`).  The
Addendum recommends a McBSP as the 256×Fs clock source clocked from ABE_CLK,
and starts the serial port from its device driver after the AE port.  So a
firmware-less ABE serial port cannot move audio, but the legacy McBSP path
needs no ABE at all — and E5 already ran it at 48 096 frames/s.

**Constraint.**  The ABE engine is still the only route to the reference's
on-SoC mixing/low-power features; the firmware blob (`abe_firmware_array`)
and HAL are in hand if that ever becomes a goal, but it is optional and out
of scope for audible playback.  Do not read "ABE_CLK / DPLL_ABE / CM1_ABE"
as "the ABE firmware" — the first is PRCM clock hardware, the second is the
AE.  The E9 data-port stall is **not** evidence that the clock nets are
separate: the committed `mcbsp1_pins` group leaves `clkx`/`fsx` at `0x0000`
(input buffer disabled), while a consumer needs `0x0100`; the E9 build's pad
values were not recorded, so re-test before concluding.  Raw McBSP register
pokes remain forbidden (trap 193).

**Evidence.**  Report **213**; `hardware/abe-hal-addendum.txt` (SWPU245F
§§2.1.1/2.1.2/3.2.7/3.9/4.13.1); TRM chapter 12 (legacy mode) and
§23.5.4.3/§23.5.4.9; the shipped `libabe.so.1` (`abe_connect_serial_port`
`0x4a4c`, `abe_init_atc` `0x8a34`, `abe_load_fw` `0x59d0`, `abe_block_copy`
`0x9714`) and `deva-ctrl-omap4abe-wm8994.so` (`mcbsp_update_port_clock_rate`
`0x25158`, `mcbsp_poweron_port_int` `0x25608`, the stubs `0x6e94`/`0x6e9c`);
the reference capture (`R0x302 = 0x4000`, `R0x304 = 0x0040`, `R0x601/2 = 1`,
all four clock pads `0x0100`).

**Executed (session 46).**  The corrected two-engine build was retargeted from
McBSP1 to **McBSP3** after the oracle's routing probe, and it works: the
440 Hz tone is audible in both ears at 48 kHz.  See §59 and report 214.

---

## 59. The WM8994 is on McBSP3; the working path is two ASoC links, and the OSS channel re-negotiation must reconfigure the McBSP (session 46)

**Decision.**  Keep the two-link card: link 1 `40124000.mcbsp` +
`wm8994-aif1` (E5 clocks/codec, `CBC_CFC`), link 2 `40126000.mcbsp` +
`wm8994-aif2` (data, `CBP_CFP`, consumer).  The board DTS enables `&mcbsp3`
with the PDM pad group (`0x106/0x108/0x10a/0x10c` =
`0x0109/0x0009/0x0109/0x0109`), disables `&mcbsp1`, and keeps `&mcbsp2` as the
clock provider.  In `omap-mcbsp`, the `hw_params` early-return guard compares
the channel layout (`XPHASE`) as well as rate/width, so the OSS mono-first
negotiation reconfigures for stereo.

**Why.**  The oracle's own routing log is `AIF 0 Downlink:
MM_DL_PORT->MM_EXT_OUT_PORT->MCBSP3`; McBSP3 is the only L4_ABE target active
during playback, its `PCR0 = 0x0003` (consumer), and its pads are the PDM
group in mode 1.  The codec is AIF1 master (`R0x302 = 0x4000`), AIF2 slave
(`R0x304 = 0x0040`), DAC1 from AIF1DAC1.  `abe_mcbsp1_dx` is the
`AIF 4 → MCBSP1` route, not the codec.  On Linux, the E5 mcbsp2 clock net
reaches McBSP3 (the same BCLK/LRCLK the codec uses); the data link drains and
the codec outputs.  The right channel was silent because the OSS first
`hw_params` is mono at 48 kHz/S16, and the driver's guard (rate/width only)
skipped the later stereo call, leaving `XPHASE` clear.  Comparing `XPHASE`
reconfigures; `XCR2` becomes `0x8041` and both slots play.

**Constraint.**  The data link's codec DAI is `wm8994-aif2` only as an ASoC
stand-in (the physical data is AIF1's DACDAT); a dummy codec drags the format
to U8.  The second PCM must open at the card's rate (trap 196).  The speaker
path was not exercised (headphones only); its controls read routed, so the
next experiment is the same tone without headphones.  The `pcm:` and `live N:`
diagnostics were retired in session 48, and the speaker still plays.  MCLK1 is
still dead; this design does not need it.

**Evidence.**  Report **214** and
`docs/captures/wm8994-e10-mcbsp3-2026-11-13.txt`: the oracle slog/pads/McBSP3
registers; Linux `XCR2 = 0x8041`, the 40 s / 7 684 096-byte data stream, the
codec's `R0x732 = 0x6020` and `R0x601/2 = 1`, and the operator's both-ears
verdict.

---

## 60. The speaker path is the codec's line outputs, `spk` is active low, and GPIO1_15 must be high (session 47)

**Decision.**  Drive the output stage from the jack, and use the **line
outputs** for the speakers, not the class-D amplifier:

* Headphones in (`hp` high): `PM1` HPOUT1L/R, the charge pump (`R0x04c`
  bit 15), `R0x060 = 0xcc`.
* Jack out: HPOUT1/SPKOUT/charge-pump off, `R0x060 = 0`, `R0x036 = 0`,
  `R0x039 = 0x01c8`, and the line-out route — `R0x038 = 0x0080`
  (`LINEOUT_VMID_BUF_ENA`), `PM3 |= 0x3c00` (LINEOUT1P/N + LINEOUT2P/N),
  `R0x01e` mutes cleared, `R0x034/R0x035 = 1` (MIXOUTL/R → LINEOUT1P/2P),
  after `R0x02d/R0x02e = 1` (DAC1 → MIXOUT).

The board enables belong to the machine driver, not to a gpio-hog:

* **`spk-gpios = <&gpio2 12 GPIO_ACTIVE_HIGH>`** — the reference's `spk`
  (hwio signal 0x93, pad 0x068).  It is an **active-low** amplifier enable:
  low while the speakers play, high at teardown and while idle.  The
  `disp-en-12-hog` is removed; the line was never a display enable.
* **`boost-gpios = <&gpio1 15 GPIO_ACTIVE_HIGH>`** — the reference's
  runtime-only output, the amplifier rail enable the QNX driver asks
  `powerman` for as **`audio_boost`**; driven high at probe.

**Why.**  With the headphones unplugged the speaker stayed silent after every
codec register we could match.  The reference's own driver shows the speaker
branch (`enable_codec_playback_device`, VA `0x2c814`, `enable_codec_line_out`):
`powman_alive("audio_boost")` → `gpio_set_output(spk, 0)` → the `R0x39`/`R0x38`/
`PM3`/`R0x1e` sequence above; the teardown mirrors it and raises `spk`.  The
reference's live codec while the speakers play is `PM1 = 0x0013`,
`PM3 = 0x3cf0`, `R0x036 = 0`, `R0x038 = 0x80`, `R0x04c = 0x1f25`,
`R0x060 = 0`.  On the bench, matching only the codec is not enough: `spk` low
alone is still silent, and with `spk` low **and** GPIO1_15 high both speakers
play.

**Constraint.**  The `audio_boost` net is not schematic-confirmed; GPIO1_15 is
the behaviourally confirmed line.  The DPLL/BCLK data path is untouched: the
two ASoC links, `XCR2 = 0x8041` and FLL1-from-BCLK stay as §59.  A DTS change
(the hog removal, the new properties) changes the chainloader CRC and needs a
both-region flash; a driver-only change is region 1 (trap 190).

**Evidence.**  Report **215** and
`docs/captures/wm8994-speaker-2026-11-13.txt` — the oracle and Linux full
register dumps during speaker playback, the static RE of
`enable_codec_line_out`/`disable_codec_line_out`/`codec_gpio_init`, the
`/sys/kernel/debug/gpio` states (`spk` out lo, `boost` out hi during the
stream), and the operator's verdict (both speakers at DAC1 volume 96 and 40).
Traps 207–210, correction 3.28.

**Honest caveat.**  The class-D path (`SPKMIX`, `SPKOUT`) is left in the repair
for the headphone branch's old shape but is unused; it may be retired with the
diagnostics.

---

## 61. "Hardware blocked" is a hypothesis: RE the reference driver and run it on the oracle first (session 47)

**Decision (operator, session-47 close).**  Before a board feature is written
off as needing a probe/scope/schematic, do two things: **static RE of the
reference's own driver/BSP** (in subagents, file-only) to find every GPIO,
PMIC/LDO and clock write it performs, and **run that reference driver on the
minimal 1917 oracle with its own controls** (PPS/powerman, its own mixer or
networking stack) while reading the same registers and pins on both sides.  The
WL1283 is reopened under this rule; the small diagnostics cleanup that came
first was done in session 48.

**Why.**  The speaker spent several sessions as "board-level, needs a probe":
the codec registers matched, the `spk`/`hp` lines matched, and the conclusion
was that the amplifier or its rail needed measuring.  It was a **driver
problem** with three parts — the speakers are the codec's *line outputs*, `spk`
is an **active-low** enable asserted only while playing, and GPIO1_15 (the
`audio_boost` enable) must be high.  None of that was visible in our DT or in
the codec register file; all of it fell out of (a) decompiling
`enable_codec_line_out`/`codec_gpio_init` and (b) making the oracle route to
the speaker with `Headphone Select` = false and capturing its registers.  The
same class of evidence closed the ABE question (report 213) and the MCLK1
model (report 208).  Conversely, the WL1283 was closed on a *negative host-side
test* (report 196) without ever running the reference's WLAN driver on the
oracle — the asymmetry this decision removes.

**Constraint.**  The oracle is unauthenticated (bench only, never networked,
trap 173).  Its services are started by hand and `/tmp` is wiped by a reboot.
Cross-OS reads are compared as *state*, not by poking a device a vendor driver
owns (DECISIONS §31).  A test still runs in the driver/DTS and is judged on the
bench, one variable per boot — a poke is never the evidence (trap 209).

**Evidence.**  Session 47: report 215 and capture
`docs/captures/wm8994-speaker-2026-11-13.txt`; DECISIONS §60; the operator's
direction at the close ("the same methodology that got us from hardware blocked
to actually going and solving the problem").  Prior applications: reports
208/209/213/214.

---

## 62. The bench link is RNDIS + dropbear, not the ACM console (session 48)

**Decision (operator).**  The gadget carries an **RNDIS** network function in
the same configuration as the CDC-ACM console, `usb0` comes up at
**`169.254.0.1/16`** from the region-1 `rcS`, and **dropbear** serves ssh there
(key-only, root, listening on that address alone).  The ACM console stays
bound: it is the recovery path and the only channel when the network stack is
what broke.  `tools/pbssh.sh` serves both, with `PB_LINK=usb|door`.

**Why RNDIS and not CDC-ECM.**  Windows has an in-box RNDIS driver and **no**
in-box CDC-ECM class driver — an ECM device appears under "Other devices" with
no driver — while the reference firmware itself presents RNDIS
(`0fca:8012`, "RIM Network Device"), which is the link this project's TabletOS
bench has used since session 20 through the host's `pb-rndis` profile.  RNDIS
is also in-box on Linux (`rndis_host`) and macOS, so one function covers every
host the bench is likely to meet.

**Why dropbear and not OpenSSH.**  Fit, not preference.  Dropbear is a single
static ARM binary of ~970 KB with no libcrypto, no PAM, no shadow suite and no
privilege-separation helper; OpenSSH's sshd is several times that and assumes
all three, none of which exists on this BusyBox root.  The operator's framing
settled the trade-off: this is a bench tool, and the userland it will be
replaced by (postmarketOS/Nura, once the WL1283 works) brings its own ssh.

**Why the host keys are generated on the host.**  The board's SoC RNG sits
behind the secure firewall, so the CRNG never seeds itself and `/dev/urandom`
is predictable until the console credits entropy (trap 87).  A host key
generated on the device would be weak; the keys are made with `dropbearkey` on
the bench host and shipped in the image, and they are gitignored like the rest
of `local/`.

**Constraint.**  Key-only: password, PAM and shadow are compiled out, because
there is no `crypt()`, no `/etc/shadow` and no reason for either on a
single-cable link.  The unit is **not** firewalled and the address is
link-local, so this is bench-only in the same sense as the QNX oracle
(trap 173) — never put the unit on a network with it.  Port 22 on
`169.254.0.1` now means *two different servers* depending on which OS is
booted, which is why `pbssh.sh` decides by probing the door's qconn 9090 rather
than by looking at the interface: on TabletOS the door arrives over the very
same RNDIS link.

**Evidence.**  Session 48 bench: `0fca:8010` with four interfaces (ACM + RNDIS)
and a host net device `enp8s0f3u1i2`; `usb0` `169.254.0.1/16`; dropbear
listening on `169.254.0.1:22`; `ssh` gives `uid=0(root)`; **2.3 MB/s** for an
8 MiB push, against the ACM link's 134 KB/s that drops bytes (trap 51);
`uname -r` = `7.3.3` #45.  DECISIONS §62, traps 214/215.

**Known limitation (corrected).**  Command-only and interactive sessions both
work.  An earlier note in this session recorded interactive sessions as broken;
that was wrong — it was the **agent's own shell having no tty**
(`/proc/self/fd/0 -> /dev/null`), so its `ssh` requested no pty and the remote
shell exited immediately.  The operator's terminal gives a full
`root@playbook:~#` with history and completion, and `script -qec "ssh …"
/dev/null` reproduces it from this side.  Trap 216 makes this a rule: check the
harness before recording a defect.



---

## 63. The WL1283 is not host-program bound: the reference runs the chip on this unit, and its program replayed on Linux changes nothing (session 49)

**Decision.**  Stop treating the SDIO bring-up as a host-controller problem.
The MMCHS5 program the 1917 driver uses has been replayed in `omap_hsmmc` and
is negative; so is the reference's power-on ordering.  The next evidence must
come from the reference's **boot** (what a full TabletOS asserts before
`wifi.sh` runs), not from its WLAN driver, and the probe for it is a
**stock-TabletOS capture at the moment `ti0` comes up**, diffed against our
Linux boot.  Do not re-run the two replays; an overlapping test must state what
differs.

**Why.**  DECISIONS §61 mandated running the reference driver on the oracle
with its own controls.  Session 49 did that and it worked: `devnp-ti1283.so`,
loaded exactly as `/base/scripts/wifi.sh` loads it (`-o nvram`, firmware staged
in `/var/ti1283`, then `ifconfig ti0 up`), logs `sdioAdapt_ConnectBus: Send
commands sequence: 0, 5, 3, 7`, downloads its firmware (`Firmware Version: Rev
7.1.4.10.77`) and leaves `ti0` **UP,RUNNING** with the assigned MAC
`14:74:11:8f:9c:c3` — with WL_EN (`GPIO2_DATAOUT` bit 22) **and** WL_IRQ
(`GPIO2_DATAIN` bit 21) high.  On the same unit under our Linux image every
readable precondition is identical apart from that one bit, so the chip and its
rails are fine and the difference is elsewhere.  Replaying the reference's
MMCHS5 program (`SYSCONFIG = (v & ~0x331d) | 0x320d`, `SOFTRESET`, `SRA`,
`HCTL |= SDVS18`, `CAPA |= VS18`, `SDBP`, `ISE = 0`, `IE = 0x317f0137`,
`STAT = ~0`, `CON = 0x85`, early DTW) leaves the card silent, and so does
driving WL_EN from the host (`low → 20 ms → high → 120 ms`, after the
controller is up) instead of a boot-time hog.  The register half could not have
mattered: TRM Table 24-75 marks `CON` `OD`/`HR`/`CDP` "only for MMC cards", so
they are inert for SDIO.

**Constraint.**  The oracle is **not** a substitute for the stock OS here: it is
the minimal image, its `/base` has no `/lib/firmware/ti1283`, it needed the
firmware staged by hand and `-o nvram` for the NVS, and it only reaches the bus
after `ifconfig ti0 up` (no wifi service runs).  So its "the reference works"
result is real but says nothing about what a full boot asserts.  One variable
per boot; the driver/DTS only (a poke is never the evidence, trap 209).  The
kernel patch must stay byte-reproducible: both experiments were reverted and
the tree re-verified against pristine + the shipped patch, file by file.

**Evidence.**  Reports **216** (the BT half: `BT_EN` = gpio 55 = `GPIO2_23`,
driven by `btp-btmgr`, held low while the WLAN works) and **217** (the oracle
bring-up and both replays); capture
`docs/captures/wlan-oracle-up-2026-11-14.txt`; `PBREF: reference MMCHS program
applied (CON=0x685 HCTL=0xb02 SYSCTL=0xe1e07 CAPA=0x04e10080)` on image
`0x04473A45`; the BT/`gpio_config` table in
`docs/reference/qnx-hwio/gpio-table-winchester.csv`.  Traps 219–227.

**Addendum (same session) — the stock-OS comparison was run and is negative.**
Stock TabletOS was booted with `ti0` up (its own wifi service, MAC
`14:74:11:8f:9c:c3`, `inet 192.168.0.212`) and its readable state captured
(1 136 words: CORE/WKUP pads, GPIO1/2, `CM_PER`/`CM2`/`PRM`, TWL `0x80`–`0xB5`)
and diffed against our Linux boot.  136 of 1 120 common words differ and **none
of the WLAN-relevant ones**: the pads, WL_EN/WL_IRQ, `PRM 0x4A307564` and every
rail either match or are states the reference itself runs the chip with, and the
reference's extra GPIO1/GPIO2 outputs are all driven low — the level our inputs
read.  So the readable board state is excluded as well, and the remaining
classes are the unreadable MMCHS5 block and the chip-side pins.  Report 218.

---

---

## 64. A hardware fact is measured with the device's own decoded status, never with a board GPIO (session 49)

**Decision.**  When a device's state has to be established on the bench, use the
**device's own decoded status** — the controller's `STAT`/`PSTATE`, a response
register, a decoded error bit — and read the **bus state at the instant of the
transaction**.  A board GPIO is not evidence of a device's state unless the
device is the thing driving it and that has been proven separately.  When a test
result is negative, check first that the instrument could have produced a
positive.

**Why.**  The WL1283 was called "silent" for sixteen sessions on the strength of
`GPIO2_DATAIN` bit 21 (`WL_IRQ`).  It is not a liveness signal: the **reference's
own chip reads 0** (`0x08000018`) until its driver has powered it and downloaded
firmware, and only then `0x08200018`.  So every comparison between sessions 33
and 48 compared our *pre-driver* state with the reference's *post-firmware*
state.  Two further gaps: the per-command traces had been archived in session 37,
so "silent" rested on the errno `-110` (which collapses `CTO` with `DTO`), and
the bus state was only ever read *after* a failed probe, i.e. already torn down.
Restored and corrected, the measurement is a *stronger* negative — `CTO` only, on
a bus that is powered and clocked at 400 kHz / 1.8 V, with `CMD0` succeeding —
and it also produced the session's most useful new information: `CTO` is a
fixed **64-card-clock** window, so at 400 kHz a card slower than 160 µs is
indistinguishable from an absent one.  That is a testable difference, and it was
invisible under the old instrument.

**Constraint.**  The decoded-status instrument costs a driver patch; keep it in
the archive (`kernel/archive/wl1283/measurement-instrumentation-2026-11-14.patch`)
and re-apply it rather than re-inventing it.  A board GPIO may still be used as
*corroboration* once the device's own status is understood (as `WL_EN` is), and
`GPIO2_DATAIN` bit 21 remains a valid observation **after** firmware is known to
be running.

**Evidence.**  Reports **227** (the three flaws and the corrected measurement),
**216** (`BT_EN`), and the oracle's pre-driver capture in report 217 §2.1;
traps 231/232/233.

---

## 65. Neither "the card is slow" nor "BT silence means unpowered" is a live hypothesis (session 50)

**Decision.**  Stop treating the identification **timing** and the **BT core**
as open explanations for the dead SDIO card.  The card answers at none of
400/300/200/100 kHz with `CTO` only, so it is not "slower than the 160 µs
window" (at 100 kHz the window is 640 µs); and the BT core answers no
`HCI_Reset` even with `BT_EN` genuinely driven, so BT cannot be used as a
die-liveness oracle.  The next evidence must be a **live capture of the
reference's MMCHS5 block** at `ti0`-up (and any still-unread board/clock state),
or the QNX-in-Linux harness — not another timing sweep and not the BT half.

**Why.**  (a) The slow-clock test is decisive in the negative: `mmc_rescan`'s
ladder tried all four frequencies and each ended `attach_sdio no` with
`STAT = 0x00018000` (`CTO` only, `RSP0 = 0`); a WL1283 does not need more than
640 µs to answer `CMD5`.  (b) The oracle already proves the chip runs under the
reference (report 217), so a silent BT core under Linux cannot mean "the die is
unpowered" — it means either the chip is not powered *by our boot* or BT needs
more than `BT_EN`.  The reference's BT half was only ever decoded statically
(report 216), and the one named chip-side requirement, the 32.768 kHz SLOW_CLK,
has **still never been read** — both addresses the docs cited are other
resources (`0x8C` = VAUX3, `0x60` = VCORE3's state; correction 3.31).  Without
a positive reference BT capture, BT silence is not evidence about power.

**Constraint.**  One variable per boot, and prove the revert.  `f_min` is not
the initial clock — it opens the rescan ladder (trap 235) — and the BT pulse
must be verified at the pad (`0x07C` mux 3, `DATAOUT` bit 23) before a silence
is recorded (trap 234).  Do not cite `0x8C` or `0x60` as `CLK32KG`.  The
instrumentation is the archived 66-line patch, re-applied, never reinvented.

**Evidence.**  Reports **228** (BT probe) and **229** (slow identification
clock); captures `docs/captures/wl1283-bt-probe-2026-11-14.txt` and
`wl1283-slow-clock-2026-11-14.txt`; experiment image `0x91E22899` (#58) and the
reverted image `0x17C2E119` (#59); traps 234/235; correction 3.31.

---

## 66. The WL1283's 32 kHz is the TWL6030 `CLK32KG` at physical `0xBC`, and it must be enabled before the MMC5 probe (session 50)

**Decision.**  Model the WL1283's 32.768 kHz `SLOW_CLK` as the TWL6030
`CLK32KG` resource (physical `0xBC`/`0xBD`/`0xBE`, module-relative
`0x8C`/`0x8D`/`0x8E`), and **enable it at boot**.  The implementation is
`CONFIG_CLK_TWL=y` plus a `clk_prepare_enable("clk32kg")` in `clk-twl`'s probe;
it runs at ~1.9 s, before `omap_hsmmc`'s MMC5 probe at ~3.0 s.  Do **not**
describe the resource as physical `0x8C` (that is VAUX3) or as `0x60` (that is
VCORE3's state).

**Why.**  This is the root cause of the dead card, measured causally: a fresh
boot has `0xBC..0xBE = 07/01/00` (state OFF) and `mmc4: Failed to initialize a
non-removable card`; writing the state (`0xBE = 0xE1`, exactly what `clk-twl`'s
prepare computes, or the reference's `0xBD/0xBE = 0x05/0x55`) makes the card
answer — `mmc4: new high speed SDIO card at address 0001`, `0x0097:0x4076`, two
functions.  The reference boot leaves the resource ON (`07/05/55`); Linux left
it OFF because `clk-twl` was a module nothing loaded.  The address was
misidentified for several sessions because two address spaces were conflated
(`twl_i2c` adds the PM_RECEIVER base `0x30`), and the one measured difference
(report 192 §7's `0xBC`–`0xBE`) was dismissed as "not `CLK32KG`".

**Constraint.**  The clock framework has no "always on" flag that *prepares* a
clock, so the enable is deliberately in the provider's probe; it must precede
MMC5, which is why the driver is built in.  The MFD cell has no `of_node`, so
`of_clk_add_hw_provider(NULL, …)` is a no-op (safe).  One variable per boot;
the state was proved on a fresh boot, not by a rescan of an already-initialized
card (a rescan does not cold-reset the chip).  The post-enumeration work
(wlcore/wl12xx modules + mainline `wl128x-fw-5-sr.bin`/`wl128x-nvs.bin`, the
per-unit NVS from `hd5`) is separate.

**Evidence.**  Report **230** and capture
`docs/captures/wl1283-enumerate-2026-11-14.txt`; image **`0x69CDAC94`**
(kernel #60) with `CLK32KG = 07/01/55` and the SDIO card at boot; trap 236;
corrections 3.30/3.31.

---

## 67. The WL1283 WLAN is brought up by the mainline wlcore stack plus three board properties (session 50)

**Decision.**  Use the upstream `wlcore`/`wl12xx`/`mac80211`/`cfg80211` stack
for the WL1283, with three board-specific DTS pieces and one boot-script rule:
a `ti,wl1283` child under `&mmc5` (`reg = <2>` = SDIO WLAN function, WL_IRQ
gpio 53 / GPIO2_21 edge-falling, 26 MHz ref/TCXO), `cap-power-off-card` on the
host, an `mmc-pwrseq-simple` that owns `WL_EN` (gpio 54 = GPIO2_22, low → 50 ms
→ high → 120 ms), and `rcS` loading `cfg80211 mac80211 wlcore wl12xx
wlcore_sdio` in that order.  Firmware is the mainline `wl128x-fw-5-sr.bin` +
`wl128x-nvs.bin`.

**Why.**  This is the complete bring-up, measured step by step: without the
child node `wlcore_probe_of()` returns `-ENODEV` silently; without
`cap-power-off-card` the card's runtime PM is disabled and
`pm_runtime_resume_and_get(&card->dev)` returns `-EACCES`; and without a real
power cycle every firmware boot after the first times out (`sdio write failed
(-110)`) because `omap_hsmmc` has no `card_hw_reset` and a permanent WL_EN hog
never cycles the chip.  With all three, `wlcore: firmware booted (Rev
7.3.10.0.142)` and `wlan0` appears — **but the interface is not stable**: the
WL_IRQ status read times out (`-110`) and wlcore recovery-loops (report 231
§6).  The bring-up is real; the WLAN is not yet usable.

**Constraint.**  The pwrseq replaces the `wl1283-en-hog`; the two cannot own
the same line.  `vwl1283` (VIO) stays `regulator-always-on`; the pwrseq gates
the core.  The region-1 rootfs is the carrier for the modules and firmware;
`build_rootfs.py --firmware` now actually installs the tree.  The assigned MAC
`14:74:11:8f:9c:c3` is patched into the generic NVS; the radio calibration is
still generic, and the interface additionally recovery-loops on a WL_IRQ status
read timeout (report 231 §6).

**Evidence.**  Report **231** and capture
`docs/captures/wl1283-wlan-up-2026-11-14.txt`; image **`0x9712A086`**
(kernel #60) + `local/images/rootfs-region1-wl1283.ext4`; trap 237.

---

## 68. The WL1283 runs in CAM, not ELP: the `-110` was the chip's sleep (session 51)

**Decision.**  Set `wl12xx_default_conf.conn.sta_sleep_auth = WL1271_PSM_CAM`
so the WL1283's firmware **never enters ELP**.  This is the port's answer to the
`-110` recovery loop: the failing transfer is the FW-status read (CMD53 to
`0x1efc0`, 84 bytes, byte mode, 256-byte block), issued from the WL_IRQ thread
right after `firmware booted`, and it fails only once the chip has slept.  ELP
is a power optimization; CAM costs battery and nothing else.

**Why.**  Session 50 left three suspects (the firmware/chip match, the SDIO
block size, the ELP/status path) and no way to separate them, because the
prescribed instrument (`wlcore_sdio dump=1`) prints per transfer and thereby
changes the timing of the thing it measures (trap 52): under `dump=1` the
failure did not reproduce.  A temporary `dev_err` on the **error path** — which
prints nothing on success — gave the address and length above, and three
one-variable tests then separated the candidates: pinning the platform device
active (`power/control = on`) is stable; runtime PM *on* with `sleep_auth = 0`
(CAM) is stable; and re-enabling ELP at runtime on that working system
reproduces the `-110` and the loop within seconds.  The same 84-byte read
succeeds whenever the chip is awake, so the transfer is legal and the state is
the fault.  `wl128x-fw-4-sr.bin` could not be a control *at that point*: wlcore's
floor was `7.3.10.*.133` and 4-sr is `7.3.5.0.98` ("firmware boot failed despite
3 retries"), so that test was never about the `-110`.  **§69 later lowers the**
**floor and finds 4-sr is the firmware that works** — the 5-sr image panics on
scan, so 4-sr is not merely "a control" but the shipped one.

**Constraint.**  Dynamic PS while associated is separate and unaffected; only
the host-driven ELP is disabled.  A userspace `echo 2 > …/wlcore/sleep_auth`
still re-enables ELP for an experiment (that is the reproduction), and a module
reload returns to the compiled default.  The diagnostic `dev_err` is **not**
kept: `wlcore/sdio.c` is `cmp`-identical to pristine, and only
`drivers/net/wireless/ti/wl12xx/main.c` is added to the patch (58 files /
8 676 lines).  Module-only change → region-1 flash, region-0 CRC unchanged
(trap 190).  Build modules **in-tree** (`make … modules`): an `M=` build marks
them `(O)`/out-of-tree, which taints the kernel and pollutes every later dmesg;
`--strip-debug`, never `strip -s` (a fully stripped module is rejected with
"module has no symbols").

**Open.**  *Why* the wake is not honoured is not settled: `wlcore_runtime_resume`
writes `ELPCTRL_WAKE_UP` and skips the completion wait when it is running in the
IRQ thread, and on this chip/firmware the first read after that wake is not
answered.  It needs a non-printk instrument (the DRAM ring) to separate "wake
latency" from "`WL_IRQ` around the sleep transition".  Revisit if the WLAN must
run on battery.

**Evidence.**  Report **232** and capture
`docs/captures/wl1283-elp-2026-11-14.txt`; image `0x9712A086` + rootfs
`7e067560…`; patch sha256 `1c57e575…`; `wl12xx.ko` md5 `1ff6daa7…`; trap 239.

---

## 69. The WL1283 runs the 4-sr firmware; 5-sr panics on scan (session 51)

**Decision.**  Ship `wl128x-fw-4-sr.bin` (`Rev 7.3.5.0.98`) as the single-role
firmware and lower `wl12xx`'s SR floor to **7.3.5.0**:
`WL128X_MAJOR_SR_VER 5`, `WL128X_MINOR_SR_VER 0` in `wl12xx.h`, and
`WL128X_FW_NAME_SINGLE = "ti-connectivity/wl128x-fw-4-sr.bin"` in
`wl12xx/main.c`.  Both firmware files stay installed, so returning to 5-sr is
one `#define`.

**Why.**  With `5-sr` (`Rev 7.3.10.0.142`) every scan died inside the firmware:
no scan-complete event, the driver's 30 s `WL1271_SCAN_TIMEOUT`, then an
unintended recovery, and with `fwlog=continuous` the recovery's panic-log read
proved the FW had actually crashed (reports 233/241).  Everything else had been
excluded first — the transport (report 232), the client tooling and the
regulatory database (233 §5), the per-unit NVS (233 §2), and the board itself:
stock TabletOS on this unit runs `ti0` UP/RUNNING and **associated** on vendor
firmware `Rev 7.1.4.10.77` with `IPC_EVENT_SCAN_COMPLETE` six seconds after boot
(234).  With the floor lowered, `4-sr` boots the same driver and **scans**: 17,
20 and 21 BSS on three consecutive runs, both bands, no errors — and the same
after a real region-1 flash and reboot.  So the newest wl128x service pack is
broken for scanning on this chip, and the newest build below the break is the
right one here.

**Constraint.**  The override says "this board runs 7.3.5", not "any firmware is
fine": older service packs are still rejected, and the comment in `wl12xx.h`
records why.  The cost is an older service pack (fewer fixes than 5-sr); if
coexistence or BLE work later needs 5-sr, the panic is the thing to fix — reports
233/241 are the reproduction, and the 5-sr file is still on the image.  This
changes the firmware name, so the shipped rootfs carries **both** files and the
module is rebuilt whenever the choice changes (region-1 flash; module-only, trap
190).

**Evidence.**  Report **235**; region-1 image `f159a221…` (`rootfs-region1-
wl1283-scan.ext4`, `wl12xx.ko` md5 `2fb86c4d…`); patch **59 files / 8 713 lines**,
sha256 `2be9e99c…`; traps 233/241/243.

---

## 70. Ship the CCMP crypto modules and the per-unit NVS; the country is configuration (session 52)

**Decision.**  The region-1 rootfs carries **`ccm.ko` and `ctr.ko`**, and `rcS`
loads them (`ccm ctr`) **before** the wireless stack.  The shipped
`wl128x-nvs.bin` is the **per-unit** calibration
(`local/work/wl128x-nvs-perunit.bin`).  The regulatory country is **not**
baked in: bring-up documentation requires `iw reg set <CC>` before associating
on a 5 GHz AP the world domain does not permit.

**Why.**  The modules are the actual association blocker: mac80211 allocates a
`ccm(aes)` AEAD for every CCMP key in `ieee80211_key_alloc()`, so without
`ccm` the PTK install returns `-ENOENT` and wpa_supplicant reports
`WRONG_KEY` (traps 244).  `mac80211.ko` has no link dependency on them, so
`depmod` cannot supply them — they must be shipped and loaded.  The NVS is the
radio's own calibration (468-byte NVRAM record, first 468 bytes of the generic
file) and is simply the correct baseline.  The country is deployment data:
hard-coding Argentina would be wrong for any other unit, and the world domain's
`PASSIVE-SCAN` on 5735–5835 MHz is a legal constraint, not a bug (trap 245).

**Constraint.**  `ccm`/`ctr` are module-only, so adding them keeps the
region-0 CRC and needs a region-1 flash (trap 190).  Older service packs are
still rejected by the lowered SR floor; 4-sr remains the shipped firmware
(§69).  BusyBox has no `udhcpc` default script, so the lease must be applied by
hand (`ip addr add` / `ip route add`) — recorded rather than fixed.

**Evidence.**  Report **236** §1–§5; the instrumented `-ENOENT`
(`PBNL new_key enter` / `PBKEY-ENTER … cipher=0xfac04` / `err=-2`) and the same
handshake succeeding with the modules loaded; `wpa_state=COMPLETED`,
`PTK=CCMP GTK=CCMP`, DHCP lease 192.168.0.212, gateway and 1.1.1.1 reachable.

---

## 71. The gadget's DMA needs 4-byte-aligned buffers; do not widen Wi-Fi to 40 MHz (session 52)

**Decision.**  Keep the two gadget-path changes that make MUSB's HSDMA
actually engage: `musb->g.quirk_avoids_skb_reserve = 1` in
`musb_gadget_probe()` (so u_ether leaves RX buffers at `NET_SKB_PAD`), and a
realign copy for misaligned TX frames in `gether_start_xmit()`.  Keep
`wl12xx_ht_cap` at **HT20** (`GRN_FLD | SGI_20 | RX_STBC`, `rx_highest = 72`).

**Why.**  The gadget ran at 3.3 MB/s because `dma_channel_program()` refuses any
buffer that is not 4-byte aligned on RTL >= 1.80 (ours reads `0x0800`) and
silently falls back to PIO; both u_ether paths hand it 2-mod-4 addresses
(trap 246).  With the fix the DMA IRQ scales with the transfer and throughput
goes **RX 3.3 → 6.3 MB/s, TX 3.3 → 4.1 MB/s**.  The 40 MHz experiment is the
opposite: the AP offers it and the firmware associates, but the rate collapses
to MCS1/MCS0 and RX falls to 622 KB/s (trap 247), so the driver's HT20
advertisement is correct rather than an omission to "fix".

**Constraint.**  The realign is one ~1500-byte copy per misaligned frame — a
deliberate cost, only on the frames that would otherwise be PIO.  The
`quirk_avoids_skb_reserve` flag affects every gadget net function, which is the
intent.  This is a workaround for u_ether's alignment, not a musb fix: a future
u_ether that aligns its own buffers would make the copy dead code.  RNDIS'
one-frame-per-transfer structure is now the USB limit; CDC-NCM is the next
candidate and was **not** tested.

**Evidence.**  Report **236** §6–§8; the interrupt counters before/after
(`dma` IRQ 6 → scaling), the one-shot `PBDMA ep3-tx refused: addr 0x81907016`
probe, the measured rates, and the proven revert of the 40 MHz change
(`wl12xx.ko` md5 `2fb86c4d…`, identical to the baseline).

---

## 72. The BT transport is UART2 with its CTS/RTS pads muxed, H4 in userspace, and mgmt to power it (session 52)

**Decision.**  The WL1283's BT core is driven over **UART2** (`/dev/ttyS1`) with
the **full pad set** in `uart2_pins` — CTS (`0x118 = 0x0118`) and RTS
(`0x11A = 0x0000`) as well as RX/TX.  `BT_EN` (gpio 55) is pulsed low → 50 ms →
high before use.  Attach the **H4** line discipline from userspace (the two
ioctls `hciattach` uses; `pbhci --attach`), and power/configure the controller
over the **mgmt** channel, not `HCIDEVUP`.

**Why.**  The pad pair is what made the core look dead for three sessions: with
`0x4A100118` left in safe mode the chip never turns its transmitter around, and
the moment the reference's idle value (`0x00000118`) is written it answers
`HCI_Reset` — no other change.  Mainline 7.3.3 has no `btwilink`/`ti-st`, so the
transport is H4 plus userspace; `HCIDEVUP` is `ENOSYS` on this kernel, so power
comes from mgmt (which is also what BlueZ uses).

**Constraint.**  This is the *transport*, not yet a working BT stack: `hci0` is
created and the kernel exchanges commands with the chip (`0x201c` answers with a
short Command Complete, which is benign), but the controller stays down until
mgmt power works, and the service pack is not loaded.  `BT_EN` is held low by
the reference while the WLAN runs (report 216) — check whether that is also
required here before making the two cores run together.  The firmware question
is open: the reference's `WL1283.bts` is the chip's own service pack (315 HCI
commands), while the handoff's earlier preference for linux-firmware's
`TIInit_7.2.31.bts` is unverified.

**Evidence.**  Report **237**; the pad readback (`0x011F011F` → `0x00000118`
→ `04 0e 04 01 03 0c 00`), the boot-time pad value after the DTS fix,
`/sys/class/bluetooth/hci0`, and the `Opcode 0x201c` exchange.  Trap 248.

---

## 73. Load the BT service pack before attaching H4; the kernel's controller is the thing to fix (session 53)

**Decision.**  The WL1283's BT core is brought up by replaying the reference's
**`local/work/1917/base/lib/firmware/bluetooth/WL1283.bts`** over H4 **before**
attaching the line discipline, and the remaining work is treated as a
**mainline `hci_uart` problem**, not a chip problem.  `LE` is out of scope for
now: the controller refuses it and the reference stack never used it.

**Why.**  Three measurements, in report 238:

1. **The core works.**  Over a plain H4 tty it answers `HCI_Reset`, reports
   `hci ver 6` / `lmp ver 6` / `mfr 0x002b` (TI, Bluetooth 4.0) and **runs a full
   BR/EDR inquiry that finds a peer** (`f0:a3:b2:bb:d1:00`, class `0x011c00`),
   reproducibly.  Nothing about BR/EDR needs the reference any more.
2. **The pack is what lets the kernel register.**  `WL1283.bts` replays 315/315
   and moves the LMP subversion `0x2b0f` → `0x2b33` (the value its own header
   declares).  It also fixes the **length** of the `LE_Read_Supported_States`
   (`0x201c`) reply, from 11 to 12 bytes, which is what stops `hci_cc_func()`
   rejecting it.  Measured with a negative control on the identical attach:
   without the pack `MGMT_OP_READ_INDEX_LIST` = **0 controllers**, with it =
   **1**.  So the previous plan ("power it over mgmt") was unreachable, and the
   pack is not optional.
3. **What is left is a stray byte, and its origin is the open question.**  After
   the last init reply completes, a single `0x30` arrives ~200 ms later and the
   kernel's H4 receiver rejects it as not-an-H4-type (`-EILSEQ`, logged as
   `Frame reassembly failed (-84)`), which leaves the controller unopenable and
   `SET_POWERED` returning `0x05` (`-ETIMEDOUT`).  It **never** appears when the
   same sequence is driven from userspace, so a host-side origin is favoured but
   not established.  Flow control was a wrong guess and is retracted:
   `hci_uart_set_flow_control()` is called only by the vendor protocols and never
   by H4, and an A/B on a clean boot registers the controller with `CRTSCTS` on
   *and* off.

**Constraint.**  The pack is **volatile across a `BT_EN` power cycle** (it
survives `HCI_Reset`), so a raw probe must not pulse `BT_EN` after loading it.
`N_HCI` attaches to the **tty**, so killing the attaching process leaves the
discipline behind and the kernel silently eats later bytes — reset it with
`rootfs/bt/btdetach.c` before a raw probe, or a live chip looks dead.  LE is
**refused by the controller** (`0x0c` with a plausible payload,
`Write_LE_Host_Support` = `0x11`, LE feature page all zeros) — but the chip
reports **BT 4.0** and sets the LE-supported LMP bit, and the reference OS being
BR/EDR-only reflects the vendor never shipping an LE stack, **not** a hardware
limit, so "no known sequence" is not "impossible".  `l2cap`/`sco`/`rfcomm`/`hidp`
are modules and must be shipped before HID can work.

**Evidence.**  Report **238**; the inquiry run; the `READ_INDEX_LIST` 11-byte vs
13-byte replies; `MGMT_OP_READ_INFO` returning BD_ADDR `8e:e4:3c:22:61:00`;
`README.md` and the five tools in `rootfs/bt/`.  Traps 249/250.

---

## 74. The hd3 root is a Nura catacomb image; the kernel stays our chainloader (session 54)

**Decision.**  The real root on hd3 is a **Nura** (formerly postmarketOS)
**catacomb** rootfs produced by `pmbootstrap install --split` with a scaffolded
`device-blackberry-playbook` port modelled on `device-samsung-espresso7` —
**not** our `build_rootfs.py` BusyBox tree.  The kernel remains our CRC-sealed
chainloader image: the port declares `flash_method="none"` and a
`linux-blackberry-playbook` **artifact package** satisfies pmbootstrap's
mandatory `mkinitfs` step by installing `/boot/vmlinuz`, the DTB,
`/usr/share/kernel/winchester/kernel.release` and the 43 modules under
`/lib/modules/7.3.3`.  The split **boot** image (512 MiB ext2) is unused; only
the **root** image (597 MiB bare ext4) is flashed, to hd3 at loader block
`0x4905` (raw `0x49000000`).  `initramfs/init.c`'s `ROOTFS_RAW_OFF` becomes
`0x49000000`; the initramfs mounts the root read-write and execs `/sbin/init`
(BusyBox init → OpenRC → `tinydm` → `catacomb`).

**Why.**  This is the operator's item 7a design (session 53): hd3 holds a
**flasher-restorable** ext4 image, so a broken root is recoverable from the
bootrom; region 1 and the sealed IFS remain the fallback.  The host-side run
(report 240) settled the two open questions: pmbootstrap builds the rootfs for
a device that owns no kernel, and a `linux-*` package can wrap our 7.3.3 tree.
The only structural difference from the espresso reference — its
`heimdall-bootimg` flash method — is expressed by `flash_method="none"` plus the
external chainloader.

**Constraint.**  The `linux-blackberry-playbook` package is a **prebuilt
artifact wrapper**, not a source rebuild inside pmbootstrap; a production port
should use the pristine 7.3.3 tarball + `kernel/patches/` and
`pmbootstrap build --envkernel` (`helpers/envkernel.sh`), with the same
packaging layout.  Two host-side image fixes are required and must be part of
the artefact: remove the `/etc/fstab` `/boot` UUID line (`tinydm` needs
`localmount`, and there is no boot partition), and add
`ttyGS0::respawn:/bin/sh -l` for the ACM console.  The DE will run on software
rendering until SGX540 is up (item 7a step 5).  No NVRAM/MCT/RPMB write; the
hd3 write is the operator's call.

**Evidence.**  Report **240**; the pmbootstrap 3.12.1 run and its log; the
image inspection (`debugfs`/`e2fsck`) showing `/sbin/init` → BusyBox init,
`catacomb.desktop` as the tinydm session, `kernel.release` = `7.3.3`, 43
modules, and 464 packages; the hd3 dry-run (`0x4905..0x6E54`, inside MCT
`0x1C`).  The region-0 image is `0x939D5C` B, CRC `0x8B709950`.

---

## 75. The `PB*` bring-up instrumentation is `pr_debug` (dyndbg), not unconditional `pr_info`

**Decision (operator, session 54):** the general bring-up traces must not print
on every operation in production boots.  They stay compiled in but gated by
dynamic debug; the two per-request traces stay behind the `pb_trace` module
parameter.

**Evidence.**  The first Nura boot `dmesg`
(`docs/captures/playbook-live-2026-11-15-hd3-nura-boot.txt`, 1 746 lines) is
dominated by `PBC`/`PBSIO`/`PBINI`/`PBX`/`PBM`/`PBG`/`PBS`/`PB:` lines on every
MMC/probe operation; per-I/O `pr_info` to the console was itself the old
17–32 KB/s write-path bottleneck (trap 52, report 136), and the operator asked
to remove or gate the spam.  The eMMC stall is **not** caused by the prints — it
precedes the `mmc1` rescan — so this is a log/perf fix, not the stall's fix.

**Consequences.**  `PBSIO`/`PBINI`/`PBX`/`PBM` (`omap_hsmmc.c`), `PBC`
(`mmc/core/{core,host,mmc_ops}.c`), `PBR` (`drivers/base/dd.c`), `PBG`
(`gpio-omap.c`), `PBS` (`ti-sysc.c`), `PB:` (`arch/arm/mm/mmu.c`) are
`pr_debug`; `CONFIG_DYNAMIC_DEBUG=y` is enabled so they can be turned on at
runtime; `PBREQ`/`PBIRQ` remain behind `pb_trace`.  The patch is re-exported
(63 files / 8 998 lines, sha256 `48c14a41…`) and the image is `0xE84693A1`
(built, not flashed).  Do not re-add per-I/O `pr_info` (trap 264).

## 76. The hd3 root is read-only, with a tmpfs overlay for writes (session 54)

**Decision (operator, session 54):** the hd3 Nura root is mounted read-only and
all writes go to a tmpfs overlay; the eMMC is not written on boot.

**Evidence.**  The first ext4 journal/udev write after the 597 MiB bootrom image
stalls the eMMC (`mmc1: Card stuck being busy!`, report 241 §3); a later 4 KiB
write returns `I/O error`; the region-1 no-journal root is stable.  The operator
approved flashing the overlay image (the read-only design) at the session's end.

**Consequences.**  `initramfs/init.c` mounts the loop `LO_FLAGS_READ_ONLY` and
the ext4 `MS_RDONLY`+`noload`, with a 256 MiB tmpfs upper/work on `/overlay`
and overlayfs at `/newroot`; the hd3 image has the root fstab line and the tty1
getty removed and the WLAN firmware; the region-0 image is `0xE85217E5`.  A
writable eMMC root (busy timeout/cache/no-journal) remains a separate
experiment.  [report 242]

**Executed (session 55, report 243).**  The packed container
(`both-0xE85217E5-overlay.signed`) was flashed in one bootrom session from the
booted Nura root (`--from-bootrom --password 0000 --apply`; `COMPLETE 0x40C0 ->
cmd 0x4006`, `done`).  The unit booted `7.3.3 #67` on the overlay
(`overlay / … lowerdir=/rootfs,upperdir=/overlay/upper,workdir=/overlay/work`)
with the lower `ro without journal`, **no** `Card stuck`/`Aborting`, and the
image's own top-up moved `BOOTCTR_FCTRY` `0x1d -> 0x32` (`PASS`).  `elogind`
and `tinydm` started, `/run/user/10000` and the catacomb Wayland socket exist,
and `catacomb` runs; the screen is black because its GL renderer fails
(`ZINK: failed to load libvulkan.so.1`), i.e. the next blocker is SGX540, not
the root or the seat.

## 77. SGX540: the openpvrsgx-devgroup 7.3 driver in-tree, DDK 1.17.4948957 (session 55)

**Decision.**  Bring up SGX540 with the **`openpvrsgx-devgroup/linux_openpvrsgx`
branch `pvrsrvkm-7.3`** (HEAD `101c687a…`), not the `tmlind` 6.1 fork the
pvrports `linux-openpvrsgx` APKBUILD pins, and package only the
`pvrsrvkm_omap4_sgx540_120.ko` variant.  The driver goes in-tree at
`drivers/gpu/drm/pvrsgx/` with its Kconfig sourced from `drivers/gpu/drm/Kconfig`
and `obj-$(CONFIG_SGX) += pvrsgx/`; the config is `CONFIG_SGX=y`,
`CONFIG_PVRSGX_1_17_4948957=y` (+ABI), `CONFIG_SGX_DRM=y`, `CONFIG_SGX_OMAP=m`;
`&sgx_module` is enabled in the board DTS.  Userspace is the TI DDK
**1.17.4948957** (`sgx-ddk-um`, `MightyM17/sgx-ddk-um` `c7dbb0a0…`, `ti443x`)
with `mesa-pvr-dri-classic` 21.3.9 and `libglvnd`, `MESA_LOADER_DRIVER_OVERRIDE=pvr`.

**Why.**  Mainline 7.3.3 binds nothing to `ti,omap4430-gpu`; the devgroup's 7.3
branch is the current port of the DDK to our kernel line, so no rebase is
needed, and it already selects `SOC=omap4 SGX=sgx540 SGX_REV=120` (the board's
`ti,omap4430-gpu` compatible).  The pvrports reference device (Samsung espresso,
OMAP4430 + TWL6030) supplies the same DDK and the userspace recipe.

**One kernel change the driver requires:** `EXPORT_SYMBOL(__vmalloc_node_range_noprof);`
in `mm/vmalloc.c` (the devgroup branch has the same line; without it modpost
fails for every variant).  It is a GPL export of an existing symbol, not a
behaviour change.

**Evidence.**  Report 244: the build (zImage `6 880 640` B, DTB `96 461` B,
image CRC `0xA8F0F30C`), the probe (`pvrsrvkm 56000000.gpu: Enabling quirks
00000001`, `[drm] Initialized pvr 1.17.4948957 for 56000000.gpu on minor 1`),
`/dev/dri/card1`/`renderD129`, `uevent DRIVER=pvrsrvkm`, and the module
vermagic `7.3.3 mod_unload modversions ARMv6 p2v8`.  The DDK blobs are
glibc/armhf (`NEEDED libc.so.6`, `/lib/ld-linux-armhf.so.3`) and the root is
musl 1.2.6, hence `gcompat` + the patched Mesa.

**Constraint.**  The blobs stay gitignored in `local/`.  The kernel patch
re-export (358 driver files) is pending: either the main patch grows by the
driver or the driver is vendored under `kernel/` with a documented copy step.
One variable per boot: the kernel driver was validated on its own before the
userspace.

## 78. SGX540 userspace: the pvrports stack (libglvnd + mesa-pvr + sgx-ddk-um) with gcompat (session 55)

**Decision.**  Run the SGX540 userspace as the pvrports stack — `libglvnd`
1.6.0, `mesa-pvr-dri-classic` 21.3.9 (the `amber-pvr` Mesa, `pvr` DRI), and the
TI DDK `sgx-ddk-um` 1.17.4948957 (`ti443x`) — with **`gcompat`** for the glibc
blobs on this musl root and **`wayland-libs-server`** (mesa-pvr's EGL needs it).
Select the driver with `MESA_LOADER_DRIVER_OVERRIDE=pvr`; libglvnd reaches the
vendor EGL through `/usr/share/glvnd/egl_vendor.d/50_amber.json`.  The packages
are available prebuilt (pvrports `v23.12/armv7`) and also build from source in
the edge chroot (`pmbootstrap build --arch armv7 mesa-pvr-dri-classic`).

**Why.**  The DDK blobs are glibc/armhf and the root is musl 1.2.6; the
pvrports Mesa is the only Mesa that carries the classic `pvr` DRI (mainline
Mesa dropped classic drivers; the pvrports README uses the amber branch for
this reason).  Hand-staging the vendor `pvrsrvctl` under a bare `gcompat` was
tried and fails (`--help` segfaults, trap 279), so the packages are the route.

**Evidence.**  Report 245: `pvrsrvinit` → `PVR_K: UM DDK-(4948957) and KM
DDK-(4948957) match. [ OK ]`; the headless EGL/GLES2 probe reports
`GL_VENDOR = Imagination Technologies`, `GL_RENDERER = PowerVR SGX 540`,
`GL_VERSION = OpenGL ES 2.0 build 1.17@4948957`.  This closes ROADMAP 7a's
"a trivial EGL/GLES 2.0 program runs on SGX540".

**Constraint / open.**  catacomb (smithay) requires
`GL_EXT_unpack_subimage`, which the SGX540 GLES2 driver does not expose, and
panics at renderer creation; pvrports supports Phosh (patched phoc) and Plasma,
not catacomb.  The DE choice (a wlroots compositor, or extending catacomb) is
open.  **Executed (session 55):** the stack is **baked into hd3** (image
`85b44deb…`) by an offline `apk --root` install into the loop-mounted image,
with the module added to `/etc/modules`/`modules.dep`, the `sgx-ddk-um` service
in the default runlevel and the `pvr` override in a tinydm env file; a fresh
boot autoloads the module, starts the service, logs the DDK match and runs the
EGL probe.  Blobs stay gitignored in `local/`.

---

The repository licence and visibility are decided below; the remaining
policy questions (publication of the proprietary corpus) stay open and are
recorded here so nobody assumes a policy exists.

## 79. Catacomb on the SGX540: a smithay GLES2 fallback (session 56)

**Decision.**  Keep catacomb as the Nura compositor and patch **smithay 0.7.0**
(the pinned rev) to treat `GL_EXT_unpack_subimage` as optional.  The renderer
creation check becomes a warning, and the upload paths fall back to per-row /
whole-damaged-row `TexSubImage2D` (and a NULL-alloc + per-row full upload for a
padded stride).  Build catacomb from a local pmaports package
(`local/work/nura/pmaports/main/catacomb/`, `pkgrel=10000`, `!check`) with the
patch applied to the fetched cargo checkout in `prepare()`.

**Why.**  The SGX540 is a GLES 2.0 part with neither the extension nor GLES 3.0;
smithay's guard excluded it.  The Khronos spec explicitly allows the per-line
fallback; the GPU, EGL/GLES 2.0 and the pvr stack were already working.  The
alternative (Phosh/phoc) is a version mismatch (pvrports phoc 0.52 vs edge
0.58/greetd/wlroots 0.20).  Catacomb is the Nura default and the lightest.

**Constraint.**  The patch is against the pinned smithay rev; a smithay bump
needs a re-port.  Building needs `--no-cross --no-ccache` (native rust 1.100.0
vs armv7 1.99.1; no sccache) and LTO under QEMU (~18–20 min).  The OSK
key-press path still janks; the fallback is correct but not a performance fix.

**Evidence.**  `GL_EXT_unpack_subimage not supported, using per-row uploads`
in the tinydm log; catacomb maps `libGLESv2_PVR_MESA`/`libsrv_um`/`libusc`/
`pvr_dri.so`; `squeekboard` composites; the touch cursor tracks.  Report 246.

## 80. The SGX driver is vendored; the board patch stays reviewable (session 56)

**Decision.**  Ship the 362-file / 6.5 MB `openpvrsgx-devgroup` driver as
`kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz` (source URL, branch,
commit, licence and sha256 in `kernel/vendor/README.md`) with a documented copy
step, and keep `0001-playbook-winchester-7.3.3.patch` to the integration
(`drivers/gpu/drm/{Kconfig,Makefile}`, `mm/vmalloc.c`, the DTS, the config) and
the board fixes.  The patch is 64 files / 8 800 lines (sha256 `014eb8a8…`).

**Why.**  Three options were considered: fold the driver into one patch (~429
files, ~150k lines), a second driver patch (~6.5 MB series), or vendor it.  The
operator chose the vendor archive: the main patch stays reviewable, and the
third-party code is a pinned dependency with explicit provenance.

**Constraint.**  A build from a clean checkout must apply the patch, then
extract the archive into `drivers/gpu/drm/`, then build.  The export check is
apply-and-compare (0 rejects; 64/64 files and 362/362 driver files identical)
plus the tree walk after `make clean` (traps 161/211).  The touch Y fix is in
the main patch (kernel `#69`); the two generated `scripts/mod/*.h` that the old
63-file export carried were removed.

**Evidence.**  Report 246 §6; `kernel/vendor/README.md`.

## 81. Suspend is disabled on the Nura root (session 57)

**Decision.**  The Catacomb initrc keeps DPMS (`swayidle timeout 180 "catacomb
msg dpms off"` + `resume "catacomb msg dpms on"`) and has **no suspend
action**.  `loginctl suspend` is removed from
`local/work/nura/pmaports/main/postmarketos-ui-catacomb/initrc` (`pkgrel=1`)
and from `/etc/catacomb/initrc` in the hd3 image.

**Why.**  `/sys/power/state` advertises `freeze mem`, so elogind tries
suspend-to-RAM.  On this platform the panel blanks, USB disappears and WDT2
resets the unit about a minute later, spending a factory boot.  Measured twice
in session 57; `BOOTCTR_FCTRY` went `0x2b → 0x2a` across one of them.  DPMS off
is safe and any touch restores the panel.

**Constraint.**  Suspend/resume is not implemented, not "impossible": a future
experiment could try `freeze` alone or a driver-level suspend.  Until then, an
idle root must not invoke the suspend action, and a pre-session-57 root must
have `swayidle` killed by hand before a long idle.

**Evidence.**  Report 247 §5; trap 295; the running root's
`/sys/power/state = "freeze mem"`; the `BOOTCTR_FCTRY` readings above.

## 82. The Munin input model: falling edge, parity re-read, poll-on-touch (session 57)

**Decision.**  Request the touch IRQ **falling-edge only**; when a report read
fails the counter-parity consistency check, re-read up to 4 times with
`usleep_range(200,400)` instead of dropping the sample; and while any contact is
down, re-arm the driver's poll work with a 10 ms delay so the lift is read.  A
both-edge IRQ must not be requested on this line.

**Why.**  The controller asserts its line for the whole contact and releases it
on the lift, which is a rising edge.  With a falling-edge-only IRQ the driver
read the touchdown and then **nothing** for the rest of the contact (measured:
2 reads across a 480 ms contact while the report counter advanced 40 samples),
so the release was only seen at the next falling edge — fast taps merged into
one contact and the OSK autorepeated a held key.  A both-edge request is the
obvious alternative but the OMAP GPIO irqchip delivered neither edge: the
`1-0065` counter stayed at **0** and touch died.  The parity re-read is
independent: the report register updates asynchronously and 6.3 % of polled
reads are torn.

**Constraint.**  The poll runs at 10 ms only while a contact is down; idle
behaviour is unchanged (~174 IRQ/s from the controller, no input events).  The
driver serialises the IRQ thread and the poll work with a mutex.  The `trace`
module parameter is off by default.

**Evidence.**  Report 247 §1; capture `touch-munin-2026-11-16.txt` §2/§3;
traps 296/297; kernels `#70`/`#73` (region 0 `0xB9DD91E3`).

## 83. The Munin sampling policy: poll while the line is asserted, confirm a new down (session 58)

**Decision.**  (a) Keep the 10 ms poll armed while any contact is down, while a
down is pending confirmation, while the controller's **IRQ line reads asserted**
(the optional `irq-gpios`), and for a 200 ms grace period after the last
contact.  (b) When a slot goes up→down and its coordinates equal that slot's
previous contact exactly, and that contact lifted within 300 ms, hold the down
back one sample and report it with the next sample's position.  (c) Keep the
falling-edge IRQ and the parity re-read (decision §82); do not request both
edges.

**Why.**  Two measured failures, one report register:

* The line is asserted for a whole gesture and the chip reuses contact slots
  across a burst.  The old poll stopped at the first all-up sample, so an
  all-up sample *between* two contacts of a fast burst ended the gesture: a fast
  `hello` arrived as `h,e,o` because the two `l` taps were never read.
* The first sample of a new contact can still carry the slot's **previous**
  coordinates, because the chip updates the report register *after* the IRQ.
  Reporting it repeats the previous key — the position ghost, `h,e,h,h,e`
  instead of `h,e,l,l,o`, and an in-contact move from the old position to the
  new one.  The vendor's QNX driver has no contact-id filter to copy:
  `is_contact_down` treats `b3` only as a down flag, and `get_contact_id`
  returns the digit index.

**Constraint.**  A genuine double tap on the same key is confirmed by the next
sample, so the confirm costs at most one sample (~10–20 ms) and never drops the
tap.  The `irq-gpios` descriptor is optional; without it the 200 ms grace window
still covers a burst.  `line=` and `down=<mask>` were added to the `trace`
output.

**Evidence.**  Report 248; capture
`touch-munin-2026-11-16-session58.txt` §2–§3; kernel `#74` (region 0
`0xED58EF36`).  The remaining backspace/enter repeat is squeekboard's
action-key repeat (one contact → three `0x7f`; a letter never repeats), not this
driver — trap 299.

## 84. The hd3 root is mounted read-write and grown once (session 58)

**Decision.**  Mount hd3 (the Nura root) **read-write** and use it directly —
no read-only lower, no tmpfs overlay.  The initramfs opens `/dev/mmcblk1`
O_RDWR, creates the loop without `LO_FLAGS_READ_ONLY`, and mounts ext4 with
`barrier=0`; before the mount it writes `write through` to
`/sys/block/{mmcblk1,loopN}/queue/write_cache`.  A one-shot
`/etc/local.d/pb-grow.start` runs `resize2fs` on the mounted root and leaves
`/etc/pb-grown`, growing the 626 MB image to the whole region (56.5 G).  The
same initramfs installs the bench SSH kit (static dropbear, host keys,
authorized key, the two `local.d` scripts).

**Why.**  The overlay's tmpfs upper discarded every write on reboot, and the
operator wants a persistent root with room.  The earlier read-write attempt
(session 54, report 241) failed because the first journalled write hit the
eMMC's `FLUSH_CACHE` and aborted the journal; barriers off plus write-through
avoid the journal flush, and the emmc accepted the data writes (a 16 KiB
O_DIRECT probe and a 15-million-block resize both succeeded).  The ttyGS0
getty remains as the recovery console.

**Constraint.**  An **explicit** flush (`sync`) was seen to stall in session
58, but session 59 measured the card has **no cache** (`CACHE_SIZE = 0`,
`CACHE_CTRL = 0`), so it is not a `FLUSH_CACHE`; the "clear the cache" fix is
moot (report 250 §1, §85).  The stall is an intermittent busy-after-WRITE;
`barrier=0` + write-through keep the FS usable.  The way back is reflashing the
`f7858110…` hd3 image at `0x4915`; the media FS is no longer that image.

**Evidence.**  Report 249 §2–§3; trap 300; kernel `#77`, region 0
`0x294F8E36`; `/dev/loop0 56.5G, 53.9G free`, `PERSIST_1820` survives a reboot.

## 85. Fix the OSK repeat by installing wvkbd on catacomb 1.5.0, not by moving to 1.7.x (session 59)

**Decision.**  Replace squeekboard with **wvkbd** on the existing catacomb
1.5.0 image: install `wvkbd-mobintl` 0.21, add DejaVu Sans and start wvkbd with
`--fn "DejaVu Sans 16"`, edit the UI initrc (`wvkbd-mobintl -L 260 …` instead
of `squeekboard &`, OSK keys rebound to `pkill -USR2/-USR1 -x wvkbd-mobintl`),
and add `tools/bench/pb-touchwake.py` (at `/usr/bin/pb-touchwake`) so touch
wakes a DPMS-blanked panel.  The pmaport APKBUILD depends on `wvkbd-mobintl` +
`font-dejavu` (`pkgrel=3`).  **No catacomb 1.7.x move, no GLES2-shim rebase, no
Rust build, no kernel rebuild and no region-0 flash.**  Also: the session-58
"clear the eMMC cache" item is closed by measurement — the card has no cache
(`CACHE_SIZE = 0`, `CACHE_CTRL = 0`), so no `FLUSH_CACHE` is issued; the stall
is a plain WRITE (report 250 §1).

**Why.**  The operator observed that catacomb 1.5.0 and 1.7.0 differ little in
their changelogs and asked whether wvkbd could simply be installed.  Primary
sources confirmed it: catacomb 1.5.0 already initialises
`VirtualKeyboardManagerState` (`zwp_virtual_keyboard_v1`, `src/catacomb.rs:303`),
the protocol wvkbd speaks, and its OSK state control (`VkActions`) only executes
a program, so the initrc's `sm.puri.OSK0` D-Bus calls were squeekboard-specific,
not a catacomb requirement.  wvkbd has no squeekboard action-key repeat.  A
one-tap BackSpace test delivered one `0x7f` (was three), the operator confirmed
the keyboard renders and types well, and forced DPMS-off + one tap restored the
panel.  All persisted across two reboots.  The cache premise was wrong: the
"249"/"33" were EXT_CSD byte indices, not values.

**Constraint.**  A flasher-restorable hd3 image with all the OSK/icon/daemon
fixes and the swayidle-free initrc was baked as
`blackberry-playbook-root-osk-wvkbd.img` (`07555bde…`, e2fsck clean) — not
flashed; reflashing the old `f7858110…` would lose them.  One combining-mark
OSK label (`⌨͔`/`⌨͕`) still renders oddly — cosmetic.  `pb-touchwake.py` wakes a
*manual* DPMS-off, but repeated DPMS resume wedges the DSI link (black panel,
only a reboot clears it); with swayidle's `resume` removed, two cycles were
clean but the third wedged.  **So swayidle is removed — the panel stays lit**
(traps 289/298/301); the reference OS's robust DSI resume is unported.
`epitaph` (the panel) still segfaults in EGL setup on the PVR GLES2 driver —
the remaining reason the boot UI is bare (a patched Rust rebuild is open).

**Evidence.**  Report 250 §1–§2a; session-59 note; cached
`catacomb-v1.5.0.tar.gz` (`src/catacomb.rs:303`, `input.rs:33`); Alpine
edge/community armv7 `wvkbd-0.21-r0` (sha256 `7a9be1a3…`); `keylog.py` capture
(one `0x7f`); the pmaport `postmarketos-ui-catacomb` APKBUILD/initrc.

## 86. Fix `epitaph` in its own package; do not change catacomb or Mesa (session 60)

**Decision.**  Keep catacomb 1.5.0 and Amber Mesa 21.3.9 unchanged and patch
`epitaph` 1.4.0 in a local pmaport (`main/epitaph`, `pkgrel=10005`): create the
GL rasterizer **after** the EGL context is current, cap the glyph atlas at
`GL_MAX_TEXTURE_SIZE`, and replace the dual-source text shader with an
equivalent single-output premultiplied shader (`ONE`/`ONE_MINUS_SRC_ALPHA`).
Install the panel's own udev/polkit rules (`rules/`) and put the session user
in group `catacomb`.  No kernel, DTB, initramfs or compositor change.

**Why.**  The panel crash had two measured causes in the client, not the
system: the lazy renderer builds the atlas texture before any context exists
(GL calls are silent no-ops, so the texture is undefined), and softpipe
advertises `GL_EXT_blend_func_extended` but segfaults when the text shader
draws with it.  Both are fixed by the smallest change inside `epitaph`; the
driver advertises the extension honestly enough that disabling it at runtime
is only a diagnostic (`MESA_EXTENSION_OVERRIDE`).  The compositor's PVR path is
unaffected — a Wayland window client gets softpipe regardless of
`MESA_LOADER_DRIVER_OVERRIDE=pvr`, so waiting for PVR was never the fix.

**Constraint.**  The binary is a rebuild, so it lives in the gitignored
`local/work/nura/pmaports/main/epitaph/` with the patch
(`fix-renderer-init.patch`, sha512 `f035f4c5…`); the restorable hd3 image still
carries the old binary unless it is rebaked.  The APKBUILD sets
`CARGO_TARGET_DIR` outside `$srcdir` to keep dependency builds across rebuilds.
The panel is a `Layer::Bottom` surface, so a fullscreen toplevel covers it.
The ~2 s slider/button latency is still open (the upload-path item), and volume
is not in the 1.4.0 drawer.

**Evidence.**  Report 251; session-60 note; the pre-context/no-op and
`GL_MAX_TEXTURE_SIZE` probes (`local/work/src/glprobe*.py`,
`glshader2.py`); `RC=143` on a 6 s run; the `grim` screenshot with
`Thu. 1`/`03:20`/signal/Wi-Fi/battery; `BACKLIGHT_WRITE_OK` as `playbook`;
traps 303–305.

## 87. Software clients use llvmpipe, not softpipe; the compositor keeps PVR (session 60)

**Decision.**  Replace `/usr/lib/xorg/modules/dri/swrast_dri.so` with Alpine
3.16's Mesa 21.3.9 `mesa-dri-gallium` build (llvmpipe), and install
`libLLVM-13.so` plus the `libdrm_amdgpu`/`libdrm_nouveau` sub-libraries from
the matching libdrm.  Keep the original as `swrast_dri.so.amber`.  The
compositor is untouched: it continues to use `pvr_dri` through GBM/DRM.

**Why.**  The ~2 s UI latency measured as the client, not the compositor:
during a 2 s slider drag `epitaph` used 3.16 s CPU vs catacomb's 0.16 s, and
the 1024×585 drawer draw took 1.6–2.3 s in the client.  The amber Mesa's
Wayland platform gives clients softpipe, Mesa's reference rasterizer; a
Wayland client cannot select `pvr_dri`, and the DDK has no EGL.  Alpine 3.16
ships the same Mesa 21.3.9 with llvmpipe in `swrast_dri.so`; the DRI interface
matches and it loads (`GL renderer "llvmpipe (LLVM 13.0.1, 128 bits)"`).
Measured result: the drawer `render` drops to 2.7–6 ms and the drag CPU to
1.65 s (~4×); the remaining 420–550 ms is llvmpipe's deferred `swap`.

**Constraint.**  The replacement changes every software EGL client (intended);
keep the `.amber` backup and re-copy it to roll back.  The files live on the
live root only; the flasher-restorable hd3 image does not have them.  The
first draw after startup pays the LLVM JIT (1.75 s panel / 4.15 s drawer).
`maxcpus=1` means llvmpipe runs one thread, and the MPU is at 400 MHz — the
next levers (traps 312/313).  GL clients remain software (trap 314).

**Evidence.**  Report 253; session-60 note; the `epitaph: draw …` lines for
softpipe (`/tmp/epi6.log`) and llvmpipe (`/tmp/epi7.log`); `/proc/<pid>/stat`
CPU sums; the `PBGL` lines; `/proc/<catacomb>/maps` (`pvr_dri`) vs
`/proc/<epitaph>/maps` (`swrast_dri`, `libLLVM-13`).

## 88. The kernel bench is the region-1 root; the CPU work is instrumented, not guessed (session 61)

**Decision.**  For kernel experiments the unit boots
`local/work/kernel-region1.img` (CRC `0x433232F1`): the **non-SMP** kernel with
`ROOTFS_RAW_OFF = 0x29000000`, i.e. the busybox root **on region 1**, so a failed
kernel still leaves a shell (`pb> ` on the ACM, dropbear on `169.254.0.1:22`).
hd3 stays the **1917 vendor UFS** (flashed to obtain a live QNX oracle); the Nura
root is not restored at wrap-up.  Post-mortem evidence for a hanging kernel comes
from the DEBUG_LL ring through the **zero + silent-read-back** procedure and
`tools/bench/{memzero,ringdump}.c` — not from booting the reference OS.

**Why.**  A kernel that hangs at `~0.000 s` (the SMP build does) never creates the
USB gadget, so the only console is the ring; and a region-1 root gives that ring
back without depending on hd3 or on the Nura services.  The oracle route was tried
first because that is how earlier sessions read the ring, but on this image a QNX
boot leaves `0xAA` fill in the ring pages (contradiction file
`docs/contradictions/ring-survives-a-qnx-boot.md`), and hd3 had to be given up to
get the oracle at all.  The read-back kernel must be silent: `earlyprintk`
removed (`/init`'s `rlog` is a second writer) and `CONFIG_DEBUG_LL=n` if the
decompressor's line matters.

**Constraint.**  The ring's `+0x1000` printk window has an **unidentified
writer** (trap 317a), so marker runs cannot be trusted until it is identified —
three marker builds this session were also invalid because they were made while
the tree DTS had `earlyprintk` removed; every marker/read-back image must be
checked with `grep -ac earlyprintk`.  Region 1 was mounted read-write, so its
media hash is no longer the baked `49e318bf…` (now
`a3277272…`), and its module set no longer matches the kernel config (trap 320).
hd3's Nura root is recoverable only by flashing
`local/work/nura/images/blackberry-playbook-root-apps-audio.img`
(`f7858110…`, 625 999 872 B) at `0x4915` and re-applying the session-59/60 live
fixes.

**Evidence.**  Report 254 (SMP trace, ring method, oracle measurements); traps
315–320; the verified media reads in `STATE.md` (region 0 sha256
`bbee7beb…`, trailer magic `0xD7C82D1F` + CRC `0x433232F1`; region 1 sha256
`a3277272…`; `BOOTCTR_FCTRY = 0x31`).

## 89. The chainloader hands the ring off and copies in blocks; WDT2 stays the kernel's (session 62)

**Decision.**  Three changes in `boot/chainloader/chainloader_kernel.S.in`:

1. **`clear_ring` is replaced by `ring_handoff`.**  The DEBUG_LL ring is an
   append-only character stream: a boot keeps writing where the previous one
   stopped.  The chainloader sanitises a header that cannot be live
   (`index >= 0x7F00` → `count = index = 0`, because a QNX boot leaves `0xAA`
   fill and `0xAAAAAAAA` as an index would walk `ring_put` out of the page) and
   records the last two entry headers in ring2 (`BC_PRIMARY`): `+0xb8` magic
   `RHND`, `+0xbc/+0xc0` prev count/index, `+0xc4/+0xc8` prevprev, `+0xcc/+0xd0/
   +0xd4` the previous boot's pre-jump CRR, kernel-entry CRR and entry stamp.
2. **`copy_words` copies in eight-word `LDMIA`/`STMIA` bursts** (`r4-r10` saved,
   because the caller keeps `BC_PRIMARY` in `r4` and the CRR sample in `r11`).
3. **The chainloader never writes WDT2.**  The loader's 7.8125 s arming stands and
   the kernel keeps owning the timer after its late-initcall re-program.

`tools/pb_ring.py` decodes the new contract (`--boot prev|cur|all`, plus the
timing line), and the read-back image is built with `earlyprintk` removed from
its DT `bootargs` (a `fdtput` on the carved DTB — no kernel rebuild).

**Why.**  `+0x1000` is not a printk window: it is the ring's own character array
at character #3840, the first byte past the old clear (`+0x80..+0xFFF`), and the
only writer of the page is `ring_put` (report 255 §1).  A kernel that dies early
prints ~4 KB, so it never wrote there; the read-back boot's chainloader then
erased the real log and the "window" showed an older boot's text — which is why
session 61's markers could not be trusted.  With the hand-off, the failed log
survives and `rcu_init()` turned out to complete.  The block copy is what made an
SMP boot possible at all: kernel entry was at **7.450 s of the 7.812 s window**
(copy 0.825 s + XZ decompression 6.619 s) leaving 362 ms, while the kernel needs
~0.74 s to reach its own WDT2 re-program — so the "hang" was the watchdog.

**Constraint.**  The read-back image must stay quiet (`loglevel=0`, no
`earlyprintk`): a multi-10-KB log wraps the 32 KiB ring and overwrites the
failure.  Only ring2 carries a trusted hand-off record (the mirrors'
`+0x80..+0xFF` is overwritten by `bc_mirrors` and by `/init`'s `rlog`).  A
power-off wipes the ring (DRAM), so capture before any power cycle.  Programming
WDT2 from the chainloader wedged the unit and left the timer stopped — never
again (trap 322).  The SMP kernel boots only with both the block copy and the
quiet boot; `earlyprintk`/`ignore_loglevel` can return once the kernel owns the
watchdog.  The session's tree instruments (the `PBDBG` set in
`init/main.c`, the `CRR` stamp in `head.S`) and `CONFIG_SMP=y` in
`local/kernel-tree/.config` are experiments and must be removed before a
kernel-patch re-export; the chainloader is not part of the patch.

**Evidence.**  Report 255 (identification, timing table, the SMP boot, the
*suspected* SMP-only root-mount failure — **withdrawn by report 256**); traps
312 and 315 corrected, 317a closed, 321–326 added; the recovered logs
`local/work/{rcu2-log.txt,smp-plain-log.txt,mark62-log.txt}`; the images
`kernel-readback-quiet.img` (`0x5BBCD22E`), `kernel-smp-quiet.img`
(`0xA2FA490E`), `kernel-smp-mark62.img` (`0x0A70D405`).

## 90. The SMP root-mount failure was a rootfs-offset artefact; hd3 becomes the ext4 bench root (session 63)

**Decision.**  Withdraw trap 326: there was no SMP-only ext4 mount bug.  The SMP
image (`kernel-smp-quiet.img`, `#78`) had an initramfs with
`ROOTFS_RAW_OFF = 0x49000000` (hd3), the UP read-back image (`#79`) had
`0x29000000` (region 1); hd3 at the time held the 1917 vendor UFS (QNX6), so the
SMP image's `mount -t ext4` failed correctly.  Flash the region-1 ext4
(`49e318bf…`, 64 MiB) to hd3 at loader block `0x4915` and the same SMP kernel
mounts `/dev/loop0 on / type ext4` and boots a full userland with dropbear.  No
kernel rebuild, no retry, no delay.  Keep region 1 and the sealed IFS/RCFS and
the `ufs-1917-devuser.ufs` (`482e0473…`, packed `371b09a1…`) as the way back.

**Why.**  The failing loop's capacity drop is exactly `0x49000000` bytes
(`124583936 − 122191872` sectors × 512) — the loop's backing offset, hd3 — and
`qnx6 49000000` mounted that media read-only as QNX6.  `initramfs/init.c:452`
defines `ROOTFS_RAW_OFF = 0x49000000ULL`.  The 1917 UFS is a deliberate
repurpose, recoverable from the host image (safety §4).  `nosmp` was not a
"one possible CPU" test: `nr_cpu_ids` stayed 2 (`SLUB: CPUs=2`), only online
CPUs were capped (trap 327).

**Constraint.**  dropbear blocks in `wait_for_random_bytes` on a fresh boot
(firewalled SoC RNG, trap 87): the port is open but SSH gives "Connection timed
out during banner exchange".  Seed with `/bin/pbconsole`'s `entropy <hex>`
(≥32 hex digits) — `random: crng init done` then SSH works; re-seed each boot
that serves dropbear.  The early "cpu1 hangs in `smp_init()`" reading was
**superseded later in session 63**: CPU1 brings up fine and dual-core boots at
least sometimes (trap 329 corrected, trap 330).  Then the MPU OPP (§91).

**Evidence.**  Report 256; `local/work/kmsg-nosmp.txt` (failing boot),
`local/work/dmesg-smp-nosmp-hd3-root.txt` (successful SMP boot with hd3 ext4);
traps 326 corrected, 327–329 added; flash logs
`local/work/flash-{smpnosmp,hd3,cpu1,recovery}.log`.

## 91. The chainloader raises VDD_MPU and the MPU DPLL to 1008 MHz; dual-core boot stays flaky (session 63)

**Decision.**  Keep the **fast chainloader** as the region-0 build path: at
entry (MMU/caches off, physical writes) it commands VDD_MPU = 1.35 V via
`PRM_VC_VAL_BYPASS` and programs the MPU DPLL to 1008 MHz before the copy/XZ
decompress.  This is safe across warm reboots and does not touch WDT2 (trap
322).  It cuts kernel entry to 3.276 s of 7.812 s (~4.5 s spare) and makes the
single-core boot reliable (3/3 clean reboots).  Keep `kernel-fastcl-nosmp.img`
(`0x8B83421F`) as the region-0 bench image.

**Why.**  The loader's 7.8125 s WDT2 window was the real limit on a marginal
boot (trap 325).  XZ decompression dominates it; at 1008 MHz it falls from 6.6 s
to 2.959 s.  `clk_set_rate()` at runtime proved 1008 MHz stable at the current
voltage and gave a measured 2.54× CPU speedup (13.63 s vs 34.66 s).  The chainloader
route applies the clock before decompression and it persists through boot.  1.2
GHz crashes the unit — rejected.  The VC command registers and a healthy battery
rule out power as the cause of the remaining dual-core wedge (trap 331).

**Constraint.**  The chainloader grew 852 → 1000 B (tracked template
`boot/chainloader/chainloader_kernel.S.in`; pre-change copy at
`local/work/carve/chainloader_kernel.S.in.session63-orig`).  Dual-core at 1008
MHz boots successfully at least once (`kernel-ipidbg-cpu1.img`, `0xF8264016`,
`#91 SMP`, both cores, `twd` on both) but nondeterministically (1/2 wedges) —
a timing/race in the IPI/TLB-flush path (trap 330), not yet fixed.  The tree
carries extra gitignored `PBCPU:`/`PBCPU1:`/`PBIPI1:`/`PBSMF:` markers on top of
the session-62 instruments; remove all before a kernel-patch re-export.
`.config` stays `CONFIG_SMP=y`, `CONFIG_NR_CPUS=2`.  Next: capture the ring from
a wedged dual-core boot and read the last IPI markers.

**Evidence.**  Report 257; ring `local/work/r2-fastcl.words` (timing),
`local/work/r2-cpu1ok.words` (dual-core bring-up), media trailer read
(`1f2dc8d7 1f42838b` = CRC `0x8B83421F`); register reads `PRM_VC_VAL_BYPASS =
0x003A5512`, `PRM_VC_VAL_CMD_VDD_MPU_L = 0x3A3A1400`, `bq27541-0` 3819000 µV /
97 % / Full; traps 327–331; `cmdline` and benchmark runs via `tools/pbssh.sh`.

## 92. The dual-core wedge is downstream of the IPI; read the reference's core-up sequence (session 64)

**Decision.**  Keep `kernel-fastcl-nosmp.img` (`0x8B83421F`) as the region-0
bench.  Treat the dual-core wedge as *not* an IPI delivery/service fault: the
next kernel instrument goes in `flush_old_exec()`/`mmput()`, written by CPU0 only
(because CPU0 and CPU1 `printascii` share one unlocked ring and garble markers,
trap 332).  In parallel, reverse the **reference's** core bring-up (`startup-
playbook` and `setup-core-inactive`) to learn whether it starts both cores at
IFS boot, brings them up sequentially, and what PMIC/VC sequencing surrounds it —
before adding more kernel timing experiments.

**Why.**  HANDOFF §0a was run: a wedged `kernel-ipidbg-cpu1.img` (`0xF8264016`)
boot was captured through the quiet read-back image and decoded (report 258).
The 5512-character wedge log shows full `PBCPU1:` bring-up, `online cpus=02`, a
`PBSMF: pre`/`post csd_lock_wait` pair, ~170 `PBIPI1: CALL_FUNC enter`/`done`
pairs, and **four clean `enter`/`done` pairs after `PBCPU: pre run_init(/init)`**
before silence.  So the IPI is sent, received and serviced; this is the
handoff's fourth branch, not a GIC SGI or csd-ack fault.  Kernel entry was a
normal 3.299 s of 7.812 s, and power is ruled out (trap 331).

**Constraint.**  The final `execve` shows no `PBSMF` line, but one earlier pair
is visibly interleaved with CPU1 text — absence in a dual-core log is weak
evidence (trap 332).  A marker-only kernel edit does not change vermagic, so no
module rebuild is needed for the next instrument; a config change would require
rebuilding every module (trap 313).  Region 0 was restored and verified after
the experiment; `BOOTCTR_FCTRY = 0x31`.

**Evidence.**  Report 258; session-64 note;
`local/work/r2-64.{bin,words}`, `r2-64-{prev,all}.txt`,
`ipi-wedge-findings-64.txt`, `boot2-usb.log`; traps 330 updated, 332 added.

## 93. Keep the targeted MUSB device-mode fix as the dual-core build path (session 64)

**Decision.**  On winchester, `omap2430_musb_enable()` calls only
`omap_control_usb_set_mode(USB_MODE_DEVICE)` and returns, skipping
`omap_musb_set_mailbox()` in the `musb_start()` path.  Keep
`kernel-usbdev-cpu1.img` (`0xC675E206`) as the dual-core test image; retain
`kernel-fastcl-nosmp.img` (`0x8B83421F`) as the reliable single-core fallback.

**Why.**  The dual-core wedge is triggered by `/init`'s USB gadget bind:
`musb_start` → `omap2430_musb_enable` → `omap_musb_set_mailbox` faults (PID 1
Oops, `Attempted to kill init!`) or `pbrpmb` hangs.  Disabling the gadget
entirely prevented the wedge (>100 s) but removed ACM/RNDIS.  The targeted
device-mode-only call gave 3/3 clean dual-core boots with `online = 0-1`,
gadget up and `pbrpmb` OK.  The broad mailbox-skip gave 4/4 boots but is less
suitable because it omits the OTG state setup.  [report 262]

**Constraint.**  This is a driver-source experiment in the gitignored tree; it
must be reviewed (and the exact bad indirect call inside
`omap_musb_set_mailbox` identified) before any kernel-patch re-export.  No
`.config` change was made, so modules/vermagic are unchanged.  3/3 boots is a
small sample — soaked in session 65: 6/6 clean boots plus a 376 s run with the
gadget link alive.  The USB teardown is intermittent, not an idle timer (report
263 §4; trap 337), and remains open.  Session 65 also showed that serializing
the two mailbox callers does **not** fix the fault (§95).

**Evidence.** Report 262 §3 (image CRC, boot outcomes, `pbrpmb` line); operator
screenshots (Oops call trace); `local/work/r2-*.{bin,words}` captures.

## 94. Build the kernel for ARMv7 (session 65)

**Decision.**  Disable `CONFIG_ARCH_MULTI_V6` in the working and tracked configs.
The kernel is built `-march=armv7-a` with `__LINUX_ARM_ARCH__=7`; `CONFIG_SMP=y`
and `CONFIG_NR_CPUS=2` stay.  `kernel/winchester-7.3.3.config` is now the working
config.

**Why.**  The unit is an OMAP4430 (Cortex-A9, ARMv7-A) only.  ARMv6 support made
`CONFIG_CPU_ARM1176 → CPU_V6K → CPU_32v6`, and `arch/arm/Makefile`'s
`ifeq ($(CONFIG_CPU_32v6),y)` branch then overrides the v7 `-march` with
`-march=armv6k`.  The vermagic betrayed it (`ARMv6 p2v8` while the kernel log
said `CPU: ARMv7 Processor`).  ARMv6K code does run on Cortex-A9, so this was a
codegen/performance defect, not a fault — but it also means every module was
built for the wrong ISA.

**Constraint.**  This is a `.config` change, so the vermagic changes (`ARMv7`)
and every module must be rebuilt; the Nura root received the new set
(`/lib/modules/7.3.3`, `depmod`).  A future config change repeats that.  The
tracked config now differs from the session-58 export, so the kernel patch/config
pair must be re-exported before it is published as a reproducible build.

**Evidence.**  `kernel/winchester-7.3.3.config` (`CONFIG_SMP=y`,
`CONFIG_NR_CPUS=2`, no `ARCH_MULTI_V6`); compile flags
`-march=armv7-a -D__LINUX_ARM_ARCH__=7` from
`local/kernel-tree/drivers/usb/musb/.omap2430.o.cmd`; module vermagic
`7.3.3 SMP mod_unload modversions ARMv7 p2v8`; image `0x158D8A85`/`0xC9FEE2D1`,
6/6 clean dual-core boots and a 376 s soak (report 263 §2).

## 95. Keep the device-mode-only MUSB workaround; do not restore the stock mailbox yet (session 65)

> **Superseded by §98 (session 67).**  The fault was identified (a freed TWL6030
> comparator) and fixed; the stock `omap_musb_set_mailbox()` call is restored and
> validated on dual-core.  This entry records why the workaround was kept at the
> time, not a live instruction.

**Decision.**  `omap2430_musb_enable()` keeps the winchester early return that
calls only `omap_control_usb_set_mode(glue->control_otghs, USB_MODE_DEVICE)`.
The glue mutex (`set_mailbox_lock`) stays as hardening for the remaining callers.
The stock bind-path `omap_musb_set_mailbox()` call is **not** restored until the
faulting transfer is identified.

**Why.**  Session 64's diagnosis (a two-caller race) predicted that serializing
the callers would fix it.  Session 65 tested exactly that: the mutex plus the
stock call still panicked on the first dual-core boot (`0x19E24D8F`), and
`panic=10` turned it into a ~10 s reboot loop (`BOOTCTR_FCTRY 0x22 → 0x1c`).
So the fault is not, or not only, the race; the session-64 observation that
`otg->set_vbus` once held a slab address points at corruption of the
`usb_phy`/`usb_otg` object.  The workaround is the only path with 6/6 boots and a
376 s soak.

**Constraint.**  This is a driver-source experiment in the gitignored tree; it
must be reviewed before any kernel-patch re-export, and it is now a *blackberry-
only bypass* of a stock path (OTG host mode would also need the stock call, so
this decision is an obstacle to OTG host and is revisited with the root cause).
No `.config` change is involved.

**Evidence.**  Report 263 §1 (mutex build, panic, loop, recovery top-up
`0x1c → 0x32`); session-64 screenshots; `local/work/flash-mutex2-*.log`,
`flash-recover-190153.log`.

## 96. hd3 carries the baked Nura image; a power cut is a filesystem event (session 65)

**Decision.**  hd3 holds the Nura root from
`local/work/nura/images/blackberry-playbook-root-osk-wvkbd.img`
(sha256 `07555bde…`, 625,999,872 B), flashed at block `0x4915`, grown to 62.5 G,
with the ARMv7 modules installed.  It is the rw root; the flasher-restorable base
is the same image.  Power cuts are treated as a risk to the ext4, not only to
DRAM.

**Why.**  The BusyBox ext4 that session 63 had put on hd3 was damaged by the
power cycles needed to work around the USB teardown: `EXT4-fs: This should not
happen!! Data will be lost`, corrupt inode bitmap, deleted-inode references, and
a `/var/log` trace file was lost.  The operator asked for the Nura root on hd3;
flashing it re-creates the filesystem cleanly and restores the intended
userspace (`catacomb` on the SGX540, dropbear, 62.5 G).

**Constraint.**  The root is mounted `barrier=0` + write-through (session 59), so
a power cut can still damage it (trap 336); prefer a clean `reboot`.  The baked
image is the session-59 state and predates the session-60/61 fixes (`epitaph`
r10005, llvmpipe, the udev/polkit rules); a rebake is still owed.  Region 1
remains the fallback and the 1917 IFS + vendor UFS remain the way back.

**Evidence.**  Report 263 §3; `local/work/flash-nura-*.log` (626,065,440 B,
`FLASH_OK`); the first-boot log (`resize2fs` to 15,273,984 blocks) and the
ARMv7 module install (`depmod` OK, 0 module-size mismatches, `pvrsrvkm` bound,
`catacomb` running).

## 97. The mailbox fault is a stale comparator; audit its lifetime, keep the workaround (session 66)

> **Superseded by §98 (session 67).**  The audit was carried out and found the
> freed-comparator cause; the fix is in, and the workaround is gone.  This entry
> records the session-66 position and the audit it called for.

**Decision.**  Keep the device-mode-only `omap2430_musb_enable()` workaround and
the `set_mailbox_lock` mutex.  The next work on the mailbox is a **PHY-lifecycle
audit** of the TWL6030 `phy_companion` registered into the `omap-usb2` PHY —
**not** more `PBMBX` branch markers.  The kernel patch is unchanged (65 files /
9 110 lines, `6f9bef24…`): the session-66 driver/DTS diagnostics were built in
the gitignored tree and reverted, with the revert proven by source hashes, the
absence of `PBMBX` strings in the rebuilt `vmlinux`, and the DTB bootargs back
to `panic=10`.  Region 0 was restored to `0xC9FEE2D1`.

**Why.**  Session 66 completed HANDOFF-65 §0d with `PBMBX` markers and `panic=0`,
recovering the hung boot's DRAM ring.  Entry pointers are valid — `status=4`
(`MUSB_VBUS_OFF`), valid `xceiv`/`otg`, `otg->set_vbus = 0xc0729b94` =
`omap_usb_set_vbus` kernel text — so the "wild pointer at entry" explanation is
ruled out.  Branch markers show `sv` valid immediately before `otg_set_vbus()`;
the Oops then jumps to `0xc2c05800` (a `kmalloc-1k` slab), `LR =
omap_musb_set_mailbox+0x1e0`, with no `PBMBX prechain`.  Disassembly pins the
fault to `omap_usb_set_vbus()`'s tail call `phy->comparator->set_vbus`: the
`struct phy_companion` set by `twl6030_usb_probe()` holds a slab address where
`twl6030_set_vbus` text should be.  So the root cause is a stale/corrupt
comparator — a PHY-lifecycle fault one level below `musb->xceiv`, which is why
neither the mutex (session 65) nor an `otg->set_vbus` text guard (session 64)
could help.  `panic=0` avoided a trap-335 counter-draining loop.

**Constraint.**  No fix is in the tree: a fix must establish why
`phy->comparator` becomes stale (`omap_usb2_set_comparator()` /
probe-deferral/rebind; the `cpcap-charger.c` writer of `phy->comparator`) and
then let the stock `omap_musb_set_mailbox()` call run cleanly on dual-core
(3+ boots) before the early return is deleted.  Restoring the stock call is
required for OTG host mode, so this decision is an obstacle until the audit is
done.  Adding more branch markers has no value.  No `.config` change was made.
`BOOTCTR_FCTRY` was not re-read at the close (last known `0x26`); the USB link
dropped ~60 s after the restore boot (trap 337) while the unit kept running.

**Evidence.**  Report 264; capture
`docs/captures/musb-mailbox-fault-2026-11-19.txt`; raw rings
`local/work/r2-session66{,-m2}.bin`; images `0xF1AA4568` / `0x405E8997` and the
restored `0xC9FEE2D1`; source backups
`local/work/omap2430.c.session66-{orig,markers}` /
`local/work/omap4-winchester.dts.session66-{orig,panic0}`;
`arm-linux-objdump -d local/kernel-tree/vmlinux` at `c0a23c6c`/`c0729b94`;
trap 338; DECISIONS §93/§95.

## 98. Fix the TWL6030 comparator lifetime and restore the stock mailbox (session 67)

**Decision.**  Fix the dangling comparator at its source and **delete the
winchester device-mode-only early return** in `omap2430_musb_enable()`; the
stock `omap_musb_set_mailbox()` call runs on dual-core.  The `set_mailbox_lock`
mutex stays as hardening.  The fix has three parts:
`twl6030_usb_ldo_init()` returns `PTR_ERR(twl->usb3v3)` so a `-EPROBE_DEFER` is
honoured; a `devm_add_action_or_reset()` action clears the PHY comparator
(`omap_usb2_set_comparator(NULL)`) on any probe failure and on remove; and
`omap_usb2_set_comparator()` drops the `usb_get_phy()` reference with
`usb_put_phy()`.  The board DTS uses `panic=0` for the bring-up (trap 335).
Region 0 is `0x3547D613` (`#109 SMP`); the patch is 67 files / 9 136 lines
(`d19adff8…`).

**Why.**  The report-264 Oops is not corruption in place: the comparator object
is a `kmalloc-192` **devm** allocation (the kernel reports `pointer offset 64`,
i.e. `sizeof(struct devres)`) whose first word — `set_vbus` — is a `kmalloc-1k`
heap pointer instead of `twl6030_set_vbus` text.  `twl6030_usb_probe()` stores
`&twl->comparator` in the `omap-usb2` PHY before `twl6030_usb_ldo_init()`, and
`ldo_init()`'s `regulator_get(dev, "usb")` (the board's `usb-supply = <&vusb>`)
collapsed every error to `-ENODEV`.  A deferred `vusb` therefore failed the
probe permanently (no retry), devres freed `twl`, and `phy->comparator` dangled.
The workaround had only hidden the dereference by skipping `otg_set_vbus()`.
The other `phy->comparator` writer (`cpcap-charger.c`) does not probe on this
board.  The three-part fix removes both the free-while-registered path and the
pre-existing `usb_get_phy()` leak (which a deferral retry would otherwise
multiply).

**Bench.**  Image `0x3547D613` (`7.3.3 #109 SMP`, armv7l), flashed at block
`0x825`; **3/3 clean dual-core boots** (`online=0-1`), gadget
`binding gadget driver [g1]` at ~1.41 s, `twl6030_usb … Initialized` at ~0.8 s,
no Oops/panic; `BOOTCTR_FCTRY 0x2a → 0x29 → 0x28`.  This meets §97's success
criterion and the handoff's "3+ clean boots before deleting the early return".

**Constraint.**  `panic=0` is a bring-up setting (trap 335); restore
`panic=10` once deliberate-fault images are done.  OTG host mode is reachable
again but untested.  The VUSB teardown (trap 337) is a separate fault and is
still open.  The PHY drivers are new to the patch, so a build from the patch
alone now includes them.

**Evidence.**  Report 265; session-67 note; `local/work/flash-session67.log`;
`local/work/session67-boot3-evidence.txt`; source backups
`local/work/{phy-twl6030-usb.c,phy-omap-usb2.c,omap2430.c,omap4-winchester.dts}.session67-orig`;
`local/work/export67/`; trap 339; DECISIONS §95/§97.

## 99. Both cores must take userspace work: verify `nproc`/PID-1 affinity, keep the inittab widening until the kernel fix (session 67)

**Decision.**  Treat "`nproc` = 2 and PID 1's mask is `{0,1}`" as the definition
of the CPU item being done, not "`online = 0-1`".  Ship the bench-root
workaround in `/etc/inittab` —
`::sysinit:/usr/sbin/taskset -p 3 1` before the OpenRC entries — and carry it
into any hd3 rebake.  A kernel-side fix in `sched_init_smp()` replaces it later;
until then this is the verified state.

**Why.**  On `0x3547D613` (`#109 SMP`, the image with the mailbox fix) the
scheduler reported `SMP: Brought up 1 node, 2 CPUs` and `online = 0-1`, yet
**PID 1 was affinity-masked to `{0}`** — `taskset -p 1` → `1`, `nproc` → `1` —
so every userspace process inherited `{0}` and only kernel threads had `0-1`.
`taskset -c 1 <work>` worked, proving CPU 1 was healthy; it was simply never
given userspace tasks.  Reproduced on 3/3 fresh boots.  The inittab line fixes
it durably (2 boots with it, 3 without: `nproc` 2, a respawned shell `0-1`, a two-thread
busy loop splitting `cpu0` 2643 / `cpu1` 2622 user ticks); removing it
reproduces the pin.  Consequence: report 263 §4b's memory-throughput "no
scaling with cores" and the UI-latency figures were measured with CPU 1 starved
of userspace and must be re-taken.  The mechanism is not yet pinned down:
`sched_init_smp()` widens init to `housekeeping_cpumask(HK_TYPE_DOMAIN)` (=
`cpu_possible_mask` with no `isolcpus=`), and the scheduler/isolation sources
are byte-identical to pristine, so the suspicion is a `cpu_active_mask` timing
issue at that call.

**Constraint.**  The inittab change is on hd3's root, not in the region-0 image,
so it does not change the image CRC and does not survive a reflash of hd3 unless
the rebake includes it.  `cpufreq-dt` is bound and scales
(`300000 600000 800000 1008000`); the CPU supply is still unattached, and the
`twl6030_uv_to_vsel: OUT OF RANGE` lines are startup VC init clamped to VSEL
`0x3A` = 1.35 V (the chainloader's own value), not a cpufreq fault.

**Evidence.**  Report 266; session-67 note (§"Second half");
`local/work/session67-cpuaffinity.txt`, `local/work/session67-state.txt`;
`local/work/pbcmd.py`; trap 340.

## 100. Hardware GL for the UI is a project (pvr Wayland EGL platform or a GBM-path compositor), not a setting (session 67)

**Decision.**  Do not spend further effort making software rendering faster.
The next GPU step is one of: (a) a pvr Wayland EGL platform
(`wl_drm`/`linux-dmabuf`) so Wayland clients get an `EGLDisplay` backed by
`pvr_dri`; (b) bring up a compositor that renders clients itself on the
GBM/pvr path — pvrports ships `phoc` for Phosh, which is its supported
configuration and the smallest first step; or (c) a dmabuf bridge.  Keep
`epitaph-1.4.0-r10005` installed in the meantime.

**Why.**  Measured on the unit: a **Wayland client does not get the SGX** —
`epitaph` on `wayland-1` maps `swrast_dri.so` and reports `softpipe`, and
`MESA_LOADER_DRIVER_OVERRIDE=pvr` does not change that.  What *does* work is the
**GBM/DRM** platform: `eglGetPlatformDisplay(EGL_PLATFORM_GBM_MESA, <renderD129>)`
gives `EGL 1.4`, 12 window configs, `GL_RENDERER = PowerVR SGX 540`, and
`EGL_MESA_image_dma_buf_export`; the compositor (`catacomb`) reaches pvr the
same way (maps `pvr_dri` + `gbm`).  `pvr_dri.so` is a Mesa gallium DRI driver
loaded *by* libEGL (it exports no EGL entry points), which is normal — `swrast`
has the same shape.  **`libEGL_amber` is *not* wayland-only**: it advertises
wayland, x11, gbm, surfaceless and device platforms.  (An earlier revision of
this decision said it advertised only `wayland` and that `pvr_dri` had "no
Wayland glue"; that came from a bad anchored `grep` and is withdrawn — trap
344.)  **Why Mesa's wayland platform still refused `pvr_dri` is established in
session 68 (report 269):** it requires the compositor to serve the legacy
`wl_drm` protocol — that is how it gets a DRM fd and calls
`loader_get_driver_for_fd()`.  **catacomb (Smithay) does not serve `wl_drm`**,
so `dri2_initialize_wayland_drm()` fails and `eglInitialize()` silently retries
with `ForceSoftware = TRUE`, loading `swrast_dri` and never reading the
override.  wlroots/phoc, KWin and Mutter do serve it — exactly pvrports'
supported set.  So the route is a `wl_drm`-serving compositor (b) or a pvr
Wayland EGL platform (a); no Mesa patch is involved in the rejection.  Trap
345.

**Constraint.**  All three options are code, not configuration; (b) has a
vendor-supported configuration to copy but changes the desktop stack.  hd3 still
carries the amber softpipe `swrast_dri.so` (6.9 MB), so even the session-60
llvmpipe improvement is absent until a rebake.  The compositor itself is already
on the GPU (`catacomb` maps `pvr_dri` + `gbm`).

**Evidence.**  Reports 267 §2/§3 and **268** (§0 the GBM measurement, §1 the
source survey, §3 the plan); session-67 note; trap 314 (mechanism appended) and
trap 344 (the withdrawn claim); traps 341–343; `local/work/egltest.py` and
`/tmp/gbmtest2.py`.

## 101. The Wayland-client gate is `wl_drm`; catacomb now serves a PRIME-only one (session 68)

**Decision.**  Treat the compositor's serving of the legacy `wl_drm` global as
the necessary requirement for hardware-accelerated Wayland clients on this
stack.  Rather than migrate to a desktop (Phosh is too heavy for 1 GB), **serve
a PRIME-only `wl_drm` from catacomb itself** — a bounded Rust global that
reuses Smithay's existing dmabuf import.  **Status: the driver selection works,
but the client buffers do not present under catacomb (black); presentation is
the open problem** (report 269 §4e–§4f).  Until it is solved, keep the
compositor on the SGX and the clients on `wl_shm` (`/etc/catacomb/initrc`
unsets the override for them).  Keep `MESA_LOADER_DRIVER_OVERRIDE=pvr` in the
session environment (required for the compositor).  Keep the fully open
`powervr_sgx` stack on the roadmap as the long-term route.

**Why.**  Measured and source-confirmed (report 269): Mesa 21.3.9's Wayland EGL
platform obtains its DRM fd only from `wl_drm`; without it `eglInitialize()`
quietly retries with `ForceSoftware = TRUE` and loads `swrast_dri`, so the
override is never consulted.  catacomb advertises `wl_shm`/`zwp_linux_dmabuf_v1`
but not `wl_drm`; phoc (wlroots 0.19, `types/wlr_drm.c`) does, and under the
built pvrports phoc a Wayland-EGL client reported `GL_RENDERER = PowerVR SGX
540` and mapped `pvr_dri` (with the override), while the same probe without it
reported `softpipe`.  Stock phoc additionally proved the wlroots DRM/GLES2 path
reaches the SGX and needs pvrports' `GL_EXT_unpack_subimage` patch to create its
renderer.

**Constraint.**  The fix is on the live hd3 root (catacomb `1.5.0-r10002`,
`wl-drm-prime.patch`, 432 lines); the baked image still has r10000, so a
reflash reverts it — include it in the next rebake.  The global is PRIME-only
(GEM names rejected); Mesa uses PRIME because the capability is advertised.  A
heavy workload (video, WebKit) and frame latency are not yet measured.  The
wlroots/phoc route remains proven and installed but unused; Phosh was rejected
on memory grounds.

**Bench.**  catacomb `1.5.0-r10002` running; `global(32, "wl_drm", 2)`;
`waylandtest.py` → `PowerVR SGX 540`; clients map `pvr_dri` and import their
linear `AR24` buffers without error — **but a `grim` capture is black except
the compositor chrome**, so presentation is broken.  Safe state: the
compositor on the SGX, `/etc/catacomb/initrc` (backup `.session68-pvr`) unsets
`MESA_LOADER_DRIVER_OVERRIDE` so the clients display via `wl_shm`.  pvrports
phoc 0.52.rc1 installed but unused; tinydm is on catacomb.

**Evidence.**  Report **269** (§1 the globals, §1b the loader log, §2 the Mesa
source, §4a the stock-phoc control, §4b the phoc client result, **§4c the
catacomb implementation, §4d the open-stack note, §4e the bench validation**);
`local/work/` `waylandtest.py`, `gbmtest2.py`, `egltest.py`, `httpproxy.py`;
`local/work/nura/pmaports/main/catacomb/wl-drm-prime.patch`; the built
`catacomb-1.5.0-r10002.apk` (sha256 `5fdf7a1c…`) and
`phoc-0.53.0-r9992.apk`; tinydm log on the unit; trap 345.

### Repository license

**Decided (session 23): GPL-3.0-or-later.**  The project's own code and
documentation are licensed under GPL-3.0-or-later (see `LICENSE`).  This is the
simplest licence compatible with `tools/bbusb.py`, a GPL-3.0 derivative of
bb10mt.  The kernel patch and the copies under `kernel/source/` remain
**GPL-2.0-only** (they are Linux 7.3.3 / 6.15.11 derivatives); `NOTICE` records that and
the rest of the provenance.  The mixed corpus is unchanged: our own sources, the
GPL-2.0 kernel delta, TI TRM/datasheet references, and third-party vendor
tooling under the gitignored `local/vendor/`.

**Addendum (2026-11-01): three tracked files now carry GPL-3 derivation, which the
choice has to account for.**

* the container code in `tools/bbusb.py` is a transcription of `TMFCQPackStream`
  from bb10mt's `qcfm.pas`, and bb10mt is **GPL-3.0** (`local/vendor/bb10mt-main/LICENSE`). It is
  transcribed rather than imported because the Pack Pascal needs cannot be
  installed here — but transcription is still a derivative work, and the file also
  **embeds the 560-byte `signature_data` constant copied verbatim** from that
  source. This is the clearest GPL-derived artifact in the tree.
* `tools/bbusb.py` is a **Python port of `bbusb.pas` and `ucrypto.pas`**
  (`HashPassV2` directly, framing and handshake by the same source).  It moved out
  of `local/vendor/` into `tools/` on the operator's ruling that it is our code,
  which brings a second substantial GPL-3 derivation into the tracked tree.
* `tools/pre_os_ifs_flash.py` already *reads* `signature_data` out of
  `qcfm.pas` at run time (`load_signature()`), so it depends on the GPL source
  being present, though it does not carry the constant itself.

Files written this session that are **not** GPL-derived, for contrast:
the `info`, `flash` and `reset-osregion` commands in `tools/bbusb.py`, and
`tools/tests/test_offline.py`.  Their content came from static RE of `CFP.exe` and
of the LDR_01 loader (opcodes and payload shapes — protocol facts), not from
copied source.  The project chose **GPL-3.0-or-later** in session 23 (see
`LICENSE`/`NOTICE`); the QC container format itself is RIM's, and reimplementing
a format is not the same as copying an implementation.

### Repository visibility

**Public.**  The GitHub repository is a fresh public snapshot of this tree; the
full working history remains in the private local repository.  The snapshot
excludes `.commandcode/`, the proprietary datasheets, the bb10mt source and the
path-leaking host binary.  Visibility is a property of the host, not something
the tree can prove.

### Publishing the proprietary QNX dumps and the TI TRM

**Undecided, currently withheld.** `local/` (device dumps, the sealed IFS, the
other images) and the whole `hardware/` directory (the TI TRM text/PDF and the
TWL6030/TC358764 datasheets) are gitignored as blocks — nothing there is tracked
or published.  Whether, when and in what form any of this is published is open;
the default in force is "device-derived and vendor material stays local".  The
reports quote TRM page/line references precisely so
the analysis can be followed without redistributing it.

### Provenance of the `bbusb` module

**Location resolved 2026-11-01; licensing still open.**  The module is **ours** and
now lives at **`tools/bbusb.py`**, tracked.  The operator's ruling: it was never
vendor material — putting it under `local/vendor/` was a mistake ("the rest of the
stuff in vendor does check out, but bbusb should be part of tools").  The ramloader
blob it uploads is the opposite case: `loader_06001A06-00.bin` (**LDR_01**, uploaded
over USB, never on media — report 98 §1.1 item 1, report 121 §12) is RIM material and
therefore stays gitignored, now at **`local/loaders/`**; `bbusb.DEFAULT_LOADERS`
resolves `$BBUSB_LOADERS`, then `tools/loaders`, then `local/loaders`, then the old
`local/vendor/bbusb/loaders` path.

**Licensing, recorded rather than decided:** the module is a Python port of bb10mt's
`bbusb.pas` and `ucrypto.pas` (`HashPassV2` is a direct port; framing, packet
numbering and the bootrom handshake follow the same source), and bb10mt is
**GPL-3.0**.  Moving it into the tree therefore puts a second GPL-3-derived file
alongside the container code in `tools/bbusb.py` (see the addendum above).  Reports `135`/`141` and
older docs still cite the pre-move `local/vendor/bbusb/...` paths — those are
historical records and are left as written.


---

## 102. The black client surfaces are a GLES2 NPOT wrap bug; fix the texture wrap in Smithay (session 69)

**Decision.**  Treat the black Wayland-client surfaces as a **texture-wrap
defect, not a driver or `wl_drm` defect**: the EGLImage import path must set
`GL_TEXTURE_WRAP_S/T = GL_CLAMP_TO_EDGE` on the imported texture.  Ship it as
`rootfs/catacomb/smithay-eglimage-clamp.patch`, applied to the fetched Smithay
checkout after the two existing Smithay patches, as catacomb `pkgrel=10003`.

**Why.**  In GLES 2.0 a non-power-of-two texture with the default `REPEAT` wrap
is *incomplete*, and sampling it returns opaque black with no GL error.
Client buffers are NPOT (1024x20, 1024x585, 640x200, …).  Smithay's
`GlesRenderer::import_egl_image()` binds the imported image and leaves the wrap
at the default, while its own shm and surface import paths (`gles/mod.rs`
≈ lines 940, 1059, 1132) set `CLAMP_TO_EDGE`.  wlroots sets it on the same
textures, which is why the identical client presents under phoc.

**Evidence (measured).**  (a) Our presenting client renders correctly into its
drawable — its pre-swap `glReadPixels` is `(255,0,255,255)`, `nz=64/64` — yet
is black under catacomb.  (b) A CPU-filled `wl_drm` dumb buffer is black under
catacomb while the same pixels via `wl_shm` display; the layer geometry is
therefore fine.  (c) A standalone program reproducing catacomb's renderer
(`dlopen`'d EGL, GBM display on `card0`, config+context, surfaceless current)
imports the buffer with `eglCreateImageKHR(EGL_LINUX_DMA_BUF_EXT)`, binds it
with `glEGLImageTargetTexture2DOES`, and samples **opaque black**
(`nz=0`), with no error at any step.  (d) Adding only the two `TexParameteri`
calls makes the same program sample the buffer's real pixels
(`nz=64/64`).  (e) Under phoc the same client colours are visible on the panel
(operator observation).  Tools: `tools/bench/egl/` (`pb-egltest`,
`pb-layerdrm`, `pb-gbmsample`, `pb-gbmimport`); report 269 §4g.

**Constraint.**  Reproduce the compositor's EGL path only with `dlopen`'d
`libEGL.so.1`; a binary that links it at load time gets `EGL_BAD_MATCH` (or a
segfault) on a GBM-platform surfaceless `eglMakeCurrent`, which produces
misleading results.  The fix is generic Smithay (worth upstreaming) and does
not touch the DDK, `wl_drm` or Mesa.

---

## 103. Clients must bind GL attribute/uniform locations explicitly; do not assume declaration order (session 69)

**Decision.**  Treat hard-coded GLES2 attribute indices and uniform locations as
a defect in the client.  In our packages, `glBindAttribLocation` before linking
and `glGetUniformLocation` by name (epitaph `bind-attribs.patch`,
`pkgrel=10008`).

**Why.**  GLES2 does not guarantee that the linker assigns attribute or uniform
locations in declaration order, and the PowerVR compiler does not: measured on
the unit against epitaph's own text program, `a_Position=2, a_UV=1, a_Flags=0,
u_Projection=1, u_Texture=2`.  epitaph passed `0/1/2` to
`glVertexAttribPointer` and wrote its projection with `glUniform4f(0, …)`, so
under `pvr_dri` the geometry was fed from the wrong attribute, the projection
was never set (every glyph collapsed to a point) and the write to location 0 hit
the sampler and returned `GL_INVALID_OPERATION`.  The same client worked on
softpipe purely because that linker used 0/1/2 in declaration order.

**Evidence.**  (a) A one-shot `glReadPixels` histogram inside the client
(`debug-framebuffer.patch`) reported the entire 1024x20 bar as one colour,
`(24,24,24)`, with `glerr = 1282` — the client drew only its clear colour.
(b) A probe linking epitaph's own shaders on the SGX printed the indices above
and `glUniform4f(0, …)` → `0x502`.  (c) After the fix the panel's modules must
appear; the build is the verification.  Report 269 §4h, trap 348.

**Constraint.**  When a client shows only its background, check the client's
own framebuffer before suspecting the compositor or the driver: a silent
"nothing drawn" is usually an index/location assumption, not a GPU fault.  This
is a general portability fix and worth upstreaming to epitaph.

---

## 104. Fix the vendor allocator's pitch waste in userspace; treat the TILER window as the budget (session 70)

**Decision.**  Treat the GPU buffer cost as **two separate facts** and act on
both:

1. **The budget is the 128 MiB TILER scan-out window**, which omapdrm pins every
   buffer into.  Measure pinned occupancy from
   `/sys/kernel/debug/dri/omapdrm.0/gem` (sum `size` where `pin_cnt > 0`) — never
   from `dri/*/mm` (the VMA space, always `used 0`) or `dma_buf/bufinfo` (**it
   blocks**, trap 352).
2. **The waste was a vendor pitch-alignment bug, and it is fixed in userspace**
   by an `LD_PRELOAD` shim (`tools/bench/gpu/dbmfix.c`) rather than by patching a
   closed binary or the kernel.

**Why.**  `libdbm` (proprietary, 15 KB, `sgx-ddk-um`) describes a linear buffer
as **`width = 1, height = <total bytes>, bpp = 8`**.  omapdrm's
`omap_gem_dumb_create()` calls `drm_mode_size_dumb(dev, args, SZ_8, 0)`, which
aligns the **scanline pitch to 8 bytes**; a 1-byte-wide row therefore becomes an
8-byte pitch, so a 1024x600 AR24 buffer allocates **19,660,800 B instead of
2,457,600**.  The kernel is faithful — it recomputes `size = pitch × height` and
ignores any size passed.  Because `libdbm` reaches the kernel through
`drmIoctl`'s **PLT**, the request can be corrected without modifying any closed
binary: re-express the same bytes as `width=<bytes>, height=1`.

**Evidence (measured).**  The multiplier is exactly **8.00** at bpp 8/16/32 and
at five resolutions (a geometry effect would vary with size).  A raw
`DRM_IOCTL_MODE_CREATE_DUMB` gives 1.00× for the same geometry.  A logging
`LD_PRELOAD` shim captured the actual arguments (`CREATE_DUMB 1x2457600 bpp=8 →
pitch=8 size=19660800`).  With the fix: idle desktop pinned TILER
**59.4 → 14.0 MiB** (and **9.5 MiB** on a fresh boot), **every** GEM object
**1.00×**, **8/8** re-rendering pvr clients clean at a flat 20.7 MiB (before:
3/5 failed while climbing to 112.3 MiB), and the **panel is operator-confirmed
correct twice**.  Trap 349 no longer reproduces.  Report 271.

**Constraint.**  The shim is a **bridge, not the destination**: package it
(`pvr-dbmfix`) and, longer term, fix it upstream (in `libdbm`/the DDK, or in
omapdrm accepting a 1-wide buffer without pitch waste).  Two measurement traps
guard the reading: a run that dies at `eglCreateWindowSurface` never creates a
buffer, so its "zero releases" is meaningless (trap 351); and when fixed and
unfixed runs are mixed, **the unfixed ones leave 18,513,920 B objects behind and
look like a leak** — check object *sizes*, not the total.  Apply it by
`reboot -f`, not by restarting `tinydm` (trap 353).  **This supersedes the same
section's first version**, which read the failure as 32-bit tiling and
recommended `LINEAR` buffers that were already linear.

---

## 105. Rebuild hd3 at file level, carrying the ARMv7 module tree; never let the catacomb APK overwrite the UI initrc (session 71)

**Decision.**  The flasher-restorable hd3 image is produced by applying the
delta **file by file**, not by `apk --root --upgrade` of the two APKs.  The
delta is:

1. `catacomb` `1.5.0-r10003` (binary + `catacomb.desktop`; **not** the APK's
   `/etc/catacomb/initrc`),
2. `epitaph` `1.4.0-r10008` (binary),
3. `/etc/inittab` + `::sysinit:/usr/sbin/taskset -p 3 1`,
4. the PowerVR pitch fix (`/usr/local/lib/dbmfix.so`, the
   `catacomb-dbmfix` wrapper, `catacomb.desktop` `Exec=`; report 271),
5. **`/lib/modules/7.3.3` replaced with the live ARMv7 SMP tree** (842 `.ko`,
   856 files, 28.1 MB; vermagic `7.3.3 SMP … ARMv7 p2v8`),
6. **the desktop permissions set** (`rootfs/README-permissions.md`):
   `/etc/polkit-1/rules.d/50-playbook-desktop.rules` (`root:polkitd` 0640),
   `/etc/udev/rules.d/90-playbook-backlight.rules`, `/etc/deviceinfo`
   (`deviceinfo_zram_swap_algo="lzo-rle"`), and `playbook` added to the
   **`video`** group — without these the bar cannot change brightness or
   enable Wi-Fi and the unit has no swap.

The package database is spliced from the live root's own records
(`/lib/apk/db/installed`, `/etc/apk/world`), because apk's `C:` identity hashes
are opaque and the world pins name them.  Implemented as
`tools/rebake_hd3.py`, called by `tools/rebake-hd3.sh`; it runs as root
(loop-mount) or as a normal user (debugfs), and verifies every file, the initrc
md5, the versions, the module vermagic and `modules.dep` before printing the
image hash.

**Why.**  Two defects were found by reading the image, not by trusting the
recorded delta:

* **The image's modules were ARMv6.**  `pvrsrvkm_omap4_sgx540_120.ko` had
  vermagic `7.3.3 mod_unload modversions ARMv6 p2v8` in a flat 44-module
  directory, while the `#109 SMP` kernel is ARMv7 and the live root carries the
  full 842-module tree.  A flash without the modules would come up and then fail
  every `modprobe` — the GPU, WLAN and BT included.  The session-70 delta was
  measured from the package DB and files and missed it (trap 356).
* **The catacomb APK's initrc is the wrong file.**  `/etc/catacomb/initrc` is
  owned by `postmarketos-ui-catacomb`, not `catacomb`; the image's copy is the
  bench-tuned pvr variant (md5 `00fdff84…`).  The r10003 APK carries the upstream
  default (`f829d28d…`: squeekboard/swayidle/bash), so `apk --upgrade` would
  file-conflict with the UI package and, if forced, replace the working initrc
  (trap 357).  This also explains why the live root, where the file is still
  `00fdff84…`, is not a plain `apk upgrade` of the image.
* **The session-70 permissions set was never in the image (or the live root).**
  `rootfs/README-permissions.md` recorded the fix for the bar's brightness and
  Wi-Fi and for zram, but `/etc/polkit-1/rules.d` and `/etc/udev/rules.d` were
  empty and `playbook` was not in `video`.  Measured live in session 71: after
  installing the three files and adding the group, `echo 200 >
  /sys/class/backlight/backlight/brightness` works as `playbook`, `nmcli radio
  wifi off/on` succeeds, and `postmarketos-zram-swap` activates **1489 MB
  lzo-rle**.  Note `udevadm trigger` defaults to `--action=change`, which does
  not match the rule's `ACTION=="add"` — use `--action=add` (trap 358).

**Constraint.**  The DB records must come from a root that already has the exact
packages installed; the tool therefore requires `local/work/rebake-ref/` (pull
it with `tools/pbssh.sh`).  The image must stay at its natural 625,999,872 B so
the initramfs's one-shot `resize2fs` grows it to 62.5 G on first boot — do not
pre-grow it.  `/etc/pb-grown` must be absent (it is), or the grow is skipped.
Flashing remains the documented pre-OS `0xF7` loop at loader block `0x4915`; a
**reset** (`reboot -f`) is enough to enter the bootrom — a physical power cycle
is not required (see SAFETY §4).

**Evidence.**  The final image
`local/work/nura/images/blackberry-playbook-root-gpu-20261125.img`
(sha256 `5d3eac8f…`, 625,999,872 B, `e2fsck -fn` clean, UUID unchanged, no
`/etc/pb-grown`); the first (GPU-only) rebake is kept as
`…-20261125-preperm.img` (sha256 `9b656d36…`); the base is `07555bde…`.
Verified in the image: `V:1.5.0-r10003`, `V:1.4.0-r10008`, `C:`/world pins
`Q1yOHN…`/`Q1kwXB…`, the inittab line, initrc md5 `00fdff84…`,
`Exec=/usr/local/bin/catacomb-dbmfix`, `dbmfix.so` sha256 `cc302b42…`,
pvrsrvkm sha256 `afdca89d…` with vermagic `7.3.3 SMP … ARMv7 p2v8`, 842
`modules.dep` entries, the polkit rule (gid 105, 0640), the udev rule, and
`/etc/deviceinfo`, with `video:x:27:root,playbook`.

**Bench, after the flash (measured).**  The image booted, grew to 62.5 G,
`apk list -I` showed `catacomb-1.5.0-r10003`/`epitaph-1.4.0-r10008`, the
inittab line was present, `nproc` 2 / PID 1 mask 3, `pvrsrvkm` and `wlcore`
loaded (ARMv7), the panel was `connected` at backlight 255 with **0 DSI errors**
on the clean boot, and **8/8** re-rendering pvr clients were clean
(`GL_RENDERER=PowerVR SGX 540`, every pre-swap readback correct, `swap=1
err=0x3000`) with pinned TILER **flat at 20.66 MiB** and the largest GEM object
**2,457,600 B**.  `BOOTCTR_FCTRY` read `0x31 → 0x30`.  (Session 71; report 272.)

---

## 106. The browser: build the fork's WPE 2.54.3 from the WPE tarball + six patches, and Kumo webkit-only with the servo dependency dropped (session 71)

**Decision.**  The browser stack is built as two local pmaports packages:

1. **`wpewebkit` 2.54.3** — the **official WPE release tarball**
   (`wpewebkit-2.54.3.tar.xz`, 49,591,296 B) plus the fork's six commits as
   patches (`b86110562d`, `dd88b3eb8d`, `5ef6e19e41`, `41dbc7cc99`,
   `8e81edd149`, `e4f4ac7156`; they sit directly on the 2.54.3 release commit
   `c01fbd90` and apply cleanly).  Build `-DPORT=WPE`,
   `-DENABLE_WPE_PLATFORM=ON`, **`-DENABLE_WPE_LEGACY_API=OFF`** and the built-in
   `WPE_PLATFORM_{DRM,HEADLESS,WAYLAND}` backends **OFF**, because Kumo
   implements its own `WPEDisplay`/`WPEView`/`WPEToplevel` in Rust and passes a
   DRM node and dmabuf feedback.  `-DENABLE_JOURNALD_LOG=OFF`;
   `-DCMAKE_C/CXX_STANDARD_LIBRARIES=-lintl`; `USE_GBM`/`USE_LIBDRM` ON;
   system malloc; clang/lld; no introspection/docs/webdriver/cog.
2. **`kumo` 1.10.0** — `--no-default-features --features webkit`, with
   `0001-drop-optional-servo.patch` (remove the servo/stylo git dependencies;
   Cargo fetches ~3 GB otherwise) and `0002-webkit-only-cfg.patch` (Kumo 1.10.0
   is **not** clean without servo: `ServoState` is imported unconditionally,
   `tracing::error` is imported only with both features, and `AtomicU32` is
   gated on servo).  Build with **`--no-cross`** (crossdirect cannot install the
   armv7-only `wpewebkit` dependency in the native chroot); `sccache`,
   `clang18-libclang` + `LIBCLANG_PATH=/usr/lib`, and
   `CARGO_TARGET_DIR=/mnt/pmbootstrap/rust` (persistent).

**Why.**  The fork is the only source of the touch zoom and touch context menu
(`WPEGestureController`); upstream WPE has neither.  The GTK tarball has no WPE
port and the fork's git tree is 6.4 GB (mostly LayoutTests), while the fork's
commits apply cleanly to the 50 MB WPE release.  Kumo's `wpe-platform-sys`
already binds the fork's gestures, so the static header compare is the cheap API
gate (a host `cargo check` fetched 3.1 GB of optional servo/stylo and is not
cheap).  Kumo's own display means the engine's Wayland/DRM/headless display
backends are dead code; the legacy libwpe API is not needed.

**Constraint.**  Both packages are on the **live root only**; the flashed hd3
image (`5d3eac8f…`) does not contain them, so the next rebake must add
`wpewebkit` and `kumo` (runtime only; the dev packages the engine install pulled
are not needed on the unit).  The local pmbootstrap patch
(`pmb/chroot/shutdown.py`, `kill_sccache`) is needed for qemu-only Rust builds;
the `cache_rust` mount must be writable by uid 12345.  The Kumo GUI experiment
(SGX render, RSS, touch zoom/context menu) is the next session's one experiment;
reboot first to clear the accumulated GEM (84 objects / 166 MiB total / 25.6 MiB
pinned after 5 h).

**Evidence.**  `wpewebkit-2.54.3-r1000.apk` (34 MB, sha256 `032e5121…`),
`kumo-1.10.0-r1000.apk` (2.6 MB, sha256 `b312ecfb…`), both installed on the unit
(`apk list -I`, `pkg-config --modversion wpe-webkit-2.0` = 2.54.3,
`kumo --version`); reports 273/274; traps 360–364.

## 107. Kumo/WPE WebKit is blocked by the pvr GBM's missing dmabuf export; fix the GBM/PRIME gap, not a setting (session 72)

**Decision.**  Treat "Kumo renders on this stack" as **blocked at the GBM
capability level, not by configuration**.  The engine runs and is on the SGX
(`kumo` and `WPEWebProcess` map `pvr_dri`), but WPE WebKit 2.54's coordinated GBM
accelerated surface requires a GBM buffer whose dmabuf planes can be exported,
and the PowerVR GBM backend here cannot export them.  Pursue, in order:

1. **Route the pvr GBM image allocation through the exportable dumb/PRIME path**
   (as libdbm does for the compositor's own buffers) — a substantial pvr
   classic-driver change, not a one-liner.  The bounded test
   (`tools/bench/gpu/gbmprime2.c` + `ioctllog.c`) shows the allocated GBM buffer
   is a real DRI image (no `CREATE_DUMB`) but the DDK returns **no GEM handle**
   (`gbm_bo_get_handle_for_plane = 0xFFFFFFFF`), so the standard
   `PRIME_HANDLE_TO_FD` fails and `gbm_bo_get_fd = -1`; a Mesa patch
   "implementing the fd export" has nothing to export, and a WebKit-side
   fallback is **impossible**.
2. **`The1TrueJoe/powervr_sgx`** (the fully open stack, Mesa 26.2.5) as the
   durable fix — but **SGX540 is still "wanted", not supported** (SGX545 works,
   SGX530 in bring-up), so it is a porting project, not a session.

Until one lands: do **not** keep the unit on Kumo (it drives GEM toward the TILER
budget and stopping it wedges the pvr driver — trap 367); the desktop stays on
the pvr clients (libdbm/PRIME), which are unaffected.

**Why.**  Proven with `local/work/gbmplane.py` (session 72, report 275 §2): on
`/dev/dri/renderD129` (pvr) `gbm_bo_create(AR24, …, GBM_BO_USE_RENDERING)` gives
`plane_count=1` but `gbm_bo_get_fd_for_plane(bo,0)` and `gbm_bo_get_fd(bo)` are
both `-1`; on `/dev/dri/card1` `gbm_bo_create` fails outright
(`PVRDRIPlaneCreate: Cannot create display buffer without a display device`).
The omapdrm nodes export normally.  WebKit's `fromGBMBufferObject()` returns
`nullopt` on a negative plane fd, so `AcceleratedSurface` logs `Failed to extract
DMA-buf attributes` and never creates the page surface → a gray page.  The pvr
clients (`epitaph`, `tabula`, `catacomb`) display because libdbm allocates DRM
dumb buffers and exports PRIME handles (`drmPrimeHandleToFD`), never the GBM
plane API.  `WPE_DRM_DEVICE` and `WPE_BUFFER_FORMAT` were both tried and do not
help: the first moves the node (the pvr node gives garbage handles, 6255103 ≥
768 / 0xFFFFFFFF); the second forces a linear `AR24` buffer and removes the pvr
*render* errors but the export still calls the plane API.  A software render is
blocked separately: Kumo panics without a DRM node path (`main.rs:385`, trap
365) and swrast cannot bind over this GBM (`DRI_DRI2` missing).  And a WebKit
PRIME fallback cannot help: `tools/bench/gpu/gbmprime.c` shows
`gbm_bo_get_handle_for_plane(0) = 0xFFFFFFFF` and `drmPrimeHandleToFD = -1` on the
pvr GBM (only the omapdrm nodes export).  The bounded follow-up
(`gbmprime2.c` + `ioctllog.c`) shows the allocated GBM buffer is a real DRI image
(no `CREATE_DUMB`) but the DDK gives it **no GEM handle**, so `PRIME_HANDLE_TO_FD`
fails — the DDK, not Mesa, is the wall.

**Constraint.**  The recommendation is a code change (a GBM/Mesa pvr backend or
the open stack), not a runtime knob — record this so no session
re-derives `WPE_*` attempts.  `powervr_sgx`'s SGX540 support status must be
re-checked before starting a port (it moves; check the repo's "What works"
table).  The two packages remain on the live root only; the next hd3 rebake must
add them, but Kumo will stay gray until the GBM/PRIME gap is closed.

**Evidence.**  Report 275 (§1 the runs, §2 the probe, §3 the alternatives);
`tools/bench/gpu/gbmplane.py`, `tools/bench/gpu/gbmprime.c` and
`tools/bench/gpu/softshim.c`; traps 365–367; report 268
(the GPU survey) and 269 §4d (dmabuf feedback needs a current Mesa); the engine
sources `AcceleratedSurface.cpp:306`, `DMABufBuffer.cpp:78`,
`WPEToplevel.cpp:622` (`WPE_BUFFER_FORMAT`), `WPEDisplay.cpp:690`
(`WPE_DRM_DEVICE`).

## 108. The long-term graphics route is the open `powervr_sgx` SGX540 port; keep the closed stack meanwhile (session 72)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 109. The SGX540 identity is measured, and the open tree already carries the 28-bit core class (session 73)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 110. Nothing goes upstream until it runs on the hardware (operator, session 73)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 111. Test the open SGX540 driver in a COPY of the tree with the closed DDK off (session 73)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 112. The SGX540 port's per-core values are ours and gated on `SINGLE_CONTEXT`; the DDK 1.8 drop is K (session 74)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 113. An instrument counts entries, not state; and a uAPI "pass" is not evidence until its fence is understood (session 75)

**Decision.**  When a hardware symptom has two opposite explanations that both
predict "the word is 0", the instrument must **count an event** rather than store
a state, and it must be **negative-controlled** before its zeros are believed.
Correspondingly, do not accept a uAPI subtest's pass/fail as evidence about the
microkernel until the fence it waits on is known, and prefer the driver's own
counters (`resets`) and the microkernel's own counters over a test binary's
verdict.

**Why.**  Session 74's kernel-CCB trace stored WO/RO at the timer test and at
`kick` entry, and every word read 0 for a job that "passed" — which is equally
consistent with *the event never reached `kick`* (doorbell closed) and *`kick`
ran, found `WO == RO`, and returned*.  A count of entries separates them, and on
silicon both counters stayed 0 through a whole job window, settling the first.
In the same boot the "passes" turned out to be the driver's own
`job_timeout_ms = 2000` firing at 2016806/2020499 µs: the test's syncobj is bound
to `drm_sched`'s finished fence, which the reset finishes **without** an error,
and `drm_syncobj_array_wait_timeout()` never inspects the error, so the expiry
returns 0 and prints `ok`.  Had the suite's verdict been trusted, the port would
have gone looking for a completion path for a dispatch that never happened.

**Constraint.**  The counter lives in free control-block words (0x3d/0x3e here)
gated on its own build flag, and the SGX545 serial image plus the un-instrumented
SGX540 build stay **byte-identical** so the revert is one flag
(`rootfs/powervr-sgx/0003-sgx540-kick-counter.patch`; with `UK_KICKLOG` unset the
same command reproduces `7056fc74…`).  A store at the top of the event entry is
**not** a valid instrument on this core — it faults (session 74) — so an entry
counter must ride after an existing read.  Register evidence still comes only
from inside the driver (trap 384).

**Evidence.**  Report 278 and `docs/captures/sgx540-ukernel-kick-counter-2026-11-26.txt`
(the run, its negative control, the timing figures); traps 388-391
(`1/1 passed` semantics, `consumed` after a reset, the build id in `dmesg`, and
hd3's missing `scp`).

**Added at the session's close, from the same day's evidence.**  Two further
rules, both earned by mistakes in this session:

1. **A differing constant is not a defect until it is compared with the
   vendor's *call sites*.**  Session 75 read `sgx540_regs.event_kick2 = 0x0ac0`
   against `pvrsgx_regs.h`'s `EVENT_KICK2 = 0x0ae8`, plus the init/job kicks
   going to different registers, and wrote it down as a sufficient cause of the
   stall.  The DDK's own kernel driver does exactly the same under
   `SGX_FEATURE_MULTI_EVENT_KICK`, and the header constant is another core's —
   retracted the same session with no boot spent (trap 392).  Reading a header
   is not the same as reading how it is used.
2. **A passing read-back is only as good as what it compares.**  The driver's
   `check_event_pds()` gate compares `EUR_CR_EVENT_OTHER_PDS_EXEC` with a value
   derived from our own heap layout — real evidence the write landed, none at all
   that the address means the right thing (trap 393).  Where both sides of a
   check come from the same assumption, say so, and compare the *derivation*
   against the vendor's instead.

3. **An instrument for a periodic event must be dynamic.**  A counter stored
   somewhere the host *samples* (a debugfs dump of static memory) cannot show a
   1 kHz event at all — however carefully it is placed.  Session 75's first
   instrument was of that shape and its zeros were read as "the task never ran",
   which happened to be the right answer for the wrong reason; the same
   instrument would have missed a running timer entirely.  `UK_TICKLOG` writes a
   value into the microkernel's own memory and the host compares two reads —
   that is the shape to copy.  (The static count of `kick` *entries* was still
   valid: it counted events, not time, trap 394.)

4. **A mask named in a GPL header is not evidence that the silicon holds it —
   and "it does not read back" is not a diagnosis until each bit is written
   alone.**  Session 74 added `EUR_CR_EVENT_PDS_ENABLE_SW_EVENT_MASK` (bit 14) to
   the driver's dispatch word and presented it as one of four corrections that
   made the microkernel start.  A per-bit write/read-back sweep shows the register
   does **not** implement that bit — it reads 0 even when written on its own, so
   it is absent rather than masked — and the constant is functionally identical
   to the value it replaced.  One `cat` would have saved the claim.  A single
   read cannot separate "absent" from "masked by a neighbour"; a per-bit sweep
   can, and it is a debugfs node away.
5. **Corollary for the fact sheet's tags:** a **C** measurement may contradict a
   **K** header, and when it does, the register attribution is the thing that is
   wrong, not necessarily the field.  `SW_EVENT` exists — in
   `EVENT_HOST_ENABLE`, not `EVENT_PDS_ENABLE`.  Record both, and do not "fix"
   the driver toward the header without the read-back.

Both are the same class as the report-271 lesson (log a syscall's arguments, not
its result): prefer the primary source's *use* over a plausible-looking number,
and prefer a counter you can read twice over a word you can only snapshot.

## 114. The panel gesture guard is TEMPORARY; the real fix is one line in catacomb, and llvmpipe is not a workaround for it (session 76)

The operator asked the right question: "you're going to simply disable the bottom
handle by setting it to 0 height, instead of fixing it so it can turn the
backlight on and off without wedging DSI?"  The answer is yes, for now, and the
record must say so plainly.

**What is applied:** `catacomb msg gesture-handle --height 0` at the end of
`/etc/catacomb/initrc` (md5 `56888215…`, previous kept as
`initrc.pre-gesture0`).  It stops the panel wedging during a bench session by
removing the double-tap sleep notch entirely.  **It costs a real feature** — the
gesture handle's window-cycle gestures — and it is a guard, not a repair.

**Where the defect actually is.**  Not in the kernel and not in rendering:

* `src/windows/mod.rs` `on_double_tap()` sends `set_display_status(false)` for a
  double-tap in the centre 20 % of the handle — by design, documented as
  "20% DPMS off";
* `src/input.rs:505` calls `set_display_status(true)` on **every** double-tap,
  with no check of the current state.

So a double-tap in the notch always does ON then OFF, and the measured pair was
34 ms apart.  The intended fix is one guarded line:

```rust
Some(TouchAction::DoubleTap) if !self.display_on => self.set_display_status(true),
```

Wake only when actually off.  Then the notch can only ever sleep, the ON→OFF
pair cannot happen, and every gesture keeps working.  It needs a catacomb
rebuild (r10009, same flow as r10003/r10008).

**What is NOT established, and must not be hand-waved.**  Tight ON→OFF pairs
over the IPC path (`catacomb msg dpms on; catacomb msg dpms off`, 20 iterations)
did **not** wedge the link — `NO_PACKET_SENT` stayed 0 throughout.  So "OFF too
soon after ON" is not by itself sufficient, and the in-gesture path differs from
the IPC path in a way not yet identified.  That difference is the real question,
and it is the same class as the reference OS's DSI resume path this port never
took.  **Do not record the guard as having fixed the wedge.**  (Because the
operator redirected the session to the GPU, this is parked by instruction, not
because it is solved.)

**llvmpipe is a separate, real improvement, not a workaround for this.**
Restoring it (session 76 addendum) took the desktop from softpipe to
`llvmpipe (LLVM 13.0.1, 128 bits)` — 4.3 ms vs 48.0 ms for a 1024×585
clear+finish — and the operator confirmed the desktop is snappier.  It did
**not** stop the blanking, which is what ruled out a rendering race and pointed
at the input path.  The hd3 flasher image still carries neither llvmpipe nor
`libLLVM-13`; the rebake must add both.

## 115. The vendor's microkernel is REFERENCE, never a deployment target — the open driver compiles its own (operator, session 76)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 116. Parse every control-block dump by word index, verify a new instrument by disassembling it, and give a self-clearing register a landing control (session 77)

**Decision.**  Three rules from one session, all instances of "the instrument
must be proven before its numbers are read":

1. **Parse every ctlblk dump by word index, never by eyeball.**  Dump rows are
   8 words; ctlblk word 0x2a is the **3rd** word of row 6 while 0x2c — the tick
   counter — is the **5th**.  The "tick = 1" readings of sessions 75–76 are
   misparse candidates precisely because word 0x2a reads 1 on every boot and
   sits two words away; a word-index parse of session 77's boots reads tick = 0
   every time, and with it **"the dispatch pass is the timer's" is withdrawn**.
2. **Verify a new instrument by disassembling the emitted image.**  The
   session's snapshot-store bug (`limm r5, #0x39` — bytes — where the comment
   says "word 0x39 → 0xe4"; `imae rD,rA,#imm,rB` is `rA*imm + rB` with **no**
   scaling) was found in one minute by reading `st.a.d r5, #0, r4`'s neighbours
   in `sgx-disasm` output, after two sessions of trusting the numeral.  The
   same read verified the new kick counter (`st.a.d r17, #63`) and the tick
   site (`st.a.d r17, #44`) before they were deployed.
3. **A self-clearing register's read-back is not evidence without a landing
   control.**  `EVENT_KICK`'s NOW bit read 0 in all 8 immediate post-write
   samples — and so did the same register around the **launch** kick, whose
   write demonstrably dispatches.  All-zeros is what a landing doorbell looks
   like on this silicon; without the control the job-kick zeros would have
   been read as "the doorbell never lands", which the launch control forbids.

**Constraint.**  The kick counter now lives on the `kick` entry's **first
instruction** at control-block word **0x3f** (free verified mechanically: no
`cores/sgx540.py` constant, no other `r17` access, no `st_sa(SA_SELF)` site
with `UK_REARM`/`UK_FRAMEPROF` off; `st.a.d r17, #63` assembles directly), and
its zero is negatively controlled by the entry counter's 2 in the same dump
(DECISIONS §113's rule).  The snapshot store stays broken until its limm is
fixed to `#{ENTRY_STATUS * 4}`; word 0x39 may not be cited until then.

**Evidence.**  Report 280 and `docs/captures/
sgx540-kick-entry-counter-2026-11-27.txt` (three boots in order: the kick
measurement, the doorbell control, the dispatch-register dump); traps 406–408.


## 117. The sgx540 entry takes the sgx545 command tables verbatim; every per-core register constant is settled against the 540 header or the vendor binary's write set (session 79)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 118. The whole DDK 1.8 drop is usable evidence — its microkernel source and its specification PDFs included (operator, session 80)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 119. The desktop is on llvmpipe because the closed pvr stack is blocked at modprobe — measure the renderer, never `map_files` (session 80)

**Decision.**  Record the live GL renderer by asking GL, or by reading
`/proc/<pid>/maps` **plus** a renderer string — never
`/proc/<pid>/map_files`.  `map_files` lists *attempted* `dlopen`s, so the closed
vendor userspace appears there even when it cannot initialise.

**Why.**  Session 80 told the operator the compositor was rendering on the
SGX540 through `libEGL_amber` → `pvr_dri.so` → `libGLESv2_PVR_MESA`, on the
strength of `map_files`.  The operator disagreed from the bench ("it's way
slower than it was on the GPU"), and measurement settled it:

```
/etc/modprobe.d/powervr-open.conf: install pvrsrvkm_omap4_sgx540_120 /bin/false
/etc/modprobe.d/powervr-sgx-opts.conf:  options powervr_sgx edm_init=1
lsmod: no pvrsrvkm            (trap 381)
pb-gbmsample /dev/dri/card1:   GL=llvmpipe (LLVM 13.0.1, 128 bits)
                               PVR:(Error): Couldn't connect to services
```

So the closed stack's userspace is present, gets mapped, tries to initialise,
and fails because the kernel side is blocked; the compositor falls back to
llvmpipe.  Both `pvr_dri.so` and `kms_swrast_dri.so` are mapped at once, which
is what makes `map_files`/`maps` alone misleading.

**Updated (session 89).**  The *mechanism* above stands unchanged — but the
premise ("the desktop is on llvmpipe because the closed stack is blocked") no
longer holds: the closed stack is unparked and the desktop is on the SGX540
(DECISIONS §140).  Note also that `pb-gbmsample`, the tool this section cites, is
**not installed on the current root**; the equivalent read today is
`/proc/<pid>/maps` **plus** the `epitaph: GL renderer …` line in
`/home/playbook/.local/state/tinydm.log`.  The rule the section exists for —
never infer a renderer from `map_files` — is unaffected.

**Evidence.**  `docs/sessions/session-80.md` (dead ends); the live
`pb-gbmsample` output; `tools/bench/egl/`.  Session-89 re-check:
`docs/sessions/session-89.md`.

## 120. `LASTKICK` is excluded — a flag is only a suspect on the kick that carries it; and one control-block word, one instrument (session 81)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 121. The render stall is in the STATE_LOAD records; bisect the stream with env-gated knobs, and batch variants per boot (session 81)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 122. The render stall is the MTE state EMIT (`MTE_EMIT` b17); diffing the DDK's own reference builder is the way to find a structural suspect (session 82)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 123. A GPU-side instrument must have a positive control on the same core path — and on this stack the client task classes are all downstream of the stall (session 83)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 124. A register field's POSITION is part of the per-core contract — derive it from the core's header, never share one constant (session 83)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 125. An instrument that changes the layout it is supposed to probe is not an instrument — and a bounded writer is a named defect (session 84)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 126. Time a failure with a real clock; a fault that ends the job early is masking what is underneath; and a readback must be able to see a write (session 84)

**Decision.**  Three rules from the session-84 continuation, each earned by a
measurement that would otherwise have been read wrong.

1. **Time every failure mode, not just its message.**  The page fault and the
   session-79 timeout are the *same* wall seen through different end conditions:
   coverage 4 KiB (fault not cleared) → **0.07 s** `page fault`; 24 KiB (cleared) →
   **2.05 s** `job timed out`.  The fault terminates the job almost immediately, so
   it has been **masking** the 2 s stall and cutting the measurement window 28×.
   **Clear the fault before any mid-hang sample.**  (It also explains sessions
   79–82: the fault was not absent, it was unreachable until the DMS_CTRL fix got
   the job far enough to make a memory access at all.)  And use `/proc/uptime` —
   the device's BusyBox `date` has no `%N`, and my first attempt with it reported
   "0 ms" for every run, which is exactly the kind of number that gets believed.
2. **A readback instrument must be shown able to see the event it measures.**
   The coverage range now reads back after the render, and the first version
   reported "0/16384 nonzero".  Two defects: `__clear_cache` on ARM is
   `cacheflush(2)`, which **cleans** as well as invalidates, so a read-time clean
   wrote the still-dirty pre-fill back over the GPU's data; and a zeroed range
   cannot distinguish "wrote zeros" from "never wrote".  Fixed by flushing the
   fill pattern to DRAM *before* the GPU runs and by counting
   untouched/zeroed/foreign.  The result — with the fault cleared, i.e. the
   configuration where the writer **succeeds**, the range is **16384 dwords, all
   untouched** — is still not evidence per §113/trap 430 (no validated GPU store
   into a client BO exists on this stack), but it is *directional*: the access
   deposits no data even when it succeeds, which is the shape of a **page-table
   walk**, not a mis-addressed store.  Say "directional", not "measured".
3. **A retraction is part of the record.**  I read "mapping `0x1000` makes the
   render done" as a result; it was a fence returning with the firmware
   momentarily down (`elapsed 0.04 s`, `firmware running: 0` right after — the
   trap-388/389 class).  On a clean boot the same mapping gives the identical
   fault.  The reading is withdrawn here, and the *shape* of the error is worth
   keeping: a suspiciously fast "success" on a GPU that resets is a fence, not a
   render.

**What was checked and excluded.**  `FIX_HW_BRN_31620` is in the SGX540 rev-120
block ("workaround in services"), our driver implements none of it, and its
constants match the fault's arithmetic exactly — a **4 MiB** page-table range
(`BRN31620_PT_ADDRESS_RANGE_SHIFT 22`), a dummy page at **offset `0x1000` in
every directory** (PDE 0/PTE 1), while the fault at `0x401000` is PDE 1/PTE 1.
It is nonetheless **not implicated**: mapping `0x1000` does not move the fault,
and covering the faulting page yields a walk that deposits nothing.  It stays
unimplemented and **unfalsified** — an MMU-writer candidate
(`docs/reference/sgx540-ddk18-facts.md` §6), not the cause.  Likewise
`BIF_FAULT`'s `SB` field (b4-8), added to the driver's fault message for one
module build, reads **`sb 0x00`** and does not narrow requestor bit 13.

**Constraint.**  Client-side plus one module build that was **reverted**
(`154bc398…` → `.pre-sb` `96368b07…`, file restored and md5-verified).  No
firmware, flash, media or RPMB change.  The live tool is `/tmp/frame-cover`
`756ffd30…`; production is unchanged.  Nothing goes upstream (§110).

**Evidence.**  Trap 434; capture "SESSION 84 CONTINUATION";
`docs/sessions/session-84.md` (the continuation section);
`eurasia_km/services4/srvkm/devices/sgx/mmu.c` (the BRN31620 block, its
constants and `BRN31620InvalidatePageTableEntry`); `sgxerrata.h:965` (the
rev-120 block); `sgx540defs.h:2828` (the `SB` field).

## 127. Read the driver's own coredump before building an instrument — and a valid PDE with an empty PTE is a different bug from a missing table (session 84)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 128. A measurement tool needs its own positive control before its zeros count — and in this address map, a number that matches is not a mechanism (session 84)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 130. An instrument that a later path re-writes cannot measure the earlier path — and the wall is confirmed unchanged on a validator-clean 2 s window (session 85)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 131. The state-copy PROGRAM BODY is excluded too — the vendor's own 540-compiled program does not wake the TE, so the remaining class is the task's ADMISSION to the USE pipe (session 85)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 129. A GPU reset wipes the control block — read a ctlblk instrument MID-HANG, or it reads the wipe; and `st.a.d r17,#N` is word N (session 85)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 132. When the hardware owns a dispatch, the µkernel has nothing to instrument — read the hardware's own status register (session 86)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 133. Validate a status register with an A/B before reading it as a trace — and a clock bit that goes the wrong way is a question, not a cause (session 86 continuation)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 134. Check whether we ALREADY HAVE a thing before reporting that upstream has it — and pin packaging, not prose (session 86; §134's first version was wrong and is corrected here in place)

**Decision.**  Two rules, both learned by getting them wrong in the first version of
report 284 the same evening.

**(a) A claim that an upstream "has X" must be preceded by a check that we do not
already have X.**  The cost of that check is one `md5sum`.

**(b) Read the packaging (APKBUILD / `configure.ac`), not the prose (README
TODO lists).**  Packaging records what is actually built and from which commit;
prose records intentions and is easy to over-read.

**What the first version claimed, and why both were wrong.**

*It claimed letux `letux/pvrsrvkm-1.8.869593` "contains the OMAP4 glue our port had
to hand-roll" and offered it as a find.*  It does contain it — and **so does our own
drop, byte for byte.**  Our `/home/psyden/Pdrive/GFX_Linux_DDK-master` reads
`PVRVERSION_BUILD 869593` / `"… sgxddk 18 1.8@869593"`, i.e. *the same build as the
letux branch name*.  Measured by git-blob SHA-1 over all 201 blobs in
`drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km`: **199 identical, 0 differing, 2
missing**, the two being `Makefile` and `build_KM.sh`.  `services4/system/omap4/
sysconfig.c` hashes `25eb83a3cf8c3eabc8feaecaf4b8e05f` on both sides.  And
`Makefile` is not an addition: it is an *older* variant of the one our 1.17 tree
already carries (`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/
Makefile`), which is the superset — it adds the `CONFIG_PVRSGX_*_ABI` selectors,
`pvr_linux_fence.o`, the `CONFIG_SGX_PB_*` modes and the
perf/recovery/profiling/pdump switches.  The branch also has **no `eurasia/` tree**,
so it does not build a microkernel; and its prebuilt `ukernel.bin` is the vendor
one already ruled out by trap 399 (operator direction, session 76).  I had also
written that `sysconfig.c` "independently confirms" our session-76 OCP gate — it is
the *same file*, so it confirms nothing independently.  **Net: nothing to import,
and `SYS_SGX_PDS_TIMER_FREQ` is local too — `omap4/sysconfig.h` defines it as
`(1000)`.**

*It claimed `maemo-leste/sgx-ddk-um` was "the same stack" on the strength of
`configure.ac`.*  Right conclusion, wrong evidence and wrong framing.  The operator
pointed at pvrports' TODO — "use latest pvr blobs, need to create shims for" — and
read it as "we are on old 1.8 blobs".  **Both readings were wrong, and the packaging
settles it:** pvrports' `sgx-ddk-um` APKBUILD is `pkgver=1.17.4948957` on `master`
(`_commit=94ea3944`) and on `edge` (`_commit=c7dbb0a0`), and §77 records that we
deploy **exactly the `edge` source** (`MightyM17/sgx-ddk-um c7dbb0a0…`, `ti443x`).
We are not "the same as maemo-leste" — we are the same as **pvrports edge**, because
that is the tarball we vendor.  **And the TODO means 1.17 is the practical ceiling
for the closed UM**, with newer blobs blocked on shims of the same class as the
`gcompat` shims §78 needed on our musl root.  So there is **no newer-blob stack to
adopt** — which is a stronger and more useful fact than the one the first version
asserted.

**The one find that survives, and it is worth having.**  `maemo-leste/sgx-ddk-um`
carries **`dbm/` as source** — the proprietary ~15 KB `libdbm` we could only fix
through `LD_PRELOAD` (`tools/bench/gpu/dbmfix.c`, report 271).  It still carries the
defect verbatim: `create_dumb_req.height = size; create_dumb_req.width = 1;
create_dumb_req.bpp = 8`, which `omap_gem_dumb_create()` rounds to an 8-byte pitch —
the 8× waste.  Patch it at source and **retire `dbmfix.so`, its exec wrapper and the
repointed `.desktop`.**

**Constraint.**  Host-side reading only: nothing built, deployed or booted; no bench
time.  Neither repository is copied into the tree — cite by path and line, as with
the QNX material and the local DDK drop (§112/§118).  Both are GPL-2/LGPL or
otherwise public, so no provenance problem.

**Why this is a DECISION and not just a report.**  It is the third instance in two
sessions of the same failure mode — a plausible-looking datum reported confidently
without a control: report 283's `PDS_PC_BASE` constant, session 86's
`VDM_CONTEXT_STORE_STATE` zeros, and now an in-repo file reported as a remote
discovery.  The control is cheap in every case (a read-back, an A/B arm, an
`md5sum`) and its absence is the error.

**Evidence.**  Report 284, revised; the SHA-1 blob comparison (199/0/2) and the
`Makefile` diff; `pvrports` `master` and `edge` `non-free/sgx-ddk-um/APKBUILD`;
`maemo-leste/sgx-ddk-um` @ `94ea3944` `dbm/dbm.c` and `ti443x/usr/lib` listing;
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/Makefile`.

## 135. Fix a defect where it lives when the source is obtainable — an `LD_PRELOAD` around a library is a holding pattern, and the A/B is what retires it (session 87)

**Decision.**  When a defect is inside a third-party library whose source is
available under a usable licence, patch the library.  Keep the `LD_PRELOAD`/shim
only as the revert and the control arm, and validate the source patch as an
**A/B against the unpatched build**, not against the shim.

**Why.**  The 8x dumb-buffer waste (`libdbm` asks for `width=1, height=<bytes>,
bpp=8`; omapdrm aligns the scanline pitch to 8, so a 1-pixel pitch becomes 8 and
every buffer is 8x too large) was worked around from session 70 with
`tools/bench/gpu/dbmfix.c`, an `LD_PRELOAD` on `ioctl`.  That was the right call
*then* — report 271 had the diagnosis and no source.  Report 284 found the source
(maemo-leste publishes `dbm/` under LGPL-2.1), and this session confirmed it **is
the library we ship**: the unit's `libdbm.so.1.17.4948957` exports exactly its 17
`dbm_*` symbols, carries its `dbm_helpers.c` string, and `configure.ac` pins the
same `ddk_version 1.17.4948957`.  So the defect is fixed where it is, and the shim
becomes the control arm.

**What the A/B measured.**  Both arms built by `tools/bench/gpu/build-libdbm.sh`
from committed sources — `dbm.c` patched, `dbm_stock.c` byte-identical to upstream
`94ea3944` (`8270fdf1…`) — each pushed with its md5 printed and each run with its
own library in place, through the library's own `dbm_buffer_create()` against
omapdrm, reading the kernel's own GEM total delta:

| requested | stock | patched |
|---|---|---|
| 2 457 600 B | 19 660 800 B (8.00x) | 2 457 600 B (1.00x) |
| 4 096 000 B | 32 768 000 B (8.00x) | 4 096 000 B (1.00x) |
| 1 048 576 B | 8 388 608 B (8.00x) | 1 048 576 B (1.00x) |

**The first attempt at this A/B was invalid** (trap 450): the shell copied the
patched library *before* the first run, so both arms read 1.00x.  The tell was a
null difference where a difference was predicted; printing each arm's md5 beside
its result is what caught it.

**Deployed the same session** with the operator's approval.  The first build had
**no SONAME** — upstream gets `libdbm.so.1` from libtool and a direct `-shared` link
does not, which would have let the loader record the *file name*;
`build-libdbm.sh` now passes `-Wl,-soname,libdbm.so.1`.  Verified after a reboot:
**zero** processes preload `dbmfix.so`, catacomb up and mapping the patched file,
panel `dpms On`, omapdrm GEM **7 700 480 B in 3 objects — identical to the shim's
result**, which is the correct outcome: the point is that the fix no longer depends
on an environment variable inherited from catacomb.

**Constraints.**  (a) `local/toolchains/armv7-eabihf` is **glibc** and its output
will not load on the unit's musl — build with `MUSL_CC`, and check `NEEDED` is
`libc.so`.  (b) Read sizes from the kernel's own record; the per-object debugfs
lines key on the GEM object *name*, not the caller's handle, so a before/after
**total** is the sound read.  (c) Nothing here bears on the render wall — omapdrm
is scan-out.

**Evidence.**  Report 285 (including its "DEPLOYED" section); trap 450;
`kernel/vendor/dbm-1.17.4948957/` (`dbm.c`, `dbm_stock.c`, `include/`, `config.h`);
`tools/bench/gpu/{build-libdbm.sh,dbmcheck.c}`; §104 and report 271 for the
original diagnosis and the shim.

## 136. A "policy" that rests on an instrument artefact is not a policy — re-check agent-written decisions against the vendor source (session 87, operator)

**Decision.**  When a recorded decision explains itself with a *measurement*, and
that measurement came from our own instrument rather than from the vendor's code,
treat the decision as unverified and re-check it before relying on it.  The
operator's instruction that prompted this: agent-written decisions should be
questioned with him, not inherited.

**The two instances, both found in one session.**

1. **§115's "the vendor binary is evidence, never a deployment target."**  The
   *conclusion* may still be right, but the reason it gives is weaker than the
   phrasing implies: our loader requires a `mkukfw` manifest header
   (`struct ukfw_header`, magic + entry-program list) and the vendor's
   `ukernel.bin` has no such header.  So deploying it is blocked by a **format**,
   not by a decision — which is a fact to be fixed or accepted, not a policy to be
   obeyed.  Recorded here so it is not cited as settled.

2. **Trap 396's "`EVENT_HOST_ENABLE` b29 proves init ran."**  **This was simply
   wrong, and it was wrong because the value it trusted was ours.**  The vendor
   writes **`SW_EVENT` only** to `EUR_CR_EVENT_HOST_ENABLE`
   (`sgxinit.c:3904,3917`; `SW_EVENT` = `0x4000`), so `0x0130 = 0x4000` is what a
   healthy boot reads and **b29 must be clear**.  The `0x20004000` the trap called
   "proof" came from an earlier revision of *our own* µkernel that ORed
   `EVENT_TIMER` into that register — which was withdrawn precisely because it
   stormed irq 147 to the kernel's 100 000 limit and disabled the line
   (`ukernel.py:1070-1080`).  So the trap's evidence was an artefact of a change
   we had already reverted, being read years later as a boot-health test.  A live
   idle `status` settles it: `0x0130 = 0x00004000`, `hostctl init 0x1`.

**Why this generalises.**  The project's instrument-heavy method means a
temporary probe can leave a *value* in the record that later reads like a
property of the hardware.  The test is: **did this number come from the vendor's
source, or from our own code?**  If the latter, it is evidence about us.

**Constraint.**  This does not license doubting measured bench results — those
carry boot counts and md5s.  It targets precisely the class of claim that names a
register value as ground truth without saying whose write produced it.

**Evidence.**  Trap 396 (corrected in place); report 286; the live idle `status`
(`EVENT_HOST_ENABLE 0x0130 0x00004000`, `hostctl init 0x1`);
`sgxinit.c:3904,3917`; `sgx540defs.h:2043`; `ukernel.py:1070-1080`.

## 137. §115's "never a deployment target" was about the BLOB — the vendor µkernel builds from source (session 87, operator)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 138. "Deploy the vendor µkernel" is a LAUNCH-CONTRACT project, not a file swap — and it is gated on PDS-input routing (session 88)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 139. An errata entry marked "workaround in uKernel" is not automatically ours to implement — read whether the vendor's own µkernel calls it (session 88)

**Archived (session 88).**  This section belongs to the open
`powervr_sgx` stack, which is parked; the full text is in
`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`.

## 140. The open `powervr_sgx` stack is PARKED; the closed stack is the active route again, and its history is archived out of the repo (operator, session 88)

**Decision.**  Stop work on the open `powervr_sgx` SGX540 port.  Return to the
**closed** PowerVR stack as the active graphics route, and move the entire
open-stack documentation run — **sessions 72/73–88, reports 276–297, the
`sgx540-*` captures and contradiction files, and the two SGX540 reference
factsheets** — out of the tracked tree into `local/open_powervr_sgx/`
(gitignored), with a one-page pointer in each canonical document.  The **code**
stays tracked (`rootfs/powervr-sgx/`, `tools/bench/gpu/`, the vendored DDK), so
the work is reproducible if it is ever resumed.

**Why.**  Two reasons, one measured and one about the project's shape.

* **Measured: the open stack did not produce a frame in 16 sessions, and its
  remaining path is a project with no guarantee.**  Nine explanation axes were
  closed by measurement (traps 416–460).  The wall is a register fact — the VDM
  never leaves the control stream in a stalling frame and `MTE_EMIT` b17 holds it
  there — and session 88 showed that the one experiment that could have separated
  "our µkernel is wrong" from "the design is wrong" is a **launch-contract
  project**, because both designs need a PDS-level dispatch layer this port does
  not have (reports 296/297).  The closed stack renders *today*: `pvrsrvkm`
  binds, catacomb composites on the SGX, and the desktop is validated on the
  panel (sessions 55/56).
* **Shape: the archive was dominating the documents every session reads.**  The
  open-stack material was ~1 MB of prose and supplied 37 of the last 45 traps,
  24 of the last 33 decisions, and 960 of ROADMAP's 1,184 lines.  A session
  opening this repo spent most of its reading budget on a parked axis.  The
  operator's framing: it "just bloats our repo and documentation".

**What was archived, and what was kept deliberately.**  Every removed section
keeps its **number** and title in place as a two-line stub pointing at the
archive, so `trap 447` or `§132` in an old note still resolves.  Sections and
traps that are **not** open-stack-specific were left in the canonical docs:
`§107` (the browser's GBM gap), `§119` (measure the renderer, never `map_files`),
`§135` (fix a defect where it lives), `§134`/`§136` (check what we already have;
a policy resting on our own instrument is unverified), `§113`/`§116`
(instrument rules), `§114` (the catacomb gesture guard), `§126` (time a failure),
and traps 449/450/452/453/456/458/459/460.

**What this does not decide.**  That the open stack is wrong — it is the better
long-term architecture (§107/§108 stand).  It decides what this project spends
its sessions on *now*.

**The first thing to measure on the closed route**, and it is the reason this is
not a retreat: the browser.  Report 275 showed WPE's blocker is
`gbm_bo_get_fd_for_plane` returning −1 — a **userspace GBM capability**, not the
render wall.  The closed stack's own tree exports PRIME handles (which is why the
desktop works), so the closed route is the one that can plausibly reach
WebKit/Kumo.  **netsurf is explicitly not a substitute** (operator: modern pages
do not load).

**Constraint — NO flash, but TWO blocks (corrected in session 89).**  Verified
against a module that loads today rather than inferred, which corrected an
earlier draft of this section:

* `/etc/modprobe.d/powervr-open.conf` is `install pvrsrvkm_omap4_sgx540_120
  /bin/false`; `/etc/modules` already lists the module, and `modprobe -n -v`
  prints exactly that override.  **This file is necessary but NOT sufficient.**
* **The DTB bootargs also carry `modprobe.blacklist=pvrsrvkm_omap4_sgx540_120`**
  (measured in session 89 on `/proc/cmdline`).  That suppresses the *alias*
  autoload udev would otherwise do from the DT node's `ti,omap4430-gpu`
  compatible, so with only the modprobe.d file removed the open `powervr_sgx`
  still wins `56000000.gpu` at 6.9 s and `pvrsrvkm` — loaded later by OpenRC's
  `/etc/init.d/modules` from `/etc/modules`, which bypasses the cmdline
  blacklist (trap 381) — arrives at ~28 s to a device already taken and sits at
  refcount 0.
* **The no-flash fix is to block the OPEN driver instead**, which reorders the
  race rather than the boot:
  `printf 'blacklist powervr_sgx\ninstall powervr_sgx /bin/false\n' >
  /etc/modprobe.d/powervr-closed.conf`, then `reboot -f`.  The device stays free
  until `/etc/modules` loads `pvrsrvkm` by exact name, and it binds
  (`pvrsrvkm 56000000.gpu: Enabling quirks 00000001`, `[drm] Initialized pvr
  1.17.4948957 …`).  Rollback is deleting that file and restoring
  `powervr-open.conf`.
* The installed `pvrsrvkm_omap4_sgx540_120.ko` is **ABI-identical to the running
  kernel**: `module_layout` is `0x4b198d2a` on both it and the live
  `powervr_sgx.ko`, and **77/77** shared versioned symbols are CRC-equal.  It is
  self-contained (`readelf` shows 0 `pvr*`/`pvrsgx` imports and its own
  `init_module`/`drm_dev_alloc`).
* **`CONFIG_SGX` is not a built-in core the module links against.**  It is the
  Makefile switch that *builds* `pvrsrvkm_*.ko` (`always-y += pvr` in
  `drivers/gpu/drm/pvrsgx/Makefile`), so a kernel with `# CONFIG_SGX is not set`
  runs the module perfectly well — and `System.map` having no `pvrsrv` symbol is
  correct for a module-only design, not evidence of a missing core.

**Therefore unpark = delete `/etc/modprobe.d/powervr-open.conf`, add
`/etc/modprobe.d/powervr-closed.conf`, and `reboot -f`; rollback is the reverse.**
No bootrom session, no CRC change, no flash.  Everything else about writes is
unchanged (SAFETY.md).

**Result (measured, session 89).**  The closed stack came up and **renders**: the
three desktop clients map `pvr_dri.so` + `libGLESv2_PVR_MESA` with **no**
`swrast`/`llvmpipe`/`softpipe`, `epitaph` reports `GL renderer "PowerVR SGX 540",
version "OpenGL ES 2.0 build 1.17@4948957"`, a full 1024×585 frame draws in
**0.4–1.4 ms** (`render=`), `PVR_K:(Error)` count is **0**, GEM is 15 objects /
31.5 MiB with the largest object one frame (2 457 600 B, i.e. the dbm pitch fix
holds), and the panel is `connected`/`On` with 0 DSI errors.  The desktop is off
llvmpipe.

**The browser is NOT fixed by this, and the gap is in the CLOSED stack too**
(corrects §140's premise that the closed route "can plausibly reach WebKit"):
re-running report 275's probes against the closed nodes reproduces its result
exactly — `renderD129` `plane_count=1`, `gbm_bo_get_fd_for_plane=-1`,
`gbm_bo_get_fd=-1`, `gbm_bo_get_handle_for_plane=0xFFFFFFFF`,
`drmPrimeHandleToFD=-1`; `card1` cannot create a buffer at all
(`PVRDRIPlaneCreate: Cannot create display buffer without a display device`).
So the −1 is a property of the **closed DDK's** pvr GBM, not of the open port —
the desktop works only because libdbm takes the dumb-buffer/PRIME path instead.
**Evidence.**  `local/open_powervr_sgx/README.md` (the archive's own account);
reports 296/297 (why the last path is a project); reports 275/276 (the browser
gap and the closed-vs-open comparison); `docs/contradictions/
sgx540-cache-ctrl-breaks-dispatch.md` (archived, the one unresolved open-stack
contradiction); the live unit: `CONFIG_DRM_POWERVR_SGX=m`, no `CONFIG_SGX`,
`/etc/modprobe.d/powervr-open.conf` = `install pvrsrvkm_omap4_sgx540_120
/bin/false`.

## 141. The 1.17 pvrports userspace IS a legitimate patch target; the DDK 1.8 drop is not the code we run (operator, session 89)

**Decision.**  Patching the **closed userspace we actually ship** —
`sgx-ddk-um` 1.17.4948957 from `MightyM17/sgx-ddk-um` (`pvrports`), plus
`mesa-pvr-dri-classic` 21.3.9 — is an allowed and preferred route, including
binary-level work on the stripped `libpvr_dri_support.so`.  What is **not** a
target is the decade-old **DDK 1.8** drop
(`/home/psyden/Pdrive/GFX_Linux_DDK-master`): it is not the code the unit runs.

**Why this needs recording.**  Session 89 wrote "do not patch the vendor blob"
into HANDOFF/ROADMAP as though it were the operator's instruction.  It was not —
it was the session's own inference, and the operator corrected it while asking
for an app-wide fix in preference to a WebKit-only one ("it would be good if we
could patch it (the 1.17 one from pvrports, not using the 1.8 DDK obviously)").
A future session reading the old text would have discarded the most promising
route.

**What the route means concretely.**  Session 89 measured that the pvr DRM
driver had **no** GEM/dumb/PRIME at all (trap 464) and added them, which made
`card1` exportable but left `renderD129` unchanged: on a render node the DDK
refuses every non-`RENDERING` usage
(`PVRDRIPlaneCreate: Cannot create display buffer without a display device`) and
`RENDERING` allocates device memory whose handle getters return −1.  Making the
**render** node exportable is therefore a DDK-userspace change — allowed by this
decision — not a WebKit change.

**Constraint.**  Unchanged elsewhere: the NVRAM/MCT/RPMB rules (`SAFETY.md`)
still apply, and the open `powervr_sgx` stack stays parked (§140).

**Evidence.**  Operator statement, session 89 (quoted above); the shipped package
pins `MightyM17/sgx-ddk-um` `c7dbb0a08424a4fb1c034444b00f10781c4e7108`
(sha512 verified against `local/work/pvrports/non-free/sgx-ddk-um/APKBUILD`);
`kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`; trap 464.

## 142. The DDK userspace is not the lever for the render node — the render-node buffer is a Mesa `gbm_dri` routing problem, and the DDK's type-3 gate is deliberate (session 90)

**Decision.**  Do **not** patch the PowerVR DDK userspace
(`libpvr_dri_support.so`) to make a pvr render node export a buffer.  The fix
belongs one layer up, in Mesa's `gbm_dri` backend, and it is **implemented,
built and installed**.  §141's permission to patch the 1.17 pvrports userspace
stands — this session used it, in the `mesa-pvr-dri-classic` package — but the
DDK blob itself is the wrong target for *this* problem.

**Why — three measurements, in order.**

1. **DRM core refuses dumb buffers on every render node.**  `CREATE_DUMB` and
   `MAP_DUMB` return `-EACCES` for a render client because
   `DRM_IOCTL_MODE_CREATE_DUMB` is declared without `DRM_RENDER_ALLOW` (the
   PRIME ioctls carry it).  Measured on `renderD129` (pvr) **and**
   `renderD128` (omapdrm, the control) — so it is policy, not a driver defect,
   and no userspace change can lift it.
2. **The DDK does not use dbm on a pvr render node, deliberately.**
   `PVRDRIGetDeviceTypeFromFd` returns **3** for a pvr render node (`card1`→2,
   `renderD129`→3, `renderD128`→2).  The disassembly at the decision is
   `strcmp(driver_name, "pvr")` → `moveq r4,#3` (match) / `movne r4,#2`
   (differ), and the type-3 branch at `55f8` sets `primary_fd = -1` and **skips
   `dbm_device_create`** entirely — so that screen has no dbm device and
   `PVRDRIBufferCreate` falls through to `PVRSRVAllocDeviceMem`, which returns
   no exportable handle.  A trace inside libdbm confirms it: `dbm_device_create`
   fires for `card1` and **never** for `renderD129`.
3. **Patching the type gate is actively harmful.**  Changing the `moveq` arm to
   2 collapses both arms (`match` and `differ` become the same value); `card1`
   still *reports* 2 because its name differs, but the library then
   **segfaults** at `glEGLImageTargetTexture2DOES` where the stock one
   completes.  Measured, and reverted.

**What was done instead, and it works.**  `gbm_dri` opens the matching
**primary** node once (`dri->primary_fd`), allocates dumb buffers through it
(which is exactly what libdbm already does for the desktop), skips `map_dumb`
on that path (the pvr driver installs its own `PVRMMap`, which cannot serve
dumb objects), and PRIME-exports/destroys the handle through the fd that owns
it.  A `RENDERING`-only request is diverted to this path; `SCANOUT`/`CURSOR`/
`RENDERING|SCANOUT` keep the DDK's DRI-image path, so the compositor is
untouched.  Three `libdbm` defects had to be fixed alongside it (driver-name
whitelist, `bpp=8` request, wrong fd in `cpu_access_prepare`).

**Measured result.**  `renderD129` `gbm_bo_create(RENDERING)` →
`fd_for_plane0=6, gbm_bo_get_fd=7`; **exactly 1.000×** at 1024×600
(2 457 600 B) and 1024×515 (2 109 440 B).  The full WebKit sequence —
`gbm_bo_get_fd_for_plane` → `eglCreateImage(EGL_LINUX_DMA_BUF_EXT)` →
`glEGLImageTargetTexture2DOES` → complete FBO → clear — passes **3/3** with the
installed libraries and no `LD_LIBRARY_PATH`.  The desktop is unregressed
(0 `PVR_K` errors, all three clients on dev 129, a fresh client still renders).

**Constraint — a deployment rule learned the hard way.**  `libgbm` and
`libEGL_amber` are a **struct-ABI pair**: `platform_drm.c` compiles
`struct gbm_dri_device`/`gbm_dri_bo`, so adding a field to one and leaving the
other in place segfaults in `eglInitialize`.  Install the package, never a
single file.  Likewise a library *override* must carry the name the loader
looks up — `libdbm.so.1` by SONAME, `libpvr_dri_support.so` as the bare name
`pvr_dri.so` `dlopen`s — or it is silently ignored and a working patch looks
inert.

**Evidence.**  `docs/sessions/session-90.md`;
`local/work/nura/pmaports/main/mesa-pvr-dri-classic/0002-gbm-dumb-buffer-on-render-node.patch`;
`kernel/vendor/dbm-1.17.4948957/dbm.c` and `kernel/vendor/README.md`;
`tools/bench/gpu/{pvr-import-dumb,pvr-import-stages,pvr-wpe-path,pvr-egl-formats}.py`
and that directory's `README.md`; STATE.md's Mesa row.

## 143. The Kumo NULL source sync is an unvalidated handle in the DDK userspace — the fix goes at the *producer*, not at WPE and not first in the KM (session 92)

**Decision.**  The remaining Kumo fault is a `PVRSRV_CLIENT_SYNC_INFO` whose
`hKernelSyncInfo` is 0 being placed in the render surface's source-sync list.  The
fix belongs in the **producer**, the DDK GLES `AttachTextureDependency` (1.8
name; the 1.17 binary is stripped), at `0xba80` in
`libGLESv2_PVR_MESA.so.1.17.4948957`: do not store a
zero-handle sync info and do not increment the count for it.  §141's permission
to patch the 1.17 pvrports userspace applies; the package ships **blobs only**, so
this is a binary patch.  The consumer guard in `libsrv_um` `SGXKickTA`
(`0xb2f2`) is the fallback if the producer guard proves insufficient.  The KM
`PVRSRVMapDmaBufBW` batching fix is a **companion**, not the substitute.

**Why — the source read, which overturned the previous hypothesis.**

* **WPE is not the producer.**  `AcceleratedSurface::RenderTargetShareableBuffer::
  sync()` calls `fence->clientWait()` when `exportFD()` returns nothing, and
  `willRenderFrame()` only `serverWait()`s when `importFD()` succeeded.  The
  "fence counted while `createExportable()`/`importFD()` failed" hypothesis that
  three sessions of inference produced is **disproved** by the source.
* **The producer stores unchecked.**  Shipped `libGLESv2_PVR_MESA` `0xba80`
  de-duplicates on `[entry + 20]` (= `hKernelSyncInfo`), caps at 32, `str`s the
  sync info and `str`s the count — no branch rejects a zero handle.
* **The consumer copies unchecked.**  Shipped `libsrv_um` `SGXKickTA` `0xb2f2`
  does `ldr r1, [r1, #20]` into `sCCBKick.ahSrcKernelSyncInfo[i]` and writes the
  count at `0xb31a`.
* **Why the producer, not the consumer.**  A consumer clamp fixes this kick; the
  producer guard restores the invariant that `ui32NumSrcSyncs` counts usable
  entries, which every other reader of the list depends on.  Trap 477.
* **Why not WPE.**  Every render target — including `RenderTargetSHMImage` —
  creates and imports fences, so a "disable dmabuf" build removes the buffer and
  not the dependency.

**Constraint.**  Unchanged elsewhere: NVRAM/MCT/RPMB (`SAFETY.md`), the parked
open `powervr_sgx` stack (§140), and the DDK's type-3 gate (§142 — deliberate
design, do not force it).  The current `.so` files must be kept so the revert is
a copy-back, and `card1` must be re-checked to render after the patch (trap 467's
matched-arms rule).

**Carried out in the same session, and the result.**  The guard was implemented,
deployed and run.  `tools/bench/gpu/gles2-srcsync-guard.py` writes 12 bytes at
`0xba88..0xba93` (`ldr r6,[r1,#20]` moved up, plus `cbz r6, baa4`), moving
`ldr r5`/`add r2`/`cbz r5`/`movs r3` down into the bytes the redundant
`b.n ba98` and the loop's relocated guard freed.  The de-dup loop at
`ba94..baa2` and the store path at `baaa..bac8` are untouched.  Stock
`ce00fb37…` -> patched **`5727eaa7…`**; the stock file is on the unit as
`…so.1.17.4948957.stock-s92` and `--undo` round-trips byte-identically.

**Measured:** **no handle error of any kind** across two full Kumo runs (no 149,
150 or 151, no `SGXKickSubmit` failure) and the desktop is unregressed (SGX540,
0 `PVR_K:(Error)`).  **The page still does not composite**, and the wedge changed
form: `catacomb` now **spins** (`wchan` 0, ~39 % of a core) in `ioctl` on
`renderD129` with command `0x401c6440` = `DRM_IOWR(DRM_COMMAND_BASE+0,
PVRSRV_BRIDGE_PACKAGE)` returning `0xb` EAGAIN, with 0 `PVR_K` and 0 DSI errors.
So this decision closed the source-sync defect and moved the fault to a **busy
bridge retry** — a new question, recorded in STATE/HANDOFF/ROADMAP.

**A tooling rule this produced.**  Two earlier drafts of the patch were wrong:
one deleted the de-dup loop's `cmp`/`beq` as "slack", and one dropped
`cbz r5, bac6` as redundant with the loop's own compare — it is not, because the
loop reads `array[0]` *before* its first compare, so an empty array would be
read out of bounds.  The tool now refuses to write unless its output
disassembles, with the project toolchain's objdump, to the documented listing,
**and** its control-flow model over seven input classes shows only the
zero-handle cases change.  Do not hand-edit around it.

**Evidence.**  `docs/reports/298-kumo-srcsync-source-read-2026-12-07.md` (the
instruction sequences, the measured offsets and §10 the patch and its result);
`docs/captures/kumo-srcsync-guard-run-2026-12-07.txt`; `docs/sessions/session-92.md`;
`tools/bench/gpu/gles2-srcsync-guard.py`; the shipped binaries disassembled with
`local/toolchains/armv7-eabihf/bin/arm-linux-objdump -M force-thumb`; the shipped
1.17 KM source at `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/
eurasia_km/` (`bridged_pvr_bridge.c:1584`, `handle.h:536`); the WPE 2.54.3 source
`AcceleratedSurface.cpp`.

## 144. The Kumo wedge is a wait on a GPU event object that is never signalled — it is not a bridge command returning EAGAIN (session 93)

**Decision.**  Treat the remaining Kumo fault as **a fence the kick never
signals**, not as a bridge command whose resource is exhausted and not as an
ioctl returning `EAGAIN`.  The next measurement is a **post-return** record of
the compositor's `SGX_DOKICK` (did it get refused, with what `eError`) plus the
identity of the event object it waits on — not another sweep of bridge ids.

**Why — three things measured, and one corrected.**

1. **The command is `PVRSRV_BRIDGE_EVENT_OBJECT_WAIT` (index 73).**  Kumo
   fetched the page, then `catacomb` **blocked** (`state=S`, 0 CPU ticks over
   seconds) with all six kumo/WPE processes frozen.  The in-flight
   `PVRSRV_BRIDGE_PACKAGE` decodes (`ui32BridgeID = 0xc01c6749`, `_IOC_NR` 73)
   to `EVENT_OBJECT_WAIT`, `hParamIn` 4 bytes (`hOSEventKM`), and its OUT
   `eError` is **9 (`PVRSRV_ERROR_TIMEOUT`)**.  `PVRSRVEventObjectWaitBW` →
   `OSEventObjectWaitKM` → `LinuxEventObjectWait(handle, 100/2000 ms)`
   (`event.c:379`) returns `TIMEOUT` when the event-object timestamp never
   advances, so the client is retrying a fence that is never signalled.
2. **The bridge ioctl cannot return `0xb`/EAGAIN.**  `BridgedDispatchKM`
   (`bridged_pvr_bridge.c:4907`) stores the handler's result in the OUT
   `eError`, then sets `err = 0` (line 5050) before returning; only a
   pre-dispatch rejection is negative, and a positive value is impossible.  A
   healthy GL client made 1081 bridge ioctls, **all `ret=0`**.  `-EAGAIN` occurs
   in exactly one place in the whole KM — `PVRMMap` (`mmap.c:1156`), the `.mmap`
   fop.  And `/proc/PID/syscall` prints arguments only (`fs/proc/base.c:673`),
   so no return code ever came from it.
3. **`0xb` is not RETRY.**  In `PVRSRV_ERROR` (`include4/servicesext.h`) ordinal
   **11** is `INVALID_SWAPINTERVAL` and `RETRY` is **24**; there is no EAGAIN
   ordinal.  The session-92 "returning `0xb` (EAGAIN)" is therefore an `errno`
   or a tooling artefact, not a bridge result.

**Constraint.**  Unchanged: the guard (`libGLESv2_PVR_MESA` `5727eaa7…`) stays;
NVRAM/MCT/RPMB (`SAFETY.md`); the parked open stack (§140); the DDK type-3 gate
(§142); §141's permission to patch the 1.17 pvrports userspace.  `reboot -f`
clears the wedge; **closing Kumo never does** (trap 472).

**Open, and what would close it.**  Whether catacomb's `SGX_DOKICK` before the
block was refused — the live probe read the OUT mid-flight, which is the
previous call's result, so that is not proven.  *Settle with:* an `LD_PRELOAD`
`ioctl` logger in the client (it can read OUT after `ioctl()` returns; it cannot
be injected into a running `catacomb`, so a boot-time preload is needed), or a
pid-gated `SGXDoKickBW` `PVR_DPF`; and a pid-gated `PVR_DPF` in
`LinuxEventObjectWait` printing `(handle, timestamp, timeout)` to name the stuck
object and its owner.

**Evidence.**  `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt` (the
full capture); `docs/sessions/session-93.md`; trap 479; the tools
`tools/bench/gpu/{pvr-bridge-probe.py,pvr-bridge-ids.sh,pvrbridgelog.c,
pvrclear.c}` and that directory's `README.md`; the shipped KM source at
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`
(`bridged_pvr_bridge.c:3822,4907,5050`, `event.c:379`, `osfunc.c:3206`,
`power.c:204`, `mmap.c:1156`).

## 145. The desktop UI moves to Cheip OS; the Kumo/SGX render line is parked (operator, session 93)

**Decision.**  The next session works on **replacing catacomb with the shell from
Cheip OS** (`cheipstudio-cmyk/cheip-os`, GPL-3.0-or-later) — a Rust + Slint
shell on mainline Linux and Nura/postmarketOS.  The Kumo/WebKit-on-SGX
investigation (sessions 88–93) is **parked**: no further bench time on it until
the new UI is up.

**Why the operator made it.**  The browser was the last open item and it is not
converging: five sessions produced a guard, a named bridge command and three
intermittent wedge states, and the answer so far is "a kick that succeeds does
not advance the fence the compositor waits on".  The operator's framing is that
the desktop is what they wanted, and catacomb's UI is not it.

**Why this is not a repeat of §140 (and not a contradiction of it).**  §140
parked the *open* `powervr_sgx` port because it could not produce a frame; this
parks the *Kumo-on-closed-driver* line and changes the **UI stack**, which is a
different layer.  The closed driver, the Mesa/`gbm_dri` work and the GLES guard
all stay in place and are all still live (0 `PVR_K` errors, desktop on the
SGX540).

**Why it is expected to work where catacomb does not — structural, not SoC
specific.**  Cheip's shell draws through Slint's `i-slint-backend-linuxkms`:
**direct DRM/KMS, no compositor**, with a FemtoVG then software fallback
(`system/cheip-session`).  Every fault this project has chased since session 88
lives on the Wayland client path — `PVRDRIGetDeviceTypeFromFd` returning 3, the
`gbm_bo_get_fd_for_plane` −1, `EVENT_OBJECT_WAIT` on a fence that never
advances, and the SGX IRQ storm — and **linuxkms never enters that path**.  The
unit's `card0`/`renderD128` is `omapdrm`, which already does dumb-buffer
scanout (report 271).

**What the project is, from its own tree (not recalled).**  Not an
msm8x26-only project: `devices/` holds the Lumia 735 (MSM8926, `ready`), the
Galaxy S4 (APQ8064 — its note says *"the shell runs on plain KMS
(linuxkms-skia-opengl): the Lumia MDP backends write MSM8226 registers that do
not exist on this SoC"*), the Yoga Tab 3 (MSM8909 on the stock
`linux-postmarketos-qcom-msm8916` kernel) and the Motorola Backflip (**ARMv6,
no NEON, 256 MB, GLES 1.1, no KMS at all** — and the shell runs, minus `gpu`).
The shell has **no device checks**; differences live in `devices/<codename>/`.
It ships as `cheip-shell` + `postmarketos-ui-cheip` in pmaports, which is the
same packaging world as our `local/work/nura/pmaports`.

**Constraints, unchanged.**  NVRAM/MCT/RPMB (`SAFETY.md`); one variable per
boot; **do not stop `tinydm` without asking** (trap 353) and do not close a pvr
client (trap 472).  The first run of the shell must be **out-of-session** (a
spare VT) so a failed first frame cannot leave the unit with no desktop, and
catacomb stays installed and revertible until Cheip runs.

**Evidence.**  `docs/reports/299-cheip-os-ui-route-2026-12-08.md`; ROADMAP
7a-cheip; the upstream tree read on 2026-12-08: `docs/ARCHITECTURE.md`,
`docs/PORTING.md`, `docs/OTA.md`, `shell/Cargo.toml`, `.github/workflows/
release.yml`, and the four `devices/*/device.json`.

---

## 146. Cheip OS is the desktop session: three settings, the SGX renderer, and catacomb removed (session 94)

**Decision.**  The desktop session is **Cheip OS**, launched by `tinydm` from
`/usr/share/wayland-sessions/cheip.desktop` → our launcher
`/usr/local/bin/cheip-playbook-session` → the cross-built `/usr/bin/cheip-shell`.
The launcher pins exactly three settings and leaves everything else to the
upstream launcher:

* **`SLINT_BACKEND=linuxkms-software`** — the **software** renderer, and this is a
  measurement, not a fallback.  On the SGX540 the FemtoVG GL path renders this UI
  at **3 fps** using ~12 % of one core (it is *waiting*, not computing); the CPU
  raster of the same scene does **30 fps**.  Measured cause
  (`tools/bench/gpu/pvr-gles-bench.c`): per-draw-call cost in the closed DDK is
  ~**0.16 ms** (400 draws over a bound VBO = 63 ms; the same geometry in one draw
  = 0.1 ms) while fill rate is fine (12.3 Mpix of blended overdraw in 5 ms).
  FemtoVG emits one draw per path — **two** for every antialiased path, plus 2x16
  uniform uploads and ~6 state changes — so a few hundred UI elements cost
  ~0.3 s/frame.  The GPU path is still available by exporting
  `SLINT_BACKEND=linuxkms-femtovg`, and a *batching* GL renderer (Skia via
  `--features device-skia`) is the way back to the GPU.
* **`SLINT_DRM_FLIP=1`** — force double-buffered page flips.  omapdrm implements
  `drm_framebuffer_funcs.dirty` (`omap_framebuffer_dirty` → `omap_crtc_flush`),
  so `DIRTYFB` succeeds and the software path would otherwise render *in place*
  into the buffer being scanned out — measured as tearing on the panel.
* **`SLINT_SCALE_FACTOR=1.0`** — **not a fractional scale.**  Slint's femtovg
  path passes femtovg's canvas dpi as `window.scale_factor().ceil()`
  (`i-slint-renderer-femtovg/lib.rs`); a fractional scale gives femtovg the wrong
  pixel grid and its AA fringes land wrong, damaging small text and icon
  outlines.  1.0 is the only clean value on the GL path and gives the full
  1024x600 logical screen, which the operator prefers.  **(This mechanism is
  inferred:** the artifact was seen damaged at 1.0 as well as 1.5 — see
  `7a-cheip-gl`, so it is *not* confirmed as the whole story. **)**

**The GPU was tried and measured out, for this renderer.**  The operator's
principle stands — "rendering should always be on the GPU, otherwise it is
wasteful" — but on this unit the *particular* GL renderer is the wrong tool:
FemtoVG issues one draw per path and the closed DDK charges ~0.16 ms per draw, so
the GPU path runs at **3 fps at 12 % CPU** while the CPU raster runs at **30 fps**.
The GPU is not slow (fill rate is excellent); the per-call cost is.  The route
back to the GPU is a **batching** renderer — Skia's Ganesh batches geometry into
few draws — which is ROADMAP `7a-cheip-renderer`.

**catacomb is removed.**  Operator: "get rid of catacomb for cleanliness, i don't
see any need to keep it."  `catacomb`, `epitaph`, `tabula` and
`postmarketos-ui-catacomb(-openrc)` are uninstalled; their APKs are kept in
`/root/retired-s94/` and the local package tree, so a reinstall is one command.

**Why removing it was nearly a mistake, and the general rule.**  `tinydm` is a
**dependency of `postmarketos-ui-catacomb`**, so `apk del` took the session
manager with it and the unit booted with **no session at all**.  It was
reinstalled from the host's pmbootstrap APK cache (the unit had lost DNS), and
the reinstall **reset `/etc/conf.d/tinydm`**, putting `AUTOLOGIN_UID` back to
the commented default 1000 (`playbook` is 10000) so `tinydm` refused to start
("unable to find user with uid 1000").  **Before removing a package, read its
reverse dependencies; after reinstalling one, re-check its config file.**

**Open, and the next step.**  The GL renderer **damages small glyphs and icons**
(the lock icon on the lock screen; the same content is correct under the software
renderer).  It is `trap 350`'s class, seen on the catacomb GPU desktop too.
**The driver and every one of our patches are exonerated by measurement:** stock
`libGLESv2`, stock `libdbm`, the stock Mesa pair, a **full `mesa-pvr-dri-classic`
rebuild with our `0002` patch removed**, and the **stock `pvrsrvkm` module** all
give the same damage (and GL still works with the stock module — Cheip does not
need our GEM/dumb/PRIME patch).  The driver's own GL paths are faithful: full
texture upload, atlas sub-rectangle writes, and filtered sampling at identity,
half/quarter-texel offsets and 2x magnification all pass against CPU references
(`tools/bench/gpu/pvr-gles-{upload,atlas,filter}.c`); `sgx-ddk-um` provably
ships no patches.  **Root cause found:** `i-slint-renderer-femtovg` passes
femtovg's canvas dpi as `scale_factor().ceil()`, so a **fractional scale** gives
femtovg the wrong pixel grid and its AA fringes land wrong.  **Fixed** by
pinning `SLINT_SCALE_FACTOR=1.0` in the launcher; the operator confirmed the
lock icon is clean there and prefers the scale.  See ROADMAP `7a-cheip-gl`.

**Constraints, unchanged.**  NVRAM/MCT/RPMB (`SAFETY.md`); one variable per boot;
do not stop `tinydm` without asking (trap 353).  A compositor switch over a live
DSI link can wedge the panel, so each renderer comparison is one switch per boot
where possible.

**Evidence.**  `docs/sessions/session-94.md`; `rootfs/cheip/` (the launcher,
build script, desktop entry, udev rule, runtime-dir service); the EGL config
table and the two probes under `tools/bench/gpu/`; the CPU/IRQ measurement
above; the operator's panel observations at each step.

---

## 147. Session 95 works the GPU from the bottom up, and turns the port into something upstreamable (operator, session 94 close)

**Decision.**  The next session has two halves, in this order:

1. **GPU rendering, from the bottom up** — not by changing the UI again.
2. **A clean port**: inventory the kernel patch by purpose, split out the
   bring-up instrumentation, and shape it for upstream — which is also the
   precondition for the operator's suggestion of returning to bare Linux 7.3.3
   and a fresh postmarketOS build.

**Why this order.**  Session 94 ended with the renderer question *measured and
inverted*: the software renderer does 30 fps and the FemtoVG GL path 3 fps,
because the closed DDK charges ~0.16 ms per draw call and femtovg emits one draw
per path (DECISIONS §146, trap 485a).  So "make the GPU fast" is a real
engineering question with an unknown answer, not a configuration change.  Two
things follow:

* **The renderer must be decided by measurement before any heavy build.**  A
  Skia (`device-skia`) build is the candidate because it batches, but it is
  expensive (skia-safe, clang, libstdc++ for armv7) and the premise has not been
  tested: if a realistic batched draw sequence still costs ~0.16 ms/draw on this
  DDK, no renderer change helps and the honest answer is to keep software.
  Hence step 0 of `docs/sessions/session-95.md` is a benchmark extension, and the
  anomaly it already printed — `SGXKickTA: TA went out of Mem and SPM occurred`
  on a trivial workload — is the concrete lead.
* **A from-scratch rebuild must come after the inventory, not instead of it.**
  The knowledge of which of the patch's 67 files are essential exists only in
  the tree as it is now (the DTS, the six new drivers, the generic driver fixes
  vs the `pb_event` instrumentation and board hacks).  Rebuilding first would
  throw that classification away and re-derive it at the cost of flash cycles.

**Why a clean port is worth doing at all.**  The operator's reason is upstreaming,
and `local/work/cheip-os/docs/PORTING.md` gives the target shape: a device is a
`devices/<codename>/` folder of numbered kernel patches with headers, a
`device.json`, and anything device-specific — while the shell itself must never
contain device checks.  Our tree is the opposite shape today (one 316 KB patch),
and much of it is instrumentation that must never ship upstream.

**Constraints.**  Everything in `SAFETY.md`; one variable per boot; **do not
stop `tinydm` without asking** (trap 353); a from-scratch boot is a flash cycle
with hd3 `5d3eac8f…` as the way back.  **Restore the GEM kernel module**
(`…ko.keep-s94-gem`, `1b561565…`) before any Kumo work — the unit is on vendor
stock at the session-94 close.

**Evidence.**  `docs/sessions/session-95.md` (the brief); session 94's
measurements (`tools/bench/gpu/pvr-gles-bench.c`); the patch inventory in
`kernel/patches/0001-playbook-winchester-7.3.3.patch` (67 files, +7546/−84);
`local/work/cheip-os/docs/PORTING.md`.

---

## 148. Step 0 answered: the GPU cost is per draw/state, so batching is the cure — but a Skia build needs a prototype number first (session 95)

**Decision.**  The premise behind `7a-cheip-renderer` — "a batching renderer fixes
the 3 fps" — is **supported by measurement**, and the measurement also shows the
cause is per-draw/per-state overhead rather than fill or the GPU's throughput.
But the session does **not** commit to the `device-skia` build on that basis
alone: the next step is a **Ganesh prototype** (a few hundred rects timed
end-to-end on the unit), not a rebuild.

**Why the old numbers had to be redone first.**  Session 94 timed everything with
`glFinish`, and on this DDK **`glFinish` does not wait for FBO work**: the same
12.3 Mpix of blended fill that costs ~30–40 ms as 20 separate draws timed
**0.0 ms** issued as one indexed draw and "finished" with `glFinish`.  12.3 Mpix
cannot complete in 0 ms, so every batched number in the session-94 record —
including "one indexed draw = 0.1 ms" — is a **lower bound of unknown size**, and
the error is in the direction that would have made Skia look like a certain win.
A `glReadPixels` of drawn pixels is a real barrier (it must return correct
contents), so `pvr-gles-bench.c` now uses `gpu_sync()` = `glFinish` + 1-pixel
readback, times the barrier separately (it is ~33 ms), runs each arm 8× inside
one barrier, and subtracts the barrier.  This is trap 484 ("check the control")
applied preventively — the control arm is what exposed it.

**The corrected numbers** (median of 5 runs, barrier-corrected, over the *same*
400 quads and the *same* VBO):

| arm | per frame (400 elements) | per element |
|---|---|---|
| femtovg's real `concave_fill` sequence (2× `glUniform4fv(16)`, 3 texture binds, ~12 state changes, 3 draws per AA path) | **427 ms** | **0.133 ms** |
| batched: same uniforms once, one state set, one indexed draw | **5.1 ms** | 0.012 ms |
| fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

**Two things follow, and they are different.**

1. **The diagnosis is now quantitative and consistent.**  0.133 ms/path ×
   ~2 500 paths ≈ 333 ms/frame ≈ **3 fps**, which reproduces session 94's result
   from first principles — two independent measurements of the same effect, which
   is why the corrected bench is trusted.
2. **The batched floor is only a floor for one paint class.**  ~5 ms/frame is
   400 *same-paint rects*; a real UI is many paint classes, many clips and text,
   and Skia still pays C++ CPU prep on a 2-core 1.0 GHz Cortex-A9.  It reduces
   the per-path cost; it does not make the SGX fast.  At 30 fps (33 ms/frame)
   there is already no headroom at 400 paths.

**Consequence for the roadmap.**  `7a-cheip-renderer` stays open with a sharper
close criterion: **a Ganesh prototype timed end-to-end on the unit**, not the
existence of a build.  If a few hundred rects through Skia come in under ~16 ms,
build it; if not, the software renderer is the correct answer and the GPU route
through GL is closed on this DDK.  **The desktop stays on
`linuxkms-software` until that number exists** — nothing this session changes the
session.

**Also recorded, and not a GPU matter.**  The bench runs emit
`wlcore/main.c:880 ... wl12xx_queue_recovery_work` (17×): the **Wi-Fi** driver's
threaded IRQ returns nonzero, so `wlcore` treats the firmware as wedged and
reloads it.  That is the mechanism behind "Wi-Fi is a hassle" — every recovery is
a firmware reload, hence slow scans and a first scan that misses nearby APs.  Our
kernel patch already sets `sta_sleep_auth = WL1271_PSM_CAM` and floors the
firmware at the 4-sr/7.3.5.0.98 build for the ELP and 5-sr-panic bugs (both
measured in report 235); these warnings are a **residual** in the IRQ path, a
distinct defect and a `7a-port-clean` item, not a renderer one.

**Constraints, unchanged.**  `SAFETY.md`; the agent never writes RPMB/NVRM/MCT;
`tinydm` is not stopped without asking (trap 353) — none of this needed it,
because the bench is a surfaceless EGL context, so the running session was never
disturbed (trap 481 avoided).

**Evidence.**  `tools/bench/gpu/pvr-gles-bench.c` (the corrected arms and
`gpu_sync`), `tools/bench/gpu/README.md` ("Session 95" table and the
`glFinish` trap), five runs at the session-95 bench, and
`local/kernel-tree/drivers/net/wireless/ti/wlcore/main.c:876-886`.

---

## 149. The debug patch's functional hunks belong in the production series (session 95)

**Decision.**  `0900-debug-instrumentation.patch` is **not** instrumentation only.
Where a hunk in it changes behaviour, that hunk is moved into its own production
patch and removed from `0900`.  Three have been moved:

| new patch | what it does | why it was inside `0900` |
|---|---|---|
| `0007-decompressor-xz-lookahead` | hands the LZMA decoder `_edata` instead of the tightly sized `input_data_end`, so `rc_read()` cannot run off the buffer | it was added while instrumenting the decompressor |
| `0008-ti-sysc-no-idle-on-init` | sets `SYSC_QUIRK_NO_IDLE_ON_INIT` for this machine so an idled L4 target cannot stall a child's first register access | it was added while chasing that stall |
| `0009-wdt2-pet-timer` | reprograms WDT2 to 58.6 s and pets it every 10 s | it was added while instrumenting the GIC probe |

**Why this is a decision and not a cleanup detail.**  The brief's requirement is
that the debug patch can be dropped without losing a capability.  That was
believed to be **true** after the `pb_event` calls were removed from `0005`, and
it is **false**: measured on the unit, `0001–0006` with no `0900` does not boot.
The three pieces above are necessary-but-insufficient; at least one more
functional hunk remains in `0900`, and the tracked config additionally requires
`CONFIG_DEBUG_PLAYBOOK_BC`, a symbol only `0900` defines.

**The rule that follows.**  When a patch is labelled "instrumentation", every
hunk in it must still be proved non-functional, and the test is a **boot**, not a
build.  A build proves the symbols resolve; it does not prove the machine runs.
`ROADMAP 7a-port-boot` carries the measurement and the next experiment.

**Evidence.**  `docs/sessions/session-95-boot-investigation.md` (what was ruled
out and how), `docs/sessions/session-95.md` "Step 1", `ROADMAP 7a-port-boot`,
traps 489/490.

## 150. The production series is 0001–0010, built by pmbootstrap from source; Cheip device fixes live in a cheip-device package (session 96)

**The last functional pieces moved out of `0900`** (completing §149):
`0010-debug-ll-backend` (the DEBUG_LL ring backend the tracked config
selects, the `__vmalloc_node_range_noprof` export the modular PVR driver
needs, and the `omap-mcbsp-priv.h` fields `0003` uses but never declared),
and a rewritten `0009` (trap 493: WSPR enable resumes, WTGR reloads; the
old "pet" was a poll-less disable that had silently disabled WDT2 on the
working kernel since late_initcall). `0900` shrank accordingly and still
applies on top (verified). **Criterion met by boot, not build**: 0001–0010
with no `0900` boots to userspace on the unit (candidates H and the
pmbootstrap r5; session-96 note).

**The kernel is now a pmbootstrap source package**
(`linux-blackberry-playbook`, pristine 7.3.3 + 0001–0010 + tracked config
+ vendor drop), replacing the prebuilt-tarball wrapper. The install layout
(`boot/vmlinuz`, `boot/dtbs`, `lib/modules/7.3.3`) is unchanged because the
chainloader wrap and rootfs depend on it. Two traps came with it and are
recorded (495: busybox-find empty cpio — verify embedded initramfs offline
before flashing; vendor patch named `.txt` so abuild does not auto-apply
it at the wrong root).

**Device customization follows the Cheip shape**: a
`cheip-device-blackberry-playbook` package (jflte model) carrying
`shell.env` (software renderer forced — trap 496), the NM MAC conf
(trap 487), WL1283 firmware, an ACM autologin getty script, and a
never-blank screen-timeout script (no power button; touch-wake broken).
The pmOS `device-blackberry-playbook` package stays deviceinfo + kernel
and depends on the cheip-device package. Canonical copies live in this
repo at `devices/blackberry-playbook/{APKBUILD,files/}`.

**One documented deviation**: the cheip-shell APKBUILD's armv7 RUSTFLAGS
in our pmaports copy target `cortex-a9` without `+vfp4` (upstream tunes
for the Lumia 735's Cortex-A7+VFPv4; the emitted `vfma`/`vrint` SIGILL on
OMAP4430). VFPv3 codegen runs fine on A7 hardware too. Remove the
deviation if upstream parameterises the target per device.

**Evidence.**  `docs/sessions/session-96.md`, traps 493–496, ROADMAP
`7a-port-boot` (closed).

## 151. The clean stack associates; Wi-Fi is a retry-window problem, not a build delta — the port adopts a retry policy and pins the shell/OTA (session 97)

**The session-96 "Wi-Fi association is broken in the clean stack" was a
5-second measurement window.** r5 + the cheip5 rootfs associates to
`TeleCentro-AW` after **1–5 minutes and several activation attempts**: the
first auth exchanges time out (3 tries, ~33 ms) and the firmware watchdog
(`pc 0xc0011d80`) restarts the firmware, then a later attempt lands
(`authenticated` → `associated` → `wlcore: Association completed.`), DHCP
`192.168.0.232/24`, pings 10–17 ms. The catacomb hand stack reproduces the
same failure/recovery/success, so the behaviour is the unit/firmware, not
the pmbootstrap build.

**Excluded by measurement** (one variable at a time): the compiler (Alpine
GCC 15.2.0 vs Buildroot 14.3.0), the full 802.11 module set (host GCC
force-loaded), the exact working kernel source/config (`kernel-tree-sgx`,
its embedded config), both NVS files, the regulatory domain (ch11 active,
20 dBm), the MAC (stable; trap-487 conf), mac80211 PS (`wl1271_op_config`
ignores `CONF_CHANGE_PS`), the CPU governor and cpuidle. The prescribed
module-swap bisect was additionally impossible as written: stripped `.ko`
files cannot load on 7.3.3 (trap 498).

**Decisions.**
1. **Retry policy**: `cheip-shell`'s `wifi_connect` loads the profile with
   `autoconnect-retries=0` and retries `nmcli connection up` for up to
   300 s, keeping the profile on timeout (wrong password still fails
   fast). Binary `fe2e9dca…`, A9 flags; the source + patch are in pmaports
   (0.6.34-r2).
2. **Device hygiene**: `cheip-device-blackberry-playbook` r3 removes the
   Lumia `cheip-firmware` service from the default runlevel and overrides
   the Lumia `wifi.powersave=2` with `0` (inert on wl12xx, but not ours).
3. **Pin the OTA**: the rootfs was on `cheip-shell` 0.6.40 (source not
   established — install-time repo vs OTA; no retry, not our A9 0.6.34
   build), so the unit pins the OTA host (`cheipstudio-cmyk.github.io`) to
   `127.0.0.1` and keeps the 0.6.40 binary only as a backup
   (`/root/cheip-shell-0.6.40-r0.bin`). Any future image must pin or
   disable the OTA for this device.

**Open**: the full-band wl12xx scan is erratic (0–29 BSS; directed scans
are reliable — trap 502). That is the next experiment (HANDOFF §3).

**Evidence.** `docs/sessions/session-97.md`, traps 497–502 and corrections
3.37–3.40.

---

## 152. The clean stack's GPU was bare drivers; the pvrports userspace is now installed, and the operator has driven the FemtoVG shell on it (session 98)

**The session-97 clean stack had no GPU userspace at all.** The kernel
`pvrsrvkm_omap4_sgx540_120` (vendored pvrsgx 1.17.4948957) bound and
`renderD129` existed, but mesa was stock gallium 26.3.2 — no
`libGLESv2_PVR_MESA`, no `libEGL_amber`, no `pvr_dri.so`, no `pvrsrvinit`
service. Any "GPU" measurement on that stack was llvmpipe. This session
installed the closed set as apks (`libglvnd-1.6.0-r2`,
`sgx-ddk-um-1.17.4948957-r1`, `sgx-ddk-um-openrc`, `sgx-ddk-um-ti443x`,
`mesa-pvr-dri-classic-21.3.9-r1` with our 0002 gbm patch) — the pvrports
upstream (https://gitlab.com/pvrports/pvrports) pins are byte-identical
except 0002 — started `sgx-ddk-um`, and verified `GL_RENDERER: PowerVR
SGX 540`, `pvrclear PASS`, `UM DDK match [ OK ]`, 0 `PVR_K:(Error)`,
including across a cold reboot. The device package now depends on
`mesa-pvr-dri-classic sgx-ddk-um-ti443x linux-firmware-ti-connectivity`
(the espresso7 pattern); the vendored `wl128x-fw-{4,5}-sr.bin` blobs are
byte-identical to upstream linux-firmware and were dropped — only the
per-unit `wl128x-nvs.bin` calibration stays local.

**The renderer verdict is the operator's, not an agent's.** At the
operator's request the shell was switched to
`SLINT_BACKEND=linuxkms-femtovg` (`MESA_LOADER_DRIVER_OVERRIDE=pvr`,
`CHEIP_RENDERER=gpu`) on the clean stack. The operator reports it works
but is **laggy, very low framerate, choppy**, and believes the lockscreen
glyph damage (7a-cheip-gl) is present. That reproduces session 95's
measurement (FemtoVG ~3 fps from per-draw DDK cost) and closes the
earlier ambiguity about whether the damage was catacomb-specific: it
occurs here too. The software renderer was restored immediately after;
the hybrid the operator wants — fast like software, pretty like the GPU
— needs a batching renderer (Skia Ganesh), for which §148's prototype
number is still owed. **§148's "stay on software" was an agent decision
the operator has overridden: the GPU renderer is the development target
and stays live; the unit is not used on software in the meantime.**

**Wi-Fi (HANDOFF §3)**: timed cold connects from a verified
`GENERAL.STATE 30` were 1–2 s in both arms (6/6, 0 watchdogs) while the
AP was healthy — no discrimination. Unattended autoconnect took 101 s
(full band) and timed out at 194 s (channel-pinned) with **no auth
attempt in dmesg**, while manual `connection up` was instant in both
arms: the delay is NetworkManager's autoconnect scan/backoff, not the
channel and not the radio. The directed-scan policy is therefore not
adopted; keep the §151 retry and fix autoconnect delay separately.

**Addendum (same session, Skia profiling):** a `device-skia` shell was
built and measured. Idle spin fixed via the pacer (panel interval at
target==panel). Sub-timings then isolated the freezes to per-frame
`ctx.flush()` (126–2900 ms on this DDK; components draw only 7–27 ms).
Skipping flush collapses frame cost (14 ms, worst 26 ms) but the panel
goes black — Ganesh work is never submitted, `swap_buffers` alone does
not submit it here. Partial rendering (now enabled for OpenGL) helps
steady-state only. **Standing decision: FemtoVG stays live; Skia needs
paced/deferred flushing (submit without per-frame sync) before it can
replace it. Do not redeploy no-flush builds.** Browser separately
broken: `CONFIG_USER_NS` unset → bwrap fails → exits at start; kernel
config fix owed.

**Evidence.** `docs/sessions/session-98.md`, traps 503–505.

## 153. The Skia transition freeze is the SGX540 DDK's whole-texture update/first-use cost (glyph + SmallPath atlases); partial rendering was disabled by the shell's rendering notifier (session 99)

**Measured on the unit (session 99, traps 506–508).** The flush cost is
inside the SGX540 DDK, not Skia CPU: steady idle frames flush in 2–8 ms,
while transition frames flush 1.2–3.9 s with `glTexSubImage2D` at
~850–960 ms per call and a single 6-index `glDrawElements` at ~305 ms.
Profiling with texture metadata identified the slow uploads as patches
into **2048×2048 GL_R8 (0x8229)** textures (glyph atlas and
`SmallPathAtlas`, `fmt=GL_RED`, `rl=0`, `al=1`). Host microbenchmarks on
the unit (`local/work/build99/uploadtime7-12.c`) established the rule:
a fresh upload is fast even at 2048² (27–41 ms), but updating an
already-drawn texture costs proportionally to the **whole texture**
(512² 64 ms, 1024² 317 ms, 2048² 917 ms) and the first draw afterwards
costs 60/133/309 ms (independent of drawn area; a 32×32 viewport still
pays the full 2048² cost). `glFinish` is 0.0 ms in sync mode; thread CPU
≈ render time. Offset, `GL_UNPACK_ROW_LENGTH` and resource-cache size
(96 MiB) have no effect. Skia's own source carries an Android-only
PowerVR54x R8 workaround; on this build it is compiled out.

**Decision / consequence.** The fix is to **shrink Skia's update
textures**, not to defer `ctx.flush()`. `CHEIP_SKIA_GLYPH_KB=256`
(512² A8 page instead of the default 2048²) cut glyph uploads from
~850–960 ms to 47–55 ms on the unit (measured). Skia's `SmallPathAtlas`
is hard-coded to 2048×2048 in `SmallPathAtlasMgr.cpp`, independent of
the glyph budget; a host patch exposes `CHEIP_SKIA_SMALL_PATH_KB` and
`CHEIP_SKIA_NO_SMALL_PATHS` (`local/work/build99/skia-smallpath-env.patch`;
Skia objects live in `libskia_bindings-*.rlib`) and is built into
`cheip-shell-exp8` (md5 `abf2b508…`, not yet deployed/verified).
Separately, the shell's rendering notifier (`ctl_wl.rs`) makes Slint
`partial_rendering_state()` return `None`, so session 98's
`use_partial_rendering()=true` was inert and `dirty_pct` was always the
100 % fallback; `SLINT_SKIA_FORCE_PARTIAL=1` re-enables partial
rendering with the notifier (unverified on the unit). **Standing:
FemtoVG remains live; do not redeploy no-flush builds; Skia replaces
FemtoVG only after the atlas fix passes the operator transition test.**

**Evidence.** `docs/sessions/session-99.md`, traps 506–508,
`local/work/cheip-os` branch `playbook-0.6.42` commit `b246eca`,
`local/work/build99/{uploadtime*.c,skia-smallpath-env.patch}`.

## 154. Skia OpenGL with the PowerVR54x ALPHA8 workaround is the live renderer; partial and tile-band rendering are off (session 100)

**Decision.** The standing renderer is **Skia OpenGL** (`linuxkms-skia-opengl`,
GPU) with Skia's PowerVR54x workaround enabled on every platform
(`fDisallowR8ForPowerVRSGX54x`, patched into `GrGLCaps.cpp`; A8 masks fall back
to ALPHA8), `CHEIP_SKIA_NO_SMALL_PATHS=1`, and partial rendering / tile bands
**off**. FemtoVG remains only as the backed-up fallback, not the live renderer.
The ~30 fps pacing ceiling is left open (operator stopped here).

**Why.** On the SGX540, updating an already-drawn GL_R8/GL_RED texture costs
whole-texture time (512² 50 ms + draw 15 ms) while ALPHA8 is ~0.2–0.5 ms +
0.1 ms (`uploadtime13/14.c`). Skia carried the workaround but compiled it only
under `SK_BUILD_FOR_ANDROID`. With the fix (`cheip-shell-exp9`, md5
`d041e4cc…`), glyph/SmallPath atlas uploads are ~0–0.3 ms; the operator
confirmed the quick-settings shade and Settings app smooth, telemetry 0 frames
≥0.5 s (max non-boot 118 ms, render 20.2 / worst 41.4 / interval 34.5 ms).
SmallPathRenderer re-enabled was slower (render 42.6 / interval 54.7 ms);
forced partial regressed the shade (~90 glBindFramebuffer, 70–90 ms frames);
`SLINT_SKIA_TILE_BANDS=8` produced per-band 66–144 ms flushes and severe
banding (operator: unusable). The remaining ~32 fps main / 20–28 fps Settings
is vblank-serialisation (`skia.rs:183` waits for the previous page flip) plus
the pacer's half-refresh wait, with render ~18.4 ms just over 16.6 ms.

**Constraint.** Do not redeploy `SLINT_SKIA_NO_FLUSH` (black panel); keep
partial and tile bands off; do not re-enable the small-path renderer
(measured slower). The flatness is ~20–32 fps until a shell pacer/render
change; the operator accepted the smoothness at that rate.

**Evidence.** `docs/sessions/session-100.md`; traps 509–510;
`local/work/build99/{uploadtime13.c,uploadtime14.c,skia-powerpvr-alpha8.patch}`;
tracked `rootfs/cheip/patches/skia-0001-powerpvr54x-alpha8.patch`,
`skia-0002-atlas-env.patch`, `cheip-shell/0001..0007-*.patch`;
`local/work/cheip-os` branch `playbook-0.6.42` commit `b246eca` + session-100
commits; `devices/blackberry-playbook/files/shell.env`.

## 155. Kernel config for browser and Waydroid; switch_root init; narrow OTA block; Store helper fixes (session 100)

**Decision.** The clean stack's kernel config (`kernel/winchester-7.3.3.config`
and its pmaports mirror) now includes `CONFIG_USER_NS=y`, `PSI=y`,
`CGROUP_PIDS=y`, `CPUSETS=y`, `VETH=y`, `ANDROID_BINDER_IPC=y`,
`ANDROID_BINDERFS=y`, `FUSE_FS=y`, and `NETFILTER_XT_TARGET_CHECKSUM`
(`=m`). `initramfs/init.c` makes the hd3 root the mount-namespace root
(`MS_MOVE` + `chroot(".")`) instead of a plain `chroot`. The Cheip OTA host pin
is narrowed to an OTA-only block (hosts pin removed, `cheip-os/ota` removed from
`/etc/apk/repositories`, `/etc/cheip/update.json` manifest pointed at dead
localhost) so the Store catalog on the same host works. The helper decides
Store installs on the installed DB (`apk info -e`), and picks the newest
Waydroid OTA image (`max(datetime)`); kernel config changes require
reinstalling the matching `/lib/modules/7.3.3` (module_layout CRC changes).

**Why.** `CONFIG_USER_NS=y` alone left `bwrap` `EPERM` because the chrooted PID
1 makes `current_chrooted()` true (`kernel/user_namespace.c:106`); with the
`MS_MOVE` switch_root, `unshare -Ur`, plain and nested bwrap pass and the
browser opens (slow). Waydroid failed stepwise (`Failed to load binder driver`,
then FUSE in waydroid-container `start_pre`, then veth/net/cgroups), and its
init loaded Lineage 17.1 (helper `response[-1]` oldest) — fixed to newest
(Lineage 20); Waydroid session/container were RUNNING at the wrap-up read (at
the final check Session STOPPED during a pending `waydroid app install`, binder
`cannot find target node`). Store showed "Install
failed" because `apk add` exits 2 on two persistent errors even after
installing; the helper now checks `apk info -e` (operator confirmed Linux-tab
installs succeed). The Android tab failed because the OTA pin blocked the
Store catalog host; the narrowed block keeps OTA off while the catalog loads
(operator confirmed).

**Constraint.** Changing any kernel config changes `module_layout`; install the
matching module tree from the kernel apk immediately (otherwise pvr/wlcore/etc
fail to load). Keep the OTA blocked only by the three OTA-only mechanisms, not
by a hosts pin. The post-flash boot stall (trap 515) is an **open** problem,
top priority, not settled by this decision.

**Evidence.** `docs/sessions/session-100.md`; traps 511–514;
`kernel/winchester-7.3.3.config`, `initramfs/init.c`;
`local/work/build96/imgpmb9/kernel.img` (crc `0x7D4912E9`);
pmaports `linux-blackberry-playbook` r6–r9; unit state in `STATE.md`.

**Superseded in part (session 101).** The post-flash boot stall (trap 515) is
resolved: its cause is the CPU-1 monitor SMC hang in `/pbrpmb`, fixed by pinning
`pbrpmb` to CPU 0; see §156. The config/OTA/Store/Waydroid decisions above stand.

## 156. The RPMB monitor transform must run on CPU 0: `pbrpmb` pins itself there; r10

**Decision.** `initramfs/rpmb.c` pins every `pbrpmb` process to CPU 0 with
`sched_setaffinity(0, {0})` at the start of `main()`, before any command or
monitor call.  The boot-time `/init` top-up stays enabled (`topup_try()`); the
r10 pmbootstrap kernel package (`linux-blackberry-playbook` 7.3.3-r10,
`#11-winchester`) carries the rebuilt initramfs.  Future callers of
`/dev/pbseal`/`/dev/pbunseal` (the `pbmon` SMC nodes) must also run on CPU 0.

**Why.** The secure monitor's SMC entry (`pb_smc`: `0x33`/`0x2E`/`0x2F` in
`pb_xform`) hangs the whole non-secure world when issued from CPU 1: no
USB/ACM, timers stop, and WDT2 resets the unit after its 58.6 s window.  On r7,
`pbrpmb blockscan 0x3a 0x3a` (RPMB read + `/dev/pbunseal` unseal) succeeded
pinned to CPU 0 and froze the unit pinned to CPU 1, while `counter`/`read`
(MMC RPMB only) succeeded on both CPUs.  The post-flash/Tux boot stall was this
hang inside `/init`'s `/pbrpmb` top-up: the hung r9 ring log stops after the
first `random: pbrpmb: uninitialized urandom read` at 1.759796 s (r8: after the
second at 1.732452 s), and `/init` had already run (1.439 s) and reprogrammed
WDT2 (0.444 s).  QNX pins its monitor users to CPU 0 (`trustzone-omap4`
decodes to `ThreadCtl(RUNMASK, {1})`; `rpmb-omap4`'s binary carries `"RPMB
resmgr: can't set runmask, err %d"`), which is why the reference does not hit
it.  Disabling the
top-up made 6/6 plain reboots succeed; enabling it with the CPU-0 pin also
succeeded 6/6, and r10 exercised the sealed write path (`0x1d -> 0x32`, RPMB
counter 13112, `PASS`).

**Constraint.** `sched_setaffinity` is userspace-side; the kernel does not yet
enforce CPU 0 for the monitor (a kernel-side `pbmon` check/affinity is open).
The quiet readback image's occasional hang is not explained by this (it runs
`maxcpus=1`, CPU 1 offline) and stays open.  Local Buildroot-gcc kernel builds
are not drop-in for the unit's modules; use the pmbootstrap package so the
module CRCs match.

**Evidence.** `docs/sessions/session-101.md`; trap 518 and resolved trap 515;
capture `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`;
`local/work/build96/session101/` (raw ring dumps + decoded logs + r7 config);
`initramfs/rpmb.c`; `local/work/build96/imgpmb10/kernel.img` (crc `0x25A28CD3`);
pmaports `linux-blackberry-playbook` r10.

## 157. The browser stays on the CPU path; the GPU toggle is not to be flipped until the render-node wiring is fixed; the SGX clock is a separate open experiment (session 102)

**Decision.** Cheip Web remains on its **CPU path** on the PlayBook
(`~/.local/share/cheip-web/gpu = 0`; `GSK_RENDERER=cairo`,
`GDK_DISABLE=gl,vulkan`, WebKit `HardwareAccelerationPolicy.NEVER`).  The
"Faster scrolling (GPU)" option must not be re-enabled or judged until the
render-node wiring is corrected — both `cheip-web` `gpu_wanted()` and the
shell's `wl.rs render_node()` (linux-dmabuf v4 feedback) use
`/dev/dri/renderD128`, which on this board is **omapdrm**; the SGX is
**`renderD129`**.  The SGX clock experiment (DPLL_PER 768 MHz / M7 ÷5 =
307.2 MHz) is recorded as the first open hardware-side experiment, to be done
in a one-variable boot image, not live.

**Why.** Session 102 measured the gap (report 300): (a) the SGX runs at
**192 MHz** on Linux (`dpll_per_ck` 192, `dpll_per_m7x2_ck` 192,
`sgx_clk_mux` 192) vs **307.2 MHz** on the 1917 reference (DPLL_PER 768, M7
÷5; reports 185/118/223); the DT's 307.2 MHz `&sgx_module` rate is lost
because `dpll_per` is shared with DSS and the closed `pvrsrvkm` never sets a
rate; (b) per-draw/state cost is still the wall (`pvr-gles-bench` at 192 MHz:
femtovg-like 400 paths 0.115 ms/path = 46.0 ms/frame, batched 1.94 ms/frame,
fill 13.4 ms) and is a DDK round-trip, not fill; (c) Cheip Web is CPU-bound
(WebKit main thread 93–96 % on animated pages, 18 % on loaded google; GTK
10–20 %, shell 10–20 %; both cores 73–75 % busy) and never gets GL because
the GPU path is keyed to omapdrm and failed → the self-fallback wrote `gpu =
0`; the operator found the GPU mode "way slower and not even work right",
consistent with the closed DDK's dmabuf/EGL export limits (sessions 89/90)
and the SGX540 whole-texture `glTexSubImage2D` cost (traps 507/509);
(d) "Tower" is the shell's built-in Slint/Skia game on the SGX (not Waydroid
/SwiftShader); its ~15 fps is the Skia render/page-flip pacing (the cap pref
is `frame_rate`, absent → panel 60 fixed; the `fps` pref is the overlay).
Waydroid/Lineage 20 does not boot (SurfaceFlinger SIGSEGV in SwiftShader
Vulkan `vulkan.pastel.so sw::DrawCall::setupSolidTriangles`), so the Store
check is blocked before install (report 300 §5; capture
`docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`).

**Constraint.** No media/rootfs/kernel change was made in session 102; the
GPU clock experiment and any renderD129-aware browser change are follow-ups.
Do not change DPLL_PER on the live unit (it can glitch the panel — reports
118/190); test as a single-variable boot image with the fallback ready.  The
reference-side GLES A/B (the 1917 minimal oracle) was not run: the unit was
on Linux.  The browser profile's manual-launch caveat (the shell only shows
windows it opens through its UI) is recorded in the session note.

**Evidence.** `docs/reports/300-gpu-ui-performance-gap-2026-12-16.md`;
`docs/sessions/session-102.md`; traps 519–522;
`local/work/cheip-os/shell/src/{wl.rs,ctl_wl.rs,ctl_games.rs,ctl_settings.rs}`
and `system/cheip-web/cheip-web`;
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`
(omap system code, Makefile, `sysconfig-am4.h`); `omap443x.dtsi`,
`omap4-winchester.dts`, `omap44xx-clocks.dtsi`; `local/work/build102/pvr-gles-bench`.

## 158. When the unit next runs the reference TabletOS, measure the memory/storage baseline and the SGX clock before anything else (session 102)

**Decision (operator, session-102 close).**  The next session that flashes the
1917 reference TabletOS (the oracle) will first run the same memory and storage
probes on it, and read its SGX clock, so the Linux numbers have a reference
counterpart.  This adds to the reference-session list the two questions that
the Linux-side measurements left open:
* the memory read throughput and dependent-load latency (`tools/bench/membw.c`)
  and the eMMC throughput/IOPS;
* the SGX clock/OPP (the reference's DPLL_PER 768 MHz / M7 ÷5 = 307.2 MHz is
  from register captures; the live `sgx_clk_mux` rate is not in them).

**Why.**  On Linux the DRAM read path measures **0.16 GB/s** with **~280 ns**
dependent-load latency, shared and non-scaling across pinned threads, while
writes reach ~2 GB/s (report 301).  The DDR is running (400 MHz LPDDR2-800),
and the EMIF configuration is the shared bootloader's, so the reference is
expected to behave the same — but that is unproven.  If the reference reads at
the same rate, the anomaly is platform-intrinsic and the "RAM is broken"
question is closed (the reference's 60 fps then comes from cache hits and
overlay composition, not bandwidth); if it reads at several GB/s, the SoC
memory-path configuration is a real fix target, and the same session can read
the EMIF/L3/DMM registers live (the reference oracle allows privileged reads;
on r10 `/dev/mem` refuses MMIO, trap 525).  The eMMC side is already at the
52 MHz High-Speed class (trap 524), but the reference number settles it.

**Constraint.**  The reference runs the QNX oracle image; no RPMB/NVRAM/MCT
write, no `sync` on the eMMC.  Push the probe binaries over the door/USB and
record the outputs in the session note.  On Linux, `/dev/mem` cannot read MMIO
and the A9 PMU reads 0 (traps 525/526), so the register side must be done on
the reference or from kernel code.

**Evidence.** `docs/reports/301-memory-and-storage-speed-2026-12-16.md`;
`docs/sessions/session-102.md`; traps 523–526; `tools/bench/membw.c`;
report 263 §4b (the first measurement) and report 185 §1 (reference DPLL_PER).

## 159. The memory anomaly is a Linux memory-path configuration, not the DDR: pursue the Linux side (session 103)

**Decision.**  The "RAM is broken" question is recorded as **answered against a
platform-wide limit**: on the same hardware the 1917 reference reads DRAM at
0.32–0.44 GB/s with ~47 ns dependent-load latency, while Linux reads 0.16 GB/s
at ~280 ns, with **identical EMIF/DDR/L3 register values** and the same
800 MHz DPLL_CORE.  The next work is on the **Linux memory-path
configuration** (candidates: the PL310 TAG/DATA latency values the board DTS
sets to `<3 3 3>`, and large pages / TLB behaviour), tested one variable per
boot image with `tools/bench/membw.c`.

**Why.**  Session 103 flashed the 1917 TabletOS oracle, ran the same
`membw.c` source on both OSes at 1008 MHz, and read the clock/memory
registers live on the reference (report 301, session-103 note, trap 531):
EMIF1/EMIF2 `SDRAM_CONFIG 0x80001AB9`, `REFRESH 0x00000618`,
`TIM1 0x10EB0662`, `PWR_MGMT 0`, `L3_CONFIG 0x070700FF` (both EMIFs), DMM
`LISA_MAP_0 0x80640300`, DPLL_CORE `0x7D05` (800 MHz).  The reference's
latency ladder is flat at DRAM latency from 4 MiB to 64 MiB, while Linux
steps up exactly when the working set passes the 1 MiB L2 and the
512-entry L2 TLB for 4 KiB pages; QNX documents that its VMM may use
variable page sizes for fewer TLB misses.  The PL310 registers also differ:
reference `TAG_LATENCY 0x00000000`, `DATA_LATENCY 0x00000111`,
`AUX_CTRL 0x1E070000`; Linux DTS `<3 3 3>` encodes `0x222`/`0x222`, and
report 301 logged `AUX_CTRL 0x7E470000`.

**Constraint.**  One variable per boot.  The board DTS comment records that
QNX's 1-cycle L2 config was a suspect in earlier wedges/corruption, so a
latency experiment keeps the fallback image ready and checks the panel and
the PVR stack.  Do not write EMIF/DMM/DPLL registers on the reference (read
only).  The eMMC is not the issue: both OSes are in the same 52 MHz 8-bit
High-Speed class (reference 22.8–26.9 MB/s and 812–822 4K IOPS vs Linux ~30
MB/s and ~870).

**Evidence.** `docs/sessions/session-103.md`; traps 531 and 523;
`local/work/build103/{oracle-membw.txt,linux-membw-2026-12-16.txt,
oracle-regs.txt}`; capture
`docs/captures/playbook-live-2026-12-16-qnx-clocks-and-memory.txt`;
`tools/bench/membw.c`; report 301; report 263 §4b.

## 160. The reference DRAM-latency figure is a QNX `rand()` artifact; the memory path is not the fix target (session 104)

**Decision.**  The "reference reads DRAM 6x faster" result of session 103 is
withdrawn.  `membw.c`'s Fisher-Yates shuffle uses `rand() % (i + 1)`; QNX's
`RAND_MAX` is 32767, so the permutation is biased and the pointer chase keeps
87.5 % L2 hits (simulation) instead of ~22 %.  Running the same biased chain
builder on Linux measured **50.8 ns at 4 MiB and 53.9 ns at 64 MiB**
(uniform: **210.7 / 285.5 ns**, `tools/bench/chasebias.c`), reproducing the
reference's 47.2 ns on the same hardware.  Future cross-OS memory A/Bs use an
explicit 32-bit PRNG for the shuffle.

**Why.** The latency ladder's TLB-boundary step and the PL310/TLB candidates
were all properties of the biased permutation.  The 4 MiB kernel-direct-map
chase (1 MiB sections, no TLB misses) still measures ~201 ns, and changing
PL310 latency/AUX/DPLL autoidle changed nothing.  EMIF/DDR/L3 registers are
identical on both OSes.

**Constraint.** The sequential-read arm still differs (QNX 0.32–0.44 GB/s vs
Linux 0.16, 0.52 with software PLD); it is a separate open question needing
the reference PL310 `PREFETCH_CTRL`/`POWER_CTRL` and ACTLR (a reference boot)
or one binary on both OSes.  Do **not** write PL310 registers directly from
non-secure Linux: it wedged the unit with no watchdog recovery (session 104).

**Evidence.** `docs/sessions/session-104.md`; trap 532; report 301; session-103
note; `tools/bench/chasebias.c`; `local/work/build104/{chasebias.out,
membw-r13-baseline.txt,membw-r14-pl310-latency.txt,membw-r18-aux.txt,
membw-r21-prefetch.txt,r19-chase.txt}`.

## 161. The sequential-read gap is the PL310 PREFETCH_CTRL offset; the HS path to set it is the PPA L2 POR service 0x23 (session 105)

**Decision.**  The RAM question of §159/§160 is closed.  The same
`tools/bench/membw.c` (explicit xorshift32 shuffle, identical chain
fingerprints) reads **0.35–0.44 GB/s** on the reference QNX with PL310
`PREFETCH_CTRL = 0x5` (6 lines ahead), versus **0.16 GB/s** on Linux with
`PREFETCH_CTRL = 0`.  The OMAP4 HLOS monitor service `0x113` leaves `0xF60`
at 0 on this device (both the direct `omap_smc1` and the DTS `&L2` attempt);
the reference writes it through the **PPA L2 POR service `0x23`**
(`OMAP4_PPA_L2_POR_INDEX`, parameter block `{1, value}`), the same path as the
HS resume code in `sleep44xx.S`.  Patch `0011-l2-prefetch-ppa.patch` routes
`L310_PREFETCH_CTRL` through `omap_secure_dispatcher(0x23, 4, 1, val, 0, 0, 0)`
and `&L2` sets `arm,prefetch-offset = <5>`.  r25 reads back `PREFETCH_CTRL =
0x5`, dmesg reports "D prefetch enabled, offset 6 lines", and `membw` 64 MiB
reads **0.35–0.36 GB/s** (PLD sweep 0.45–0.48), matching QNX; fair-shuffle
latency is ~272 ns vs ~221 ns (same class; the 47 ns was the §160 shuffle
artifact).  QNX's page size is 4096, so the TLB/large-page candidate is dead.
Cortex-A9 ACTLR was not captured on the reference and is not needed.

**Why.**  PL310 prefetch control semantics (UG585 / L2C-310 TRM): AUX bits
28/29 enable data/instruction prefetch, bits [4:0] of `PREFETCH_CTRL` set the
line offset; offset 0 prefetches the next line, offset 5 prefetches 6 lines
ahead.  The reference's `0x5` gives the A9/L2 more memory-level parallelism on
sequential reads; reproducing it on Linux reproduces the reference rate.

**Constraint.**  Do **not** write PL310 registers directly from non-secure
Linux (session 104 wedged the unit).  The PPA `0x23` path via
`omap_secure_dispatcher` is the secure-monitor route.  The reference may be
read (`memdump3`); `pread(/dev/mem)` on Linux returns `EFAULT` for MMIO, but a
read-only `mmap(/dev/mem, PROT_READ, 0x48242000)` works (`l2read.c`).

**Evidence.**  `docs/sessions/session-105.md`; traps 533–534; report 301;
report 263 §4b; `tools/bench/membw.c`; `local/work/build105/{pl310.hex,
l2read.c,pageinfo.txt,membw-qnx-ref.txt,membw-linux-r23.txt,
membw-linux-r24-prefetch.txt,membw-linux-r25-prefetch5.txt}`.

## 162. The hd3 rootfs image must be rebuilt from the recipe, not restored from a tar backup (operator, session 105)

**Decision.**  Do not rely on an hd3 tar backup/restore.  The hd3 rootfs image
must be rebuilt correctly from the recipe (pmaports device package + cheip
packages/shell + module tree + any live deltas encoded in packages), then
flashed at loader block `0x4915`.

**Why.**  The session-105 restore via `restore-linux.signed` + base
`rootfs-cheip5.img` + a streamed tar left the tree correct only after repairing
what the unit's BusyBox 1.38 tar silently skipped: 435 symlinks (all at
uncompressed archive offset ≥ 2,793,165,824 B) and 557/558 hardlinks, while all
25,749 regular files/dirs verified.  The restored tree is verified and back to
4.9 GB after removing the 2.4 GB restore tar, but the restore path is fragile
and is not a repeatable image build.

**Constraint.**  The rebuilt image must boot from hd3 unattended with only
packaged content and match the intended package set (`df` and the file list).
`tools/rebake_hd3.py` is a delta-on-old-base tool (session 71), not this
rebuild.  The session-105 saved root (`local/work/build105/hd3-root-s105.tar.gz`)
is for content comparison only.

**Evidence.**  `docs/sessions/session-105.md` (hd3 restore section); trap 535;
`docs/sessions/session-96.md` (rootfs-cheip5 build); ROADMAP `7a-hd3-image`.
