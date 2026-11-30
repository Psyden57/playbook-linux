# Handoff — session 88 (absolute) → session 89

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 89 = Linux-era 83**, written at the
session-88 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 88 RESULT, AND THE ONE THING THAT CHANGED THE PROJECT: the open
> `powervr_sgx` stack is PARKED and its history is archived out of the repo; the
> CLOSED PowerVR stack is the active graphics route again (DECISIONS §140).**
> The open port ran sessions 72/73–88 and produced no frame.  Its wall is a
> register fact (the VDM never leaves the control stream; `MTE_EMIT` b17 holds
> it there), nine explanation axes are closed by measurement, and session 88
> showed the last one — running the vendor's own µkernel — is a launch-contract
> project, because **both designs need a PDS-level dispatch layer this port does
> not have** (reports 296/297).
>
> **What moved out of the tracked tree:** sessions 73–88, reports 276–297, the
> `sgx540-*` captures and contradiction files, and the two SGX540 factsheets →
> `local/open_powervr_sgx/` (gitignored, self-documenting README, with the
> removed canonical sections in `canonical/`).  **Every removed section keeps its
> number and title** as a two-line stub, so `trap 447` / `§132` still resolve.
> The **code** stayed tracked.  ~1 MB of prose left the docs.
>
> **No boot was spent and nothing on the unit changed.**

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH and a GPU-composited
desktop are **done**; the open item is the **browser**, and it is a userspace
GBM capability gap, not a render wall (report 275, which is still tracked
precisely because it is the closed-stack browser evidence).

## 0a. Where the graphics work has got to — closed stack is active

* **The closed stack renders today.**  `pvrsrvkm_omap4_sgx540_120` binds,
  `card1`/`renderD129` appear, and catacomb composites on the SGX540 with
  smithay's GLES2 fallback (sessions 55/56, validated on the panel).  The closed
  userspace is installed on the root.
* **It is parked by ONE file, and NO flash is needed.**  Verified against a
  module that loads today, not inferred:
  * `/etc/modprobe.d/powervr-open.conf` = `install pvrsrvkm_omap4_sgx540_120
    /bin/false`; `/etc/modules` already lists the module and `modprobe -n -v`
    prints exactly that override.  **That is the whole block.**
  * `pvrsrvkm_omap4_sgx540_120.ko` is **ABI-identical to the running kernel**:
    `module_layout` `0x4b198d2a` on both, and **77/77** shared versioned symbols
    CRC-equal to the live `powervr_sgx.ko`.  It is self-contained (0 `pvr*`
    imports, own `init_module`), and `CONFIG_SGX` is only the Makefile switch
    that *builds* the `.ko` (`always-y += pvr`) — **not** a built-in core, so
    `# CONFIG_SGX is not set` does not stop it loading.
  * **Unpark = `rm /etc/modprobe.d/powervr-open.conf`, then `reboot -f`.**
    Rollback is rewriting that one line.  No bootrom, no CRC change.
  * Watch for the probe race: the open `powervr_sgx` is bound to
    `56000000.gpu` too; if the closed one loses, that shows in `dmesg`.
* **The browser is the gap.**  WPE 2.54 requires the GBM plane API and the pvr
  GBM backend returns −1 for `gbm_bo_get_fd_for_plane` (report 275).  The closed
  stack's own tree exports **PRIME handles**, which is why libdbm/catacomb work.
  Upstream Mesa has no pvr GBM backend; **pvrports' GBM source is not held**.
* **netsurf is not an answer** (operator: modern pages do not load).  WebKit/Kumo
  is the requirement.

## 0b. What the open stack established — do NOT re-derive, and do not restart it casually

The whole account is in `local/open_powervr_sgx/` (reports 276–297, sessions
73–88, `canonical/DECISIONS-107-139.md`).  The four facts that matter:

1. **The VDM never leaves the control stream in a stalling frame** —
   `VDM_WAIT_FOR_KICK` (0x0348) b0 = 0 through the full 2 s, two clean boots; 1
   at idle and 1 throughout under `SGXGEN_NO_STATE`.
