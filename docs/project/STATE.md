# Current state

## Current state — 2026-11-29 (session 88)

**Bench at the session-88 close (measured).**  Linux **7.3.3** (`Linux 7.3.3
armv7l`, `PRETTY_NAME="Nura edge"`) on hd3, root `/dev/loop0 on / type ext4
(rw,relatime,nobarrier)`, uptime 21.9 h.  Region 0 **`0x02C1DDC2`** — no flash,
and **recomputed this session** from `boot/chainloader/kernel.img` (10 450 520 B,
sha256 `70474c01…`, magic `0xD7C82D1F`; `zlib.crc32(img[:-4])` = `0x02C1DDC2` =
the file's own `end-4` field).  Region 1 `20a5edd3…`.  hd3 = the session-71
rebake `5d3eac8f…`.  Firmware **`kick18ccb`** (`d4087521…`), module
**`a0a2ad3f…`**, GPU bound to `56000000.gpu`, `resets 0`, `BIF_FAULT 0`.
`usb0` `169.254.0.1/16` UP; **`wlan0` UP on `192.168.0.232/24`** (DHCP — it
changed twice this session, so read it); dropbear running (2); `catacomb`
running; panel `bl_power` 0, `card0-LVDS-1` `connected`; battery `Full` 100 %,
4.152 V.  **`BOOTCTR_FCTRY` was NOT re-read this session**: the boot's `pbrpmb`
line had scrolled out of dmesg (21.9 h uptime, ring wrapped), so the last
measurement remains session 87's **`0x1f`** — read it fresh next session.  **No
restore required** — the unit is as session 87 left it; **no** firmware, module,
flash, media or RPMB write this session.  Device-side files deployed: **none**.

**THE OPEN `powervr_sgx` STACK IS PARKED AND ARCHIVED; THE CLOSED STACK IS THE
ACTIVE GRAPHICS ROUTE AGAIN (DECISIONS §140, operator).**  Sessions 72/73–88 were
spent on the open port and it did not produce a frame; its remaining path is a
launch-contract project with no guarantee, while the closed stack renders today.

* **What moved:** sessions 73–88, reports **276–297**, the 15 `sgx540-*`
  captures, the 5 `sgx540-*` contradiction files, and the two SGX540 reference
  factsheets → `local/open_powervr_sgx/` (gitignored, with its own README and the
  removed canonical sections in `canonical/`).  **~1 MB of prose left the
  tracked tree**: KNOWN-ISSUES 6478 → 5173 lines, DECISIONS 5636 → 4620,
  ROADMAP 1184 → 309, HANDOFF 613 → 446.
* **Every removed section keeps its NUMBER and title** as a two-line stub
  pointing at the archive, so `trap 447` or `§132` in an old note still resolves.
  **Kept in full** because they are not open-stack findings: §107 (the browser's
  GBM gap), §119 (measure the renderer, never `map_files`), §135, §134, §136,
  §113, §116, §114, §126, and traps 449/450/452/453/456/458/459/460.
* **The code stays tracked** (`rootfs/powervr-sgx/`, `tools/bench/gpu/`, the
  vendored DDK), so the work is reproducible if resumed.
* **Why it was parked, in four facts** (all closed by measurement): the VDM never
  leaves the control stream in a stalling frame (`VDM_WAIT_FOR_KICK` b0 = 0
  throughout); **`MTE_EMIT` b17 holds it there**; the client is proven against
  the DDK's own 540 capture, so the wall is µkernel-side; and nine explanation
  axes were closed, ending with the launch-stub rewrite (three stages, three
  negatives).  Session 88 showed the vendor-µkernel control is also a project:
  our loader rejects the image's patch form **and** our launch has no PDS-input
  routing (`DOUTD`/`DOUTA`) to feed it — **both designs need a PDS-level dispatch
  layer this port does not have** (reports 296/297).

**WHAT IS ACTIVE NOW — the closed stack, and the browser as the first
measurement.**  `pvrsrvkm_omap4_sgx540_120` binds and catacomb composites on the
SGX (sessions 55/56, validated on the panel); the closed userspace is installed
on the root.  **It is parked by ONE thing: `/etc/modprobe.d/powervr-open.conf`'s
`install pvrsrvkm_omap4_sgx540_120 /bin/false`.**  `/etc/modules` already
requests the module and `modprobe -n -v` prints exactly that override.  **No
flash is needed** — verified by taking the module's modversions against a module
that loads today: `module_layout` is identical (`0x4b198d2a`) and **77/77**
shared versioned symbols agree, so the installed closed module is ABI-identical
to the running kernel.  `CONFIG_SGX` is **not** a built-in core the module links
against; it is only the Makefile switch that *builds* `pvrsrvkm_*.ko`
(`always-y += pvr`), so a kernel without it runs the module fine.  **Unparking =
delete that one file and reboot**; rollback is rewriting it.  **Both outcomes pay:** renders → desktop and
browser path live, the µkernel project optional; fails → the vendor route closes
with data instead of assumption.

* **The browser is the real gap, and it is not the render wall.**  Report 275
  proved WPE's blocker is `gbm_bo_get_fd_for_plane()` returning −1 — a
  **userspace GBM capability**.  The closed stack's own tree exports PRIME
  handles, which is why the desktop works there; upstream Mesa has no pvr GBM
  backend and pvrports' source is not held.  **netsurf is explicitly not a
  substitute** (operator: modern pages do not load) — the requirement is
  WebKit/Kumo.

## Previous state — 2026-11-28 (session 87)


**Bench at the session-87 close (measured).**  Linux **7.3.3** on hd3
(`/dev/loop0` ext4).  Region 0 **`0x02C1DDC2`** (no flash all session; host image
`boot/chainloader/kernel.img`, 10 450 520 B, sha256 `70474c01…`).  Region 1
`20a5edd3…`.  hd3 = the session-71 rebake `5d3eac8f…`.  **`BOOTCTR_FCTRY 0x1f`**
(`pbrpmb: topup: 0x1f >= threshold 0x1e, no write`; record@196 = `1f000000`) —
≈6 counts spent this session, still above the 0x1e threshold so no write occurred.
Firmware **`kick18ccb`** (`d4087521…`), module **`a0a2ad3f…`** (production shape:
the session-87 rebuild with no experiment gates).  GPU bound to `56000000.gpu`,
`resets 0`, `BIF_FAULT 0`.  `usb0` `169.254.0.1/16` UP; `wlan0` `192.168.0.232/24`
UP; dropbear running; catacomb running; panel `dpms On`, `bl_power` 0; omapdrm GEM
**7 700 480 B in 3 objects** (`Total 3 objects, 7700480 bytes`).  **No restore required** — the unit is on Linux and
bootable.  Device-side files deployed this session: the patched `libdbm` (see
below), `catacomb.desktop` `Exec=catacomb`, and the module; all with the prior
copies preserved under `.stock` / `.s87clean` / `.s87attr` / `.prod87` / `.e_ctl` /
`.e_every`.

**The session's shape, in one line per axis.**  The launch-stub axis is **CLOSED by
measurement** (reports 289–291: stage 2 failed the probe, stage 1 does not exist,
stage 3 has no viable construction — the USSE emit does not re-fetch the PDS program
at any cadence).  The vendor µkernel went from "unavailable" to **buildable at 1.8
(byte-identical) and extracted-and-editable at 1.17** (reports 292–295).  The
`libdbm` shim is retired (report 285).  The render wall itself is **unchanged**.



**THE LAUNCH STUB IS NAMED — `EVENT_OTHER_PDS_{EXEC,DATA,INFO}`, a second PDS task
that emits the microkernel's `INITUKERNELPRIMARY1` USE task — and the triple is
CLOSED as a lead: the registers are ones we already write, with our own coherent
values (report 287 withdraws 286's "one bit" experiment).**  This is DECISIONS §118's "largest remaining structural difference" pinned
to specific registers and a specific program.  Report 286.  It came from the
operator's pointer to `codeberg.org/Garnet/sgx540-reversing` (the Galaxy Tab 2 —
same OMAP4430 + SGX540), whose `pds_init` README correctly claims it is "patched
with the address of the main microkernel binary"; its blob turns out to be
**byte-identical to our DDK's `g_pui32PDSUKERNEL_INIT_PRIM1`**, so the repo
contributed the pointer, not new material.

* **The mechanism (`sgxinit.c:4199-4201`).**  The vendor's init script writes the
  triple immediately after `EVENT_KICKER` and before `EVENT_PDS_ENABLE`.  It
  starts the `sgxinit_primary1_pds` program, whose `DOUTU0` is patched with
  `SetUSEExecutionAddress(… GetuKernelProgramINITUKERNELPRIMARY1Offset())` — the
  USE entry address of the microkernel's bulk (`:1866-1899`) — and whose `DATA` is
  that program's data-segment size in 16-byte units (`:3639`, `32>>4 = 2`).  **So
  the event PDS program is not what starts the microkernel; a separate PDS task
  emits the init USE task.**
* **We never write it.**  A grep of `pvrsgx_fw.c`/`pvrsgx_core.c` finds one
  comment and no write, `pvrsgx_core.c` defines no `other_pds_*` field, and the
  live `status` carries no `OTHER_PDS_*` at all.  `EVENT_PIXEL_PDS_*`
  (0x0a5c/0x0a60/0x0a64) also read **all-zero**, so the pixel/secondary PDS class
  is unprogrammed too.
* **The main confound is CLEAN but not decisive:** the idle `status` reads
  `hostctl init 0x1`, so the init task **did** run — via the event path.  So
  `OTHER_PDS` is a difference in *how* init is started, not *whether*, which makes
  it **less** likely to be the wall (the stall is downstream of init) without
  closing it.
* **A real error in our own record was caught and corrected: trap 396 is
  retracted in part.**  It said `EVENT_HOST_ENABLE` b29 (`0x0130 = 0x20004000`)
  proves init ran.  **That is backwards.**  The vendor writes `SW_EVENT` only to
  that register (`:3904,3917`; `SW_EVENT` = `0x4000`), so **`0x4000` is the
  correct value and b29 must be CLEAR**; the `0x20004000` was an artefact of an
  earlier revision of *our own* µkernel that ORed `TIMER` into `HOST_ENABLE` and
  stormed irq 147 to the kernel's limit (`ukernel.py:1070-1080`).  **Use
  `SC_VERSION` (ctlblk 0x18) or `hostctl init`, never b29 of 0x0130.**
* **The static step was done and it CLOSES the line (report 287).**  286 proposed
  setting `DM_EVENT` (`0x1800`) as a one-bit experiment.  **`DM_EVENT` is already
  set in ours:** `0x00013c01 & 0x00001800 = 0x00001800`, so it would have been a
  **no-op** — and the "bit did not move the wall" result would have been true and
  meaningless.  The real difference is **b16 alone** (`ours ^ vendor =
  0x00010000`), bit 3 of `ATTRIBUTE_SIZE`, a *per-program* field.  And our value is
  **impossible** under the vendor's layout (144 B of attributes in a 16 B
  segment), which proves the two names share an offset but not an encoding.  **So:
  `EXEC` we already write, `DATA`/`INFO` are per-program and coherent for ours,
  and the launch-stub rewrite (§118) is the only remaining option — the operator's
  call, not a boot.**  Trap 452: never read a bit out of a hex constant by eye.

