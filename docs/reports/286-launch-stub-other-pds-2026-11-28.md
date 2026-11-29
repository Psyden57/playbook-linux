# Report 286 — the launch stub, named: `EVENT_OTHER_PDS_*` and the PDS init task

Date: 2026-11-28 (session 87).  **Static reading only — no boot, no build, nothing
deployed.**  Follows the operator's pointer to
`codeberg.org/Garnet/sgx540-reversing`.

## Where this came from

The operator supplied `codeberg.org/Garnet/sgx540-reversing` — a 2022 RE project
on **the Galaxy Tab 2 7.0 (P3110)**, i.e. the same OMAP4430 + SGX540 as the
PlayBook.  Its `ukernel/` directory holds USE-image dumps (`ukernel`, `TA`, `3D`,
`SPM`) with instruction-level disassembly, and one 44-byte `pds_init` blob whose
README says:

> the `pds_init` binary is patched with the address of the main microkernel
> binary. It's likely that it is the first piece of code that runs on the GPU and
> it is responsible for starting the actual bulk of the firmware.

That claim is **correct**, and it is checkable against the DDK we already have.
The repo's `pds_init` is 32 bytes of zeroed patch space plus three words,
`170004E0 07030305 AF000000` — **byte-identical to our DDK's
`g_pui32PDSUKERNEL_INIT_PRIM1`** (`sgxinit_primary1_pds.h`: `PDS_UKERNEL_INIT_PRIM1_DATA_SEGMENT_SIZE (32UL)`, same three words).  Their USE images share
our 32-byte header and differ only as a different build (22 112 B vs our
19 984 B).  So the repo added no new artefact — **but it pointed at the right
mechanism, and the DDK source confirms what that mechanism is.**

## The finding: the launch is a SECOND PDS task, started by a register pair

Our port's launch does one thing: it writes `EVENT_KICKER`, `EVENT_PDS_BASE`,
`EVENT_PDS_DATA0/1`, `EVENT_PDS_ENABLE` (`pvrsgx_fw.c`, `deinit_script`'s
inverse).  The vendor's init script writes **three more registers immediately
after `EVENT_KICKER` and before `EVENT_PDS_ENABLE`**
(`sgxinit.c:4199-4201`, non-MP path):

```c
ScriptWriteSGXReg(psScript, EUR_CR_EVENT_KICKER,     <ccb event kicker addr>);
ScriptWriteSGXReg(psScript, EUR_CR_EVENT_OTHER_PDS_EXEC, psSrvInfo->ui32EventOtherPDSExec);
ScriptWriteSGXReg(psScript, EUR_CR_EVENT_OTHER_PDS_DATA, psSrvInfo->ui32EventOtherPDSData);
ScriptWriteSGXReg(psScript, EUR_CR_EVENT_OTHER_PDS_INFO, psSrvInfo->ui32EventOtherPDSInfo);
ScriptWriteSGXReg(psScript, EUR_CR_EVENT_PDS_ENABLE,     psSrvInfo->ui32EventPDSEnable);
```

The `OTHER_PDS` triple is the **`sgxinit_primary1_pds` program**: the vendor
places it in device memory and patches its three `DOUTU` inputs
(`sgxinit.c:1866-1899`):

* `DOUTU0` = the **USE execution address of `INITUKERNELPRIMARY1`** —
  `SetUSEExecutionAddress(&aui32USETaskCtrlAddrInitPrim1, 0, sUSSEAddr, …)` where
  `sUSSEAddr = USSEMemInfo->sDevVAddr + GetuKernelProgramINITUKERNELPRIMARY1Offset()`.
  **This is the "patched with the address of the microkernel" the repo saw.**
* `DOUTU1` = `PDS_DOUTU1_MODE_PERINSTANCE` (+ the temp count on cores without
  `EURASIA_PDS_DOUTU0_TRC_SHIFT`)
* `DOUTU2` = the high bits of the temp count
* and `DOUTU0 |= aui32USETaskCtrlAddrInitPrim1` — the **task-control word**.

`ui32EventOtherPDSData` is the **data-segment size in 16-byte units**
(`PDS_UKERNEL_INIT_PRIM1_DATA_SEGMENT_SIZE (32UL) >> 4 = 2`,
`sgxinit.c:3639`).

