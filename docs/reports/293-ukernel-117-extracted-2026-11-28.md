# Report 293 — the 1.17 µkernel extracted: it is a DIFFERENT program from 1.8 (5.5 % of words shared)

Date: 2026-11-28 (session 87).  **Host-side only — extracted from the unit's
`libsrv_init.so`, nothing deployed or booted.**

## The extraction

The 1.17 µkernel was thought to be unreachable because the 1.17 DDK drop is
**kernel-module only** (434 files, `eurasia_km/` only — no `.asm`, no `useasm`) and
`libsrv_init.so` is stripped to a single exported symbol.  It is nevertheless
present, embedded in the **userspace** library:

| field | value |
|---|---|
| file | `/usr/lib/libsrv_init.so.1.17.4948957`, 99 776 B |
| offset | **0x121e0** (74 208) |
| size | **19 984 B** — the same size as the 1.8 image |
| md5 | **`fb27ce82eaf6b85cdab189c8163ec1b7`** |
| header | `0026000280b022fc1047008004002ef0…` — **byte-identical to the 1.8 image's 32-byte header** |

Found by searching the library for the 1.8 image's header magic rather than by
scanning for "code-like" bytes: the earlier entropy and printable-ratio scans both
missed it, because the region sits among ARM code and its header words look like
plausible instructions.

It disassembles cleanly as USE code with our `sgx-disasm` (2498 instructions, the
same count as the 1.8 image).

## The answer to "do 1.8 and 1.17 really differ that much?"

**Yes — measurably, and not by a little.**

| | |
|---|---|
| words identical | **277 / 4996 (5.5 %)** |
| first differing word | 8 |
| last differing word | 4995 |
| differing words | 4719 |

The two images share the 32-byte header and then diverge almost immediately
(`…f8 0000000000009d08` vs `…f8 00000000000007a3` at word 8).  **A 1.8 µkernel is
not a drop-in for 1.17, and vice versa.**  This is a real, measured answer to a
question the project had only been guessing at — and it is the *opposite* of what I
suggested last turn ("perhaps they don't differ that much").  The interface is the
same (report 292's control-block check stands — every `HOST_CTL` field matches), but
the code behind it is a different program.

**What that means in practice:** the common ABI means the *same driver* can talk to
either µkernel.  The 5.5 % overlap means the vendor reworked the microkernel
substantially between 1.8 and 1.17, so the 1.8 *source* cannot be used to
reconstruct the 1.17 *behaviour* line by line.

## And it partly deflates report 292's new option

Report 292 concluded that "build the vendor's µkernel from source" had become
available because `useasm` reproduces the 1.8 image byte-for-byte.  That is still
true — **for the 1.8 µkernel**.  But the stack we actually run is 1.17, and a
1.8-built µkernel would be a 5.5 %-identical substitute whose interface matches but
whose behaviour we have never run.

So §115's premise is retired in the sense that we *can* build a vendor µkernel, and
the remaining fork is sharper than "1.8 vs open": it is

1. **1.8 µkernel + 1.8 `libsrv_um`** — a coherent pair we can build from source, but
   we do not run it today and would be moving the whole userspace back a version; or
2. **the 1.17 µkernel** — which we now have (extracted) and which, **contrary to
   this report's first version, is fully editable**: it round-trips exactly to
   assembly and back (report 294), so it can be modified at instruction level,
   though not hand-edited at the 1.8 `.asm` level (no labels/macros/comments); or
3. **the open µkernel**, still stalled at the state emit.

## Useful by-products

* **The 1.17 µkernel is now a file we can diff, disassemble and inspect**
  (`/tmp/uk117.bin` + `/tmp/uk117.dis`), which is what several earlier questions
  needed ("what does the vendor's µkernel actually do here").
* **Neither µkernel contains an `emitpds`** — 0 sites in both.  So the PDS
  dispatcher is a *separate PDS program* in both, which is consistent with
  report 290's structural finding and with trap 455's result that a USSE-side emit
  cannot re-fetch.
* The extraction is cheap and needs no bench; it should be repeated on any future
  userspace update, since it is the only way to know which µkernel a given
  userspace carries.

## Provenance

* Extracted from `/usr/lib/libsrv_init.so.1.17.4948957` at 0x121e0 (md5
  `fb27ce82…`, 19 984 B).
* Compared against the 1.8 build `ff69e400…` (report 292).
* Findings: `docs/reports/292` (the 1.8 build), `docs/reports/290` (the dispatcher),
  trap 455 (no USSE-side re-fetch).