**THE 1.17 µKERNEL IS EXTRACTED, AND IT IS A DIFFERENT PROGRAM FROM 1.8 (report
293).**  The 1.17 drop is kernel-module only, so the µkernel cannot be built from
source the way the 1.8 one now can — but it **is** shipped, embedded in the userspace:

* **`/usr/lib/libsrv_init.so.1.17.4948957` at offset `0x121e0`, 19 984 B, md5
  `fb27ce82eaf6b85cdab189c8163ec1b7`**, and its 32-byte header is byte-identical to
  the 1.8 image's.  Found by searching for that header magic — entropy and
  printable-ratio scans both missed it.  Disassembles cleanly (2498 instructions).
* **Measured difference: only `277 / 4996` words (5.5 %) are shared with the 1.8
  build**, first divergence at word 8.  So the **ABI matches** (every `HOST_CTL`
  field agrees — report 292) but the **code does not**: the vendor reworked the
  µkernel substantially between 1.8 and 1.17.  **This is the opposite of what I
  suggested before measuring**, and it partly deflates report 292's new option.
* **The fork is therefore three-way, not two:** (a) 1.8 µkernel + 1.8 `libsrv_um` —
  a coherent pair we can build but do not run; (b) the 1.17 µkernel — extracted **and
  fully editable**: it round-trips exactly through `sgx-disasm` → `sgx-asm -c sgx540
  -b` (all 4996 words identical, report 294), and a one-line edit round-trips to one
  changed word; (c) the open µkernel — still stalled at the state emit.
