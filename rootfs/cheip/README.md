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
| `build-shell.sh` | *(host script)* | Cross-builds `cheip-shell` for `armv7-unknown-linux-musleabihf` with the `device` features (linuxkms + FemtoVG + software). Builds an Alpine-edge armv7 sysroot **unprivileged** (`apk --usermode`) and drives the host's clang at it; the sysroot's own gcc/pkg-config are ARM binaries. Upstream `scripts/cross-sysroot.sh` needs root for the same result. |
| `cheip-playbook-session` | `/usr/local/bin/cheip-playbook-session` | The session launcher. Pins the three settings this unit needs and then runs the upstream launcher (or the bare binary). |
| `cheip.desktop` | `/usr/share/wayland-sessions/cheip.desktop` | The tinydm session entry (`/var/lib/tinydm/default-session.desktop` points at it). tinydm needs the file under `wayland-sessions/` to classify the session. |
| `99-playbook-tty.rules` | `/etc/udev/rules.d/99-playbook-tty.rules` | `/dev/ttyN` is 0620 root:tty (group **write-only**) in devtmpfs, but Slint's console helper opens it `O_RDWR` to set `KD_GRAPHICS`. Makes it 0660 for group `tty`; `playbook` is in that group. There is no seat manager here (tinydm autologins with `setpriv`, not PAM) to grant a uaccess ACL. |
| `cheip-runtime-dir.initd` | `/etc/init.d/cheip-runtime-dir` | Creates `/run/user/10000` before tinydm. elogind never makes it, for the same reason, and without it the shell cannot offer its Wayland socket to apps. |
| `99-playbook-wifi.conf` | `/etc/NetworkManager/conf.d/99-playbook-wifi.conf` | Turns **`wifi.scan-rand-mac-address` OFF**. NetworkManager randomises the Wi-Fi MAC for every scan, and on this board each MAC change makes the WL1283 firmware trip its own watchdog (`wlcore: ERROR HW watchdog interrupt received!`) and reload — which is the intermittent association failure of trap 487. Measured: 2/5 associations with the default, **11/11** with it off. |

## The three settings the launcher pins

* **`SLINT_BACKEND=linuxkms-femtovg`** — FemtoVG on the SGX540, measured at
  ~2.7 % of one core idle versus the software renderer's ~45 %.  **Do not** let
  the upstream `system/cheip-session` choose: it picks a Lumia `-mdp` backend
  whenever `/dev/dri/renderD128` exists, and that is omapdrm's render node here.
  Those backends write MSM8226 display-pipe registers that do not exist on
  OMAP4430.  `SLINT_BACKEND=linuxkms-software` pins the CPU instead; the backend
  also falls back to software by itself if the GL path fails.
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

None open.  The GL renderer's glyph/icon damage that this route was chasing was
a **fractional `SLINT_SCALE_FACTOR`** breaking femtovg's antialiasing, not the
driver and not any of our patches (all of which were swapped for stock and
changed nothing).  See ROADMAP `7a-cheip-gl`.  Note that `trap 350`'s cosmetic
glitches on the old catacomb GPU desktop were probably the same class of
consumer bug and were never root-caused — moot now that catacomb is gone.

## Rebuilding

```sh
sh rootfs/cheip/build-shell.sh                 # -> /tmp/cheipbuild/cheip-shell-armv7
cat /tmp/cheipbuild/cheip-shell-armv7 | tools/pbssh.sh \
  'cat > /usr/bin/cheip-shell.new && chmod 755 /usr/bin/cheip-shell.new && \
   mv /usr/bin/cheip-shell.new /usr/bin/cheip-shell'
tools/pbssh.sh 'rc-service tinydm restart'
```
