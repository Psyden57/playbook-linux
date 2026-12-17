# Contradictions

Each file here records a *disagreement between sources*: the conflicting claims,
the evidence for each, what is still uncertain, and what would settle it.

**Open questions first:** the live list is under
[Still open](#still-open--keep-these-in-mind).  Resolved files are kept for
their history.

The rule for the whole repository is: **do not silently resolve a contradiction.**
A contradiction is closed by adding evidence (usually a measurement), not by
picking the claim that reads better.  When it *is* closed, keep the file and add
a "Resolved" section saying how and when — the history is the point.

Every file in this directory is indexed below (`README.md` is this index, not an
entry).  Status is one of **open**, **resolved** or **superseded**; the one-line
note after it is what a reader needs before opening the file.

| file | status |
|---|---|
| `100-bb10mt-flash-path2-vs-operator-flashes.md` | **resolved 2026-11-01** — bb10mt's container carries the destination in the **V1 `qcfp`** record (`qcfm.pas:559`, `Delta + BlockIndex`), so an IFS container addresses `0x815 + 16 = 0x825` and never needed path 2; the earlier "offset mapped to 0 / write lands at `0x815`" reading was a bad measurement (packed from an `unpack`-rewritten `.lst`) and is retracted in-file.  `tools/bbusb.py pack` reproduces bb10mt's output byte-for-byte at `Delta` 16 and 192.  Report 164 then closed the other half: `0x39` is the **CREAD opcode**, not an MCT partition type, and partition resolution uses a fixed table — so path 2 genuinely cannot resolve (report 100 was right) and path 1 is the only write path.  Residual: which MCT the loader parses |
| `66-0xde-security-vs-bootmode.md` | **resolved (protocol) 2026-10-26; count source open** — `0xDE` is `BOOT_MODE` (`{status,mode,count}`), not a generic security/RPMB query.  Whether the `count` field *is* the RPMB `BOOTCTR_FCTRY`, and what the action-0 sentinel means, are not settled |
| `71-bootctr-stage-decrement-vs-provision-only.md` | **resolved (session 20)** — `71` §7b said the stage never decrements; `89`/`95`/`116` show it does, and reports `150`/`154` give the instruction-level mechanism (`0x8000912E`, the ARM dispatcher re-seal, and a **fatal** `0x2F` blink if the write fails).  `FACTORY-PATH.md` §2's "no write path" is superseded too |
| `85-ab-fallback-vs-factory-region0.md` | **resolved** — `85` planned both A/B regions CRC-valid; the factory path is region 0 only, once, and never reads `0x2074` |
| `104-mmc2-wall-vs-wdt2-vfs.md` | **resolved** — the ~1.5 s MMC2 "wall" was the WDT2 deadline; the eMMC blocker was `ocr_avail = 0`, fixed by `vemmc` |
| `111-vs-122-bridge-programming.md` | **resolved 2026-10-28, residual closed 2026-10-29** — the reference DOES program the TC358764 (`winch_lcdctl 0x13e50`, report 125); 121 §12/122's "nothing programs it" was wrong.  The "register port unreachable" residual was closed by `PPI_TX_RX_TA = 0x00040006` (report 132 §3): `IDREG = 0x00006500` and the whole map was read |
| `111-vs-123-tcon-byte-order.md` | **resolved 2026-10-29** — high byte first (the static-RE answer): with the bridge correctly programmed both orders drive the panel, but low-first swaps magenta↔green and inverts black/white (report 132 §8).  The follow-on frame glitch was fixed by report 133 |
| `118-vs-121-dsi-link-rate.md` | **resolved 2026-10-27** — 118 §8.2 was wrong; the reference runs four data lanes, not two |
| `bootctr-drain-vs-session10-readings.md` | **resolved for the rate (session 22); session-10 anomaly open** — one factory boot spends one count and an OS boot tops it back up (`50 → 49 → 47 → 49 → 50` measured); why session 10 read a static `0x32` is still unexplained |
| `bt-firmware-tiinit-vs-wl1283.md` | **resolved (session 53)** — the reference's `WL1283.bts` is the correct pack.  Both files' own headers settle it: the reference says `Compatibility: Quattro, 6.0.15 ROM` (this chip's BT-core generation) while linux-firmware's `TIInit_7.2.31.bts` and `TIInit_6.2.31.bts` say `BL6450, WL1271/3 2.0 ROM`, a different older family.  Confirmed on the bench: the reference pack replays **315/315** and moves the LMP subversion `0x2b0f` → **`0x2b33`**, exactly the value its header declares (report 238 §3) |
| `expired-counter-nuke-vs-retry-halt.md` | **open** — `0xFFFFFFFF` is selector 2; normal-path nuke vs retry-branch halt depends on the expired unit's `0x2801`, which was not read, and there is no sacrificial unit left |
| `fan5702-safe-model-vs-cm3217-race.md` | **open as a rule, resolved for the CM3217** — readings taken from TabletOS of a device whose QNX driver is running are unreliable (our I2C accesses interleave with `ls-cm3217`); the same part reads a clean 32 → 191 lux from Linux.  DECISIONS §31, traps 103/104 (report 182) |
| `fan5702-dimming-register-bits.md` | **open** — the datasheet-derived `0b11xxxxxx` dimming write vs the bootloader/QNX `0x36`; the on/off path (GENERAL `0x10`) is unaffected (report 179) |
| `fref-clk2-pad-reference-decode.md` | **resolved 2026-11-08 (session 32, report 185)** — a fresh read-only dump with Wi-Fi up gives CORE `0x4A10019C = 0x41000000` (pad0 mux 0 `fref_clk2_out`) and SCRM `AUXCLK1 = 0x00020100` (12.8 MHz enabled); the session-29 "mux 3" decode was a **WKUP**-pad result (`0x4A31E058` pad0) generalised to the CORE pad.  The FREF2 output is matched and not causal for CMD5 |
| `gpio2-24-resx-vs-datasheet.md` | **open** — report 122 calls `GPIO2_24` the bridge RESX (medium), but the reference reads that bit LOW during a working display while the datasheet says RESX is low-active; the pad's input path is disabled, so the `DATAIN` bit may be meaningless.  Not blocking: the display works |
| `ldr01-0x10000-header.md` | **resolved — there is no header** — report 164's corrected addendum and the session-23 handoff give `file_offset = VA − 0x80100000`; session 22's note still records the `0x10000` belief and is left as written (evidence, not product) |
| `mclk1-locks-vs-not-under-linux.md` | **open (updated session 42)** — report 204/203 say MCLK1 never clocks under our image; session 41 measured FLL1 **locked** from MCLK1 once (`0x732 = 0x6020`) and then failing on later boots and a cold boot with an identical register file; session 42's discriminator — AIF1CLK sourced **directly** from MCLK1 with the FLL bypassed — also died on its boot.  Not settled; a meter on MCLK1, or the direct test repeated across boots, would close it.  Since E1 the codec is AIF1 master (DECISIONS §53) so this file is now the single audio blocker (report 206) |
| `open-dispc-dsi-timing-fields.md` | **resolved (falsified) 2026-10-28** — all four fields and the QNX PHY words were forced and read back identical; the panel stayed black (report 124), so the split was not the blocker.  The display was later fixed by the DISPC core clock (report 133) |
| `rpmb-key-kek-vs-fallback-literal.md` | **resolved (session 18), key pinned (session 19)** — the monitor is handed the key bytes by pointer; the live page gives the CID-derived seed and the frame key `dfeec0ce…2274` (report 143).  The Linux consequence is **conditional on the block seal** (report 144), not on the key; the seal caller is solved (147), the transform is not (148/156) |
| `ring-survives-a-qnx-boot.md` | **open** — earlier sessions read the `0x88000000` DEBUG_LL ring *from QNX* with real content in it (`docs/captures/playbook-live-spare-2026-10-26-clean-ring-88000000.txt`, captured with the stock 1917 RCFS days before the session-43 prune); session 61 measured `0xAA` fill in `0x88000000`, `0x90000000` and the pbmon shadow after booting the full modified 1917 RCFS, while `0x80000000` keeps real data.  Unresolved: which image/which boot each capture shows, and who writes the fill.  *Would settle it:* the stock RCFS read at the earliest moment, two consecutive oracle boots compared, or the fill's writer found in `startup`/`procnto`.  Report 254 §2 |
| `rpmb-page-rodata-contents.md` | **open (mechanism); contents measured** — report 92 says `page+0x20/+0x40` hold the `.rodata` constants, report 141 says nothing writes them; the live page measures the constants, but who writes them is unknown (session 19) |
| `safety-no-emmc-mount-vs-readonly-root.md` | **resolved (session 17), extended (session 18)** — read-only eMMC/QNX6 mounts are allowed; the operator has now dropped the blanket writable-eMMC prohibition **for our own data** (NVRAM, the MCT, and dangerous RPMB still forbidden).  Rule in `SAFETY.md` §4/§6, decisions `DECISIONS.md` §17/§18; `hd3` to be repurposed (report 141) |
| `sgx-clkctrl-module-state.md` | **open** — `CM_SGX_SGX_CLKCTRL` is `0x01000002` (module enabled) in the older captures (reports 185/118/223) but `0x01070000` (module disabled/idle) live on the reference in session 103, repeated during GLES rendering; bit 24 (the `dpll_per_m7x2` mux) agrees, and DPLL_PER 768 MHz / M7 ÷5 are confirmed.  Whether the field means the SGX is off, or another path controls it, is unsettled |
| ~~`sgx540-stad-offset-1based-vs-0based.md`~~ | **ARCHIVED (session 88)** — moved to `local/open_powervr_sgx/contradictions/` with the open-stack history (DECISIONS §140).  Was: **open (session 84)** — `ISA.md:1484` (hardware-tagged) says `st.a.d base,#i` accesses `base + 4·(i+1)`, i.e. the immediate offset is 1-based; but the shipped UK_TICKLOG marker writes `st.a.d r17, #0x37` and lands `0x22222222` at **word 0x37**, not 0x38.  Both cannot be right, and neither reading explains why session 84's ctlblk trace instrument read 0 six times (its positive control too).  *Would settle it:* copy the proven TICKLOG store verbatim and add a second store of `0x12345678` to `#0x3e`, then read 0x37/0x3d/0x3e/0x3f by index (trap 442) |
| ~~`sgx540-ukernel-srvinit-vs-powervr_sgx.md`~~ | **ARCHIVED (session 88)** — moved to `local/open_powervr_sgx/contradictions/` with the open-stack history (DECISIONS §140).  Was: **resolved (session 74)** — the open microkernel is a complete, validated SGX5xx microkernel (emulator tests, golden SGX545 image), but `powervr_sgx` cannot load it on a **single-context** core: `mkukfw.py` requires `SINGLE_CONTEXT` + a **`pdtable` patch**, and the image routes TA/3D to **list 1** and assumes list 0 is `srvinit`'s shared kernel PD (its own source says so).  Settled, and it took four corrections rather than one: no 0xc38/0xc78 on this core, a PD-table slot for `page_dir`, the SINGLE_CONTEXT feature bits, and (the decisive one) `0x138` having one completion group.  The image is now accepted and a NULL job completes; one or two jobs pass per GPU reset before it stalls (report 277; traps 384-387) |
| ~~`sgx540-use-code-base.md`~~ | **ARCHIVED (session 88)** — moved to `local/open_powervr_sgx/contradictions/` with the open-stack history (DECISIONS §140).  Was: **open** — the upstream `powervr_sgx` guide says 535/540 have no `USE_CODE_BASE` registers, but our vendored GPL DDK 1.17 `sgx540defs.h` defines them (16 entries at `0x0A0C+4X`, addr b0-23, DM b24-25).  Needs one hardware write/read on our rev-120 SGX540 (report 276; `docs/reference/sgx540-factsheet.md` §Gaps #7) |
| ~~`sgx540-event-kick2-offset.md`~~ | **ARCHIVED (session 88)** — moved to `local/open_powervr_sgx/contradictions/` with the open-stack history (DECISIONS §140).  Was: **resolved and RETRACTED (session 75)** — the SGX540 has **four** kick registers (`KICK1` 0x0ab0, `KICK2` 0x0ac0, `KICK` 0x0ac8, `KICK3` 0x0ad8) and the DDK's own kernel driver picks between them by feature flag: with `SGX_FEATURE_MULTI_EVENT_KICK` (which the 540 sets) the **init** kick goes to `KICK2` 0x0ac0 and each **job** kick to `KICK` 0x0ac8.  So the differing offsets are the vendor's own shape, not a defect, and `pvrsgx_regs.h`'s `EVENT_KICK2 = 0x0ae8` is an unused SGX545-family constant.  Settled statically from the DDK's source, no boot needed; the "sufficient cause for the stall" reading was withdrawn (trap 392) |
| `touch-bus-i2c2-vs-i2c3.md` | **resolved 2026-11-08 (session 36, report 193)** — the board selects `driver = munin`, and `libmtouch-munin` opens QNX `/dev/i2c1` (I²C2 `0x48072000`, live Linux `i2c-1`) at `0x65`; the Pegasus `/dev/i2c2` string was the other driver.  Linux also needed the i2c2 pads muxed (`0x4A100126`/`0x4A100128` were `0x011F` = safe mode; `0x0110` made `0x65` ACK) |
| `twl-clk32kg-on-both-vs-0xbd-be-difference.md` | **resolved 2026-11-08 (session 35, report 192 §7)** — `CLK32KG` is base `0x8C` (`CFG_GRP`/`CFG_TRANS`/`CFG_STATE` = `0x8C`/`0x8D`/`0x8E`), not the FreeBSD `0xBC`.  QNX `01/05/05` vs Linux `07/05/55`: `CFG_TRANS` identical, `CFG_STATE` APP-ON in both (CON/MOD bits differ), `CFG_GRP` differs.  `0xBC`–`0xBE` is a different, still-unnamed non-regulator resource |
| `usb-vusb-drop-idle-vs-intermittent.md` | **open (trigger only)** — the *classification* is settled as intermittent: session 64 called the USB gadget teardown "idle runtime PM at ~32 s"; session 65 measured 30 s with 15 s keepalives, 90 s with SSH traffic, and **no drop at all in a 376 s boot** (240 s of continuous ACM reads + 90 s idle).  Only `twl6030_usb_irq()` disables `usb3v3`; the trigger (spurious `VBUS_DET`, the `twl6030_charger` module, or a host event) is not settled.  Report 263 §4/§4a; trap 337 |

## Still open — keep these in mind

The files below have a genuinely open question left; none of them blocks the
IFS rebuild, but each changes how a result should be read:

1. **`ring-survives-a-qnx-boot.md`** — whether a QNX boot preserves or fills the
   DEBUG_LL ring is undecided: session 61 measured `0xAA` fill where earlier
   captures show real text, and the two were taken with different QNX images.
   Read it before trusting any post-QNX ring read.  *Would settle it:* a stock
   RCFS read at the earliest moment, or two consecutive boots compared.
1. **`expired-counter-nuke-vs-retry-halt.md`** — what an out-of-range
   `BOOTCTR_FCTRY` does at boot (normal-path nuke vs retry-branch halt) is still
   untested.  The two 32 GB units in that state cannot be read without an OS, and
   there is no spare to trace it on.  Do not assume "it only refuses to boot";
   do not test it.
2. **`mclk1-locks-vs-not-under-linux.md`** — report 204 says MCLK1 never clocks
   under our image; session 41 measured FLL1 **locked** from MCLK1 once and then
   failing on later boots with an identical register file; session 42's
   direct-MCLK1 discriminator (no FLL in the path) also died on its boot.  *Would
   settle it:* a meter/scope on MCLK1, or the direct test repeated across boots.
   This decides the audio architecture: since E1 (report 206) the codec is AIF1
   master and needs MCLK1 for its FLL — this is now the single audio blocker.
3. **`gpio2-24-resx-vs-datasheet.md`** — whether `GPIO2_24` is really the
   TC358764's RESX.  The display works with the current pulse, so this matters
   only if the reset sequence is changed; do not build an experiment that depends
   on it.
4. **`rpmb-page-rodata-contents.md`** — who writes `page+0x20`/`page+0x40` of
   `rpmb-omap4`'s page, and when.  The contents are measured; the writer is not.
   It is a mechanism question behind the `0x2F` transform, not a value question.
5. **`bootctr-drain-vs-session10-readings.md`** — the *rate* is settled going
   forward (one factory boot = one count; an OS boot tops up), but session 10's
   static `0x32` across many boots is still unexplained.  Keep measuring the
   counter at both ends of a cycle rather than trusting either story.
6. **`fan5702-dimming-register-bits.md`** — whether the FAN5702 dimming
   registers `0x30/0x40/0x50` take the datasheet's `0b11xxxxxx` or the
   bootloader's `0x36`; the on/off path (GENERAL `0x10`) is unaffected.
   *Would settle it:* a brightness sweep on the live unit, or datasheet Table 4.
7. **`usb-vusb-drop-idle-vs-intermittent.md`** — whether the USB gadget teardown
   is idle runtime PM (session 64) or an intermittent event (session 65: 30 s,
   90 s, and no drop in 376 s).  Only `twl6030_usb_irq()` disables `usb3v3`.
   *Would settle it:* a kmsg capture that spans the disconnect (the session-65
   run outlived the event), or a `VBUS_DET`/`linkstat` log in that handler.
8. **`kumo-handle-type-mismatch.md`** — the pvr render node exports a buffer and
   WPE's surface is created, but the first composite fails on a handle lookup.
   Session 91 ran it three times and got **three different** refusals — type
   mismatch (151), index out of range `0xFFFFFFFF` = handle **0** (149), and not
   allocated (150) — so it is not a fixed ABI disagreement.  The
   `PVR_ABI_COMPAT` struct-layout fork is **eliminated** (the shipped UM header
   has only the 32 arm, and `hCCBKernelMemInfo` is at +32 on both sides).
   *Would settle it:* a `pr_err` in `SGXDoKickBW` printing the field name and raw
   value of the handle that fails at the first submit (one module rebuild, one
   boot), or a `PVRSRVAllocHandle` trace.  Note the session-90 "run it on
   `card1`" test cannot work: the web process selects the main device's render
   node, and `card1`/`renderD129` are the same device.  (Sessions 90/91; page
   stays gray.)
9. **ARCHIVED (session 88)** — three open-stack items moved to
   `local/open_powervr_sgx/contradictions/`, rows struck through above.  Briefly: `USE_CODE_BASE` remains a
   named-write question; the srvinit-vs-powervr_sgx item was **resolved** in
   session 74 (one-context image + `pdtable` + list-0 load); the kick-offset item
   was **resolved and retracted** the same day (it is the DDK's own
   `MULTI_EVENT_KICK` behaviour, trap 392).
11. **The doorbell itself** (no file yet) — the SGX540's event program is
    entered once and never again (report 278), and the two cheap register-level
    explanations are now cleared: the kick offsets are the vendor's shape, and
    `event_pds_addr()` agrees with `srvinit` and lands well inside
    `OTHER_PDS_EXEC`'s 22-bit/64 MiB field (trap 393).  Open: whether `EVENT_KICK`
    (0x0ac8) / `EVENT_KICK2` (0x0ac0) *land*, and whether the shared level IRQ
    (`IRQF_SHARED`, also latched by the display) is being missed.  *Would settle
    it:* the §0b read-back from inside the driver around one NULL job.

*(`bt-firmware-tiinit-vs-wl1283.md` was open here until session 53; it is now
resolved — see the table above and report 238 §3.  Left out of the live list so
nobody re-runs the experiment.)*

Residual from the resolved `touch-bus` file: the touch driver/protocol
(CY8CTMA3 Gen3 / Munin) and the `tp_intr = 1035 → GPIO2_3` inference are open;
the bus (I²C2 `0x48072000` = Linux `i2c-1`) and address `0x65` are settled.

Residual from the resolved `twl-clk32kg` file: the `0xBC`–`0xBE` resource's
**name** is still open (needs `SWCU084`); `CLK32KG` itself is settled.

Two smaller residuals, not contradictions in their own right:
`66` still does not prove that the `0xDE` `count` field *is* the RPMB record, and
`100` still has "which MCT the loader parses" (`External MCT/HWV: Enabled`)
unidentified.

### Which files touch the same hardware

* `BOOTCTR_FCTRY` (three files, deliberately not merged): decrement **mechanism**
  → `71-bootctr-stage-decrement-vs-provision-only.md` (resolved); drain **rate** →
  `bootctr-drain-vs-session10-readings.md` (rate resolved); **out-of-range**
  behaviour → `expired-counter-nuke-vs-retry-halt.md` (open).
  `rpmb-key-kek-vs-fallback-literal.md` is adjacent: it asks what authenticates
  the record those three read and write.
* Display (three files): **lane count** → `118-vs-121-dsi-link-rate.md`
  (resolved); **bridge programming** → `111-vs-122-bridge-programming.md`
  (resolved); **timing-field split** → `open-dispc-dsi-timing-fields.md`
  (falsified); the byte order is `111-vs-123-tcon-byte-order.md` (resolved).
* WL1283/PMIC (resolved 2026-11-08): `twl-clk32kg-on-both-vs-0xbd-be-difference.md`
  — `CLK32KG` is APP-ON in both; the `0xBC`–`0xBE` resource is a different,
  still-unnamed resource (identity open).
* SGX540 **(ARCHIVED session 88 — `local/open_powervr_sgx/contradictions/`)**:
  **CACHE_CTRL** → `sgx540-cache-ctrl-breaks-dispatch.md` — the vendor's srvinit writes
  0x0000ffff at 0x0804, and on our open stack that value kills event dispatch
  entirely (bisected, session 78).  The PARTDM field semantics, the reset
  value, and the working system's live value are all unmeasured; the DDK's
  "CacheCtrl" registry apphint may mean the closed stack never ran 0xffff.
  Until measured, do not write 0x0804 (trap 411).
