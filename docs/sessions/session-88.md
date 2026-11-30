# Session 88 (absolute; Linux-era 82) — boot A aborts; the open stack is parked and archived; the closed stack is the route again

> Numbering: absolute `88` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 82**
> (`absolute = Linux-era + 6`).  Continues session 87 (the launch-stub axis
> closed by measurement; the vendor µkernel built at 1.8, extracted and
> editable at 1.17).

Date / span: 2026-11-29.  Unit state at the end: **unchanged from session 87** —
Linux 7.3.3 on hd3, region 0 `0x02C1DDC2` (no flash), firmware `kick18ccb`
(`d4087521…`), module `a0a2ad3f…`, GPU bound, `resets 0`.

## Goal of this session

HANDOFF-87 §0d: **one experiment on the vendor's own 1.17 µkernel.**  Boot A
deploys the extracted image (`fb27ce82…`, report 293) unmodified, wrapped by
`mkukfw`, and reads `VDM_WAIT_FOR_KICK` (0x0348) b0 mid-hang — the vendor's
µkernel as its own control.  Boot B changes one instruction, only if boot A
differs from ours.

**Boot A cannot be built.**  Both blockers were decided host-side, before any
boot was spent, and both were already in the project's own record.

## Confirmed (measured, read in a file, or seen on the bench)

* **Our loader rejects every patch site in the vendor image.**  `fw_limm()`
  (`drm/powervr_sgx/pvrsgx_fw.c:183-195`) requires
  `(w0 & 0x1fffff) == 0xdbeef && !(w1 & 0x0003f1f0)` — the *unresolved* form
  `uselink` leaves.  The vendor ships all nine sites **resolved**
  (`w1 = 0xfc237150`, which decodes back to a full `0xDEADBEEF`).  Replaying the
  guard on the three images: vendor 1.17 **0/9**, our own 1.8 build **0/9**,
  our `kick18ccb` **2/2** (control, at `+0x0`/`+0x40`).  [report 296]
* **No legal wrap exists.**  `mkukfw` refuses a single-context wrap without a
  `pdtable` patch and every patch must name a legal placeholder, so even the
  smallest manifest is impossible — both documented attempts fail in
  `mkukfw`'s own checker (the same code `ukfw_load` runs).
* **A "repaired" wrap is legal and uninterpretable.**  Rewriting each site's
  second word into our placeholder form (`w1 & ~0x0003f1f0`) makes `mkukfw`
  accept four patches, but **six of the vendor's nine values have no name in
  our manifest vocabulary** (`PDSConstSize/DevAddrSec`, `…Prim2`,
  `IUKP2_PDSExec/Data`), our `ctlblk` patch offset (`+0x0`) lands on the
  vendor's **first instruction**, and `pdtable` (`+0x40`) on another.  [report 296]
* **The vendor µkernel reads its control block out of the SA register file.**
  240 `sa<n>` references in 1.17 and 230 in 1.8, **0 in ours**, counted two
  independent ways; `usedefs.h:57-58,70-72` aliases `R_HostCtl`/`R_TA3DCtl`/
  `R_CCBCtl` onto `sa[]`, and its first instruction writes through `sa1`.
  [report 296]
* **Only a DOUTD fills that file, and our driver emits none.**  The vendor's
  own secondary program says "the secondary attributes have been DMAd by the
  PDS" (`sgx_init.use.asm:185`; control words from the TA3D block's address,
  `sgxinit.c:1962-1985`).  `grep -rn "DOUTD\|DOUTA"` over
  `drm/powervr_sgx/` returns nothing; `pvrsgx_pds.h:16-19` defines `PDS_DOUTU`
  only.  Our control block arrives as a host-patched `limm`
  (`ukernel.py:704`).  [report 296]
* **The vendor 1.17 µkernel is NON-MONOLITHIC; ours is monolithic.**  The
  shipped image is eventhandler + init + timer + utils (`Linux.mk:56-79`), and
  the TA/SPM/3D/2D are separate USE programs with their own sources.  Measured
  in the image: **zero** writes to `VDM_CTRL_STREAM_BASE` (0x238) or
  `VDM_START` (0x200) in the vendor image; ours has both (instr 1016 / 1206).
  [report 296]
* **Two supporting measurements.**  Our EDM launch hardcodes DOUTU word 0 to
  `0x0020000f` — entry offset **0** (`pvrsgx_pds.c:111`) — while the vendor's
  event entry is at **`0x30`**; and our PDS0 slot is **`0x18` bytes**
  (`pvrsgx_fw.c:110`) against the vendor event program's **220 words (880 B)**.
