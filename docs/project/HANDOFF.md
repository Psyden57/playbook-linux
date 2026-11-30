# Handoff — session 89 (absolute) → session 90

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 90 = Linux-era 84**, written at the
session-89 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 89 RESULT, AND IT IS THE ONE THING THE OPERATOR ASKED FOR: the CLOSED
> PowerVR stack is UNPARKED and the desktop renders on the SGX540.**
> All three clients (`catacomb`, `epitaph`, `tabula`) map `pvr_dri.so` +
> `libGLESv2_PVR_MESA` with **no** `swrast`/`llvmpipe` in any of them, `epitaph`
> reports `GL renderer "PowerVR SGX 540"`, a full 1024×585 frame draws in
> **0.4–1.4 ms**, `PVR_K:(Error)` count 0, panel `connected`/`On`, 0 DSI errors.
> **No flash was spent.**
>
> **The block was TWO things, not the "one file" three sessions had recorded**
> (trap 462): the modprobe.d `install … /bin/false` **and** the DTB bootargs'
> `modprobe.blacklist=pvrsrvkm_omap4_sgx540_120`.  The applied fix blocks the
> **open** driver instead — `/etc/modprobe.d/powervr-closed.conf` = `blacklist
> powervr_sgx` + `install powervr_sgx /bin/false` — so the device stays free
> until `/etc/modules` loads `pvrsrvkm` by exact name.  Rollback is the reverse
> plus `reboot -f`.
>
> **The browser did NOT move, and the docs' premise was wrong.**  Report 275's
> probes re-run against the closed nodes give the same −1
> (`gbm_bo_get_fd_for_plane`, `gbm_bo_get_fd`, `handle_for_plane =
> 0xFFFFFFFF`, `drmPrimeHandleToFD = -1`).  Session 72's measurement was **itself
> taken on the closed stack**; "the open stack's pvr GBM" was a bookkeeping error,
> corrected in STATE/ROADMAP/KNOWN-ISSUES/DECISIONS §140.
>
> **AND THE APP-WIDE FIX LANDED: the pvr DRM driver had NO GEM AT ALL.**  It
> advertised only `DRIVER_RENDER` — no `DRIVER_GEM`, no `.dumb_create`, no
> `.gem_prime_*` — so DRM core returned `-EOPNOTSUPP` for `CREATE_DUMB` with
> **errno untouched**, and no buffer was exportable (trap 464).  The patch
> `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch` adds GEM, a 32bpp
> linear dumb allocator and PRIME export/import, and it is **deployed and
> working**: `card1` now goes `CREATE_DUMB` ok → PRIME fd=4 → handle 1, and
> `gbm_bo_create` yields `fd_for_plane0=5 gbm_bo_get_fd=6` (it FAILED before).
> `renderD129` is unchanged.  The stock module is preserved as
> `…ko.stock-0x56e`; rollback is a copy plus `reboot -f`.
>
> **The operator's position, corrected in the docs:** patching the **1.17
> pvrports userspace** is a legitimate and preferred route (DECISIONS §141); what
> is out is the decade-old DDK **1.8** drop, which is not the code we run.
> Session 89 had wrongly recorded "do not patch the vendor blob" as if it were an
> instruction.

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH, and a
GPU-composited desktop **on the closed stack** are **done**; the one open item is
the **browser**, and after session 89 it is no longer a driver gap — the pvr DRM
driver gained GEM/dumb/PRIME — but a **buffer-sharing** gap between the DDK's
userspace allocation and what WPE asks of the render node.

## 0a. Where the graphics work has got to — the closed stack is LIVE, patched, and renders

* **Measured state at the session-89 close:** `56000000.gpu` bound to
  `/sys/bus/platform/drivers/pvrsrvkm`; `card1` `DRIVER=pvrsrvkm`; module
  `pvrsrvkm_omap4_sgx540_120` md5 **`1b56156591cf0d10a54b4cced306b94c`**
  (the **patched** GEM build, 349 288 B) plus `drm_dma_helper`, refcount 7;
  `PVR_K: UM DDK-(4948957) and KM DDK-(4948957) match. [ OK ]`; desktop on the
  SGX540 (`epitaph: GL renderer "PowerVR SGX 540"`); 0 `PVR_K:(Error)`, 0 DSI
  errors; GEM 15 objects / 31.5 MiB, largest 2 457 600 B (1.00× a frame).
