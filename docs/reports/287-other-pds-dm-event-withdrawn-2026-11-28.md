# Report 287 — the `DM_EVENT` "single bit" does not exist; the comparison was invalid

Date: 2026-11-28 (session 87).  **Static analysis only — no boot spent.**  This
**withdraws** the experiment that report 286 proposed, before it cost a boot.

## What report 286 claimed

That the only unexplained difference between our `OTHER_PDS_INFO` (`0x00013c01`)
and the vendor's (`0x00003c01`) was the `DM_EVENT` bit (`0x1800`), and that setting
it was a one-bit experiment worth one module build and one boot.

## Why that is wrong

**`DM_EVENT` is already set in OUR value.**  `0x1800` = bits 11 and 12;
`0x00013c01` has both, and so does `0x00003c01`.  I read the difference as
"`DM_EVENT` absent in ours" without ever computing `ours & 0x1800`.  Setting the
bit again would have been a **no-op** — the experiment would have produced
identical behaviour and I would have reported "the bit did not move the wall",
which would have been true and meaningless.

The actual difference is **bit 16 alone** (`ours ^ vendor = 0x00010000`), and b16
is not a flag — it is **bit 3 of the `ATTRIBUTE_SIZE` field** (mask `0x001FE000`,
shift 13).  So the two values differ in `ATTRIBUTE_SIZE`:
ours 9 units, the vendor's 1.

## And that difference is not a defect either — our value cannot be read as the vendor reads it

`ATTRIBUTE_SIZE` is a **per-program** value: it describes how much attribute data
the installed PDS program consumes.  Ours is 9 units = **144 bytes**; our segment
as the vendor would read it (`0x0a6c` = 1 unit) is **16 bytes**.  **144 bytes of
attributes cannot fit in a 16-byte segment** — an impossible value.  A register
holding an impossible value under a field layout is not that field: **our `0x0a70`
does not carry the vendor's `OTHER_PDS_INFO` layout at all.**

So the vendor's `0x3c01` would be *wrong* for our program, and ours is
un-interpretable in the vendor's terms.  **The cross-name field comparison that
report 286 built its conclusion on is invalid.**  This is trap 451 pushed to its
conclusion: the two names denote the same *offset*, not the same *encoding*, and
for `INFO` we established the encodings are not merely shifted versions of each
other.

## What this means for the line

**The `OTHER_PDS` triple is closed as a lead, without a boot.**  Report 286's
contribution stands — the launch stub is `EVENT_OTHER_PDS_*` and a separate PDS
task emits `INITUKERNELPRIMARY1`, pinned at `sgxinit.c:4199-4201`/`:1866-1899` —
but it is **not** a difference we can act on, because:

* `EXEC` we already write (differing only in a raw-vs-relative encoding whose
  correctness is self-evident from the thing working at all — the PDS program is
  fetched, since `EVENT_PDS_*`/event tasks run);
* `DATA`/`INFO` are per-program and ours are coherent for our program; the
  vendor's are coherent for its own.

**So the next step is no longer "one bit".**  It is the launch-stub rewrite
(DECISIONS §118) or nothing, and that is a decision for the operator, not a boot.

## Process failure, recorded

This is the fourth instance in three sessions of the same class — a plausible
value reported without computing it (report 283's `PDS_PC_BASE`, trap 448's
`CONTEXT_STORE` zeros, trap 449's upstream-that-we-already-had, and now a flag
"missing" that was present).  **The specific tell here was cheap and mechanical:
`ours & MASK`.**  I asserted a bit was absent from a hex constant I had printed
twice.  **Rule: before claiming a bit is absent or present, print
`value & MASK`, `value | MASK`, `ours ^ theirs`, and decode every field — do not
read hex by eye.**  Recorded as trap 452 and folded into DECISIONS §136.

Also recorded: **a rebuild does not reproduce the shipped module byte-for-byte**
(`a0a2ad3f` vs `96368b07`, 2048 B apart), because the work tree carries the
project's accumulated driver work and the link is not bit-reproducible here.  So
"prove the revert" for a module means **proving it at source**, not by hash — the
shipped module is preserved on the unit as `.s87clean` and the exact two lines
touched were verified back to their original text.

## Provenance

* Report 286 (withdrawn in part here); DECISIONS §136; traps 449/451/452.
* `sgx540defs.h:2145-2166` (the `OTHER_PDS_INFO` field masks/shifts);
  `sgxinit.c:3634-3650`.
* Computed, not eyeballed: `0x00013c01 & 0x00001800 = 0x00001800`;
  `0x00013c01 ^ 0x00003c01 = 0x00010000`; `(0x00013c01 >> 13) & 0x3f = 9`.