2. **`MTE_EMIT` b17 is what holds it there.**  Clearing it wakes the TE; clearing
   `SD` or setting `USEPIPE_ALL` does not.  The state-copy USSE task never emits.
3. **The client is proven** against the DDK's own 540 capture — so the wall is
   µkernel-side, not the stream.
4. **Nine axes closed**, ending with the launch-stub/dispatcher rewrite (three
   stages, three negatives) and the vendor-µkernel control (a launch-contract
   project — reports 296/297).

**To restart it** you would build the PDS dispatch layer: `DOUTD`/`DOUTA` in the
assembler, a real PDS program region, a routed entry offset, and the
vendor-contract secondary-attribute DMA whose numbers are derived in
`canonical/DECISIONS-107-139.md` (32 words = one chunk; `DOUTD` control
`0x01E0001F`, sideband `0x01800800`).  Multi-session, no frame guarantee.  **Do
not drift into this; it is a decision.**

## 0c. The media, and the way back

* **region 0 = `0x02C1DDC2`** — `boot/chainloader/kernel.img`, sha256 `70474c01…`,
  magic `0xD7C82D1F`.  Keep the image FILE.
* **region 1 = `20a5edd3…`** (64 MiB at raw `0x29000000`).
* **hd3 = the session-71 rebake** `5d3eac8f…`, block `0x4915`, grown to 62.5 G.
* **The closed-stack kernel** is `local/kernel-tree` (it produced `0x3547D613`);
  the open-driver tree is `local/kernel-tree-sgx`.  **Unparking does NOT need a
  flash** — the closed module already in `/lib/modules` is ABI-identical to the
  running kernel; see §0d step 1.  Keep `local/kernel-tree` for the *next* image
  (e.g. to drop the modprobe shim from a build), not to unpark today.
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x825 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.

## 0d. WHERE SESSION 89 STARTS — run the closed stack, then attack the browser

**The one experiment that decides everything else: does the closed stack render
on this image, and what does the browser do on it?**

**Step 1 — unpark.  ONE FILE AND A REBOOT; NO FLASH** (verified: the installed
closed module is ABI-identical to the running kernel — `module_layout`
`0x4b198d2a` on both it and the live `powervr_sgx.ko`, 77/77 shared symbol CRCs
equal; `CONFIG_SGX` is only the Makefile switch that builds the `.ko`).
**This step has NOT been run** — those are static checks; the boot is the
measurement.

```sh
rm /etc/modprobe.d/powervr-open.conf     # the /bin/false override; /etc/modules already asks for it
reboot -f
```

**Rollback is one line** (no bootrom, no CRC change):
```sh
printf 'install pvrsrvkm_omap4_sgx540_120 /bin/false\n' > /etc/modprobe.d/powervr-open.conf
```

* **Read on the boot, in this order:** `lsmod | grep pvrsrvkm` → `ls /dev/dri/`
  → `dmesg | grep -iE "pvrsrv|sgx"` → **ask GL** (`pb-gbmsample /dev/dri/card1`)
  — **never** `/proc/PID/map_files` (§119) → panel `dpms` (ask the operator).
* **Two failure signatures, and they mean different things:**
  * **module does not load** → a modprobe/dependency problem; read `dmesg` for
    `unknown symbol` or the `install` override still firing.
  * **module loads but does not bind** → a *kernel probe* fault (clocks, power
    domain, DT); the signature is in `dmesg` before anything userspace runs.
* **Watch the probe race:** the open `powervr_sgx` also claims `56000000.gpu`.
  Do not pre-empt it; read `dmesg` for which driver won, and only then decide
  whether a `blacklist powervr_sgx` is needed.
* **If it renders:** the desktop is on the GPU; go to step 2.
* **If it does not:** capture `kmsg` and the exact failure before theorising;
  that closes the vendor route with data rather than assumption.

**Step 2 — the browser.**  Report 275's probe (`local/work/gbmplane.py`, and
`tools/bench/gpu/gbmprime.c`) reproduces the −1 in one command.  The question is
whether the **closed** stack's GBM/PRIME path satisfies WPE's
`AcceleratedSurface`:

* if `gbm_bo_get_fd_for_plane` works on the closed stack's `libgbm`, WPE may
  present with no code change — try it first, it is free;