* **The stock module is on the unit** as
  `…/eurasia_km/pvrsrvkm_omap4_sgx540_120.ko.stock-0x56e` (`56eac1ba…`).
  **Rollback of the kernel patch = copy it back, `depmod -a 7.3.3`, `reboot -f`.**
* **The two unpark blocks and the fix** — read `STATE.md`.
  In short: `/etc/modprobe.d/powervr-open.conf` removed, and
  `/etc/modprobe.d/powervr-closed.conf` added
  (`blacklist powervr_sgx`, `install powervr_sgx /bin/false`).
  **Rollback:** delete `powervr-closed.conf`, recreate `powervr-open.conf` with
  `install pvrsrvkm_omap4_sgx540_120 /bin/false`, `reboot -f`.
* **Why a load path and not a config value** (trap 461, still worth honouring):
  the module is ABI-identical to the kernel (`module_layout` `0x4b198d2a`,
  77/77 shared CRCs), so nothing about the build was ever the problem.
* **What the kernel patch changed:** the driver had no GEM/dumb/PRIME at all
  (trap 464).  With `0001-pvrsgx-gem-dumb-prime.patch`, **`card1`** exports a
  GBM buffer (`fd_for_plane0=5`, `gbm_bo_get_fd=6`) and `CREATE_DUMB`/PRIME
  round-trip; **`renderD129` does not** (the DDK refuses non-`RENDERING` usage
  there and gives no handle to `RENDERING`).
* **The browser is the gap, and it is now a DDK-userspace or WPE-side question**
  — the driver side is fixed.  **Patching the 1.17 pvrports userspace is
  ALLOWED** (DECISIONS §141); only the decade-old DDK 1.8 drop is out of scope.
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
* **The closed-stack kernel** is `local/kernel-tree` (it built the running
  module after the session-89 GEM patch); the open-driver tree is
  `local/kernel-tree-sgx`.  **Unparking and the module swap both need no flash**
  — the closed module in `/lib/modules` is ABI-identical to the running kernel
  (`module_layout` `0x4b198d2a`).  See §0a for both rollbacks; §0d is the
  experiment, not the unpark.
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x825 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.

## 0d. WHERE SESSION 90 STARTS — one experiment: make the render node export, or use the primary

**The desktop is done and verified; do not re-do the unpark or the kernel module
swap.**  Verify in two commands: `readlink /sys/bus/platform/devices/
56000000.gpu/driver` (expect `…/drivers/pvrsrvkm`) and
`md5sum /lib/modules/7.3.3/kernel/drivers/gpu/drm/pvrsgx/1.17.4948957/
eurasia_km/pvrsrvkm_omap4_sgx540_120.ko` (expect **`1b561565…`**, the GEM build;
the stock one is `.stock-0x56e`).

**Where the browser actually stands, measured.**  WPE 2.54.3 picks a render
target from the display type, and the web process's display is chosen by
`mainGBMDevice(NodeType::Render)` — the **render node of the main device**,
i.e. `renderD129`.  Two of the three targets are shut there:

1. `RenderTargetEGLImage` — needs `gbm_bo_get_fd_for_plane`; on `renderD129` the
   DDK refuses every non-`RENDERING` usage
   (`PVRDRIPlaneCreate: Cannot create display buffer without a display device`)
   and `RENDERING` gives `fd=-1, handle=0xffffffff`.  **On `card1` this is now
   FIXED** by the kernel patch (`fd_for_plane0=5`, `gbm_bo_get_fd=6`).
2. `RenderTargetTexture` — the pvr GBM display advertises
   `EGL_MESA_image_dma_buf_export` and `eglCreateImage(GL_TEXTURE_2D)` +
   `eglExportDMABUFImageQueryMESA` succeed (`fourcc=AB24`, 1 plane), but
   `eglExportDMABUFImageMESA` **SIGSEGVs** (0 `PVR_K` errors).
3. `RenderTargetWPEBackend` — no dma-buf at all; a build change.