* **The bench matched the handoff on arrival**: `7.3.3`, up 17.5 h, firmware
  `kick18ccb` (`d4087521…`), module `a0a2ad3f…`, `resets 0`, `BIF_FAULT 0`,
  idle `VDM_WAIT_FOR_KICK b0 = 1`, `EVENT_PDS_INFO 0x00013c01`, battery `Full`
  4.152 V, `usb0` `169.254.0.1/16` up.  `wlan0` is on **`10.195.132.240/13`**,
  not the `192.168.0.232/24` that §1 records — a DHCP change, noted.
  `BOOTCTR_FCTRY`'s boot line had scrolled out of dmesg (17.5 h uptime, ring
  wrapped), so the `0x1f` figure is session 87's last read, not a new one.

## Inferred (reasoning from evidence, not directly measured)

* **Boot A's question is not answerable by any image swap.**  Even if the
  vendor µkernel started, it has no VDM kick — in its own architecture the kick
  is a separate program the host loads and starts (`ta.asm`).  So "the vendor
  µkernel as its own control" compares two *launch architectures*, not two
  images.  Strength: strong (two measured facts: no 0x238/0x200 writes; the
  dispatch goes through `HOSTKICKTA` → `CheckTAQueue` → `EmitLoopBack`).
* **The four-step launch work is the PDS-input routing §115 named.**  Relax the
  patch form, derive the six vendor-only values, **add DOUTD/DOUTA and the
  secondary-attribute DMA**, and give the µkernel a real PDS program region with
  a routed entry offset.  Strength: strong for the steps, which follow directly
  from the two blockers.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Wrap the extracted image with our manifest and boot it."**  The session's
  prescribed first step, and it cannot work: §118 recorded the `fw_limm` guard
  rejecting all nine vendor sites in session 80, and §0d was written without
  re-reading it.  **This was a planning failure, not a discovery** — trap 449's
  lesson ("check whether we already have/ know X") applied to a plan.
* **"The session-87 artefacts unblock a deployment."**  They unblock *editing*
  (round-trip, patch points), which is real; they do not unblock *launching*,
  which is a different contract.  Two sessions of preparation were aimed at
  editing an image we cannot load.
* **Testing the wrap by attempting a boot** would have measured our loader's
  error path, which `mkukfw --check` reports exactly.  No boot was spent.

## Unknown / open questions

* **Does the vendor's 1.17 µkernel state-emit path differ from ours?**  Still
  unanswered, and now needs either the launch work above or a static
  instruction-level diff (report 294's round-trip makes the latter possible).
  *Settle with:* one of those two.
* **Would the 1.17 *loader* accept a 1.8-built µkernel?**  Unchanged from
  session 87, but note it is gated on the same launch work — a 1.8 build has
  the same resolved-sentinel form and the same SA-file contract.
* **Why is `ATTRIBUTE_SIZE = 9` required?**  Unchanged (session 87).
* **Does the closed stack render on this root/kernel?**  *Settle with:* `rm
  /etc/modprobe.d/powervr-open.conf`, `reboot -f`, then `lsmod` / `ls /dev/dri/`
  / `dmesg` / `pb-gbmsample /dev/dri/card1`.  Rollback: rewrite that one line.
* **Which driver wins `56000000.gpu`?**  Both claim it.  *Settle with:* that
  boot's `dmesg`; may need `blacklist powervr_sgx` or `modprobe -r`.
* **Can WPE present on the closed stack?**  Report 275's `−1` was measured on
  the *open* stack's pvr GBM; the closed tree exports PRIME handles.  *Settle
  with:* re-running `local/work/gbmplane.py` and `tools/bench/gpu/gbmprime.c`
  against the closed nodes — free, before any code change.
* The page-fault writer, the `-k 1` MTE-clock state, the owed patch-series
  export (DECISIONS §110): all unchanged.

## Continuation — the reading task: the contract is documented, and BRN_33181 died without a boot (report 297)

At the operator's direction ("the 1.8 drop has full `srvinit` source … that
converts fact 4 from blocker to documented difference at zero cost"), the
session read the vendor's own launch code instead of booting.

**Nothing on our side is defective — it is a different mechanism.**  The vendor
µkernel's whole register view *is* the SA secondary-attribute file
(`usedefs.h:57-72`: `SA(x)`→`sa[]`, `R_TA3DCtl`/`R_HostCtl`/`R_CCBCtl` =
`sa[0]`/`sa[1]`/`sa[2]`), fed by one `DOUTD` that `srvinit` builds from the TA3D
block's address (`sgxinit.c:1956-1990`).  Our µkernel takes one pointer by a
patched `limm` and reads the rest from the control block.  So our
`MOVS→DOUTU`-only assembler is **complete for our design**, and blocker 2 is a
difference to build to, not a bug to find.

**The contract for our core derives exactly** — every gate checked against the
540's rev-120 block: `SECATTR` = 3 pointers + 29 words of `SGXMK_STATE`
(`SGX_MAX_CONTEXT_PRIORITY` 3, six 3-word arrays; no 2D/MP/BRN-31272/31780/
33920/31939/28889 member; `SGX_DISABLE_UKERNEL_SECONDARY_STATE` never defined)
= **32 words = 128 B = exactly one `EURASIA_PDS_CHUNK_SIZE`**, fed by a `DOUTD`
with `SBASE = sTA3DCtl` and control **`0x01E0001F`**, sideband **`0x01800800`**
(48-byte segment, 128-byte attribute space).  Both halves agree with the
vendor's shipped `PDS_UKERNEL_INIT_SEC_DATA_SEGMENT_SIZE (48)` and
`SGX_LOOPBACK_ATTRIB_SPACE(32)` — that cross-check is the control.

**`FIX_HW_BRN_33181` is a dead end on this core, settled statically.**  It is
defined for rev 120 and marked "workaround in uKernel", but its hook `IDLETA()`
has **zero** call sites in the vendor's µkernel (as does `RESUME_TA(`), and the
only idle calls are `IDLE3D()` (`ta.asm:449`, `:3870`) gated on
`FIX_HW_BRN_23378`, which is **not** in the 540's block.  **The vendor's own 540
µkernel does not do it either**, so implementing it would make our µkernel
differ from the vendor's at the one layer the wall work holds constant.  It is
off every open list (trap 460, DECISIONS §139).  This also corrects session 86's
note that `IDLETA` is used by the `LOAD/STORE/STORETA` context-switch paths —
those are the *3D* idle sites and they are `IDLE3D`, under a different BRN.

## The operator's decision — park and archive the open stack (DECISIONS §140)

At the close the operator made the project-level call: **park the open
`powervr_sgx` stack, archive its documentation out of the repo, and return to the
closed stack.**  Their reasoning, recorded because it is the rationale the docs
now rest on:

> "park and archive all of the docs and recorded documentation we've done since
> session 73 … because all of that just bloats our repo and documentation, i
> would rather have it all separate, perhaps in /local/open_powervr_sgx/.  Then
> we can go back to the closed stack, and see if we can fix it."

and, on the browser:

> "netsurf is pretty much useless nowadays (most pages won't load right or at
> all), hence why i want webkit/kumo."