* if not, the gap is pvrports' GBM backend, whose source we do **not** hold —
  then the options are to obtain it, or to reach WebKit through a
  PRIME-handle path (which the desktop already proves works).

**Do NOT** propose netsurf, and **do not** re-open the open stack without an
explicit decision (§0b).


## 1. Bench state at the session-88 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  sha256 `70474c01…`, magic `0xD7C82D1F`, 10 450 520 B |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** (live) |
| hd3 | the session-71 rebake **`5d3eac8f…`** at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw |
| `BOOTCTR_FCTRY` | **`0x1f`** — *not re-read in session 88*: the boot's `pbrpmb` line had scrolled out of dmesg at 21.9 h uptime, so this is still the session-87 close value (`pbrpmb: topup: 0x1f >= threshold 0x1e, no write`; `record@196 = 1f000000`).  **Read it at the session-89 open** by filtering dmesg on `pbrpmb`, and if the ring has wrapped, note the idle and do not infer a value |
| CPU | `nproc` 2; PID 1 affinity `0,1` |
| GPU | `card1`/`renderD129` = `powervr_sgx`; `card0`/`renderD128` = `omapdrm`.  `resets` climbs **one per render** in a sweep, so start every measurement set from a fresh boot (`resets 0`) — a swept GPU returns empty messages (traps 423/424).  `BIF_FAULT 0` at idle |
| firmware | `/lib/firmware/powervr_sgx/sgx540_ukernel.bin` = **`kick18ccb`** (`d4087521…`, 14 760 B) — **verified again at the session-88 close; it was never changed this session** (a host-side session).  Preserved for the next session: `.prod87` (same), `.e_ctl` `d25a6f50…`, `.e_every` `6ea3abef…` (the report-291 emit arms), plus the older `.kick17ccbtrace` `79bffc34…` (invalid), `.kick16tail` `744b072d…`, `.working` = kick10 `3fbbd11b…`.|
| module | **`a0a2ad3f…`** live, **unchanged this session** (md5 re-read at the session-88 close); the production-shape rebuild; byte-neutral against `96368b07…` outside the gated `UK_REARM_EVERY` path, which is off).  Preserved on the unit: **`.s87clean` `96368b07…`** (the shipped module) and **`.s87attr` `e68307ec…`** (the report-289 `ATTR_SIZE=1` experiment, which **fails the probe** — do not deploy it by accident).  `a0a2ad3f…` carries per-core `DMS_CTRL` + fault diagnostics, the `VDM_WAIT_FOR_KICK`/`PDS_PC_BASE`/USE2/USE3 fields from session 86, and the fault message.  Older reverts: `.pre-dms540` `92e14ad4…`, `.pre-reqlog` `91729a08…`, `.pre-pdlog` `21833840…`, `.pre-reqbase` `2c191e1a…`, `.pre-edm32` `6ca3b4bf…`, `.pre-usectrl` `f54af284…`, `.pre-serv` `4a928e15…`, `.pre-render` = `.working` `10c6f435…` |
| desktop | **llvmpipe** (DECISIONS §119).  Do **not** conclude "on the SGX" from `map_files` |
| panel | LVDS `card0-LVDS-1`, `bl_power` 0, dpms On; gesture handle 0 height (temporary, DECISIONS §114) |
| WLAN | **`wlan0` UP, on `192.168.0.232/24` when re-checked at the very close** (it moved during the session: `10.195.132.240/13`, then `192.168.0.232/24`; session 87 also recorded `192.168.0.232/24`).  It is DHCP — **read it, do not treat any value as canonical**.  `usb0` `169.254.0.1/16` UP, dropbear running.  **`iw` is not installed.**  GPU resets take `wlan0` down — expect it to need a re-read after a render sweep |
| device-side tools | **`/tmp/frame-cover` `756ffd30…`** — coverage + READBACK + pre-fill flush; **the kickoff prompt calls this the one to use** (re-verified on the unit at the session-87 close).  **`/tmp/frame-mapto2` `f6b5c81a…`** (session 84: `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` as a **coverage** map — layout unchanged, announces `sgxgen: cover …`; **this is the one to use**), `/tmp/frame-vdm8k` `56a55161…` (the VDM-ring negative), `/tmp/powervr_sgx_frame` `1177fafd…` (baseline), **`.loc` `68bc15af…`** (production default + the `SGXGEN_*` knobs), **`.s83` `3da50fab…`** (the marker build), `.relpds` `ebf463f3…`, `.vend` `a0d48593…` (**wrong form — do not cite**), `.doutd` `d285cd17…`, `.pipe` `c7ef9997…`, `.v540` `ef49eb03…`; `/tmp/powervr_sgx_test` `16545fd5…`.  **`/tmp/frame-mapto` `775889e7…` (session 83) RELOCATES the tool's own rings — its layouts must not be cited**; `/tmp` is on the ext4 (trap 354) |
| host | clone `local/work/powervr_sgx` (upstream `95f78ca` + uncommitted patches; DECISIONS §110).  Session 84 touched `tools/gen/{sgxgen.c,sgxgen.h}` (`map_extra_range`) — **not in a patch**.  Session 83 touched `tools/gen/mkusse.py`, `drm/tests/powervr_sgx_frame.c`, and `tools/gen/usse_progs.h` carries the four added marker programs (production programs byte-identical).  Trees `local/kernel-tree-sgx` (compiles) and `local/kernel-tree`; DDK 1.8 at `/home/psyden/Pdrive/GFX_Linux_DDK-master` |