So the architecture is: the event PDS program is not the thing that starts the
microkernel.  **A separate PDS program (`OTHER_PDS`) runs first and emits the
`INITUKERNELPRIMARY1` USE task**; that task is the entry point of the
microkernel's bulk.  That is exactly the "three PDS programs ending in
`emitpds.tasks.taske`" that DECISIONS §118 named as the largest remaining
structural difference — now pinned to specific registers and a specific program.

## Why this matters for our wall

Our microkernel's `init` entry is dispatched **through the event PDS path**,
which means it has to be admitted by the event task's own scheduler.  If the
event task is what the MTE state emit depends on, then an `init` that only ever
ran via the event path may never have established what the vendor establishes
through `OTHER_PDS`.

**This is a hypothesis with a falsifiable prediction, not a conclusion.**  The
prediction: programming `EVENT_OTHER_PDS_EXEC/DATA/INFO` with our own
`INITUKERNELPRIMARY1` equivalent and the correct task-control words should change
the mid-hang state.  Specifically, `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) b0 — the
validated instrument from session 86 (trap 447) — is the read that would show it.

**What we do not currently do.**  Checked, and the first version of this report
got it **wrong** — see "The static step" below, which corrects it.  To be precise
here: `grep` for `OTHER_PDS` across our driver's `.c`/`.h` returns **one comment
and no write**, and `pvrsgx_core.c` defines no `other_pds_*` field — **but the
three registers are not untouched.**  They are the same offsets we already drive
under `SGX545_CR_EVENT_PDS_BASE` (`0x0a68`), `_DATA0` (`0x0a6c`) and `_DATA1`
(`0x0a70`).  So our code writes them; what differs is the **encoding and the
values**, and the name we know them by.

## Confounds to respect before spending a boot

These are the reasons this could be a dead end, and each is cheap to check:

1. **Our `init` may already be reached by the event path.**  If `SC_VERSION`
   (ctlblk 0x18 = `0x00010000`, a microkernel-only store) is set on a live boot,
   then the init task *did* run, and the missing `OTHER_PDS` is a difference in
   *how*, not *whether*.  **Check this first**; if init ran, `OTHER_PDS` is
   unlikely to be the wall.
2. **`SGX_FEATURE_MP` is not defined for the 540**, so the `#if` block above the
   non-MP writes is dead code here — only the three `SGX_MP_CORE_SELECT(…, 0)`
   writes apply.  Do not port the MP variants.
3. **`EVENT_OTHER_PDS_EXEC`'s value matters as much as the address**: it encodes
   the USE core/pipe selection, not just a pointer.  Computing it from
   `SetUSEExecutionAddress` semantics is the fiddly part and the likeliest place
   to get a plausible-looking wrong answer.
4. The 540's `FIX_HW_BRN_*` set may change the required program — the repo's
   `pds_init` matches our `binary2_540` build, which is the right one to trust.

### Confound 1 was checked immediately, and it is CLEAN — with a trap correction

The idle `status` on the unit (session 87, `resets 1`) reads:

```
hostctl init 0x1                      <- init ran
EVENT_HOST_ENABLE 0x0130 0x00004000
EVENT_PDS_ENABLE  0x0a58 0x2204b00f   <- TIMER present here, where it belongs
EVENT_PDS_EXEC    0x0a68 0x00803930
EVENT_PDS_DATA    0x0a6c 0x00000001
EVENT_PDS_INFO    0x0a70 0x00013c01
EVENT_PIXEL_PDS_* 0x0a5c/0x0a60/0x0a64 = 0
```

**There is no `OTHER_PDS_*` in the status at all** — the driver does not read the
triple, consistent with it never writing it.  `EVENT_PIXEL_PDS_*` reading all-zero
also shows the third PDS class (the pixel/secondary program) is unprogrammed.

`hostctl init 0x1` says the init task ran.  So the confound resolves in the
direction that makes this line **less** likely to be the wall — but not
decisively, because "init ran via the event path" and "init ran as the vendor
starts it" are still different, and the stall is downstream of both.