* **The 1.17 patch points are now MAPPED (report 295) — nine of them.**  Report 294
  said the image had "zero `0xDEADBEEF`"; **that was a search error.**  The sentinel
  is the **`BEEF` family** (`0x000DBEEF`, `0x004DBEEF`, `0x008DBEEF`, `0x024DBEEF`,
  `0x028DBEEF`), stored as the immediate of a `limm` (`fc237150`) — searching the
  source constant finds nothing even in the 1.8 image we build.  Sites in 1.17:
  `+0x1ab0, +0x1ac0, +0x1ac8, +0x1b00, +0x1b10, +0x1bb0, +0x1bc0, +0x4608, +0x4620`
  (`IUKP1_PDSConstSizeSec`…`ELB_PDSDevAddr`).  The 1.8→1.17 delta is **not**
  constant, so they are found by sentinel, not offset.
  `tools/bench/gpu/uk117-patchpoints.py` prints them, 9/9 with matching names on
  both images.  **An edit at one of those words is overwritten at load time and
  measures nothing** (trap 457).
* **By-product worth having:** neither µkernel contains an `emitpds` (0 sites in
  both), so the PDS dispatcher is a separate PDS program in both — consistent with
  reports 290 and trap 455.
* Reproducible: `tools/bench/gpu/extract-uk117-ukernel.sh` (self-checks the md5;
  non-fatal on mismatch, since a userspace update would legitimately carry a new
  µkernel).