**THE ONE EXPERIMENT — pick the route with a measurement, not a rebuild.**
Session 89 proved that a GBM buffer on the **primary** node now exports.  The
question is whether the SGX will **render into** such a buffer and whether a
second process can **import** it — i.e. is `card1` a usable whole path, or only
an exportable allocation?

Inputs (all already on the unit, `ctypes`, no compiler, no reboot):
`/tmp/gbmplane.py`, `/tmp/gbmprime`, `/tmp/scanout.py`,
`/tmp/pvr-usage-by-node.py`; host copies in `tools/bench/gpu/`.

1. On `card1`: `gbm_bo_create(AR24, 1024×600, RENDERING|SCANOUT)` → confirm
   `fd_for_plane0 >= 0` (measured `5`).
2. Import that fd into the pvr EGL (`EGL_LINUX_DMA_BUF_EXT`) and **render a
   clear into it through an FBO**, then read back one texel.  The compositor
   already renders into imported dumb buffers, so this should pass — it is the
   gate that decides whether option 1 above is viable at all.
3. If it passes, the browser work is a **WPE patch**: make the web process's GBM
   device the primary node (`DRMDeviceManager`/`WebProcessGLib`), then rebuild
   with the existing fork recipe (`local/work/nura/run-build-wpewebkit.sh`).
4. If it fails (render-into-imported is broken on the SGX), the route is the
   **DDK userspace** instead — `PVRDRIPlaneCreate`/`PVRDRIBufferCreate` on a
   render node — which is **allowed** (DECISIONS §141) and app-wide, or the
   `PlatformDisplay::WPE` build.

**What each outcome means.**  Step 2 pass → do the WPE primary-node patch (one
rebuild, no driver work).  Step 2 fail → go to the 1.17 userspace, and expect
disassembly work on `libpvr_dri_support.so` (the by-plane getters are thin
forwarders to libdbm — trap 463 — so the change is about which allocator the
render node takes).  Either way, **do not** touch the DDK 1.8 drop and **do not**
re-run the `WPE_*` permutations (report 275 §1.2–§1.4).

**Do not leave Kumo running or kill it** (trap 367 — a kill wedges the pvr driver
and freezes the panel with 0 DSI errors; reboot instead), and it can drive GEM
toward the 128 MiB TILER aperture.  A wedged compositor shows as `catacomb` in
`LinuxEventObjectWait` with 0 DSI and 0 `PVR_K` errors.

