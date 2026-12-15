# Cheip OS on the PlayBook — the session files

The desktop UI is **Cheip OS** (`cheipstudio-cmyk/cheip-os`, GPL-3.0): a Rust +
Slint shell that draws through Slint's `i-slint-backend-linuxkms` — **direct
DRM/KMS, no compositor**.  Installed in session 94; catacomb was removed.  The
decision record is `docs/project/DECISIONS.md` §146 and the working record is
`docs/sessions/session-94.md`.

The upstream project is **not** vendored here: it is a checkout under
`local/work/cheip-os/` (gitignored), and `shell/vendor/` in *that* checkout is
the source of the backend we build.  What is tracked here is the glue that makes
it run on this unit.

| file | installed as | why |
|---|---|---|
| `build-shell.sh` | *(host script)* | Cross-builds `cheip-shell` for `armv7-unknown-linux-musleabihf` with the `device-skia` features (linuxkms + Skia OpenGL + FemtoVG + software). Builds an Alpine-edge armv7 sysroot **unprivileged** (`apk --usermode`) and drives the host's clang at it; the sysroot's own gcc/pkg-config are ARM binaries. Upstream `scripts/cross-sysroot.sh` needs root for the same result. |
| `patches/` | *(host patch series)* | The tracked fixes for upstreaming: `patches/cheip-shell/` (the seven commits of the `playbook-0.6.42` branch: glprof, render sub-timings, flush toggles, atlas env knobs, partial switch, Store installed-DB check, Waydroid newest-image pick) and the Skia source patches (`skia-0001-powerpvr54x-alpha8.patch`, `skia-0002-atlas-env.patch`). Apply and rebuild per "Patches and rebuild" below. |
| `cheip-playbook-session` | `/usr/local/bin/cheip-playbook-session` | The older session launcher (session-94 tinydm setup). The unit now runs the `cheip-shell` package's `/usr/libexec/cheip/cheip-session`, which sources `/var/lib/cheip/shell.env`; this wrapper is kept as the fallback. |
| `cheip.desktop` | `/usr/share/wayland-sessions/cheip.desktop` | The tinydm session entry (`/var/lib/tinydm/default-session.desktop` points at it). tinydm needs the file under `wayland-sessions/` to classify the session. |
| `99-playbook-tty.rules` | `/etc/udev/rules.d/99-playbook-tty.rules` | `/dev/ttyN` is 0620 root:tty (group **write-only**) in devtmpfs, but Slint's console helper opens it `O_RDWR` to set `KD_GRAPHICS`. Makes it 0660 for group `tty`; `playbook` is in that group. There is no seat manager here (tinydm autologins with `setpriv`, not PAM) to grant a uaccess ACL. |
| `cheip-runtime-dir.initd` | `/etc/init.d/cheip-runtime-dir` | Creates `/run/user/10000` before tinydm. elogind never makes it, for the same reason, and without it the shell cannot offer its Wayland socket to apps. |
| `99-playbook-wifi.conf` | `/etc/NetworkManager/conf.d/99-playbook-wifi.conf` | Turns **`wifi.scan-rand-mac-address` OFF**. NetworkManager randomises the Wi-Fi MAC for every scan, and on this board each MAC change makes the WL1283 firmware trip its own watchdog (`wlcore: ERROR HW watchdog interrupt received!`) and reload — which is the intermittent association failure of trap 487. Measured: 2/5 associations with the default, **11/11** with it off. |

## What `shell.env` selects (the running configuration)

Cheip OS's `system/cheip-session` sources `/var/lib/cheip/shell.env` (its
`[ -r /var/lib/cheip/shell.env ] && . …`).  The tracked copy is
`devices/blackberry-playbook/files/shell.env` (installed by the device package).