## 2. Working rules

* Read `docs/project/SAFETY.md` before any write.  One variable per boot.  An
  agent never writes RPMB; NVRAM read-only.
* Kernel printk goes to the panel; `console=ttyGS0` is inert.  Use `reboot -f`.
  **Ask the operator what is on the panel**; do not screenshot.
* **Do not restart `tinydm`** (trap 353), **do not leave Kumo running or kill it**
  (trap 367) — reboot.
* **Do not call `sync`** (trap 300).  `/tmp` is on the ext4 (trap 354).
* **Register reads:** only from inside the driver (trap 384).
* **Revert experiments and prove the revert.**  Look up every external fact.
  Write the durable fact into the repository in the same turn.
* **A uAPI "pass" is only evidence once the fence is understood** (trap 388).
* **Parse every ctlblk dump BY WORD INDEX**; **one word, one instrument** (trap
  422); **a word is free only if no store anywhere touches it** (trap 403).
* **A GPU-side marker's zero is not evidence** (trap 430, session 83) until a
  task of the **same class and pipe** has been seen to write.  On this
  stack **no client task class can be that control in a stalling frame** — the
  vertex pipe services nothing, and the event pipe that runs is the µkernel's.
  (The per-instruction pitfalls are itemised once, in §0b's instrument rules.)
* **A knob that RELOCATES is not a knob that COVERS** (trap 433, DECISIONS §125,
  session 84).  Check what an instrument does to the *layout* it is meant
  to probe, before trusting a sweep built on it — and prove it with `-n 0`
  (setup only, no render, so no GPU reset).  Session 83's
  `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` moved the tool's own general allocations
  instead of adding a range, so its size sweep was three duplicate points and its
  readings also unmapped the baseline.
* **A footprint that does not respond to the client is not a client field**
  (trap 433, session 84).  Before matching a measured size against a field, try
  to move it with that field's inputs; the writer here was invariant to surface
  size, kick count and the draw, which ruled out every candidate in one pass.
* **Time every failure mode, with a real clock** (trap 434, DECISIONS §126,
  session 84).  The page fault ends the job in ~0.07 s while the timeout takes
  2.05 s — the fault has been *masking* the wall, so **clear it before any
  mid-hang sample**.  Use `/proc/uptime`: the device's BusyBox `date` has no `%N`,
  and "0 ms" for every run is the tell that the clock is not working.
* **A readback must be shown able to see the write** (trap 434, session 84).
  `__clear_cache` on ARM *cleans*, so a read-time clean of a dirty pre-fill writes
  the pattern back over the GPU's data; flush the fill to DRAM once, before the
  render, and pre-fill with a pattern (not zeros) so "wrote zeros" and "never
  wrote" differ.  A zero from an unvalidated readback is *directional*, not
  evidence (trap 430 still stands).
* **Firmware builds**: explicit output paths; `build.py`'s output is raw and must
  be wrapped by `mkukfw --manifest`; the SAME `UK_*` flags for `test_emu.py`.
  **A module change costs a reboot**; never unbind pvrsrvkm live (trap 383).
  **GPU resets take `wlan0` down.**
* **Reboot before measuring anything if the boot's `open microkernel` line has
  wrapped out of dmesg** (trap 390) — or confirm the firmware file's md5.
* **A render can (intermittently) wedge the DMM and storm IRQ 147** (traps
  423/424): reboot, or read the GPU's registers mid-hang.
* **The client is proven (session 82)** — match the DDK capture/encoder before
  touching the µkernel; the wall is there.
* **Do not trust the SGX545's init-register offsets for the 540** (trap 428).

## 3. The build and deploy recipe, exactly

**This section is the OPEN stack's recipe and is retained for the archive only.**
It is not the active loop: on the closed route nothing needs building to unpark
(one file, §0d), and a *kernel* rebuild only matters if the next image has to
change (e.g. to drop the modprobe shim from a shipped rootfs).  For that case the
tree is `local/kernel-tree` (`CONFIG_SGX=y`, `CONFIG_PVRSGX_1_17_4948957=y`) and
the loop is DEVELOPMENT.md §3, which builds region 0 and flashes block `0x825`.

```bash
# ALL paths below are relative to the CLONE (local/work/powervr_sgx), which is
# gitignored -- not to the repo root.  ROOT is the repo.
cd local/work/powervr_sgx
ROOT=$(cd ../../.. && pwd); export PATH=$ROOT/local/toolchains/armv7-eabihf/bin:$PATH
export SGX_ASM=$PWD/../sgxasm/sgx-asm

# 1. firmware (only if the µkernel changes).  The PRODUCTION recipe, verified in
#    session 87 to rebuild kick18ccb to d4087521... exactly, is UK_CCBTRACE=1 and
#    **NOT** UK_WAITLOG -- the two collide on ctlblk word 0x38 (DECISIONS 120,
#    trap 422).  Use the same UK_* flags for the gate.
F="UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100 UK_CCBTRACE=1"
env $F UK_BUILD_ID=<id> python3 ukernel/build.py sgx540 /tmp/<id>.bin /tmp/<id>.json
env $F SGX_CORE=sgx540 python3 ukernel/test_emu.py                 # all OK
python3 ukernel/golden/check.py                    # SGX545 golden 83b5b0a7…
python3 drm/tools/mkukfw.py /tmp/<id>.bin -o /tmp/<id>w.bin --manifest /tmp/<id>.json
python3 drm/tools/mkukfw.py --check /tmp/<id>w.bin                            # ok
# push (hd3 has NO scp/sftp-server — trap 391); preserve the old file first:
cat /tmp/<id>w.bin | ../../../tools/pbssh.sh 'cat > /lib/firmware/powervr_sgx/<name>.new; md5sum …'
# 2. module: build BOTH source copies (env.sh at the REPO root)
. $ROOT/tools/env.sh
cp drm/powervr_sgx/*.c drm/powervr_sgx/*.h $ROOT/local/kernel-tree-sgx/drivers/gpu/drm/powervr_sgx/
cd $ROOT/local/kernel-tree-sgx && make ARCH=arm CROSS_COMPILE=$CROSS_COMPILE \
  M=drivers/gpu/drm/powervr_sgx modules
#    deploy to /lib/modules/7.3.3/kernel/drivers/gpu/drm/powervr_sgx.ko, keeping
#    the old as .pre-<change>; then reboot -f (a module change costs a boot).
# 3. the frame tool (client-side; no reboot).  Plain usse_progs.h = production.
python3 tools/gen/mkusse.py > tools/gen/usse_progs.h     # needs SGX_ASM
arm-buildroot-linux-gnueabihf-gcc -static -O2 -Wall -DSGXGEN_DRM \
  -Idocs/uapi -Itools/gen \
  -I$ROOT/local/toolchains/armv7-eabihf/arm-buildroot-linux-gnueabihf/sysroot/usr/include/drm \
  -o /tmp/pb-frame drm/tests/powervr_sgx_frame.c tools/gen/sgxgen.c -lm
#    push as /tmp/powervr_sgx_frame.* and chmod +x (an upload loses the exec bit).
#    NOTE: the DDK drop lives on /home/psyden/Pdrive, which is NTFS (ntfs3).  That
#    is fine for the builds done so far (the drop has ZERO symlinks, so nothing
#    breaks), but if anything starts failing with permissions, case-folding or
#    symlink errors, copy the drop under local/work/ (ext4) and build there.
# 4. confirm `open microkernel <id>` in dmesg; null family FIRST; then background
#    the frame tool and sample /sys/kernel/debug/dri/129/status at ~0.5/1.4 s:
#      S=/sys/kernel/debug/dri/129/status
#      /tmp/powervr_sgx_frame.loc -n 1 >/tmp/r.txt 2>&1 & P=$!
#      sleep 0.5; grep -E 'CLKGATESTATUS|TE_STATE|DPM_PAGE_STATUS|DMS_CTRL|USE_CTRL' $S
#      sleep 0.9; grep CLKGATESTATUS $S; wait $P; grep -E 'frame 0|frames right' /tmp/r.txt
```

## 4. Useful local extracts

**All paths are repo-relative unless marked gitignored.**  The open-stack
material was archived in session 88; `local/` and `local/work/` are gitignored.

* **The open-stack archive** (`local/open_powervr_sgx/`, gitignored): `README.md`
  explains it; `reports/` = 276–297, `sessions/` = 73–88, `captures/`,
  `contradictions/`, `reference/` (the two SGX540 factsheets), and `canonical/`
  with the **removed canonical sections** (`KNOWN-ISSUES-traps-416-460.md`,
  `DECISIONS-107-139.md`, `ROADMAP-7a.md`) plus full snapshots of the five docs.
  **This is where traps 416+ and §107–139 now live**; the stubs in the tracked
  docs point here.
* **For the closed route:** `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz`
  and `kernel/vendor/README.md` (source, licence, sha256, the copy step) — the
  closed DDK is vendored and `local/kernel-tree` is the tree that produced
  `0x3547D613`.
* **The browser gap:** `docs/reports/275-*.md` **is tracked** (kept on purpose —
  it is the closed-stack evidence).  The probes are `local/work/gbmplane.py`
  (gitignored) and `tools/bench/gpu/{gbmprime.c,gbmprime2.c}` (tracked).
* **The DDK drop** (`/home/psyden/Pdrive/GFX_Linux_DDK-master`, **on NTFS**): read
  it for anything about the closed stack's own behaviour — it is the
  `srvinit`/`srvclient` source the closed userspace is built from, and
  DECISIONS §118 cleared the whole drop as evidence.
* **libdbm:** `kernel/vendor/dbm-1.17.4948957/` (`dbm.c` patched, `dbm_stock.c`
  the control arm) and `tools/bench/gpu/{build-libdbm.sh,dbmcheck.c}` — deployed
  and validated (report 285, archived; `§135` in the tracked DECISIONS).
* **The clone** (`local/work/powervr_sgx/`, gitignored) is the *open* stack's
  tree; keep it for reference, but it is not the active route.


## 5. What could not be verified

Each item names what would settle it.  The open-stack questions moved with the
archive (`local/open_powervr_sgx/canonical/DECISIONS-107-139.md`); what follows is
what is still open **on the closed route**.

* **Whether the closed stack renders on this kernel/root as built today.**  It did
  at `0x3547D613` (sessions 55/56); it is parked by **one file** and needs no
  flash (§0a).  *Settle with:* the §0d step-1 reboot.
* **Whether WPE can present on the closed stack — i.e. does the closed GBM export
  plane fds?**  Report 275 proved the −1 is in the pvr GBM on the *open* stack;
  the closed tree uses PRIME handles for libdbm.  *Settle with:* re-running
  `local/work/gbmplane.py` and `tools/bench/gpu/gbmprime.c` against the closed
  nodes — free, before any code change.
* **What the closed stack does with the panel** — the session-56/69 validation was
  on a different root and module set.  *Settle with:* the step-1 boot, panel read
  (ask the operator for a visual check; do not screenshot).
* **The closed stack's one known gap:** WPE's `AcceleratedSurface` needs the GBM
  plane API; if the closed `libgbm` cannot serve it, the fallback is a
  PRIME-handle path (the desktop proves that works).  *Settle with:* the probe.
* **The owed patch-series export** for the earlier driver/µkernel/tool work —
  the open-stack part is archived with its code still tracked; **nothing is in a
  patch** (DECISIONS §110).  Not needed unless the open stack resumes.
* **The intermittent USB teardown** (trap 337), **the CPU supply / 1.35 V
  question** (report 266), **PID-1 affinity** (report 266), **the heavy-redraw
  measurement** — all still open and unchanged; they are ROADMAP 7a's non-GPU
  items.


## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 89 (absolute; Linux-era 83)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: run the closed stack, then attack the browser),
ROADMAP.md item 7a, KNOWN-ISSUES.md §2 (traps) and §3, DEVELOPMENT.md
§2/3/3a/4/5/7a, DECISIONS.md (107-140; §140 is the new direction),
docs/reports/INDEX.md, docs/sessions/session-88.md (session-87.md is archived at
local/open_powervr_sgx/sessions/).

THE BIG CHANGE — read this before doing anything:

 (1) THE OPEN powervr_sgx STACK IS PARKED AND ITS HISTORY IS ARCHIVED OUT OF THE
     REPO (DECISIONS §140, operator, session 88).  Sessions 72/73-88 produced no
     frame.  Sessions 73-88, reports 276-297, the sgx540-* captures and
     contradiction files and the two SGX540 factsheets now live in
     local/open_powervr_sgx/ (gitignored) with its own README and the removed
     canonical sections in canonical/.  ~1 MB of prose left the tracked tree.

 (2) EVERY REMOVED SECTION KEEPS ITS NUMBER AND TITLE as a two-line stub, so
     "trap 447" or "section 132" in an old note still resolves -- the stub points
     at local/open_powervr_sgx/canonical/.  The CODE stayed tracked
     (rootfs/powervr-sgx/, tools/bench/gpu/, the vendored DDK).

 (3) THE CLOSED POWERVR STACK IS THE ACTIVE GRAPHICS ROUTE AGAIN.  It renders:
     pvrsrvkm_omap4_sgx540_120 binds and catacomb composites on the SGX540
     (sessions 55/56, validated on the panel).  It is parked by ONE file,
     /etc/modprobe.d/powervr-open.conf (install ... /bin/false); /etc/modules
     already asks for the module.  NO FLASH IS NEEDED: the installed closed
     module is ABI-identical to the running kernel (module_layout 0x4b198d2a on
     both it and the live powervr_sgx.ko; 77/77 shared symbol CRCs equal), and
     CONFIG_SGX is only the Makefile switch that BUILDS the .ko -- not a
     built-in core.  Unpark: rm that file, reboot -f.  Rollback: rewrite it.

 (4) THE ONE REAL GAP IS THE BROWSER, AND IT IS NOT A RENDER WALL.  WPE 2.54
     needs the GBM plane API and the pvr GBM returned -1 for
     gbm_bo_get_fd_for_plane (report 275, now archived).  The closed stack's own
     tree exports PRIME handles, which is why the desktop works.  NETSURF IS NOT
     AN ANSWER (operator: modern pages do not load) -- the requirement is
     WebKit/Kumo.

WHY THE OPEN STACK WAS PARKED, in four measured facts (do not re-derive, and do
not restart it casually): the VDM never leaves the control stream in a stalling
frame (VDM_WAIT_FOR_KICK 0x0348 b0 = 0 throughout); MTE_EMIT b17 holds it there;
the client is proven against the DDK's own 540 capture, so the wall is
ukernel-side; and nine explanation axes were closed, ending with the launch-stub
rewrite (three stages, three negatives) and the vendor-ukernel control, which
session 88 showed is a launch-contract project -- our loader rejects the image's
patch form AND our launch has no PDS-input routing (DOUTD/DOUTA) to feed it.
BOTH DESIGNS NEED A PDS-LEVEL DISPATCH LAYER THIS PORT DOES NOT HAVE (296/297).
Restarting it means building that layer: multi-session, no frame guarantee.

THE EXPERIMENT (HANDOFF 0d): step 1 -- rm /etc/modprobe.d/powervr-open.conf and
reboot -f (no flash); read lsmod, /dev/dri/, dmesg (module-load fault and
kernel-probe fault are DIFFERENT signatures), ASK GL for the renderer (never
/proc/PID/map_files, DECISIONS 119), panel dpms.  Watch the 56000000.gpu probe
race with the open powervr_sgx -- read dmesg, do not pre-empt.
If it renders, the desktop is on the GPU -- then step 2, the browser: re-run
local/work/gbmplane.py and tools/bench/gpu/gbmprime.c against the CLOSED nodes
first (free) and see whether WPE can present with no code change.  If it does
not render, capture kmsg before theorising and close the vendor route with data.

WHERE IT STANDS UNTIL THEN: Linux 7.3.3 on hd3 (Nura).  region 0 0x02C1DDC2 (no
flash), region 1 20a5edd3..., hd3 5d3eac8f grown to 62.5 G.  card1/renderD129 =
powervr_sgx running the open microkernel kick18ccb (d4087521); module a0a2ad3f.
usb0 169.254.0.1/16 UP, wlan0 UP (address is DHCP -- read it), dropbear running,
panel dpms On, resets 0.  Desktop LLVMPIPE right now.  BOOTCTR_FCTRY 0x1f is
session 87's last read: the session-88 boot's pbrpmb line had scrolled out of
dmesg, so READ IT FRESH.

TRAPS THAT STILL APPLY (full list in KNOWN-ISSUES §2; the open-stack ones are
stubbed but resolvable): "upstream has X" needs a check we do not already have X
(449); an A/B is two runs with the arms ACTUALLY in place (450); never read a bit
out of a hex constant by eye -- print & MASK, | MASK, ^ (452); never treat a
cross-field inequality as an anomaly without confirming the fields measure the
same quantity (453); a size match is not a content match (456); a scripted doc
edit can silently delete sections -- verify heading counts (458); a prescribed
experiment must be checked against the record that documents its blocker (459);
an errata entry marked "workaround in uKernel" is not automatically ours to
implement (460).

BENCH: region 0 0x02C1DDC2; region 1 20a5edd3...; hd3 live /dev/loop0 ext4 rw;
nproc 2; battery ok; panel bl_power 0, dpms On; usb0 169.254.0.1/16
(PB_LINK=usb tools/pbssh.sh works; if it times out check the cable, the host VPN
(trap 341) and ufw (trap 342) first).  Firmware kick18ccb (d4087521); module
a0a2ad3f.  On the unit: firmware .prod87/.e_ctl(d25a6f50)/.e_every(6ea3abef);
modules .s87clean (96368b07) and .s87attr (e68307ec); libdbm .stock (9a496937).
Host: local/open_powervr_sgx/ (the archive), local/work/powervr_sgx (the open
stack's clone), local/kernel-tree (the CLOSED-stack tree), local/kernel-tree-sgx
(the open one), the DDK at /home/psyden/Pdrive/GFX_Linux_DDK-master (NTFS).

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill Kumo (367).  An
agent never writes RPMB; NVRAM read-only.  Revert experiments and prove the
revert; look up every external fact; do not call sync (300); /tmp is on the ext4
(354).  There is NO RAM-boot path.

SAFETY: read SAFETY.md first.  One variable per boot.  Flash region 0 only when
only it changed; both regions in one bootrom session only when both changed.
Start the flasher, then reset with reboot -f; the bootrom holds ~20 s.

UPDATE THE DOCS as you go and commit: STATE.md, HANDOFF.md, ROADMAP.md,
KNOWN-ISSUES.md, DECISIONS.md and the session note.  WRAP-UP: only the operator
decides when the session stops; then record the bench state, write the session
note, update the canonical docs, verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