## 1. Bench state at the session-89 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash this session; recomputed from `boot/chainloader/kernel.img` (10 450 520 B, sha256 `70474c01…`, magic `0xD7C82D1F`) |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — re-read from media this session (`dd … skip=656 count=64`) |
| hd3 | the session-71 rebake **`5d3eac8f…`** at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw |
| `BOOTCTR_FCTRY` | **`0x2c`** (`pbrpmb: topup: 0x2c >= threshold 0x1e, no write`).  Health check, not a budget; read it fresh (`dmesg \| grep pbrpmb`), and if the ring has wrapped note the idle rather than inferring |
| CPU | `nproc` 2; PID 1 affinity mask `3` (`0,1`) |
| GPU | **`card1`/`renderD129` = the CLOSED `pvrsrvkm`**, `card0`/`renderD128` = `omapdrm`.  `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`.  `/sys/kernel/debug/dri/1/clients` lists `elogind`, `catacomb`, `tabula`, `epitaph` |
| desktop | **SGX540** — `pvr_dri.so` + `libEGL_amber` + `libGLESv2_PVR_MESA` in all three clients, **no** `swrast`/`llvmpipe`; `epitaph: GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957"`; `render=` 0.4–1.4 ms per 1024×585 frame, `swap=` 0.1–3 ms |
| module | **patched** closed **`pvrsrvkm_omap4_sgx540_120`** md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B, GEM/dumb/PRIME) + `drm_dma_helper`, refcount 7, vermagic `7.3.3 SMP mod_unload modversions ARMv7 p2v8`.  **Stock** kept as `…ko.stock-0x56e` (`56eac1ba…`, 348 024 B) |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; `powervr-sgx-opts.conf` = `options powervr_sgx edm_init=1` (inert).  **`powervr-open.conf` is gone** |
| firmware | the OPEN stack's files are all still on the unit and untouched: `sgx540_ukernel.bin` = `kick18ccb` (`d4087521…`), `.prod87`, `.e_ctl` `d25a6f50…`, `.e_every` `6ea3abef…`, plus the open module reverts.  **Inert while `powervr_sgx` cannot load** |
| panel | LVDS `card0-LVDS-1` `connected`, dpms `On`, `bl_power` 0; **0 DSI errors** on the boot; gesture handle 0 height (temporary, DECISIONS §114) |
| GEM | 15 objects / **31 498 240 B**, largest **2 457 600 B** (1.00× a frame — the libdbm pitch fix holds); `PVR_K:(Error)` count **0** |
| WLAN | DHCP — **read it every time**.  It was **DOWN** at the close (no association; the `wlcore` recovery WARNs at `main.c:880` are the known noise, and `iw` is not installed).  `usb0` `169.254.0.1/16` UP, dropbear running — **use usb0 for the bench** |
| browser | `wpewebkit-2.54.3-r1000`, `kumo-1.10.0-r1000` installed on the **live root only** (not in the hd3 image).  **Not running** |
| host | probes in `tools/bench/gpu/` (**eleven** Python/`ctypes` scripts + `gbmprime{,2}.c`; the results table is in that directory's `README.md`), plus the pinned `sgx-ddk-um` source and the kernel patch under `kernel/vendor/`; Mesa pvr source `local/work/mesa-pvr-src/`; DDK 1.8 drop at `/home/psyden/Pdrive/GFX_Linux_DDK-master` (not the code we run); open-stack archive `local/open_powervr_sgx/`; trees `local/kernel-tree` (closed) and `local/kernel-tree-sgx` (open) |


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
  task of the **same class and pipe** has been seen to write.  On the open stack
  **no client task class could be that control in a stalling frame** — the
  vertex pipe services nothing, and the event pipe that ran is the µkernel's.
  (The per-instruction pitfalls are itemised once, in the archive:
  `local/open_powervr_sgx/canonical/KNOWN-ISSUES-traps-416-460.md`.)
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

## 3. Appendix — the OPEN stack's build recipe (archived; not the active loop)

**Retained for reference only — the closed stack is the active route and needs no
build to run** (two modprobe.d files, §0a; the kernel patch is already built and
installed, `kernel/vendor/README.md`).  This recipe matters only if the open
stack is resumed, or if the next region-0 image has to change — e.g. to drop both
the cmdline `modprobe.blacklist=` and `powervr-open.conf` from a shipped rootfs
instead of patching them on the unit.  For a closed-stack kernel rebuild the tree
is `local/kernel-tree` (`CONFIG_SGX=y`, `CONFIG_PVRSGX_1_17_4948957=y`), the
driver comes from the vendored archive plus
`kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`, and the loop is
DEVELOPMENT.md §3, which builds region 0 and flashes block `0x825`.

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
* **For the closed route:** `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz`,
  `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch` (this session's GEM
  work) and `kernel/vendor/README.md` (source, licence, sha256, the copy step,
  the build recipe and the `depmod` step) — the closed DDK is vendored and
  `local/kernel-tree` is the tree that builds it.
* **The browser gap:** `docs/reports/275-*.md` **is tracked** (kept on purpose —
  it is the closed-stack evidence).  All probes are in `tools/bench/gpu/`
  (tracked, `ctypes`, no compiler needed on the unit); the results table and
  what each one answers are in that directory's `README.md`.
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

**Settled this session — do not re-test:** the closed stack renders on this
image; `card1` exports a dma-buf and `renderD129` does not; the desktop is on
the SGX540 with 0 `PVR_K`/DSI errors.  `STATE.md` carries the numbers.

* **Whether the SGX will RENDER INTO a `card1`-exported buffer and whether
  another process can import it.**  This is the gate for the WPE-side route.
  *Settle with:* the experiment in §0d (create on `card1` → import via
  `EGL_LINUX_DMA_BUF_EXT` → clear through an FBO → read back one texel).
* **Whether the 1.17 DDK userspace can be made to give a render-node buffer an
  exportable handle.**  App-wide route, allowed (DECISIONS §141); the by-plane
  getters already forward to libdbm (trap 463), so the question is which
  allocator `PVRDRIBufferCreate` chooses on a render node.
  *Settle with:* disassembly of the shipped `libpvr_dri_support.so` (Thumb;
  `arm-linux-objdump -M force-thumb`) around the 7-argument
  `PVRDRIBufferCreate`, plus pvrports source if it publishes one.
* **Why pointing Kumo at `card1` wedged the compositor** (`LinuxEventObjectWait`,
  0 DSI/`PVR_K` errors) while a plain `gbm_bo_create` on `card1` does not.
  *Settle with:* one Kumo run with only `WPE_DRM_DEVICE` changed, watching
  `catacomb`'s `wchan` and `dri/1/clients`.
* **Where the cmdline `modprobe.blacklist=pvrsrvkm_omap4_sgx540_120` came from**,
  and whether the next region-0 image should drop it together with
  `powervr-open.conf`.  *Settle with:* the DTS/bootargs history for the image.
* **Whether the trap-350 cosmetic glitches persist on the hardware renderer** —
  they were seen on the GPU desktop before, so probably unchanged, but session
  89 did not ask the operator to look.  *Settle with:* his eye on a redraw.
* **The owed patch-series export** for the earlier driver/µkernel/tool work —
  the open-stack part is archived with its code still tracked; **nothing is in a
  patch** (DECISIONS §110).  Not needed unless the open stack resumes.
* **The intermittent USB teardown** (trap 337), **the CPU supply / 1.35 V
  question** (report 266), **PID-1 affinity** (report 266), **the heavy-redraw
  measurement** — all still open and unchanged; they are ROADMAP 7a's non-GPU
  items.


## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 90 (absolute; Linux-era 84)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: the one experiment), ROADMAP.md item 7a,
KNOWN-ISSUES.md §2 (traps; 462/463/464/465 are this session's) and §3,
DEVELOPMENT.md §2/3/3a/4/5/7a, DECISIONS.md (§140 the route, **§141 the new
permission to patch the 1.17 pvrports userspace**), docs/reports/INDEX.md,
docs/reports/275-kumo-runtime-sgx-gbm-2026-11-26.md,
docs/sessions/session-89.md.

THE BIG CHANGE — read this before doing anything:

 (1) THE CLOSED POWERVR STACK IS LIVE AND THE DESKTOP RENDERS ON THE SGX540.
     All three clients map pvr_dri with no swrast/llvmpipe; epitaph reports
     "PowerVR SGX 540"; 0 PVR_K errors; 0 DSI errors.  NO flash was spent.
     Do not redo the unpark.

 (2) THE KERNEL DRIVER NOW HAS GEM/DUMB/PRIME, AND THAT IS DEPLOYED.  It had
     NONE: driver_features was DRIVER_RENDER only, with no dumb_create and no
     gem_prime_*, so DRM core returned -EOPNOTSUPP for CREATE_DUMB with errno
     untouched and nothing could be exported (trap 464).  Patch:
     kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch.  Measured: card1
     CREATE_DUMB ok, PRIME fd=4 round-trip, gbm_bo_create gives
     fd_for_plane0=5 / gbm_bo_get_fd=6 (it FAILED before).  renderD129 is
     UNCHANGED.  The installed module is md5 1b561565... ; the stock one is
     beside it as .stock-0x56e; rollback is a copy, depmod -a 7.3.3, reboot -f.

 (3) THE BROWSER IS STILL GRAY, AND THE REASON IS ONE LINE OF WPE: the web
     process takes its GBM device from mainGBMDevice(NodeType::Render), i.e.
     renderD129, where the DDK still allocates device memory.  WPE_DRM_DEVICE
     moves only the main device.  Forcing Kumo onto card1 fetched the page but
     left it gray AND wedged the compositor in LinuxEventObjectWait (0 DSI and
     0 PVR_K errors) -- recovered by reboot.

 (4) THE OPERATOR'S POSITION, corrected in the docs: patching the **1.17
     pvrports userspace** (MightyM17/sgx-ddk-um c7dbb0a0, mesa-pvr-dri-classic
     21.3.9) is ALLOWED and preferred for an app-wide fix (DECISIONS 141).
     Only the decade-old DDK 1.8 drop is out of scope.  Session 89 had wrongly
     recorded "do not patch the vendor blob" as an instruction.

THE ONE EXPERIMENT (HANDOFF 0d), ~15 minutes, no compiler, no reboot: on card1
create a GBM buffer (RENDERING|SCANOUT), import its fd into the pvr EGL with
EGL_LINUX_DMA_BUF_EXT, clear through an FBO and read back one texel.
  PASS -> the SGX renders into an exported card1 buffer: do the WPE patch
          (primary GBM node) and rebuild with local/work/nura/
          run-build-wpewebkit.sh.
  FAIL -> go to the 1.17 DDK userspace (allowed): make PVRDRIBufferCreate /
          PVRDRIPlaneCreate produce an exportable buffer on a render node.
Inputs already on the unit: /tmp/gbmplane.py, /tmp/gbmprime, /tmp/scanout.py,
/tmp/pvr-usage-by-node.py; host copies in tools/bench/gpu/.

WHERE IT STANDS: Linux 7.3.3 (Nura edge) on hd3.  region 0 0x02C1DDC2 (no
flash; recomputed from the image), region 1 20a5edd3... (re-read from media),
hd3 5d3eac8f at 0x4915 grown to 62.5 G.  BOOTCTR_FCTRY 0x2c (health check; /init
tops it up).  card1/renderD129 = the CLOSED pvrsrvkm (patched 1b561565...),
card0/renderD128 = omapdrm.  usb0 169.254.0.1/16 UP, dropbear UP, wlan0 is DHCP
and was DOWN -- read it.  Panel connected/On, bl_power 0, battery Full 4.151 V.
Desktop on the SGX540.  Kumo not running.

TRAPS THAT STILL APPLY (KNOWN-ISSUES §2): a block "verified as one file" can be
two -- read all four load paths and the ordering (462); a vendor getter that
returns -1 is not proof the vendor cannot do it -- disassemble the wrapper (463);
a DRM ioctl returning -1 with errno 0 means the DRIVER LACKS THE OP -- read
struct drm_driver before blaming a blob (464); "upstream has X" needs a check we
do not already have X (449); an A/B is two runs with the arms ACTUALLY in place
(450); never read a bit out of a hex constant by eye (452); never treat a
cross-field inequality as an anomaly without confirming the fields measure the
same quantity (453); a size match is not a content match (456); a scripted doc
edit can silently delete sections -- verify heading counts (458); a prescribed
experiment must be checked against the record that documents its blocker (459);
an errata entry marked "workaround in uKernel" is not automatically ours (460).

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check
the cable, the host VPN (341) and ufw (342) first).  nproc 2; panel bl_power 0,
dpms On.  Host: L=local/kernel-tree (the CLOSED tree, where the module is built),
local/work/mesa-pvr-src (Mesa 21.3.9 pvr), local/work/pvrports (APKBUILDs),
local/work/src/wpe-src (WPE 2.54.3 tarball + six patches),
local/open_powervr_sgx (the archive), the DDK 1.8 drop at
/home/psyden/Pdrive/GFX_Linux_DDK-master (NOT the code we run).

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill Kumo -- reboot
(367), and a wedged compositor is catacomb in LinuxEventObjectWait with 0 DSI and
0 PVR_K errors.  An agent never writes RPMB; NVRAM read-only.  Revert experiments
and prove the revert; look up every external fact; do not call sync (300); /tmp
is on the ext4 (354).  There is NO RAM-boot path.

SAFETY: read SAFETY.md first.  One variable per boot (a module change costs a
boot; never unbind pvrsrvkm live, 383).  Flash region 0 only when only it
changed; both regions in one bootrom session only when both changed.  Start the
flasher, then reset with reboot -f; the bootrom holds ~20 s.

UPDATE THE DOCS as you go and commit: STATE.md, HANDOFF.md, ROADMAP.md,
KNOWN-ISSUES.md, DECISIONS.md and the session note.  WRAP-UP: only the operator
decides when the session stops; then record the bench state, write the session
note, update the canonical docs, verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