**THE VENDOR µKERNEL NOW BUILDS FROM SOURCE AND REPRODUCES THE SHIPPED IMAGE
BYTE-FOR-BYTE (report 292).**  DECISIONS §115 said "the vendor binary is evidence,
never a deployment target"; that reasoning rested on our loader needing a `mkukfw`
manifest the blob lacks, which only applies to **the blob**.  The DDK ships the
complete assembler (`eurasia/tools/intern/useasm`, ~60k lines) and the µkernel's
USE assembly, so it can be **built**.

* **Verified:** assembling `eventhandler.use` + `sgx_init.use` + `sgx_timer.use` +
  `sgx_utils` and linking in the DDK's documented order (`Linux.mk:74-79`,
  `sgx_utils` **last**) gives **`ff69e400d5fd57c1e8afb3a58d1b8c5d`, 19 984 B,
  2498 instructions — zero bytes different** from the shipped `ukernel.bin`.
  Each module's object body is byte-identical too (only the `USEOBJ` timestamp
  differs).
* **Reproducible:** `tools/bench/gpu/build-vendor-ukernel.sh --check` does the
  whole thing from a clean directory.  It carries the five workarounds an "<io.h>"
  shim, the gawk headers, `-DSGX540 -DSGX_CORE_REV=120`, **`-DSUPPORT_SGX540`**
  (without it the tool builds then fails *at the end of a run* with "No default
  target"), and a bison-3.x `YYLLOC_DEFAULT` replacement — plus the `-O0` build,
  because `-O2` segfaults in the post-assembly listing path (upstream bug).
* **What it changes:** the µkernel is now a source artefact we can rebuild, diff,
  patch and emit in our own format.  Questions this project treated as
  unanswerable — "what does the vendor's µkernel do here", "is our image
  behaviourally different because of the µkernel" — become `grep` and a build.
* **What it does not change:** the vendor µkernel is DDK **1.8** and our driver is
  **1.17**, so their interfaces differ and a 1.8 µkernel needs a 1.8 `libsrv_um`
  (source in the drop, unverified).  **The render wall is untouched.**
* **Open decision for the operator:** whether "build the vendor's 1.8 µkernel +
  its 1.8 UM" is a better route to a first frame than the open stack.  That is a
  real fork and should be taken deliberately.

**THE LAUNCH-STUB REWRITE IS SCOPED AND ITS CHEAPEST STAGE IS MEASURED AND CLOSED
(reports 288/289).**  Operator decision: rewrite rather than fall back to the
parked vendor stack.

* **The vendor starts the microkernel in three chained PDS→USE tasks** (report 288):
  host starts the init PDS task (`EVENT_OTHER_PDS_*`), `InituKernelPrimary1`
  emits **two** more (Secondary and Primary2, both with `PDSSEQDEPENDENCY`) and
  ends `phas`/`nop.end`, and **`InituKernelPrimary2` re-points `0x0a68`/`0x0a6c`
  from the GPU side** at the event program (`sgx_init.use.asm:207-230`, patched by
  `sgxinit.c:2813-2821`).  We emit none of that: our whole image has **one**
  `emitpds` (the loopback) and **no store to 0x0a68/0x0a6c** — the three
  substantive differences are no Primary2 emit, no GPU-side re-point, and no
  `PDSSEQDEPENDENCY` chaining.
* **Stage 0 answered:** we write `0x0a6c = 1` and `0x0a70 = 0x00013c01`
  ourselves and deliberately; the values describe **our** 4-word stub.
* **Stage 2 (re-point the parameters from the host) is CLOSED by measurement.**
  Report 288 read the `ATTRIBUTE_SIZE` 9 (144 B) against our 1-unit (16 B) segment
  as incoherent and set it to 1.  **The driver then does not come up at all:**
  `microkernel did not start (EDM launch faulted: BIF int 0xc002 fault 0x7ac0000)`,
  `probe ... failed with error -5`.  So `ATTR = 9` is **required** and `DATA` and
  `ATTRIBUTE_SIZE` are **different quantities** that are not expected to agree
  (trap 453).  Reverted: `a0a2ad3f…` restored, driver bound, zero "did not start",
  `0x0a70` back to `0x00013c01`.
* **Stage 1 DOES NOT EXIST either (report 290).**  `pvrsgx_fw.c:680` already writes
  `cr->event_pds_base` with `event_pds_addr(sdev)`, and that helper performs **the
  same `PDSExecBase` subtraction the vendor does** — so report 286's "we write a raw
  address" was wrong (trap 454: the driver reaches the register through a per-core
  table field, which two name/constant greps missed).  And the debugfs `pds` node
  shows the target is **our PDS0 stub** (6 words), where the vendor's register holds
  a **220-word dispatcher**.  **So the remaining difference is WHO DISPATCHES** —
  PDS in the vendor's design, the µkernel in ours (DECISIONS §132), now visible in
  the launch registers.