**What was done, and the three choices that made it safe:**

1. **Archived to `local/open_powervr_sgx/`** (gitignored) with its own README:
   sessions 73–88, reports 276–297, the `sgx540-*` captures and contradiction
   files, the two SGX540 factsheets, and — crucially — `canonical/` holding the
   **removed canonical sections verbatim**.  ~1 MB of prose left the tracked
   tree; KNOWN-ISSUES 6478 → 5173 lines, DECISIONS 5636 → 4620, ROADMAP 1184 →
   309, HANDOFF 613 → 446.
2. **Every removed section keeps its number and title** as a two-line stub
   pointing at the archive, so `trap 447` or `§132` in an earlier note still
   resolves — a repo-wide search is not needed to read old history.
3. **General method rules were kept in full**, because they are not open-stack
   findings and the closed-stack work needs them: §107 (the browser's GBM gap),
   §119 (measure the renderer), §134/§135/§136, §113/§114/§116/§126, and traps
   449/450/452/453/456/458/459/460.

**The tooling had to learn about the archive**, and that is why it is a
deliberate change rather than an `audit-ok` exemption: `tools/docs_audit.py` now
resolves a `report NNN` against `docs/reports/` **or**
`local/open_powervr_sgx/reports/`, and accepts a struck-through
`docs/contradictions/README.md` row as an archived file.  Without that, 68
citations would have been reported as dangling — the right response was to
teach the checker the new invariant, not to silence it.

**The unparking mechanism — I got this wrong TWICE, and the second correction is
the one that matters.**  First I wrote that the modprobe line was "the second
lock, not the first", reasoning from `# CONFIG_SGX is not set`.  The operator
challenged it (three sessions had recorded the modprobe line); I "corrected" it to
"two locks, both needed, plus a region-0 flash".  **Both readings were wrong**,
and the check that settled it is the one I should have run first — compare the
candidate module's modversions against a module that **loads today**:

| check | result |
|---|---|
| `module_layout` — closed module vs live `powervr_sgx.ko` | **identical**, `0x4b198d2a` |
| shared versioned symbols | **77 / 77** CRC-equal |
| `pvr*` imports in the closed module | **0** (self-contained, own `init_module`) |
| what `CONFIG_SGX` actually does | builds the `.ko` (`always-y += pvr`) — **not** a built-in core |
| what stops the load | `modprobe -n -v` → `install /bin/false` |

So the closed module is **ABI-identical to the kernel running right now**, and
`# CONFIG_SGX is not set` is irrelevant to loading it.  `System.map` having no
`pvrsrv` symbol is *correct* for a module-only design.  **Unpark = delete
`/etc/modprobe.d/powervr-open.conf` and reboot; rollback = rewrite it.**  No
flash, no bootrom, no CRC change — the three earlier sessions were right all
along.

The error's shape is worth keeping: I checked *whether a symbol was set* and never
asked *how the module loads*, then repeated the mistake in a different form.  A
config value is a fact about the build; a load path is a fact about the boot; and
the cheapest check in both cases was to diff against something already working.
That is trap 461, now stated with both wrong readings recorded.

## Handoff archaeology — what session 72 started from (operator request)

Session 72's kickoff was `git show e639bfd:docs/project/HANDOFF.md` (293 lines,
written at the session-71 close; `git log --follow` is needed to reach it — a
plain path log stops in October).  Compared against the tracked docs today:

**Still present, so nothing was lost:** the WPE/Kumo build recipe (reports **273**
and **274** are both tracked, with the permanent build fixes), the
run-as-`playbook` session-environment recipe (report **275**, and the
`XDG_RUNTIME_DIR=/run/user/10000` form in KNOWN-ISSUES), trap **322** (WDT2 from
the chainloader), trap **350** (cosmetic glitches), the `pvr-dbmfix` item (in
three docs), the heavy-redraw measurement, and the CPU/USB items (`7a-cpu`,
`7a-affinity`, `7a-usb`, `7a-mem`).

**Genuinely homeless — restored into ROADMAP 7a this session:**

* **`7a-gem` — the GEM growth.**  After 5 h: 84 objects / 166 MiB / 25.6 MiB
  pinned on a fresh-boot 8 objects / 14.7 MiB, with six unpinned 9,707,520 B
  objects (`1024×2370×4`).  Source unknown; would be settled by walking the
  objects with the clients stopped.
* **`7a-dpms` — the power-button DPMS binding.**  The initrc binds the power
  button's release to a DPMS toggle, and a DPMS off can wedge the DSI (trap-353
  class).  A decision is owed for the next image.
* **`7a-pkg`** — `pvr-dbmfix` was described in three docs but never carried as a
  tracked *item*; now it is one (packaging only: the source patch is deployed).

The first two were the real loss the operator predicted: they lived only in a
handoff section that later sessions rewrote away, and no other document held
them.

## Superseded / uncertain

* **My own two claims about why the closed stack is parked** ("the block is
  `CONFIG_SGX`, so a flash is needed"; then "two locks, both needed") — both
  **wrong**, both superseded in-session by the modversions diff.  The current
  statement (STATE / HANDOFF / DECISIONS §140) is that the modprobe line alone is
  the block and **no flash is needed**.  Trap 461 records both readings.
* **Session 87's HANDOFF §0d** (boot A) is superseded: it cannot be built
  (report 296).
* **DECISIONS §115/§118's framing of "the vendor binary is never a deployment
  target"** — already retired by §137; §138 adds that deployment is a
  launch-contract project, not a file swap.
* **Session 86's note that `IDLETA` is used by the
  `LOAD3DCONTEXT`/`STORE3DCONTEXT`/`STORACONTEXT` paths** — those are the *3D*
  idle sites and they are `IDLE3D`, gated on a different BRN (report 297 §4).

## Artefacts produced

* **Report 296** — the abort, both blockers, and the non-monolithic finding.
* **Report 297** — the vendor launch contract (derived and cross-checked), the
  "the difference is a mechanism, not a defect" conclusion, and the
  `FIX_HW_BRN_33181` dead end.
* **Archive**: `local/open_powervr_sgx/` (gitignored) — the whole open-stack run,
  with its own README, plus `canonical/` holding the removed sections verbatim.
* **Docs**: traps **459**/**460**/**461**, DECISIONS **§138**/§139/**§140**, the
  report INDEX collapsed 276–297 to an archive pointer, STATE/HANDOFF/ROADMAP
  rewritten for the closed-stack route, ROADMAP `7a-gem`/`7a-dpms`/`7a-pkg`
  restored from the session-72 handoff, this note.
* **Documentation defect repaired**: `DECISIONS.md` carried a 126-line orphaned
  duplicate of §135's pre-deploy draft and §134's pre-rewrite text, appended
  after §136 by session 87's scripted edit (trap 458's damage, committed).
  Removed with verified anchors and a section-count check (136 before and
  after, §130–§137 each present once).  No bench artefact, no build, no deploy.
* **No firmware, no module build, no flash, no media write, no RPMB write.**
  The unit is exactly as session 87 left it.