**This check also caught a real error in the project's own record.**  Trap 396
said `EVENT_HOST_ENABLE` b29 (`0x20000000`) proves init ran.  That is backwards:
the vendor's `srvinit` writes **`SW_EVENT` only** to that register
(`sgxinit.c:3904,3917`), and `SW_EVENT` is `0x4000`, so **`0x0130 = 0x4000` is the
correct value and b29 must be clear**.  The `0x20004000` trap 396 called "proof"
was an artefact of an earlier revision of *our own* µkernel that ORed `TIMER` into
`HOST_ENABLE` — withdrawn because it stormed irq 147 to the kernel's limit and
disabled the line (`ukernel.py:1070-1080`).  Trap 396 is corrected in place; the
usable init tests are `SC_VERSION` (ctlblk 0x18) and `hostctl init 0x1`.


## The static step: the three values computed, and the trap in them

`sgxinit.c:3634-3650` gives the formulas.  For the SGX540 (`FIX_HW_BRN_*` set,
`SGX_FEATURE_MULTITHREADED_UKERNEL` undefined, so the `SD_MASK` term is live;
`EUR_CR_EVENT_OTHER_PDS_INFO_DM_EVENT` is guarded on
`defined(EUR_CR_EVENT_OTHER_PDS_INFO_DM_EVENT)`, which `sgx540defs.h:2161` DOES
satisfy, so the `DM_EVENT | PNS_MASK | USE_PIPELINE_0` group is live too):

```
EXEC  = (pdsInitPrim1DevAddr - PDS_EXEC_BASE) >> 4   << 4     (16-byte aligned)
DATA  = (32 >> 4) << 0                    = 2                (16-byte units)
INFO  = DM_EVENT(0x1800) | PNS(0x400) | USE_PIPELINE_0(0) | SD(0x1)
        | (align16(NUM_ATTRS*4) >> 4) << 13
```

**Computed exactly** (`sgxdefs.h:8389` `ATTRIBUTE_SIZE_ALIGNSHIFT 4`;
`sgx540defs.h:2154` shift 13; `NUM_ATTRS = sizeof(PVRSRV_SGX_EDMPROG_PRIMATTR)/4`
= 2 words, or 3 with `SUPPORT_SGX_HWPERF` — both align to 1 unit):

```
vendor INFO = 0x1800 | 0x400 | 0 | 0x1 | (1 << 13) = 0x00003c01
vendor DATA = 2
vendor EXEC = 0   (the init program's base IS PDSExecBase)
```

**Our live values, for comparison:**

| reg | ours | vendor | difference |
|---|---|---|---|
| `0x0a68` EXEC | `0x00803930` | `0` | raw devaddr vs `PDSExecBase`-relative |
| `0x0a6c` DATA | `0x00000001` | `2` | 1 vs 2 sixteen-byte units |
| `0x0a70` INFO | `0x00013c01` | `0x00003c01` | **bit 16 set in ours; `DM_EVENT 0x1800` absent in ours** |

**And the INFO difference is not random — it is our own knob.**  `0x00013c01` is
hardcoded in `pvrsgx_fw.c:700` for the `edm_init` path; `ATTRIBUTE_SIZE` in ours
decodes to `0x9` (36 words) where the vendor's is `1` (4 words), and bit 16 is set
where the vendor has nothing.  So the register is carrying *our* launch program's
attribute size, which is the correct thing for the program we actually run — the
vendor's `1` describes *its* program's 4-word segment.

**Which refines the hypothesis, and partly deflates it.**  Because `INFO` and
`DATA` legitimately describe whichever PDS program is installed, a difference
here is **not** evidence of a defect — the vendor's numbers would be *wrong* for
our program.  The one field that is a genuine, unexplained difference is
**`DM_EVENT` (0x1800)**, which asks the data manager to raise an event when this
task completes.  The MTE state emit *is* a data-manager event, so this is the only
part of the triple worth testing — and it is a single-bit experiment:
`INFO 0x00013c01 -> 0x00013c01 | 0x1800`, everything else held.


**And here is the trap, which is worth the whole static read.**  `0x0a68` is our
own `SGX545_CR_EVENT_PDS_BASE` — the address our driver **already writes** in
`init_script` (`sgx_wr(sdev, cr->event_pds_base, event_pds_addr(sdev))`), and that
our `status` dumps under the name **`EVENT_PDS_EXEC`**.  The vendor's
`EUR_CR_EVENT_OTHER_PDS_EXEC` is **the same offset** with a different
*encoding* in its low bits: the address lives in `[4..25]`
(`ADDR_MASK 0x03FFFFF0`, `ADDR_SHIFT 4`), so `devaddr >> 4` and *not* the raw
address.  So:

* we already program this register — as a raw device address;
* the vendor programs it as a **PDSExecBase-relative** value in bits 4..25;
* and because `PDSExecBase` is the base of this very program
  (`psMicrokernelPDSInitPrimary1MemInfo->sDevVAddr`), the vendor's EXEC is
  **`0`** — the program sits at offset 0 of its own base.

Live check: our `status` reads `EVENT_PDS_EXEC 0x0a68 0x00803930`, i.e. a raw
device address, not a shifted offset — consistent with our encoding and not the
vendor's.

So "we never write the triple" needs **correcting**: we write `EXEC`
(the base) and leave `DATA` and `INFO` at what our own init sets.  The difference
is in the **encoding and the `DATA`/`INFO` pair**, not in the register being
untouched.  `DATA` is `0x0a6c` and `INFO` is `0x0a70` — and our `status` labels
those two **`EVENT_PDS_DATA` and `EVENT_PDS_INFO`**, reading `1` and
`0x00013c01`.  Our `1` happens to equal the vendor's `DATA` (2 units vs our 1),
and our `INFO` (`0x00013c01`, USE_PIPELINE_0 + SD, no DM_EVENT, attribute size 6)
differs from the vendor's (which would carry `DM_EVENT 0x1800`).

**This materially changes the hypothesis.**  It is no longer "we don't program the
OTHER_PDS task at all"; it is "we program its three registers with **our own
encoding and our own DATA/INFO**", which means the PDS task *is* started, but on
values derived for a different purpose.  The falsifiable next measurement is
therefore cheaper and sharper than a new mechanism: **set `INFO` to the vendor's
value (adding `DM_EVENT 0x1800` and the vendor's attribute size) and `DATA` to
`2`, leaving `EXEC` as the base, then read `VDM_WAIT_FOR_KICK` b0 mid-hang.**
`DM_EVENT` is the interesting bit — it is the "the data manager raises an event
when this task completes" flag, and the MTE state emit *is* a data-manager
event.



**Gives:** a correct pointer to the `OTHER_PDS` mechanism, an independent
confirmation that the SGX540's USE firmware is `ukernel`/`TA`/`3D`/`SPM`, and
instruction-level disassembly of a real 540 microkernel in a readable form.

**Does not give:** anything our DDK drop lacks.  Their `ISA.md` is 45 lines
against our clone's ~1600 — **ours is far more complete**.  Their `pds_init` is
our `sgxinit_primary1_pds`.  Their USE images are the same build family.  The
repo is valuable as **corroboration and as a pointer**, not as new material.

## Next step, cheapest first

1. **Read `SC_VERSION` and `EVENT_HOST_ENABLE` on the current boot** (no reboot,
   the driver's `status` node if it carries them, else a one-field module build).
   If init ran, this whole line drops in priority.
2. **Static: compute the three `OTHER_PDS_*` values** for our core from
   `sgxinit.c`'s formulas, and diff against what our driver would write.  No boot.
3. **Only then** one module build + one boot: write the triple, read
   `VDM_WAIT_FOR_KICK` b0 mid-hang with the fault cleared, `gen 0`.

## Provenance

* `codeberg.org/Garnet/sgx540-reversing` @ `master` (`c1588475`): `ukernel/`
  (`pds_init`, `ukernel`, `TA`, `3D`, `SPM` + `*-disasm`), `info/ISA.md`,
  `info/driverstructure.md`, `info/compiler-misc.md`.  Public.
* DDK drop: `eurasia/services4/srvinit/devices/sgx/sgxinit.c:1851-1899` (program
  patch), `:3639` (data size), `:4199-4201` (the three register writes);
  `eurasiacon/binary2_540_omap4430_android_release/target/intermediates/
  sgxinit_primary1_pds/sgxinit_primary1_pds.h`.
* Our port: `local/work/powervr_sgx/drm/powervr_sgx/pvrsgx_fw.c` (the init
  script, and the one comment naming `OTHER_PDS_DATA` with no write).
* DECISIONS §118 (the launch-stub difference), §132 and trap 447 (the
  `VDM_WAIT_FOR_KICK` instrument this would be read with).
