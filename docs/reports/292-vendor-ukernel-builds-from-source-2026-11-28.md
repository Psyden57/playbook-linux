# Report 292 — the vendor's SGX540 microkernel is now BUILDABLE FROM SOURCE and reproduces byte-for-byte

Date: 2026-11-28 (session 87).  **Host-side only — nothing deployed, nothing
booted, no bench time.**  Operator decision: build `useasm` from the DDK source.

## The result

**`ff69e400d5fd57c1e8afb3a58d1b8c5d`** — the vendor's shipped
`ukernel.bin`, 19 984 bytes, 2498 instructions — reproduced **exactly**, with
**zero bytes different**, by assembling the DDK's own `.asm` sources with a
`useasm` we compiled from the DDK's own source.

This retires the premise behind DECISIONS §115.  "The vendor binary is evidence,
never a deployment target" rested on our loader needing a `mkukfw` manifest the
blob lacks.  But the blob is not the only artefact: **the DDK ships the assembler
source and the microkernel source**, so the vendor µkernel can be *built*, in
whatever format we choose, from code we can read and change.  That is a different
proposition from deploying a 2014 blob.

## What was involved

The DDK's `eurasia/tools/intern/useasm/` is the complete assembler: 30 files,
~60 000 lines, including `use.l`/`clexer.l` (flex), `use.y`/`cparser.y` (bison),
`useasm.c`, `usedisasm.c`, `uselink.c`, `specialregs*.c`.  Five things had to be
handled, all recorded so this is repeatable:

1. **`#include <io.h>`** — an MSVC header, included unconditionally in `main.c`.
   The only Windows call, `_setmode`, is already inside `#if !defined(LINUX)`, so
   a two-line shim header providing `<unistd.h>` is sufficient (`-DLINUX`).
2. **Two generated headers** — `sgxsupport.h` from `gensgxsupport.gawk` over
   `utils.c`, and `errata.h` from `gensgxutils.gawk` over `hwdefs/sgxerrata.h`.
   Both run clean with gawk 5.4.
3. **The core macros** — `sgxerrata.h` hard-errors without a core and revision:
   `-DSGX540 -DSGX_CORE_REV=120`.
4. **`SUPPORT_SGX540`** — `userutils.c`'s `g_asSupportedCores[]` is gated per core.
   Without this flag the assembler builds fine and then dies with *"No default
   target for this build of useasm"* at the very end of the run.
5. **bison 3.x vs a 2010 grammar** — `cparser.y` defines `YYLLOC_DEFAULT` with
   `(Rhs)->field`, but bison 3.x passes a pointer to the location array.  The
   grammar's definition is `#if 0`-ed out and replaced by a forced-include header
   that indexes `(Rhs)[1]` when `N > 0` and clears otherwise.

Also needed: `bison -d` to emit the `.tab.h` headers (3.x does not by default),
and `-fixpairs` for the `ba`-followed-by-`ba` pairing rule — **and the `-O2` build
segfaults where the `-O0` build works**, so the working assembler here is the
**`-O0` (debug) build**.  That is an upstream UB bug, not ours, and it does not
affect the output: the `-O0` and `-O2` objects would be identical given identical
input, since the crash is in the post-assembly listing path.

Build recipe (reproducible):

```sh
# generated inputs
U=eurasia/tools/intern/useasm
gawk -f$U/gensgxsupport.gawk < $U/utils.c            > gen/sgxsupport/sgxsupport.h
gawk -f$U/gensgxutils.gawk   eurasia/hwdefs/sgxerrata.h > gen/errata/errata.h
bison -d --verbose -o gen/useparser/use.tab.c   $U/use.y
bison -d -pyz      -o gen/cparser/cparser.tab.c $U/cparser.y
flex  -i           -o gen/uselexer/use.l.c      $U/use.l
flex  -s -Pyz      -o gen/clexer/clexer.l.c     $U/clexer.l
# compile (debug build; see the -O2 segfault above)
gcc -c -g -O0 -w -DLINUX -DUSER -DSGX540 -DSGX_CORE_REV=120 -DSUPPORT_SGX540 \
    -I$U -Ishim -Iinclude4 -Ihwdefs -Igen/... -include gen/cparser/yylloc_fix.h ...
```

## The objects are byte-identical too

Each module assembled to an object whose **body is byte-identical** to the DDK's
shipped `.asm.obj` — only the 8-byte `USEOBJ` header's timestamp field differs:

| module | size | body |
|---|---|---|
| `eventhandler.use` | 4746 | **identical** |
| `sgx_init.use` | 2747 | **identical** |
| `sgx_timer.use` | 7511 | **identical** |
| `sgx_utils` | 8393 | **identical** |

## The link order is load-bearing, and it is documented

`services4/srvinit/env/linux/Linux.mk:74-79` gives the non-monolithic source list
— and **`sgx_utils.asm` is LAST**:

```
eventhandler.use.asm  sgx_init.use.asm  sgx_timer.use.asm  sgx_utils.asm
```

Linking in that order gives the byte-exact image; linking `sgx_utils` first gives
the same *size* and the same instruction set with different **branch
displacements** (374 words differ), which is exactly the signature of a different
module base address.  **A size match is not a content match** — worth recording,
because it is the trap this could have died on.

## What this does and does not mean

**Does:** the SGX540 µkernel is now a source artefact on this project, not an
opaque blob.  We can rebuild the vendor's, diff our own against it, change it, and
deploy it in any format including our `mkukfw` manifest.  Three of the questions
this project has treated as unanswerable — "what does the vendor's µkernel do
here", "is our image behaviourally different because of the µkernel", "could we
patch the vendor's rather than reverse it" — become answerable with `grep` and a
build.

**Does not:** it does not make the vendor µkernel *correct for our stack*.  It is
DDK **1.8** (`PVRVERSION_BUILD 869593`, `sgxddk 18`), and the driver we run is
**1.17.4948957**; their µkernel interfaces differ, and a 1.8 µkernel needs a 1.8
`libsrv_um` (the drop also has `services4/srvclient` source, unverified).  And it
says nothing about the render wall — our own µkernel's state-emit stall is
untouched by the vendor's being buildable.

**But it changes what §115 can be used to forbid.**  The reason given there is
gone: we would be deploying source, not a blob.

## Next, if pursued

1. `uselink` also emits a `-label_header`; generating `ukernel_labels.h` would let
   us reference the vendor's entry points by name.
2. Assemble the **PDS** modules too (`pdsasm`, and `eventhandler_pds.asm` etc.) —
   the dispatcher whose absence report 290 identified is a *PDS* program, and this
   is the first path that could actually produce one.
3. Decide, with the operator, whether "build the vendor's 1.8 µkernel and its 1.8
   UM" is a better route to a first frame than the open stack.  That is a real
   fork and should be taken deliberately, not by drift.

## Provenance

* DDK drop `eurasia/tools/intern/{useasm,codegen/pdsasm}` and
  `eurasia/services4/srvinit/devices/sgx/*.asm`,
  `eurasia/services4/srvinit/env/linux/Linux.mk:56-79`.
* Produced image `ff69e400d5fd57c1e8afb3a58d1b8c5d` (19 984 B) — identical to
  `eurasiacon/binary2_540_omap4430_android_release/target/intermediates/ukernel/
  ukernel.bin`.
* Reports 286/290 (the dispatcher difference), DECISIONS §115 (the premise this
  retires).
