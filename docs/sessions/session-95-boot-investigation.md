# Session 95, late: the split series still does not boot — what was ruled out, and the tool that would settle it

**Status: UNRESOLVED. The unit is safe and on the working image; the split
series does not boot without `0900`, and three plausible causes were tested and
eliminated.** Written so the next session does not repeat any of it.

## What is proven

* **`0001–0006 + 0900` boots and runs.** `7.3.3 #2 SMP`, panel correct, desktop
  up, `cheip-shell` holding `card0`, 0 `PVR_K:(Error)`. The split series is
  sound; it is the *production subset* that fails.
* **The production series (0001–0009, no `0900`) does not boot.** Two distinct
  signatures, which matters:
  * with `DEBUG_LL=y` (any backend): **panel lights, both Tux appear, reset in
    1–2 s**. Reached SMP.
  * with `DEBUG_LL=n`: **panel never lights, fails fast**. Died earlier.

## Ruled out, with the reasoning

| hypothesis | how tested | verdict |
|---|---|---|
| **UART1 early printk to an unclocked target** (my first theory) | built with `DEBUG_LL=n`, `EARLY_PRINTK=n` → *built clean*, still failed | **wrong.** Also the earlier "it won't compile" was my own error: I forced `arch/arm/kernel/debug.o` by hand, and `obj-$(CONFIG_DEBUG_LL) += debug.o` means the Makefile never builds it when `DEBUG_LL=n`. The include is `#if defined(CONFIG_DEBUG_LL)`-guarded. |
| **XZ decompressor over-read** (`0900` misc.c, now `0007`) | extracted into `0007`; production build with it still failed | **real bug, not the cause.** Keep the patch; it is correct. |
| **ti-sysc idle-on-init stall** (`0900` ti-sysc, now `0008`) | extracted into `0008`; production build with it still failed | **real workaround, not the cause** (or not the only one). Keep. |
| **WDT2 7.8 s window** (`0900` irq-gic pet timer, now `0009`) | extracted into `0009`, verified `irq-gic.o` newer than source, still failed | **real requirement, not sufficient.** The working kernel prints `PLAYBOOK WDT: ldr fffc1800->ffe2b400 (58.6 s window), pet 10s`. Keep 0009. |
| **0900's debug-LL backend (Kconfig + `omap4bc.S` + `uncompress.h`) alone** | production + only those three files, breadcrumbs excluded | **still failed, and this one failed EARLY (no panel)** — interesting on its own: adding the ring backend changed the failure signature, so early printk *is* involved somehow. |

**So `0900` contains at least one more functional dependency that has not been
found by reading.** Two systematic passes were made:

1. every `-` (removed/changed) line in `0900` — only six, all pure brace changes
   around added `pr_debug`s, plus `uncompress.h putc`;
2. every added line that assigns a variable or calls a non-print function — this
   is how the WDT2 timer was found.

It is still incomplete. The remaining candidates are in `irq-gic.c`'s ~380 added
lines: `pb_state_init()` (maps CM1/CM2/MPU_PRM/SYNC32K/WDT2 and calls
`pb_event_init()`), `pb_gic_census()`, `pb_secure_prep()`, and the `pb_tick`
poll that runs from the GIC probe. **`pb_state_init()` is the most likely**: it
is the only thing that maps WDT2 at all, and `pb_wdt_probe()` (which kicks) is
called from the same block — my `0009` re-maps it independently, but the
*ordering* relative to `gic_of_init` may be what matters.

## The tool that settles it, and it works

**The breadcrumb ring IS readable from the running kernel** — no readback image,
no flash:

```sh
# /dev/mem exists, CONFIG_DEVMEM=y, no STRICT_DEVMEM
/tmp/ringdump 90000000 8000 /tmp/ring.bin      # ringdump is local/work/ringdump
```

Layout (`tools/pb_ring.py` header has the full one):
`+0x80` count, `+0x84` index, `+0xB8` "RHND", `+0xBC/+0xC0` prev count/index,
`+0xC4/+0xC8` prevprev, `+0x100..` the character stream. The chainloader does
**not** clear the ring, so a failed boot's log persists across the reset and is
readable from the *next* successful boot as `--boot prev`.

**This is the procedure that was set up but not completed:** flash the failing
image, let it reset, flash the working image back, dump the ring, read the
*previous* boot's segment. It was not completed because my flash+reboot timing
landed the unit in the bootrom instead of booting (the ring's prev entries came
back equal, i.e. no failed boot had happened).

Alternative that avoids flashing entirely: since the working kernel already has
`0900`, the ring on *it* shows exactly which `pb_event` code is last written
before `/init`. Comparing that against the production build's inferred path
narrows the gap.

## Cost, and the rule

`BOOTCTR_FCTRY` went `0x31 → 0x16` across these experiments and then **topped up
`0x16 → 0x32`** (`pbrpmb: topup: writing 0x16 -> 0x32 (RPMB counter 12868)`,
`PASS`), so it is healthy at `0x30` now. But ~15 boots were spent on hypotheses
that reading would have answered, and two of them tested builds that were not
real builds.

**Rule: after any config change, confirm the affected object was rebuilt before
flashing** (`ls -l <file>.o` newer than `<file>`), and **never flash a build
whose diagnostic channel is off** — with no console and no ring, a failed boot
teaches nothing, which is exactly why this session repeated itself.