* **`SLINT_BACKEND=linuxkms-skia-opengl`** — Skia Ganesh on the closed SGX540
  DDK (session 100, operator-verified smooth).  **Do not** let the upstream
  session pick: it chooses a Lumia `-mdp` backend whenever `/dev/dri/renderD128`
  exists, and that is omapdrm's render node here; those backends write MSM8226
  display-pipe registers that do not exist on OMAP4430.  Skia **needs the
  patched `cheip-shell`** in `patches/` (without skia-0001 the 512²/1024×512 A8
  atlases are GL_R8 and cost ~50 ms per update); with the patch, atlas uploads
  are ~0.2 ms.  The backend falls back to software by itself if the GL path
  fails.
* **`MESA_LOADER_DRIVER_OVERRIDE=pvr`**, **`CHEIP_RENDERER=gpu`** — the closed
  PowerVR userspace and the GPU renderer.
* **`CHEIP_SKIA_GLYPH_KB=256`**, **`CHEIP_SKIA_SMALL_PATH_KB=512`**,
  **`CHEIP_SKIA_NO_SMALL_PATHS=1`** — small atlases and the tessellating path
  renderer (measured better than the small-path atlas renderer once both are
  ALPHA8).  `CHEIP_GL_PROF=1`/`CHEIP_SKIA_FRAME_PROF=1` are diagnostics.
* **Partial rendering and tile bands stay off** — `SLINT_SKIA_FORCE_PARTIAL=1`
  and `SLINT_SKIA_TILE_BANDS` both regressed the quick-settings shade
  (session 100).
* **`SLINT_DRM_FLIP=1`** — double-buffered page flips.  omapdrm implements
  `drm_framebuffer_funcs.dirty` (`omap_framebuffer_dirty` → `omap_crtc_flush`),
  so `DIRTYFB` succeeds and the software path would render *in place* into the
  buffer being scanned out, which tears on the panel (measured).  Inert on the
  GL path; kept so a software fallback stays clean.
* **`SLINT_SCALE_FACTOR=1.0`** — **never a fractional scale.**  Slint's femtovg
  path passes femtovg's canvas dpi as `window.scale_factor().ceil()`, so at 1.5
  femtovg gets dpi 2 against a real ratio of 1.5, lays out a 512×300 canvas for a
  683×400 logical surface, and computes its AA fringes on the wrong pixel grid —
  which damages small text and icon outlines (measured on the panel: the lock
  icon is clean at 1.0 and damaged at 1.5 and 2.0).  1.0 also gives the full
  1024×600 logical screen, which the operator prefers.  Making a fractional
  scale work needs a vendored `i-slint-renderer-femtovg` that passes the honest
  factor.

The earlier FemtoVG setting (`SLINT_BACKEND=linuxkms-femtovg`) is documented in
DECISIONS §152; it is laggy on this DDK (per-draw cost) and not the current
config.  The software renderer (`linuxkms-software`) remains the fallback.

## Requirements on the unit

* `MESA_LOADER_DRIVER_OVERRIDE=pvr` in
  `/usr/share/tinydm/env-wayland.d/60-pvr.sh` — what makes Mesa use the closed
  DDK.  It has no package owner (it is from the catacomb-era work) but the GL
  path **needs** it; do not remove it.
* The closed stack live: `pvrsrvkm` bound to `56000000.gpu`, `card0`/`renderD128`
  = omapdrm (scanout), `card1`/`renderD129` = pvr (no connector), the patched
  `libdbm`/`libgbm` pair and the GLES guard.
* `AUTOLOGIN_UID=10000` in `/etc/conf.d/tinydm` (`playbook`), and `playbook` in
  groups `tty`, `input`, `video`.

## Known defect

None open on the running Skia config (session 100, operator-verified smooth;
0 frames ≥0.5 s).  Known performance ceiling: ~32 fps on the main screen and
20–28 fps in Settings — the render is ~18 ms just over one 60 Hz vblank with
`wait_for_page_flip`, plus the backend's half-refresh pacer; the Settings
scroll issues ~50–90 small GL draws (session-100 note).  The FemtoVG
glyph/icon damage that the earlier route chased was a **fractional
`SLINT_SCALE_FACTOR`** breaking femtovg's antialiasing, not the driver (see
ROADMAP `7a-cheip-gl`).

