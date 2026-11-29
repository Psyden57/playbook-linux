# Session 87 (absolute; Linux-era 81) — the µkernel became source; the launch-stub axis closed

> Numbering: absolute `87` (the project's chronological scheme — see
> `NUMBERING.md`).  Reports call this "session 81".

Date / span: 2026-11-28 (host-local; the unit was on UTC 2026-11-29 for part of it).
Unit state at the end: **Linux 7.3.3 on hd3**, `BOOTCTR_FCTRY = 0x1f`,
firmware `kick18ccb` (`d4087521…`), module `a0a2ad3f…`, GPU bound, `resets 0`.

## Goal of this session

Three things, in the operator's order: (1) the launch-stub rewrite (§118), which the
operator chose over falling back to the parked vendor stack; (2) the `libdbm`
source patch, approved for deployment because it retires an `LD_PRELOAD` shim; and
(3) — arising mid-session from the operator's questions — establish whether the
vendor µkernel is genuinely unavailable, and if not, what it actually is.

## Confirmed (measured, read in a file, or seen on the bench)

* **The `libdbm` 8× pitch bug is fixed at source, A/B-validated and DEPLOYED.**
  Stock `dbm.c` allocates 19 660 800 B for a 2 457 600 B request (8.00×); the
  patched `dbm.c` (`width = size; height = 1`) allocates 2 457 600 B (1.00×), same
  at 4 096 000 and 1 048 576 B.  Both arms built from committed sources by
  `tools/bench/gpu/build-libdbm.sh`, `dbm_stock.c` byte-identical to upstream
  `94ea3944` (`8270fdf1…`).  [report 285, incl. its "DEPLOYED" section]
* **Deployed and verified after a reboot:** patched library installed as
  `/usr/lib/libdbm.so.1.17.4948957` (`fb3b33507ea7b552088fa1104220e8c8`) with
  `.stock` (`9a49693765ec8d10d4710b7e9c897afc`) beside it; `catacomb.desktop`
  `Exec=catacomb` (shipped form); **zero** processes preload `dbmfix.so`; panel
  `dpms On`; omapdrm GEM 7 700 480 B in 3 objects.  [measured on the unit]
* **The USSE-side `emitpds` does NOT re-fetch the PDS program, at any cadence.**
  Control `s87ctl` (`d25a6f50…`, 7 emits, 7 one-shot flag loads) and experiment
  `s87every` (`6ea3abef…`, 7 emits, **0** flag loads) both read **entry = 2** with
  `tick = 0x101` (~257 passes), i.e. the emit executed hundreds of times and the
  program was fetched twice.  Both arms verified in the binary with `sgx-disasm`
  and both carry the `pds_size`/`pds_addr` loader patches.  [report 291]
* **`ATTR_SIZE = 9` is required.**  Setting it to 1 (`0x00013c01` → `0x00003c01`)
  makes the driver fail to come up: `microkernel did not start (EDM launch faulted:
  BIF int 0xc002 fault 0x7ac0000)`, `probe ... failed with error -5`, no
  `/dev/dri/card1`.  [report 289; experiment module `e68307ec…` kept as `.s87attr`]
* **The vendor 1.8 SGX540 µkernel BUILDS FROM SOURCE and reproduces the shipped
  image byte-for-byte.**  `ff69e400d5fd57c1e8afb3a58d1b8c5d`, 19 984 B, 2498
  instructions, **zero bytes different** from
  `eurasiacon/binary2_540_omap4430_android_release/.../ukernel/ukernel.bin`.
  [report 292; `tools/bench/gpu/build-vendor-ukernel.sh --check`]
* **The DDK 1.17 drop is kernel-module only** — 434 files, `eurasia_km/` only, no
  `.asm`, no `useasm`.  [measured: `tar tJf` on the vendored archive]
