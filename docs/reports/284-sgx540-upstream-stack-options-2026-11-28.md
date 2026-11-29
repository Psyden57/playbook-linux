# Report 284 (REVISED) — two upstream artefacts checked against what we already hold

Date: 2026-11-28 (session 86).  **Revised the same evening after the operator
challenged two claims in the first version.  Both challenges were correct.**

The first version of this report said `letux/pvrsrvkm-1.8.869593` "contains the
OMAP4 glue our port had to hand-roll" and treated that as a find, and it said
`maemo-leste/sgx-ddk-um` was "the same stack" on the strength of `configure.ac`.
The operator pushed back on both:

> "The one we have is gitlab.com/pvrports/pvrports, and i thought it used the old
> ddk 1.8 blobs instead of ddk 1.17 (it says it's in the TODO to update the blobs in
> that repo's description)"

> "But i thought our DDK drop was already exactly that... i thought it had the
> source for everything? sessions keep underestimating how complete the DDK drop
> is."

**Both objections are right, and the second one is the more important failure.**
The corrected findings below are all **V** (verified by byte comparison or by
reading the fetched file this session).

---

## 1. The letux branch ships NOTHING we do not already have.  Verified byte-for-byte.

This is the headline and it reverses the first report entirely.

**Our DDK 1.8 drop** is `/home/psyden/Pdrive/GFX_Linux_DDK-master`.  Its
`eurasia_km/include4/pvrversion.h` and `eurasia/include4/pvrversion.h` both read:

```c
#define PVRVERSION_BUILD             869593
#define PVRVERSION_STRING  "blaze_android_sgx_ogles1_ogles2_GPL sgxddk 18 1.8@" ...
```

That is **`sgxddk 18`, DDK 1.8 build 869593** — *precisely* the version in the
letux branch name.  So `letux/pvrsrvkm-1.8.869593` is not a different DDK; it is
the same build we have had locally all along.

**Measured, not assumed.**  I listed every blob in
`drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km` via the GitHub tree API (201 blobs,
`truncated:false`), computed each one's git blob SHA-1 over our local copy, and
compared:

```
identical: 199   differing: 0   missing: 2
```

**Every one of the 199 files we hold is byte-identical.**  The only two files letux
has that we do not are `Makefile` and `build_KM.sh`.  `sysconfig.c` — the OMAP4
glue I presented as a discovery — hashes `25eb83a3cf8c3eabc8feaecaf4b8e05f` on
both sides, 25 338 bytes each.

And `Makefile` is not an addition either: it is an **older variant** of the
`eurasia_km/Makefile` that our own 1.17 tree already carries at
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/Makefile`.  I
diffed them: ours is the *superset* — it adds
`CONFIG_PVRSGX_1_7_862890_ABI`/`CONFIG_PVRSGX_1_17_4948957_ABI` ABI selection,
`pvr_linux_fence.o`, `CONFIG_SGX_PB_SHARED`/`HYBRID`/`PER_CONTEXT` integration,
`CONFIG_SGX_HW_PERF`/`HW_RECOVERY`/`HW_PROFILING`/`PDUMP`/`USSE_EDM_STATUS_DEBUG`
switches, the intel `dc_poulsbo` display path, and `DRM_PVR_RESERVED1`.  letux's
copy is the plainer, earlier form.  **It is the same `openpvrsgx` wrapper,
predating the one we run.**

**So: reading the letux tree gains us nothing.**  There is no OMAP4 glue to import,
no `SYS_SGX_PDS_TIMER_FREQ` to go and fetch — both were already on this disk.  The
first report's §2 "two things in that file are already useful" is exactly the
failure the operator named: an in-repo fact presented as a remote discovery.

**What IS true and worth keeping** (both from the *local* drop, not from letux):

* `eurasia_km/services4/system/omap4/sysconfig.h` defines
  **`SYS_SGX_PDS_TIMER_FREQ (1000)`**, and `sysconfig.c:336` feeds it to
  `psTimingInfo->ui32uKernelFreq`.  This is a **local, primary-source** answer to
  the timer-period question — but see §3, there is no open question left to answer.
* `eurasia_km/services4/system/omap4/syslocal.h:86` defines `SGX_OCP_NO_INT_BYPASS`,
  and `sysconfig.c:804` does `IRQSTATUS_2 <- 1` then `IRQENABLE_SET_2 <- 1`.  This
  corroborates our session-76 OCP gate, but it is **our own drop corroborating
  itself** — not a second source.  The first report called it "independent
  confirmation from a second copy of the vendor source".  It is the same copy.

**The one thing the first report got right about letux:** it is a full kernel tree
with the KM wired into `drivers/gpu/drm/pvrsgx/`.  But so is the tree we build —
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/` with `pvr-drv.c`,
`Kconfig`, `Makefile`.  We are already running that integration.

---

## 2. pvrports: the operator is right that the TODO says "use latest pvr blobs" — and it matters, but not the way it looks

I checked the actual packaging rather than the README's prose.

**pvrports' `sgx-ddk-um` APKBUILD is 1.17.4948957, not 1.8.**  `master`:

```
pkgver=1.17.4948957
_commit=94ea394473ea72db5e77cdf49e4bb3a8491ced09
source="https://github.com/maemo-leste/sgx-ddk-um/archive/$_commit.tar.gz"
```

`edge`:

```
pkgver=1.17.4948957        # same version
_commit=c7dbb0a08424a4fb1c034444b00f10781c4e7108   # different commit
source="https://github.com/MightyM17/sgx-ddk-um/archive/$_commit.tar.gz"
```

And `DECISIONS.md:2707` records that **we deploy `MightyM17/sgx-ddk-um`
`c7dbb0a0…`, `ti443x`, 1.17.4948957** — i.e. **exactly the pvrports `edge`
source**, which is the one we took.  So on the userspace question the first
report's conclusion stands, but for a better reason than I gave: we are not
"the same as maemo-leste", we are **the same as pvrports edge**, because that is
literally the tarball we vendor.

The maemo-leste `ti443x/usr/lib` listing confirms the blobs are 1.17 by filename:
`libsrv_um.so.1.17.4948957`, `libGLESv2_PVR_MESA.so.1.17.4948957`,
`libusc.so.1.17.4948957`, `libpvr2d.so.1.17.4948957`, and so on.

**So what does the TODO mean?**  The `edge` README says:

> - Use latest pvr blobs, need to create shims for

So pvrports maintains an *open* TODO to move to newer blobs, and the shim work is
the blocker.  In other words: **1.17 is the newest DDK that works with their
userspace/integration without shims**, and the shims they anticipate are for a
newer DDK's ABI.  That is a statement about how *hard* it is to move off 1.17, not
evidence that they run 1.8.  Our own finding is consistent: getting the closed UM
to work on a musl root needed `gcompat` (DECISIONS §78), which is exactly the class
of shim they are describing.

**Consequence, and it is a real one:** there is no newer-blob stack to adopt.  Both
pvrports and we sit on 1.17.4948957 as the practical ceiling for the closed UM, and
the open µkernel is the only route past it.  That is now a **verified** statement
rather than an assumption.

---

## 3. What is actually left to do, corrected

The first report's list of five tasks was largely busy-work on material we already
hold.  Strike items 2 and 4 outright.  The revised list:

1. **`dbm` source — still the one real find, and it survives scrutiny.**  The
   `dbm/` directory in the maemo-leste repo is not something we have.  It is the
   source of the proprietary 15 KB `libdbm` we shimmed with `LD_PRELOAD`
   (report 271, DECISIONS §78), and it still carries the defect:
   `create_dumb_req.height = size; width = 1; bpp = 8` → `omap_gem_dumb_create()`
   rounds to an 8-byte pitch → the 8× waste.  **Patch at source and retire
   `dbmfix.so` + its exec wrapper + the repointed `.desktop`.**  Verify by
   fetching the `dbm/` directory and diffing its public API against what our shim
   intercepts.
2. **Does anything build the microkernel other than us?**  *Rephrased and now the
   only question that could change the plan.*  We know: our local 1.8 drop has a
   **complete prebuilt vendor 540 microkernel** — `ukernel.bin` (19 984 B,
   `ff69e400…`), `ukernel.h`, `ukernel_labels.h` — and trap 399 already records
   that it is **reference evidence, not a deployment target** (operator direction,
   session 76).  Our deployed firmware is our own build, `12f12abb…`, 16 640 B.
   The open question is not "does letux have a µkernel build" (it does not — its
   `eurasia_km` has no `eurasia/` tree at all).  It is **whether the open µkernel
   remains the right bet at all**, given that no surveyed upstream has one and the
   only alternative in hand is the 2014 vendor blob we have already ruled out.
3. **Nothing else.**  The OMAP4 glue, the timer constants and the OCP gate were
   already in `Pdrive/GFX_Linux_DDK-master`, and are already in the docs.

## 4. The process failure, recorded

The first version of this report fetched a file from GitHub and described it as a
discovery, when the same file — byte-identical — had been on this disk since
session 74 and is cited in `docs/reference/sgx540-ddk18-facts.md`.  The cost of
that check was one `md5sum`.  **A claim that an upstream "has X" must be preceded
by a check that we do not already have X**, exactly as a claim that a register
"reads Y" is preceded by a read-back.  This is the same error class as report 283's
`PDS_PC_BASE` constant and the session-86 `VDM_CONTEXT_STORE_STATE` zeros: a
plausible-looking value that would have been reported confidently and wrongly.

## Provenance

* Local: `/home/psyden/Pdrive/GFX_Linux_DDK-master` — `eurasia_km/include4/
  pvrversion.h`, `eurasiacon/binary2_540_omap4430_android_release/target/
  intermediates/ukernel/{ukernel.bin,ukernel.h,ukernel_labels.h}`,
  `eurasia_km/services4/system/omap4/{sysconfig.c,sysconfig.h,syslocal.h}`.
  **SHA-1 blob comparison against letux: 199 identical, 0 differing, 2 missing.**
* `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/` — the tree we build.
* `gitlab.com/pvrports/pvrports` `master` and `edge`: `non-free/sgx-ddk-um/APKBUILD`,
  `community/linux-openpvrsgx/APKBUILD`, READMEs.
* `github.com/maemo-leste/sgx-ddk-um` @ `94ea3944`: `configure.ac`, `dbm/dbm.c`,
  `ti443x/usr/lib` listing.
* `github.com/openpvrsgx-devgroup/linux_openpvrsgx` branch
  `letux/pvrsrvkm-1.8.869593`: `drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km/`
  tree (201 blobs) and `Makefile`.
