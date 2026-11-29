# Report 284 — two upstream stacks to evaluate against the closed one
# (maemo-leste `sgx-ddk-um`, and openpvrsgx `letux/pvrsrvkm-1.8.869593`)

Date: 2026-11-28 (session 86, at the operator's request).  **Read-only survey of
two public repositories.  No bench work, nothing built, nothing deployed.**

The operator asked two questions, and they have different answers:

1. Is `github.com/maemo-leste/sgx-ddk-um` a **better stack than the closed one we
   already have**?
2. Does `github.com/openpvrsgx-devgroup/linux_openpvrsgx/tree/letux/pvrsrvkm-1.8.869593`
   **have anything we might need**?

Short answers.  (1) It is the **same DDK version we already run** — not a new
stack — but it ships **`dbm` as source**, which is the library we patched with an
`LD_PRELOAD` shim.  (2) **Yes, and it is more interesting than expected**: it is a
*full Linux kernel tree* carrying the **DDK 1.8.869593 kernel module** — the exact
build whose GPL drop we have been reading as evidence — shaped as a reviewable
driver, including the **OMAP4 system glue (`sysconfig.c`)** that our port had to
hand-roll.

Everything below is tagged **V** (verified in the fetched files this session) or
**U** (unverified — a next-session task, with the check named).

---

## 1. maemo-leste/`sgx-ddk-um` — the same 1.17 UM, plus `dbm` source

### What it is  (**V**)

`configure.ac` states the version outright:

```m4
m4_define([ddk_version_major], [1])
m4_define([ddk_version_minor], [17])
m4_define([ddk_version_release], [4948957])
```

That is **1.17.4948957** — *byte-for-byte the same DDK version* we vendor
(`kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz`) and the same one the closed
`pvrsrvkm_omap4_sgx540_120` userspace is built from.  The repo describes itself as
"PowerVR SGX DDK 1.17 binaries/libraries".

Layout (**V**): `ti343x/usr`, `ti443x/usr` (prebuilt user-mode trees; `ti443x` is
our OMAP4430 family), `headers/usr`, `pvrsrvinit/`, `scripts/`, `debian/`,
`etc/profile.d`, and **`dbm/`**.

What is *built* versus *shipped* (**V**): `configure.ac` outputs only three
Makefiles —

```m4
AC_OUTPUT([ Makefile  pvrsrvinit/Makefile  dbm/Makefile ])
```

— so `dbm` and `pvrsrvinit` come from source here and **the actual driver
libraries under `ti443x/usr/lib` are still prebuilt blobs**.  That matters for
the answer below: this is *not* an open userspace, it is the closed 1.17 userspace
with two components opened up.

### The find: `dbm/` is the source of the library we shimmed  (**V**)

Report 271 root-caused the 8× GPU buffer waste to `libdbm` describing a linear
buffer as `width = 1, height = <total bytes>, bpp = 8`, which
`omap_gem_dumb_create()` then rounds up to an 8-byte pitch.  We fixed it with an
`LD_PRELOAD` wrapper on `ioctl` (`tools/bench/gpu/dbmfix.c`, gated on `DBMFIX=1`)
precisely because we had no source to patch.

`dbm/dbm.c` in this repo is that source, and the defect is right there:

```c
static int
buffer_create(dbm_device *dev, uint32_t size, uint32_t flags, dbm_buffer **buf)
{
  ...
  create_dumb_req.flags = 0;
  create_dumb_req.height = size;   /* <- total bytes used as a HEIGHT */
  create_dumb_req.width  = 1;      /* <- one 8-bpp column                 */
  create_dumb_req.bpp    = 8;
  if (drmIoctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &create_dumb_req))
    return -errno;
```

and the stride helper is the general form of the same arithmetic:

```c
static int
get_buffer_stride_and_size(dbm_device *dev, uint32_t width, uint32_t height,
                           uint32_t bpp, ...)
{
  *stride = align(bpp, 8) / 8 * align(width, 8);
  *size   = *stride * height;
}
```

Two more facts from the same file that corroborate our measurements (**V**):

* **`dbm_device_create()` hard-requires omapdrm by name**:
  `if (strcmp("omapdrm", ver->name)) { errno = ENODEV; return NULL; }`.  So dbm
  only ever serves the display node, never the pvr node — consistent with what we
  measured in reports 269/270 (the desktop works because libdbm exports **PRIME**
  handles, and the pvr GBM cannot export at all).
* **It opens the primary node separately** when handed a render node
  (`drmGetNodeTypeFromFd`/`drmGetPrimaryDeviceNameFromFd`, `fd_is_primary`),
  because "render nodes cannot be used for privileged operations".  That is the
  two-fd shape our `pb-gbmsample` probes ran into.

So the practical value is concrete and small: **we could patch the 8× at source
instead of carrying an `LD_PRELOAD` + exec-wrapper + repointed `.desktop`.**  It
does not change what the desktop renders on.

### Is it a "better stack" than the closed one? — **no, it is the same stack**  (**V**)

It is the same DDK generation, the same blobs for the actual driver libraries, and
the same architecture (closed KM + prebuilt UM).  Nothing here moves us off the
closed KM, and nothing here supplies an open microkernel.  What it *would* buy:

* **`dbm` source** (above) — lets us retire `dbmfix.so`.
* A **second maintainer's** packaging of the same 1.17 blobs: if maemo-leste's
  `ti443x` binaries are built with different options than pvrports' `v23.12/armv7`
  set we run today, a diff could be informative.  **U** — the check is to fetch
  `ti443x/usr/lib` and compare file lists, versions and linkage against our
  `local/` pvrports set (glibc vs musl matters: our root is musl and only works
  because of `gcompat`).
* `pvrsrvinit` from source — the DDK's own launcher, which is the component whose
  *behaviour* our open microkernel is reconstructing.  Worth reading as
  **evidence** even if never deployed (DECISIONS §118 already clears the whole
  drop for reading).

**Verdict:** not a candidate to replace the closed stack, and not a route to an
open one.  It is a **library-source win (dbm)** plus a **reference artefact**
(`pvrsrvinit`).  Low risk to pursue, low ceiling.

---

## 2. openpvrsgx `letux/pvrsrvkm-1.8.869593` — a full kernel tree with DDK 1.8 inside

### What it is  (**V**)

Contrary to what the URL suggests, this is **not** a small driver repo: it is a
**complete Linux kernel tree** (1,506,193 commits, `arch/`, `fs/`, `mm/`, `net/`,
`rust/`, `sound/`, …).  The driver lives at:

```
drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km/
    eurasiacon/build/linux2/
    include4/
    services4/            <- the kernel module source
    tools/intern/debug/
    Makefile  build_KM.sh  COPYING  INSTALL  README
```

`eurasia_km/README` is the vendor's own: *"SGX Embedded Systems DDK for Linux
kernel … GNU General Public License version 2"*.

**The version is the significant part: `1.8.869593`.**  That is the *same*
`PVRVERSION_BUILD 869593` as the GPL-2 drop we have been treating as our primary
**K** evidence since session 74 (`/home/psyden/Pdrive/GFX_Linux_DDK-master`, see
`docs/reference/sgx540-ddk18-facts.md`), and the same drop that gave us
`FIX_HW_BRN_27330`, the 540's `sgx540defs.h`, and the `pds_mte_state_copy` program
we excluded in session 85.  Until now we have had that source **as a pile of
files outside the repo**; this is the same code **assembled into a buildable
driver inside a mainline-shaped tree**.

### The OMAP4 glue is there, and it corroborates two of our measurements  (**V**)

`services4/system/omap4/sysconfig.c` is present.  This is the layer our port had
to reverse-engineer by hand — clock enable/disable, the SGX device map, the SOC
timer, DVFS, and the power-state callbacks.  Three things in it bear directly on
open questions:

1. **It confirms the OCP interrupt wrapper gate we found independently in session
   76** (fact sheet "Events and kicks"):

   ```c
   #define SGX_OCP_NO_INT_BYPASS   /* sgxlocal/syslocal.h */
   ...
   OSWriteHWReg(gpvOCPRegsLinAddr, EUR_CR_OCP_IRQSTATUS_2, 0x1);
   OSWriteHWReg(gpvOCPRegsLinAddr, EUR_CR_OCP_IRQENABLE_SET_2, 0x1);
   ```

   That is exactly `IRQSTATUS_2` (0xfe38) then `IRQENABLE_SET_2` (0xfe44) bit 0,
   which is what made irq 147 deliver for us.  Independent confirmation from a
   second copy of the vendor source.

2. **It carries the timing constants we have been guessing at.**  `SysInitialise`
   fills `SGX_TIMING_INFORMATION` with `ui32CoreClockSpeed = SYS_SGX_CLOCK_SPEED`,
   `ui32HWRecoveryFreq = SYS_SGX_HWRECOVERY_TIMEOUT_FREQ`,
   `ui32ActivePowManLatencyms = SYS_SGX_ACTIVE_POWER_LATENCY_MS`, and —
   the interesting one —
   **`ui32uKernelFreq = SYS_SGX_PDS_TIMER_FREQ`**.  Our `EUR_CR_EVENT_TIMER`
   period question (trap 395: the "period vs count, 1000×" confusion) is exactly
   this quantity.  The values live in the OMAP4 `syslocal.h`/`sysconfig.h` in the
   same tree and are a **U** fact to read first.

3. **`gpsSysSpecificData->ui32SrcClockDiv = 3;`** and a GP-timer base
   (`SYS_OMAP4430_GP11TIMER_REGS_SYS_PHYS_BASE`) — the SOC timer the vendor
   microkernel reads for its clock.  Relevant to our timer work and to any
   `ui32uKernelTimerClock` derivation.

### Why this matters strategically  (**V**, with the inference marked)

The port's three options have been: (a) the **closed binary KM** we run today,
blocked at modprobe and needing a µkernel we cannot maintain; (b) the **open
`powervr_sgx`** stack, where we are twelve sessions into a hand-written
microkernel and still cannot get a first frame; (c) nothing else.

This repo is a **fourth shape**: the *closed DDK's kernel module, GPL, as readable
and buildable source*, with the OMAP4 glue the port wrote by hand already present.
It is not "open" in the powervr_sgx sense — it still runs Imagination's microkernel
and still needs the 1.8 UM to talk to it — but:

* every line is **GPL-2 source we can read, diff and rebuild** (DECISIONS §115's
  rule — "the vendor binary is evidence, never a deployment target" — is about the
  *binary*; this is source, and §118 already clears reading it);
* the **OMAP4 glue, clocking, DVFS and power-state handling** are exactly the
  parts our port found hardest and least documented;
* it is **1.8**, i.e. the generation our evidence drop documents, so every
  register and errata fact in `sgx540-ddk18-facts.md` applies to it directly.

**The honest caveat (inference, flagged):** it is still a closed-microkernel
design, and the 1.8 UM must match it — so it is a candidate to *replace our
closed pair with a source-buildable pair*, not to give us the open stack the
operator chose in session 85.  Whether it finds or draws a first frame on our
540 is **U** and is the whole question.

---

## 3. What to do next session (cheapest first)

Nothing here was built or booted, so all of it is host-side reading:

1. **`dbm` source** (highest value per hour).  Fetch `dbm/`, build it against our
   libdrm/GBM, and see whether it can replace `dbmfix.so` outright.  Check whether
   upstream has since fixed the `width=1/bpp=8` creation (it is *still* there on
   `master`, **V**), and if not, patch it as `tools/bench/gpu/dbmfix.c` does but at
   source.  **No boot needed** to evaluate; one boot to deploy.
2. **letux `SYS_SGX_PDS_TIMER_FREQ` and `SYS_SGX_CLOCK_SPEED`** — read the OMAP4
   headers and settle trap 395's timer-period question from primary source.
   **No boot.**
3. **Does the letux tree carry the microkernel?**  Check whether
  `drivers/gpu/drm/pvrsgx/1.8.869593/` includes the `ukernel` build (the 1.8 drop
  ships it as `ukernel.h` source, per `sgx540-ddk18-facts.md` §8).  If the
  microkernel builds as part of the driver, that is a materially different
  proposition from our current "our own µkernel, hand-written".  **No boot.**
4. **Its SGX540/OMAP4430 Kconfig and device-tree binding** — does it claim our
   core, and how does it wire `ti,sysc`/the power domain?  Compare against
   `kernel/source/omap4-winchester.dts` and `pvrsgx_of.c`.  **No boot.**
5. **maemo `ti443x/usr/lib` vs our pvrports `v23.12/armv7`** — file list, versions,
   linkage (glibc/musl).  Only worth it if we intend to keep the closed UM.  **No
   boot.**

Do **not** conclude either repo is "better" before (1)–(4); the only thing verified
today is what each repo *is*, plus the `dbm` source and two corroborations.

## Provenance

* `https://github.com/maemo-leste/sgx-ddk-um` (master): `configure.ac`, `dbm/dbm.c`,
  directory listings.  DDK 1.17.4948957.  Public.
* `https://github.com/openpvrsgx-devgroup/linux_openpvrsgx` branch
  `letux/pvrsrvkm-1.8.869593`: `drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km/`
  (`README`, tree), `services4/system/omap4/sysconfig.c`.  DDK 1.8.869593,
  GPL-2.  Public.
* Neither repo is copied into the tree; cite by path and line as with the QNX
  material and the local DDK drop (DECISIONS §112/§118).