* **The 1.17 µkernel is embedded in the userspace library**, not the kernel module:
  `/usr/lib/libsrv_init.so.1.17.4948957` at offset **`0x121e0`**, 19 984 B, md5
  **`fb27ce82eaf6b85cdab189c8163ec1b7`**, 32-byte header byte-identical to the 1.8
  image's.  [report 293; extracted from a copy whose md5 equals the unit's file,
  `5816e36b…`]
* **The 1.17 and 1.8 µkernels are DIFFERENT programs:** `277 / 4996` words (5.5 %)
  identical, first divergence at word 8.  [report 293]
* **The 1.17 µkernel round-trips exactly** through `sgx-disasm` → `sgx-asm -c sgx540
  -b`: 4996/4996 words, `identical overall: True`.  Same for the 1.8 image.  A
  one-line `nop`→`idf` edit changes exactly one word at the same size.  [report 294;
  `tools/bench/gpu/ukernel-roundtrip.sh`]
* **Nine loader patch points, mapped in both images.**  The 1.8 source has nine
  `.export`ed patch labels; `uselink -label_header` gives their 1.8 offsets
  (`0x0e50 … 0x3e50`), and the same nine sentinels appear at 1.17 offsets
  `0x1ab0, 0x1ac0, 0x1ac8, 0x1b00, 0x1b10, 0x1bb0, 0x1bc0, 0x4608, 0x4620`.
  [report 295; `tools/bench/gpu/uk117-patchpoints.py`, 9/9 with matching names on
  both images]
* **The patch sentinel is the `BEEF` family, not `0xDEADBEEF`:** `0x000DBEEF`,
  `0x004DBEEF`, `0x008DBEEF`, `0x024DBEEF`, `0x028DBEEF`, each followed by the
  `limm` opcode `0xFC237150`.  Searching the source constant in either byte order
  finds nothing in either image.  [report 295]
* **We already re-point `EVENT_OTHER_PDS_EXEC` host-side**, with the vendor's
  `PDSExecBase`-relative encoding (`pvrsgx_fw.c:680` + `event_pds_addr()` at
  `:577-585`), and the debugfs `pds` node reports `offsets match: yes` /
  `resolved target ... is exactly the PDS0 stub`.  [report 290]
* **The 1.8 and 1.17 control-block ABIs agree** field for field: `HC_INIT 0`,
  `HC_POWER 1`, `HC_CLEANUP 2`, `HC_TIMERCLK 6`, `HC_INTFLAGS 8`, `HC_INTCLEAR 9`
  all match `sgx_mkif_km.h`, and `HC_BGBLOCK 15` is the DDK's `ui32PerfGroup` at
  `+0x3c`, deliberately reused because `powervr_sgx` has no HWPerf.  [report 292 §]
* **The production firmware recipe reproduces exactly:** `UK_CCBTRACE=1` **without**
  `UK_WAITLOG`, with `UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100`,
  rebuilds `kick18ccb` to `d4087521803889e860e6eccf1cb3c995`.  [measured this
  session while validating an edit was byte-neutral]
* **Bench at the close:** Linux 7.3.3 on hd3 (`/dev/loop0` ext4), GPU bound
  (`powervr_sgx` → `56000000.gpu`), `resets 0`, `BIF_FAULT 0`, `usb0`
  `169.254.0.1/16` UP, `wlan0` `192.168.0.232/24` UP, dropbear running, catacomb
  running, panel `dpms On`, `BOOTCTR_FCTRY 0x1f` (`pbrpmb: topup: 0x1f >= threshold
  0x1e, no write`).  [measured]

## Inferred (reasoning from evidence, not directly measured)