* **Stage 3 is CLOSED BY MEASUREMENT (report 291) — the launch-stub/dispatcher
  axis is done.**  The missing mechanism was a USSE-side `emitpds` that re-fetches
  the PDS program.  The record already had a negative (`rearm9`) with one hole: the
  one-shot flag was consumed by the **first** task end at boot, so the emit fired
  once, early, and never on a pass a fetch could follow.  Closed with
  `UK_REARM_EVERY=1` (emit at **every** task end, no flag) against a one-shot
  control, same tree:

  | arm | emits | flag loads | entry | tick |
  |---|---|---|---|---|
  | control `s87ctl` `d25a6f50…` | 7 | 7 | **2** | `0x101` |
  | every `s87every` `6ea3abef…` | 7 | **0** | **2** | `0x101` |

  `tick = 0x101` (~257 passes) proves the emit executed hundreds of times; the
  program was still fetched exactly twice.  Both arms verified in the binary
  (7 `emit.t2` sites, `sgx-disasm`) and both carry the `pds_size`/`pds_addr`
  patches.  **So a USSE-side `emitpds` does not cause a PDS fetch at any cadence**,
  and with the two earlier negatives (emit at `init_set`'s end faults the launch;
  `phas` at every task end regressed) **stage 3 has no viable construction.**
* **The launch-stub / dispatcher axis is therefore CLOSED** — the ninth such axis
  (traps 416, 425, 427, 446, 447, 448, 449, 451–455).  Per the abort condition
  agreed before this work, **the parked vendor stack is now the answer unless the
  operator chooses otherwise.**  The remaining difference from the vendor is
  structural: their `EVENT_PDS_EXEC` points at a 220-word dispatcher that issues
  its own `doutu` per event; ours points at a 6-word stub that hands every event
  to the µkernel.
* **`ATTRIBUTE_SIZE` is load-bearing and not understood:** `1` fails the probe
  (report 289), `9` works, and 9 (144 B = 36 words) is too small to cover the
  control-block words our event handler reads (to `0x3c` = 240 B), so the field is
  not a window over our handler either.  Only "9 is required" is established.
**THE LIBDBM 8× PITCH BUG IS FIXED AT SOURCE, A/B-VALIDATED AND DEPLOYED — the
`LD_PRELOAD` shim is RETIRED.**  `libdbm` asked for `width=1, height=<bytes>,
bpp=8`; omapdrm aligns the scanline pitch to 8, so every buffer was allocated 8×
too large.  Report 271 diagnosed it and we worked around it with an `LD_PRELOAD`
on `ioctl` (`tools/bench/gpu/dbmfix.c`).  maemo-leste publishes the source under
LGPL-2.1, and it **is** the library we ship.  Report 285; DECISIONS §135; trap 450.

