# Current state

## Current state — 2026-12-15 (session 100 close: Skia/ALPHA8 live and smooth; USER_NS/browser, Store and Waydroid kernel bring-up; post-flash boot stall top priority)

**The clean stack works. Wi-Fi associates.** r9 on region 0 + the cheip5
rootfs on hd3: NetworkManager takes minutes and retries (firmware
watchdog), while a manual `nmcli con up TeleCentro-AW` after a directed
scan is 1–2 s. Measured `192.168.0.232/24`, `GENERAL.STATE:100`.

**Skia OpenGL is the live renderer and is smooth (session 100).** The
SGX540 DDK's R8 (GL_RED) update/draw penalty (~50 ms/15 ms at 512²) is
removed by enabling Skia's PowerVR54x ALPHA8 fallback on every platform
(`skia-0001-powerpvr54x-alpha8.patch`, `cheip-shell-exp9` md5
`d041e4cc…`); atlas uploads are ~0–0.3 ms. The operator confirmed the
quick-settings shade and Settings app smooth, with the FPS overlay
reading ~32 fps main / 20–28 fps Settings (frame pacing: render ~18 ms
over 16.6 ms + the pacer's half-refresh wait). SmallPathRenderer disabled
(`CHEIP_SKIA_NO_SMALL_PATHS=1`); partial and tile-band rendering off
(both regressed the shade). FemtoVG remains as the backed-up fallback.

**Browser works (slow) after the kernel fix.** `CONFIG_USER_NS=y` alone
was not enough: `current_chrooted()` refused user namespaces because the
initramfs `chroot`ed into hd3. `initramfs/init.c` now uses the switch_root
pattern (`MS_MOVE` root mount to `/` + `chroot(".")`); `unshare -Ur`,
plain and nested bwrap all pass, and the browser opens.

**Store and Waydroid.** The Store Linux tab installs without false
"install failed" (apk exits 2 on two persistent errors; the helper now
decides on `apk info -e`; deployed helper `76d08652…`). The OTA pin was
narrowed so the Android catalog host works (hosts pin removed, OTA apk
repo removed, update manifest pointed at dead localhost). Android tab
works; Waydroid kernel options enabled (binder IPC+fs, PSI, veth, pids/
cpuset cgroups, FUSE, checksum target); Waydroid initialised with
Lineage 20 images (the helper's `response[-1]` bug fixed) and
**session/container are RUNNING** (IP UNKNOWN); an Android app install is
not yet verified.

**Top open issue — post-flash boot stall:** after the r8 and r9 region-0
flashes the unit sat at the two Tux logos with a frozen cursor, USB
absent, then reset itself and booted (three times this session). The
reset loop crossed `BOOTCTR_FCTRY` below `0x1e`; `/init` topped it up to
`0x32` (one sealed write) and this boot logged `0x31`. Cause unknown
(HANDOFF §3).

**Bench at the session-100 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #10-winchester SMP`** (pmbootstrap r9), clean `ui=cheip` stack; Cheip shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x7D4912E9`** — r9 image `local/work/build96/imgpmb9/kernel.img` (sha256 `6f6c6d35…`, `0xA33504` B; media trailer last-4 `e912497d`); **verified from media** |
| region 1 | sha256 **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** (read from media @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs modified in place: shell exp9, Skia `shell.env`, patched helper, r9 modules (`/lib/modules/7.3.3`, 843; backups `/root/modules-7.3.3-{r5,r8}.bak`), `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`); the reset loop crossed below `0x1e` and `/init` topped up to `0x32`, then this boot decremented to `0x31` (the write is inferred from the sequence). dmesg has since wrapped → **UNREAD now**; re-read next boot |
| `wlan0` | **connected** to TeleCentro-AW (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Charging, 35 %, 3.879 V (final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak`, `/root/cheip-helper.pre042.bak`); `/etc/hosts` / `/etc/apk/repositories` backups `/root/hosts.pre100.bak`, `/root/apk-repositories.pre100.bak`; `/etc/cheip/update.json` manifest dead localhost; FPS pref `"fps":"0"`; Waydroid images Lineage 20, session/container were RUNNING (`IP UNKNOWN`), at the final check **Session STOPPED** while an operator `waydroid app install` (NewPipe) was pending (binder `cannot find target node`; no app verified); test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |

**No restore is needed.** The smooth Skia + r9 stack is live. Older
image fallbacks: `local/work/build96/imgpmb8/kernel.img` (`0xC124A125`),
`imgpmb5/kernel.img` (`0x8A551A42`); FemtoVG backups above.

**Next step:** settle the post-flash boot stall (HANDOFF §3, operator's
top priority); then verify Android app install/launch end-to-end;
`cheip-shell` 0.6.42-r2 apk, QNX capture session, NM autoconnect and
upstream gaps remain queued. Wi-Fi/`7a-wifi` secondary.

> **Session 100 update (2026-12-15):** Skia ALPHA8 verified and live;
> USER_NS + switch_root fixes made bwrap/browser work; Store install and
> Android-tab fixes; Waydroid kernel/init bring-up (session/container
> RUNNING); post-flash boot stall tracked. Details:
> `docs/sessions/session-100.md`, traps 509–517, DECISIONS §154–155.

> **Session 99 update (2026-12-14):** the Skia transition freeze was
> root-caused on the unit: the SGX540 DDK charges a **whole-texture-size**
> cost on every `glTexSubImage2D` to an already-drawn texture and on the
> next draw afterwards (512² ~125 ms, 2048² ~1.2 s). Skia's glyph atlas
> (default 2048²) and its **SmallPathAtlas** (hard-coded 2048²) are the
> two culprits. `CHEIP_SKIA_GLYPH_KB=256` (512² glyph page) cut glyph
> uploads from ~850 ms to ~50 ms measured on unit; the SmallPathAtlas
> patch (`CHEIP_SKIA_SMALL_PATH_KB` / `CHEIP_SKIA_NO_SMALL_PATHS`) is
> built into `cheip-shell-exp8` (host `local/work/build99/`, md5
> `abf2b508…`) and still to be deployed/verified on the unit. Also found:
> the shell's rendering notifier makes Slint partial rendering `None`
> (session-98 `use_partial_rendering` was inert); env
> `SLINT_SKIA_FORCE_PARTIAL` keeps it on. Cheip branch
> `playbook-0.6.42` commit `b246eca`. FemtoVG restored live; no flash.
> `BOOTCTR_FCTRY 0x25`; battery 100 %, 4.150 V.

> **Session 98 update (2026-12-12):** the clean stack's GPU was bare
> drivers (gallium mesa, llvmpipe) — the closed pvrports userspace
> (fresh r2 build + mesa-pvr+0002) is installed, `sgx-ddk-um` runs at
> boot, `GL_RENDERER: PowerVR SGX 540` verified cold. FemtoVG is the
> live renderer (laggy, operator dev target). Skia was profiled:
> components cheap (7–27 ms), per-frame `ctx.flush()` 126–2900 ms =
> the freezes; skipping flush = black panel (unsubmitted work).
> Paced-flush fix owed (DECISIONS §152, traps 503–505 + session note).
> Wi-Fi: manual 1–2 s both arms; autoconnect ~100 s+ is NM backoff.
> Browser broken: `CONFIG_USER_NS` unset → bwrap fails (kernel fix owed).
> Cheip rebased to 0.6.42 locally (unpushed). `BOOTCTR_FCTRY 0x26`.
