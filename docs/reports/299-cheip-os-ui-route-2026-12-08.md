# Report 299 — switching the desktop UI from catacomb to Cheip OS (session 93, operator direction)

Date: 2026-12-08 (session 93, Linux-era 87).  Host-side research only: **no
bench time, nothing written to the unit.**  Sets session 94's work.

## 0. Headline

The operator has directed that the next session work on **replacing catacomb,
the current Wayland compositor, with the shell from Cheip OS**
(`github.com/cheipstudio-cmyk/cheip-os`, GPL-3.0-or-later).  The Kumo/SGX render
line is **parked**, not abandoned.

**The reason to expect this to work where catacomb did not is structural, and it
is not SoC-specific.**  Cheip's shell draws through Slint's
**`i-slint-backend-linuxkms`** — *direct DRM/KMS, with no compositor in the
path* — with Skia/FemtoVG first and, behind them, a **software raster that links
no GL at all** (§3.2).  Catacomb's entire fault is in the Wayland/`wl_drm`/PRIME
path (a render node that cannot export a dmabuf, then a fence the compositor
waits on); linuxkms never touches it.  On this unit `card0`/`renderD128` is
**omapdrm**, which already does dumb-buffer scanout.

## 1. What Cheip OS is (read from the project, not recalled)

| | |
|---|---|
| licence | **GPL-3.0-or-later** |
| language | **Rust + Slint 1.19** (UI in `shell/ui/*.slint`, logic in `shell/src/`) |
| base | **mainline Linux + postmarketOS (now Nura)**, `pmaports` packaging |
| builds to | `armv7-unknown-linux-musleabihf` (and armv6 for one device), via a CI cross-build |
| ours | OMAP4430, **armv7**, musl root — the same ABI family as their CI target |

Its own claim: "Cheip OS is one shell on top of a mainline kernel, so most of
the work for a new device is the kernel and nothing else."  **The shell never
checks which device it is on** — it reads what the hardware offers (screen size,
battery, Wi-Fi, sensors) at run time.  Device differences live in
`devices/<codename>/` only, and their rules forbid device checks in `shell/`.

## 2. It is NOT an msm8x26-only project — four devices, four different SoCs

Correction to a first reading of the README, which is written around the
reference port.  `devices/` on `main` holds:

| device | codename | SoC | arch | GPU / display path | status |
|---|---|---|---|---|---|
| Lumia 735 | `microsoft-superman-lte` | MSM8926 (Snapdragon 400) | armv7 | Adreno 3xx, Lumia **MDP** backend | **ready** |
| Galaxy S4 GT-I9505 | `samsung-jflte` | **APQ8064** (Snapdragon 600) | armv7 | Adreno 320, **plain KMS** | port |
| Yoga Tab 3 | `lenovo-lxf-p5100` | **MSM8909** (Snapdragon 210) | armv7 | Adreno 304, mainline `qcom-msm8916` kernel | port |
| Motorola Backflip MB300 | `motorola-backflip` | **MSM7201A**, ARMv6 | **armv6** | Adreno 130, **GLES 1.1 only**, MDDI fbdev, **no KMS** | port |

Two facts from those folders matter more than any of the rest:

1. **`samsung-jflte`'s own note distinguishes the backends:** *"The shell runs
   on plain KMS (linuxkms-skia-opengl): the Lumia MDP backends write MSM8226
   registers that do not exist on this SoC."*  So the MDP code is **Lumia-only**
   and there is a **generic KMS path** — which is the one our omapdrm unit
   would take.
2. **`motorola-backflip` is a precedent for a much weaker target than ours:**
   ARMv6, VFPv1, **no NEON**, **256 MB RAM**, GLES 1.1 fixed-function, and
   **no KMS at all** (MDDI on the DMA2 fbdev).  Its `works` list starts with
   `display` and `touch`, and its `missing` list includes `gpu`, `gpu-ui` and
   `suspend`.  If the shell comes up on that, a PlayBook with a real KMS driver
   and 1 GB has room.

## 3. Why this is a better route than continuing on catacomb

1. **No compositor, no Wayland client path.**  `shell/vendor/
   i-slint-backend-linuxkms-1.19.1` takes a DRM fd and drives KMS directly.
   Everything this project has chased since session 88 — `PVRDRIGetDeviceTypeFromFd`
   type 3, `gbm_bo_get_fd_for_plane` returning −1, `EVENT_OBJECT_WAIT` on a fence
   that never advances, the SGX IRQ storm — is on the Wayland/`wl_drm` path and
   **is not reached**.
