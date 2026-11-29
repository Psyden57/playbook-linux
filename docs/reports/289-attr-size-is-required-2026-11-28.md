# Report 289 — `ATTR_SIZE` = 9 is REQUIRED: the stage-2 experiment fails the probe

Date: 2026-11-28 (session 87).  **One module build, one boot, reverted and
verified.**  This is the first measured result of the launch-stub work, and it
closes the cheapest stage.

## The hypothesis it tested

Report 288 found that our `EVENT_OTHER_PDS_INFO` (`0x0a70 = 0x00013c01`) carries
`ATTRIBUTE_SIZE` = **9 units = 144 bytes**, while our PDS0 launch stub's data
segment is **4 words = 16 bytes = 1 unit** (`pvrsgx_fw.c:222`,
`pvrsgx_pds.c:79-100`).  Attributes larger than the segment that contains them is
incoherent, so the value looked like a copy of the *vendor's* event-program figure
(`PDS_UKERNEL_EVENTS_DATA_SEGMENT_SIZE 144` → 9) left in place while we run a
smaller program.  The fix was one field:

```
0x00013c01  ATTR=9 (144 B)   ->   0x00003c01  ATTR=1 (16 B)
```

Gated `SGXGEN_S87_ATTR=1`, so production was untouched.  Module `e68307ec…`;
the working module preserved as `powervr_sgx.ko.pre-attr` (`a0a2ad3f…`).

## The result: the driver does not come up at all

```
powervr_sgx 56000000.gpu: [drm] SGX core id 0x01140000 revision 0x00010200: TI OMAP4430 (SGX540 1.2.0)
powervr_sgx 56000000.gpu: [drm] powervr_sgx/sgx540_ukernel.bin: open microkernel kick18ccb, interface 1.0, features 0x8
powervr_sgx 56000000.gpu: [drm] *ERROR* microkernel did not start
                              (EDM launch faulted: BIF int 0xc002 fault 0x7ac0000, event status 0x0)
powervr_sgx 56000000.gpu: probe with driver powervr_sgx failed with error -5
```

No `/dev/dri/card1`, no `dri/129/status`, `powervr_sgx` loaded but with **no bound
device**.  So `ATTR_SIZE = 9` is not an artefact — it is **load-bearing**, and
with `1` the launch faults before the microkernel starts.

`BIF int 0xc002` and fault address `0x07ac0000`: the fault is on the PDS's own
attribute fetch, i.e. the PDS read the segment according to the *smaller* size and
then the launch's DOUTU consumed more than it had.  That is consistent with the
field being the **number of attribute bytes the task emit must route**, which for
this launch is 144 regardless of the 16-byte segment our stub *declares* — the
declared size is what the PDS DMAs, the attribute size is what the DOUTU consumes,
and they are not the same quantity.

## What this closes and what it corrects

* **Report 288's stage 2 (re-point the parameters from the host) is CLOSED.**
  There is nothing to re-point: our value is already correct and the vendor's
  reasoning for it holds in our configuration too.
* **Report 287's reason is corrected — again, and this time definitively.**  It
  argued our `0x00013c01` was "impossible" under the vendor's field layout and
  therefore that the encodings differ.  It is not impossible: `ATTR_SIZE` is a
  *separate* quantity from the segment size (`DATA`), and 9 is the correct value
  for the emit even though the segment is 1 unit.  **The two fields are not
  expected to agree.**  So report 288's "real inconsistency" was my misreading of
  the field's meaning, and this boot is what settled it.
* **The general lesson, and it is the useful one:** `DATA` (segment size, what the
  DMAs) and `INFO.ATTRIBUTE_SIZE` (what the DOUTU consumes) being different is
  *by design*, so a mismatch between them is **not** a defect signature.  I have
  now twice treated a legitimate difference as an anomaly (report 287's "impossible
  value", report 288's "incoherent pair").  **Do not use cross-field inequality as
  an anomaly test without first confirming the fields mean the same kind of
  quantity.**

## Where the launch-stub work stands now

| stage | status |
|---|---|
| **0** — who writes `0x0a70` | **answered**: we do, deliberately, and the value is correct |
| **1** — emit `InituKernelPrimary2` from the µkernel | **still open**, and now the first real step |
| **2** — re-point the parameters from the host | **CLOSED** by this boot |
| **3** — implement `InituKernelPrimary1` proper | open, and the large one |

**Stage 1 is now the cheapest untried thing**: `InituKernelPrimary2` is the task
that **re-points `0x0a68`/`0x0a6c` at the event program** (`sgx_init.use.asm:207-230`,
patched by `sgxinit.c:2813-2821`), and we never emit it.  It is firmware-only, so
no module rebuild, and it is a single `emitpds` with `PDSSEQDEPENDENCY` plus the
two `str`s.  Everything else keeps its current value.

**Note the honest uncertainty:** stage 1's emit needs the *event* program's device
address and the loopback-style second operand (`r2` = PDS data address, `r4` = the
task's control word).  Our microkernel does not currently know either as a
constant, so stage 1 needs a decision about where those come from — probably the
same `patch` mechanism the manifest already gives us for `ctlblk` constants.

## Revert, proven

`powervr_sgx.ko.pre-attr` (`a0a2ad3f…`) restored and re-verified after a reboot:
driver bound to `56000000.gpu`, `open microkernel kick18ccb`, **zero** "did not
start" lines, and `EVENT_PDS_INFO 0x0a70 0x00013c01` back to the working value.
The experiment module stays on the unit as `.s87attr` (`e68307ec…`) so the negative
can be re-run.

## Provenance

* Reports 287, 288; `pvrsgx_fw.c` (the gated experiment and its comment),
  `pvrsgx_pds.c:79-100` (the 4-word segment and why).
* `sgxinit.c:2813-2821` (`IUKP2_PDSExec/Data` patching),
  `sgx_init.use.asm:207-230` (the stores), `eventhandler_pds.h`
  (`PDS_UKERNEL_EVENTS_DATA_SEGMENT_SIZE 144`).
* Module `e68307ec…` (experiment) / `a0a2ad3f…` (restored); firmware unchanged
  (`kick18ccb`, `d4087521…`).