## Patches

Tracked in `rootfs/cheip/patches/` so the fixes are recorded and can be
upstreamed:

* `patches/cheip-shell/0001..0007-*.patch` — `git format-patch` of the seven
  commits on the cheip-os branch `playbook-0.6.42` (apply in order to a
  cheip-os 0.6.42 checkout, base `958bd1e^`): render sub-timings, the
  `SLINT_SKIA_NO_FLUSH` toggle, the Skia GL profiler (`glprof.rs`), glyph
  budget (`CHEIP_SKIA_GLYPH_KB`), partial/force-partial/tile-band switches,
  the atlas env knobs, the Store installed-DB check (`apk info -e`) and the
  Waydroid newest-image pick (`max(datetime)`).
* `skia-0001-powerpvr54x-alpha8.patch` — **the fix**: enables Skia's
  PowerVR54x R8→ALPHA8 workaround on every platform.  On the SGX540 an
  already-drawn 512² R8 atlas update costs ~50 ms (+15 ms draw), ALPHA8
  ~0.4 ms (+0.1 ms); this is what removed the transitions' freeze (session
  100, `uploadtime13/14.c` in `local/work/build99/`).
* `skia-0002-atlas-env.patch` — session-99 env knobs
  (`CHEIP_SKIA_SMALL_PATH_KB`, `CHEIP_SKIA_NO_SMALL_PATHS`,
  `CHEIP_SKIA_NO_ATLAS_PATHS`).

Apply the two Skia patches from inside the cargo-registry `skia-bindings-0.157.0/skia/`
source directory (`git apply -p1`).  Skia builds from source there but its
objects are bundled into `libskia_bindings-46d849f8d4f80db0.rlib`, so after
patching the source:

```sh
SK=~/.cargo/registry/src/index.crates.io-*/skia-bindings-0.157.0/skia
(cd "$SK" && git apply -p1 <repo>/rootfs/cheip/patches/skia-0001-powerpvr54x-alpha8.patch \
         && git apply -p1 <repo>/rootfs/cheip/patches/skia-0002-atlas-env.patch)
# the skiabin wrappers must exec /usr/bin/clang{,++} (see build-shell.sh note)
PATH=$PWD/local/work/build99/skiabin:$PWD/local/work/bin:$PATH \
  ninja -C local/work/cheip-os/shell/target/armv7-unknown-linux-musleabihf/release/build/skia-bindings-2895b00de66f498c/out/skia -j4 skia
R=local/work/cheip-os/shell/target/armv7-unknown-linux-musleabihf/release/deps/libskia_bindings-46d849f8d4f80db0.rlib
O=local/work/cheip-os/shell/target/armv7-unknown-linux-musleabihf/release/build/skia-bindings-2895b00de66f498c/out/skia/obj/src/gpu/ganesh
ar d "$R" gpu.GrGLCaps.o gpu.SmallPathAtlasMgr.o gpu.PathRendererChain.o
ar rcs "$R" "$O/gl/gpu.GrGLCaps.o" "$O/ops/gpu.SmallPathAtlasMgr.o" "$O/gpu.PathRendererChain.o"
touch local/work/cheip-os/shell/src/main.rs
CHEIP_BUILD_DIR=/tmp/cheipbuild sh rootfs/cheip/build-shell.sh \
  "$PWD/local/work/cheip-os" "$PWD/local/work/build99/cheip-shell-armv7"
```

## Rebuilding

```sh
sh rootfs/cheip/build-shell.sh                 # -> /tmp/cheipbuild/cheip-shell-armv7
cat /tmp/cheipbuild/cheip-shell-armv7 | tools/pbssh.sh \
  'cat > /usr/bin/cheip-shell.new && chmod 755 /usr/bin/cheip-shell.new && \
   mv /usr/bin/cheip-shell.new /usr/bin/cheip-shell'
tools/pbssh.sh 'rc-service cheip-shell restart'   # tinydm on the older image
```
