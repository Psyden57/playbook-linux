# Report 291 — the USSE-side emit does NOT re-fetch the PDS program, even when it fires every pass

Date: 2026-11-28 (session 87).  **Two firmware builds, two boots, both arms
verified in the binary and at runtime.**  This closes the emit hypothesis for
good, and therefore closes **stage 3** of the launch-stub rewrite as scoped.

## Why this boot was needed

Report 290 showed stage 1 (re-point from the µkernel) does not exist, leaving
stage 3: make our µkernel the dispatcher the vendor's PDS program is, i.e. emit
PDS tasks itself.  Before writing that, the mechanism had to be checked — and the
record already contained a negative: `rearm9` measured that one USSE-side
`emitpds` did not re-fetch the program (`entry = 2` with the emit's flag consumed).

That negative had one hole, which our own capture named: the one-shot flag was
consumed by the **first** task end at boot, so the emit fired **once, early**, and
every later pass had none.  It could not distinguish "the emit does not work" from
"the emit never ran on a pass a fetch could follow".  The capture's own suggested
retry was to *"repeat the emit every pass (drop the one-shot)"*.

So this session added `UK_REARM_EVERY=1` (emit on every task end, no flag) and ran
it against a control with the one-shot in place, both built from the same tree.

## Builds

Both arms: `UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100
UK_CCBTRACE=1 UK_REARM=1`, differing only in `UK_REARM_EVERY`.

| arm | build id | wrapped md5 | instructions |
|---|---|---|---|
| **control** (one-shot) | `s87ctl` | `d25a6f50…` | 1934 |
| **experiment** (every pass) | `s87every` | `6ea3abef…` | 1864 |

**Verified in the binaries, not assumed:**
* both carry the `pds_size` / `pds_addr` **loader patches** (the omission that
  invalidated the earlier `rearm5` attempt) — `{ctlblk, pdtable, pds_size, pds_addr}`;
* both carry the same **7 `emit.t2 r20, r18, r16 [f12 f13 imm=2115]` sites**
  (`sgx-disasm`), so the instruction is present and correctly formed;
* the control has **7** one-shot flag loads (`ld.a.d r4, r21, #29` = word 0x3d),
  the experiment has **0** — so the guard really is removed and the experiment
  truly emits unconditionally.

The production recipe was also re-proven while checking this:
`UK_CCBTRACE=1` **without** `UK_WAITLOG` (DECISIONS §120) rebuilds `kick18ccb` to
`d4087521803889e860e6eccf1cb3c995` exactly.

## Result

Both arms booted cleanly (`open microkernel s87ctl` / `s87every`, `resets 0`), and
the driver's `relaunch` node read:

| arm | entry counter | tick counter |
|---|---|---|
| control (emit once, at boot) | **2** | `0x101` |
| experiment (emit every pass) | **2** | `0x101` |

**The entry counter does not move.**  The tick counter at `0x101` proves the timer
path is running (that is ~257 passes), so the emit executed hundreds of times, and
the PDS event program was still fetched exactly twice — the same as the control and
the same as the session-76 baseline.

`EVENT_PDS_EXEC` differs between arms only because the firmware grew (its PDS0
stub landed at `0x00803c70` vs `0x00803a40`); `EVENT_PDS_DATA = 1` and
`EVENT_PDS_INFO = 0x00013c01` are identical, as expected.

## What this closes

**A USSE-side `emitpds.tasks.taske` does NOT cause the PDS to fetch a variant
program, on this core, at any cadence.**  Combined with the two other measured
negatives already in the record —

* emitting at `init_set`'s task end **faults the launch** (`BIF int 0xe000 fault
  0xfef4000`, probe `-5`, no `card1`);
* the vendor's `phas` sequence at every task end **regressed** (µkernel completes
  init, then sticks at a task end and never processes kicks);

— **stage 3 as scoped has no viable construction.**  Its three components each
have a negative measurement against them, and the one that was ambiguous is now
unambiguous.

## What that leaves

The remaining difference from the vendor is structural, not a missing instruction:
their `EVENT_PDS_EXEC` points at a **220-word PDS dispatcher** that decodes each
event and issues its own `doutu` per event type; ours points at a **6-word stub**
that hands every event to the µkernel, and the µkernel's entry is re-fetched only
when the *event* path calls it.  Making our design behave like theirs means
building a PDS program that dispatches per event — and the PDS-side emit that would
be the natural way to chain it is exactly what this boot has now excluded.

**So: the launch-stub / dispatcher axis is CLOSED by measurement.**  That is the
ninth axis closed this way (traps 416, 425, 427, 446, 447, 448, 449, 451-454 being
the others).  Per the abort condition agreed before this work started — *"if stages
1 and 3 leave `VDM_WAIT_FOR_KICK` b0 at 0 for the full window, the launch-stub axis
is excluded and the parked vendor stack becomes the answer"* — the vendor stack is
now the answer unless the operator chooses otherwise.

## Revert

Production firmware restored from `${F}.prod87` (`d4087521…`, verified byte-exact
by rebuild).  The two experiment firmwares stay on the unit as
`sgx540_ukernel.bin.e_ctl` / `.e_every` so the negative can be re-run.  No module
change this round; no flash; no media write.

## Provenance

* `ukernel/ukernel.py` (`UK_REARM_EVERY`, the `Asm.end` guard); firmware
  `d25a6f50…` / `6ea3abef…`; `sgx-disasm` output for both.
* Predecessors: `docs/captures/sgx540-entry-counter-2026-11-26.txt` (the
  `rearm9` negative, its control `fix1`, and the retry this session performed);
  DECISIONS §120 (the `UK_CCBTRACE`-not-`UK_WAITLOG` rule); reports 288/290.