* **Deployed the same session with the operator's approval** ("the libdbm patch is
  cleaner").  The patched library (`fb3b3350…`) is installed as
  `/usr/lib/libdbm.so.1.17.4948957` with `.stock` (`9a496937…`) preserved beside it,
  and `catacomb.desktop` `Exec=` is back to the shipped plain `catacomb`
  (`.dbmfix-bak` kept).  **The first build had no SONAME** — upstream gets
  `libdbm.so.1` from libtool and a direct `-shared` link does not, which would have
  let the loader record the *file name*; `build-libdbm.sh` now passes
  `-Wl,-soname,libdbm.so.1`.
* **Verified after a reboot:** **zero** processes preload `dbmfix.so`, catacomb is
  up and maps the patched file, panel `dpms On`, and omapdrm GEM is **7 700 480 B
  in 3 objects — identical to the shim's result.**  That identity is the correct
  outcome, not a null: the shim already achieved 1.00×, and what changes is that the
  fix is now **unconditional** instead of depending on an environment variable
  inherited from catacomb.
* **Owed:** retire `tools/rebake-hd3.sh`'s `DBMFIX_SO=` argument so the next hd3
  rebake does not reintroduce the shim.

* **The fix is `width = size; height = 1`** — one wide 8-bpp scanline, so the
  pitch is already 8-aligned and `size == pitch`.  Upstream has not fixed it
  (last `dbm.c` change `17ba0239c0`, 2025-01-08, a prime-fd flag fix), so this is
  a carried patch.
* **Measured through the library's own `dbm_buffer_create()` against omapdrm,
  reading the kernel's GEM total delta:** 2 457 600 B → **19 660 800 B (8.00×)
  stock** vs **2 457 600 B (1.00×) patched**; the same 8.00× → 1.00× at
  4 096 000 and 1 048 576 B.  Both arms built by
  `tools/bench/gpu/build-libdbm.sh` from committed sources (`dbm_stock.c` is
  byte-identical to upstream, `8270fdf1…`), each pushed with its md5 printed and
  each run with its own library in place.
* **The first A/B attempt was invalid** — the shell had copied the patched
  library before the first run, so both arms read 1.00×.  Caught by printing each
  arm's md5 beside its result (trap 450: an A/B is two runs with the arms
  actually in place).
* **Not deployed, and deliberately.**  The desktop is **llvmpipe**
  (`/usr/lib/dri/` does not exist, no closed `pvrsrvkm` loaded), so nothing renders
  on the SGX — but `libdbm` *is* live: `catacomb`, `tabula` and `epitaph` all map
  `/usr/lib/libdbm.so.1.17.4948957` via `DBMFIX=1
  LD_PRELOAD=/usr/local/lib/dbmfix.so`, launched through
  `/usr/share/wayland-sessions/catacomb.desktop`
  (`Exec=/usr/local/bin/catacomb-dbmfix`).  Live omapdrm GEM is 7 700 480 B in 3
  objects.  So the source patch **replaces a workaround that is currently
  carrying the desktop**; retiring the shim touches the live compositor and is
  the operator's call.
* **Toolchain gotcha, recorded:** `local/toolchains/armv7-eabihf` is **glibc**
  and its output will not load on the musl unit.  Use `MUSL_CC`.
* **Nothing here bears on the render wall** (omapdrm is scan-out); the SGX540
  stall is exactly where session 86 left it.

**Bench at the session-87 open (measured, not assumed).**  `7.3.3`, up 55 min at
the open.  Firmware **`kick18ccb`** (`d4087521…`) and module **`96368b07…`**, both
matching §1.  **`BOOTCTR_FCTRY 0x25`** — `pbrpmb: topup: 0x25 >= threshold 0x1e,
no write`, `record@196 = 25000000`; HANDOFF §1's `0x31` was stale and is
corrected.  `resets 1` on this boot, so any *render* measurement would need a
fresh boot — none was needed here (the harness allocates, it does not render).
`usb0` up; `wlan0` down.  Desktop llvmpipe, measured.  DRM mapping:
`card1`/`renderD129` = pvr, `card0`/`renderD128` = omapdrm, `dri/0/gem` =
omapdrm's record.