* **Stage 3 (making our µkernel the vendor's dispatcher) has no viable
  construction.**  Rests on three measured negatives: the USSE emit does not
  re-fetch at any cadence (report 291); emitting at `init_set`'s task end faults the
  launch (`BIF int 0xe000 fault 0xfef4000`, from the session-76 record); and the
  vendor's `phas` sequence at every task end regressed when tried.  **Strength:
  strong for the emit path, medium for the conclusion** — a construction we have not
  imagined could still exist.
* **Single-instruction experiments on the vendor 1.17 µkernel are now possible.**
  Rests on report 294 (exact round-trip) + report 295 (patch points known).  Not
  yet attempted.  **Strength: high on feasibility, untested in practice.**
* **A 1.8 µkernel would not substitute for the 1.17 one**, despite the identical
  ABI.  5.5 % code similarity.  **Strength: high** — but whether the 1.17 *loader*
  would accept a 1.8-built image is untested.
* **`ATTRIBUTE_SIZE = 9` is load-bearing and its meaning in our configuration is
  unexplained.**  1 fails the probe, 9 works, and 9 (144 B = 36 words) is too small
  to cover the control-block words our event handler reads (to `0x3c` = 240 B), so
  it is not a window over our handler either.  **Strength: strong that it is
  required, none for why.**

## Dead ends and wrong assumptions (valuable — do not skip)

**Seven plausible-looking conclusions this session, six wrong, all caught by a
check that cost seconds.**  The pattern is the session's real lesson.

1. **"letux `1.8.869593` gives us the OMAP4 glue."**  Wrong: our own
   `Pdrive/GFX_Linux_DDK-master` *is* `PVRVERSION_BUILD 869593`, and a blob-by-blob
   SHA comparison is **199 identical, 0 differing, 2 missing**.  Killed by one
   `md5sum`.  [report 284 — the operator caught this, not me]
2. **"pvrports' TODO means they run 1.8 blobs."**  Wrong: their APKBUILD is
   `pkgver=1.17.4948957` on both branches, and we deploy exactly their `edge`
   source.  Killed by reading the packaging instead of the README.  [report 284]
3. **"Setting `DM_EVENT` is a one-bit experiment."**  Empty: `0x00013c01 & 0x00001800
   = 0x00001800` — the bit was already set, so the write would have been a **no-op**
   and the result meaningless.  Killed by printing `& MASK`.  [report 287]
4. **"`ATTRIBUTE_SIZE 9` against a 1-unit segment is incoherent."**  Wrong twice
   over: `DATA` (what the PDS DMAs) and `ATTRIBUTE_SIZE` (what the DOUTU consumes)
   are **different quantities**, and forcing 1 **stops the driver coming up
   entirely**.  Killed by a boot.  [reports 288/289]
5. **"Stage 1: we never re-point `OTHER_PDS_EXEC`."**  Wrong: `pvrsgx_fw.c:680` has
   always done it, with the same `PDSExecBase` subtraction, four lines below the
   comment I quoted.  Killed by grepping the per-core field name.  [report 290]
6. **"A/B: stock 1.00×, patched 1.00×."**  Invalid: the shell copied the patched
   library before the first arm ran, so both arms were the same build.  Killed by
   printing each arm's md5 beside its result.  [report 285 / trap 450]
7. **"The 1.17 image has no patch sentinels."**  Wrong: the sentinel is
   `0x000DBEEF`, not `0xDEADBEEF`.  Searching the source constant finds nothing —
   **including in the 1.8 image we build ourselves**, which was the control sitting
   right there.  [report 295 / trap 457]

**Genuine dead ends, measured:**

* **The USSE emit hypothesis.**  Built and measured twice now (session 76's
  `rearm9`, and this session's every-pass `s87every`); the entry counter stays at 2.
  Closed.
* **`libdbm`'s SONAME.**  My first build had none, because upstream gets
  `libdbm.so.1` from libtool and a direct `-shared` link does not.  Caught before
  deploying; `-Wl,-soname,libdbm.so.1` added.
* **`sgx-asm`'s default output is TEXT HEX.**  Without `-b` the reassembly is
  2.25× larger and reads as a mismatch — which is exactly what I concluded first.
* **The 1.17 µkernel is not in `libsrv_init`'s `.rodata` as "code-like" bytes.**
  Entropy and printable-ratio scans both missed it.  Found by searching for the
  header magic instead.

## Unknown / open questions

* **Does the 1.17 loader accept a 1.8-built µkernel?**  The ABI matches and the
  code does not, so this is a real question.  *Settle with:* one boot deploying a
  1.8 build and reading `open microkernel` + `hostctl init`.
* **What does the 1.17 µkernel do differently at the state emit?**  Now measurable:
  deploy it (or an edited copy) and read `VDM_WAIT_FOR_KICK` b0.  *This is the
  session-88 experiment.*
* **Why is `ATTRIBUTE_SIZE` 9 required?**  Its value is load-bearing and its meaning
  in our configuration is unexplained (see Inferred).
* **Would the open driver talk to the 1.17 µkernel directly?**  Never tried.  The
  driver today loads our own image; the ABI matches, so it is plausible.
* **The `-O2` segfault in `useasm`.**  The post-assembly listing path crashes under
  `-O2`, works under `-O0`.  Not investigated; upstream UB.

## Superseded / uncertain

* **Trap 396's `EVENT_HOST_ENABLE` b29 test is invalid** — it said b29 set proves
  init ran; the vendor writes `SW_EVENT` only (`0x4000`), so b29 must be **clear**.
  The `0x20004000` it trusted was an artefact of an earlier revision of our own
  µkernel.  Corrected in place; use `SC_VERSION` or `hostctl init`.
* **DECISIONS §115's premise is retired** (by §137).  It said the vendor binary is
  never a deployment target; that rested on a `mkukfw` *format* mismatch which
  applies only to the blob, and the µkernel is now buildable from source.
* **Report 294's "1.17 ships with zero `0xDEADBEEF`" is corrected** by report 295 —
  the sentinel is `0x000DBEEF`.  Report 294 is corrected in place.
* **Trap 451's "we never write it"** is corrected in place by report 290: we write
  all three registers, host-side.

## Artefacts produced

**Reports** (all in `docs/reports/`): 285 (libdbm fix + deploy), 286 (launch stub
named `EVENT_OTHER_PDS_*`), 287 (DM_EVENT withdrawn), 288 (rewrite scoped), 289
(`ATTR_SIZE` required — stage 2 closed), 290 (stage 1 does not exist), 291 (USSE
emit does not re-fetch — axis closed), 292 (vendor µkernel builds from source,
byte-identical), 293 (1.17 µkernel extracted; 5.5 % shared with 1.8), 294 (1.17
round-trips exactly — editable), 295 (nine patch points mapped).

**Tools** (`tools/bench/gpu/`): `build-libdbm.sh`, `dbmcheck.c`,
`build-vendor-ukernel.sh`, `extract-uk117-ukernel.sh`, `ukernel-roundtrip.sh`,
`uk117-patchpoints.py`.

**Vendored** (`kernel/vendor/dbm-1.17.4948957/`): `dbm.c` (patched), `dbm_stock.c`
(unpatched control, byte-identical to upstream), `dbm.h`, `dbm_helpers.{c,h}`,
`config.h`, `include/`.

**Device-side changes** (all on hd3): `/usr/lib/libdbm.so.1.17.4948957` replaced
with the patched build (`fb3b3350…`), `.stock` preserved; `catacomb.desktop`
`Exec=` back to `catacomb`; `/lib/modules/7.3.3/.../powervr_sgx.ko` =
`a0a2ad3f…` with `.s87clean` = `96368b07…` and `.s87attr` = `e68307ec…` preserved;
firmware `kick18ccb` restored (`d4087521…`) with `.prod87`, `.e_ctl`
(`d25a6f50…`), `.e_every` (`6ea3abef…`) preserved.

**Docs**: 8 new traps (450–457), trap 396 corrected, DECISIONS §135 (fix a defect
where it lives), §136 (a policy resting on our own instrument is not a policy),
§137 (retire §115's premise), STATE/HANDOFF/ROADMAP/INDEX updated.