2. **Renderer fallback is designed in, and the software one needs no GL at all.**
   `system/cheip-session` picks, in order, Skia then FemtoVG and only then the
   CPU, counting crashes in `$XDG_RUNTIME_DIR/gpu-ui-fails` (two starts in 120 s
   ⇒ `CHEIP_FORCE_SW=1`).  Read from the vendored
   `shell/vendor/i-slint-backend-linuxkms-1.19.1/Cargo.toml`: **the
   `renderer-skia-software` and `renderer-software` features depend only on
   `drm` + `memmap2`/`bytemuck` — no `gbm`, no `glutin`, no GL** — while
   `renderer-femtovg`/`renderer-skia` pull in `gbm` + `glutin`.  So a broken
   SGX GLES2 is a *degradation* to a software raster into omapdrm dumb buffers,
   not a blocker, and that renderer is already compiled into the `device`
   build.
   * **The trap it sets for us:** the script prefers the **`-mdp`** backends when
     `/dev/dri/renderD128` exists (`linuxkms-skia-mdp`, then
     `linuxkms-femtovg-mdp`), and those are the **Lumia MDP display-pipe**
     renderers — the Galaxy S4's own note says the MDP backends "write MSM8226
     registers that do not exist on this SoC".  **Our unit has
     `/dev/dri/renderD128`** (omapdrm's render node), so an unmodified
     `cheip-session` takes that branch and is wrong here.  Force it with
     `SLINT_BACKEND=linuxkms-software`, or use the plain KMS backend the S4
     uses; `/var/lib/cheip/renderer` and `/var/lib/cheip/shell.env` (sourced
     last) are the other two knobs.
3. **The same packaging world we already have.**  This project already builds
   Nura/postmarketOS rootfs images and APKs from `local/work/nura/pmaports`
   (report 240), and Cheip ships exactly that way (`cheip-shell` +
   `postmarketos-ui-cheip`, chosen with `pmbootstrap config ui cheip`).
4. **Two of the four ports are plain mainline pmaports devices** with no
   vendor-patch pile (Yoga Tab 3 uses stock `linux-postmarketos-qcom-msm8916`),
   which is the shape of our tree.

## 4. The honest risks, each with what settles it

1. **The input layer.**  Catacomb takes touch via Smithay/libinput; Cheip's
   `device` feature enables `slint/backend-linuxkms-libinput`.  The Munin
   controller is a plain evdev device (`/dev/input/event0`, driver
   `playbook_munin`), so libinput should find it — *not measured*.
   **Settles with:** does the lock screen take a tap.
2. **Plain KMS on omapdrm.**  We have proven dumb-buffer allocation and a CPU
   readback (report 271) and omapdrm advertises atomic modeset; the Cheip patch
   to the backend adds "double-buffered dumb buffers, partial redraws on the
   phone", which is the shape omapdrm wants.  *Not exercised by the shell yet.*
   **Settles with:** their `wltest` binary, then the shell itself.
3. **Building it.**  Their release cross-builds the shell on x86_64 with an
   Alpine edge armv7 sysroot (`scripts/cross-sysroot.sh`, `scripts/cross-shell.sh`)
   and ships the binary, so the **unit should not compile it** (nproc 2).
   **Settles with:** the host cross-build producing
   `armv7-unknown-linux-musleabihf` binaries.
4. **Slint 1.19 on our Mesa.**  If Skia/GLES is chosen and the SGX GLES2 lacks
   something Slint needs, FemtoVG or the software renderer is the fallback — and
   with no compositor in the path, software raster is a legitimate end state on
   a 1024×600 panel (reports 253/267 already proved software raster is usable
   here).
5. **The vendored patch's assumptions.**  It carries the Lumia work; read
   `shell/vendor/i-slint-backend-linuxkms-1.19.1/` and check what it asks of DRM
   against `omapdrm` before building anything.
6. **A stale reference in their own tree:** `motorola-backflip/device.json`
   points at `docs/GLES1-UI.md`, which is not in `main`.  Minor, but it means
   that port's UI path may live in a branch — do not assume the GLES1 path is
   finished.

## 5. The plan for session 94 (in order, one variable per boot)

0. **Read first, on the host, no bench time.**  `shell/vendor/
   i-slint-backend-linuxkms-1.19.1/` — specifically `renderer/sw.rs` and
   `renderer/skia.rs` plus `drmoutput.rs`, which hold every DRM ioctl the
   backend issues and the modifiers/format it expects; then `shell/src/wl.rs`
   (Cheip's own smithay compositor), `shell/src/main.rs`, and
   `packaging/postmarketos-ui-cheip/`.  `system/cheip-session` has already been
   read (see §3.2) and gives the backend names and the forcing knobs.
   **Check each requirement against `omapdrm` before building anything** — in
   particular whether `sw.rs` takes a dumb buffer or a GEM/PRIME buffer, and
   which `drmMode` modifiers it asks for.
1. **Cross-build the shell on the host** for `armv7-unknown-linux-musleabihf`
   (`scripts/cross-sysroot.sh` + `scripts/cross-shell.sh`, or the Nura chroot's
   Rust).  The cheap gate: if it will not build, nothing else matters.
2. **Run it out-of-session first**, not as the session's UI — a spare VT or with
   `tinydm` stopped (**trap 353; ask the operator first**).  A failed first
   frame must not leave the unit with no desktop.
3. **Only then** install it as the UI (`postmarketos-ui-cheip`) and let
   `tinydm` start it.
4. **Keep catacomb installed and revertible** until Cheip runs; the rollback is
   re-selecting the old session, exactly as `catacomb.desktop` was reverted in
   session 93.
   **Force `SLINT_BACKEND=linuxkms-software` for the first attempt** — the
   unmodified `cheip-session` would pick a Lumia `-mdp` backend because
   `/dev/dri/renderD128` exists here (§3.2).  Only once the software path draws
   is a GLES attempt meaningful.

**Do not** touch the SGX work to make this happen.  If Cheip uses the GPU it
does so through KMS/GLES, and a wedged SGX render node must not be in the loop.

## 6. What this does not decide

Whether Cheip OS replaces the *whole* image, Kumo included.  The operator asked
for the **UI**.  Kumo/WebKit is a Wayland client, so under Cheip it would run
inside **Cheip's own smithay compositor** (`shell/src/wl.rs`) — a different path
with the same underlying SGX question, out of scope for the first pass.

## 7. Artefacts

* This report.
* `docs/project/ROADMAP.md` — item **7a-cheip** (open, with its close test).
* `docs/project/DECISIONS.md` §145 (the route change, and why it is not a
  reversal of §140).
* `docs/project/HANDOFF.md` §0d — session 94's kickoff.