## Previous state — 2026-11-28 (session 86)

**THE µKERNEL-INSTRUMENT QUESTION IS DISSOLVED AND THE WALL IS NOW A REGISTER
FACT: THE VDM NEVER LEAVES THE CONTROL STREAM, AND `MTE_EMIT` b17 IS WHAT HOLDS
IT THERE.**  HANDOFF-86 §0b asked whether the VDM's state record ever gets its
USE task *admitted*, as a µkernel instrument.  **No µkernel — ours or the
vendor's — dispatches that task**, so there was no site to instrument; that was
settled statically, then the hardware's own status register answered the
question in four boots.  Trap 447; DECISIONS §132.

* **The premise was wrong, and four sources said so before a boot.**  Our image
  writes `VDM_CTRL_STREAM_BASE` (0x238) from `cmd+0x250`, pulses `VDM_START`
  (0x200), then `lapc` — and **never reads 0x238 back**
  (`grep 'ldr #142'` = 0 hits), so it cannot walk the stream.  The vendor's
  `KickTA` writes the same two registers **unconditionally**
  (`ta.asm:3450`, `:4630`; the guarded copies are inside
  `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define).  The DDK
  spec says USSE execution "is triggered by the **SGX PDS hardware component**"
  (`Microkernel.Overview.1.1.5` §5), and the clone's own `docs/PDS.md` agrees.
  So an "admission counter" would have been a store at a site that does not
  exist — trap 430's cost with no possible upside.
* **The instrument that does exist: `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS
  b0**, named in `sgx540defs.h:1150` and read by the vendor's own per-core debug
  dump (`sgxinit.c:1073`); the vendor polls it as "wait for VDM to go idle"
  (`ta.asm:3134-3148`, exit on 1).  Read through the driver's `status` node via
  two new per-core fields (module `27d6fedf…`).
* **Validated on this silicon, with the transition seen in real time.**
  Idle **1**; the stalling frame **0** at every sample through the full 2 s in
  **two clean boots**; `SGXGEN_NO_STATE` (stream completes) **1** throughout;
  and `SGXGEN_STATE_NO_MTEEMIT` going **1 → 0** as the stream starts (TE awake,
  `0x001800f8`), then **→ 1** as it finishes.  So session 82's inference is now a
  measured register fact: **the VDM never leaves the control stream in a
  stalling frame, and clearing `MTE_EMIT` b17 is what lets it leave.**
* **What it does not say.**  b0 = 1 is not "the render works": the `NO_MTEEMIT`
  run idles the VDM and still times out, `0/1 frames right`.  And b0 = 0 does
  not separate "still decoding the record" from "blocked on the task that record
  dispatched" — only that the stall is on the **VDM's side of the stream**.
* **Two negatives in the same build.**  `PDS_PC_BASE` (0x0b2c) is **not** a live
  program counter: constant `0x00200e50` across 8 tight idle samples while
  `USE0_SERV_EVENT` climbed `0x1040f → 0x1043a`.  And **USE2/USE3 service
  counters are EMPTY** on all six at idle and through the hang, so "the task ran
  on a pipe the dump never watched" is excluded — no vertex-pipe task is
  serviced on any of the four pipes.
* **The render wall is otherwise unchanged** and the page fault still sits on top
  of it; the client is still proven (session 82), and the excluded set stands.

**Continuation in the same session — the context-store registers are INERT, and
`-k 1` STARVES THE MTE CLOCK (traps 447/448, DECISIONS §133).**

* **`VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344) are excluded, and the A/B is what
  excludes them.**  They carry a state record's own
  `BASEADDR`/`SD`/`USEPIPE`/`MTE_EMIT`/`DATASIZE`, so they were the natural read
  for "which record is the VDM parked in".  Read mid-hang with the fault
  cleared: **zero in idle, in the stalling baseline, and under `NO_STATE`** —
  the last being the arm where the stream completes and the VDM idles.  An
  identical reading across that A/B means no per-record write (trap 447's
  `PDS_PC_BASE` lesson), and the vendor only writes them inside
  `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define.  The read
  path was controlled in the same dump (`TE_SCREEN 0xf007`, `MTE_CTRL 0xa2`).
* **`-k 1` puts the MTE clock ASLEEP — a state no earlier session recorded.**
  Every session since 79 treated `CLKGATESTATUS 0x001800f0` as *the* mid-hang
  signature.  Timestamped on-device series, two clean boots per arm: `-k 2` gives
  `0x001800f0` (MTE awake) and `-k 1` gives **`0x001800e0`** — `0xf0 ^ 0xe0 =
  0x10`, bit 4, the MTE clock.  TE asleep and the VDM still in the stream in
  both, same timeout, same `0/1 frames right`.
* **It is a question, not a mechanism.**  "The VDM waits on an MTE acknowledge"
  predicts the baseline arm should work; the baseline has the MTE awake and still
  stalls.  The correlation runs against the causal direction, so it is recorded
  as a new unexplained state, not a lead to build on.
* **Two method flaws found and fixed:** sampling that starts before the tool has
  submitted misses the job window (it needs ~2 s) and nearly produced a false
  "the VDM finishes under `-k 1`"; and one `-k 1` run was taken without the
  fault-clearing knobs, so it ended in 0.07 s and every sample read post-reset.

**Session 87 starts OFF THE BENCH: two upstream artefacts checked (report 284,
REVISED).**  The first version of that report was wrong on both counts and the
operator caught it; corrected and verified:

* **`openpvrsgx` `letux/pvrsrvkm-1.8.869593` ships NOTHING we do not already
  have.**  Our `Pdrive/GFX_Linux_DDK-master` is `PVRVERSION_BUILD 869593`
  (`sgxddk 18 1.8@869593`) — *the same build as the branch name* — and a
  blob-by-blob SHA comparison of its `eurasia_km` against ours is **199 identical,
  0 differing, 2 missing** (`Makefile`, `build_KM.sh`, and our `Makefile` is the
  newer superset of theirs).  The OMAP4 `sysconfig.c` I called a discovery hashes
  `25eb83a3…` on both sides.  **No OMAP4 glue to import; no `SYS_SGX_PDS_TIMER_FREQ`
  to fetch — `sysconfig.h` has it locally as `(1000)`.**  Trap 399 already covers
  its prebuilt `ukernel.bin`.
* **pvrports' TODO "use latest pvr blobs" does not mean they run 1.8.**  Their
  `sgx-ddk-um` APKBUILD is `pkgver=1.17.4948957` on both `master` (`94ea3944`) and
  `edge` (`c7dbb0a0`), and `DECISIONS 77` records that **we deploy exactly the
  `edge` source, `MightyM17/sgx-ddk-um c7dbb0a0… ti443x`**.  The TODO means 1.17 is
  the practical ceiling for the closed UM and newer blobs need shims — the same
  `gcompat`-class problem §78 hit.  **There is no newer-blob stack to adopt.**
* **The one real find survives: `maemo-leste/sgx-ddk-um`'s `dbm/` is source we do
  not have** — the proprietary `libdbm` we shimmed with `LD_PRELOAD` (report 271),
  still carrying the `width=1; height=size; bpp=8` defect.  Patch at source and
  retire `dbmfix.so`.

**Process lesson recorded in the report:** a claim that an upstream "has X" must be
preceded by a check that we do not already have X — the cost was one `md5sum`.

**Bench at the session-86 close.**  Region 0 `0x02C1DDC2` (no flash), region 1
`20a5edd3…`; hd3 the session-71 rebake, `/dev/loop0` ext4 rw (989.9 M used,
53.2 G free).  **`BOOTCTR_FCTRY 0x25`** at the last boot (`0x25 >= threshold
0x1e, no write`).  Firmware **`kick18ccb`** (`d4087521…`, never changed);
module reverted to **`96368b07…`** and proven.  Two instrument builds are kept
on the unit: `powervr_sgx.ko.s86vdmwait` (`27d6fedf…`, the VDM idle bit +
`PDS_PC_BASE` + USE2/USE3) and `powervr_sgx.ko.s86ctx` (`604b1c5b…`, adds
`VDM_CTX_STORE_STATUS/STATE0/STATE1`); pre-session copies `.pre-s86`/`.pre-s86b`
= `96368b07…`.  `resets` climbs one per render, so every measurement set started
from a fresh boot (`resets 0`).  `BIF_FAULT 0` at idle; `usb0`
`169.254.0.1/16` up; **`wlan0` down** (the GPU resets take it down); battery
`Full` 100 %, 4.150 V; panel `bl_power` 0; desktop llvmpipe.  Twelve boots
spent, all clean.
