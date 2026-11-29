# Report 294 — the 1.17 µkernel is NOT "only patchable as a binary": it round-trips exactly and edits cleanly

Date: 2026-11-28 (session 87).  **Host-side only.**  The operator challenged the
phrase "only patchable as a binary" in report 293; the challenge was right and this
is the measurement that settles it.

## The claim that was wrong

Report 293 concluded that the extracted 1.17 µkernel is "extracted, but only
patchable as a binary".  That was an **assumption about the toolchain**, not a
measurement — I had not tried the round-trip.  It is wrong:

```
sgx-disasm uk117.bin          -> 2498 lines of readable USE assembly
sgx-asm -c sgx540 -b uk117.asm -> 19984 bytes, all 4996 words identical
```

**Exact.  Byte-for-byte.  `identical overall: True`.**

And not just the 1.17 image — the same holds for the 1.8 vendor build:

```
sgx-disasm  <vendor 1.8 ukernel.bin>  -> sgx-asm -b
ff69e400d5fd57c1e8afb3a58d1b8c5d  ==  ff69e400d5fd57c1e8afb3a58d1b8c5d
```

## Editing works

A one-line edit round-trips to a one-word change at the same size:

```
line 6: 'nop' -> 'idf'
-> 19984 bytes, words changed: 1, at word 11
```

So the 1.17 µkernel is **editable source text** with an assembler that reproduces
it exactly.  That is a materially different option from "patch a binary": we can
change an instruction, rebuild, and know precisely what changed.

## What this does and does not give us

**Does:** the 1.17 µkernel is now a maintainable artefact.  Three things that
report 293 listed as unavailable become available:

* **diff against our own µkernel** at instruction granularity — the 5.5 % figure
  from report 293 can now be read as *which* instructions differ, not just how many;
* **targeted experiment**: change one instruction in the vendor's 1.17 image, deploy,
  and see the effect — with none of the "is our image the problem" ambiguity that
  has dogged the open µkernel for eight sessions;
* **patch the vendor's µkernel rather than reverse-engineer ours** toward whatever
  behaviour the vendor's has that ours lacks.

**Does not:** it is **disassembly, not the vendor's original assembly**.  The output
has no labels, no macros, no comments, and no `DEADBEEF` patch points — see the
caveat below.  So it is not hand-editable at the level the 1.8 `.asm` sources are;
it is *instruction-level* editable, which is what we actually need.

## The caveat that matters most, found while checking

**CORRECTED by report 295 — the 1.17 image DOES carry the same patch sentinels.**
This section originally said it had "zero `0xDEADBEEF` words" and was therefore
pre-configured.  **That was a search error:** the sentinel is **`0x000DBEEF`**, not
`0xDEADBEEF` (and `0x004DBEEF`/`0x008DBEEF`/`0x024DBEEF`/`0x028DBEEF` at the other
sites), stored as the immediate of a `limm`.  Searching for the source constant in
either byte order finds nothing in *either* image — including the 1.8 one we build
ourselves, which should have been the control that caught it.  Report 295 has all
nine mapped offsets.

The consequence below still stands and is the reason report 295 exists: an edit at
a patch site is overwritten at load time, so those words must be avoided.

Two consequences:

1. **Editing an image by hand is safe only at sites that are not loader-patched.**
   A change to a patched immediate will be overwritten at load time and the
   experiment will silently measure nothing — the same class as trap 452.
2. **The 1.17 loader's patch points must be identified before any µkernel-side
   experiment.**  The 1.8 ones are documented in the source (`sgx_init.use.asm`
   `.export IUKP1_*` labels); the 1.17 ones are not, and would have to be found by
   disassembling `libsrv_init`'s `SetupuKernel`/`LoaduKernelProgram` and looking for
   the offsets it writes.  That is a real, bounded piece of work.

## Corrected statement for the record

> The 1.17 µkernel is **fully editable at instruction level**: it disassembles to
> readable assembly with our `sgx-disasm`, reassembles byte-identically with
> `sgx-asm -c sgx540 -b`, and accepts edits that round-trip exactly.  What it lacks,
> relative to the 1.8 `.asm` sources, is labels/macros/comments — and its loader
> patch points are already filled, so patched sites must be identified before
> editing near them.

## Provenance

* `/tmp/uk117.bin` (report 293, md5 `fb27ce82…`) and the vendor 1.8 build
  (`ff69e400…`); both round-trip exactly.
* `local/work/sgxasm/{sgx-disasm,sgx-asm}`; the `-b` flag selects binary output
  (without it the assembler emits text hex, which is what made the first comparison
  look like a 44 964-byte mismatch — a units error, not a code error).
* Report 293 (the extraction and the 5.5 % comparison), trap 452 (a value at a
  patched site is not your change).
