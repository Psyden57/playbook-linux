# Handoff — session 97 (absolute) → session 98

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 98 = Linux-era 92**, written at the
session-97 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 97, one line each:** the clean pmbootstrap stack **associates**
> (`TeleCentro-AW`, `192.168.0.232`) once NetworkManager retries for
> **minutes**; the session-96 "Wi-Fi broken" was a **5-second measurement
> window** and the same multi-minute behaviour reproduces on the catacomb
> hand stack; Cheip's packages leak a **Lumia `cheip-firmware` service** and
> `wifi.powersave=2`; its rootfs was on **`cheip-shell` 0.6.40, not the A9
> 0.6.34 build**; a patched shell retry + `cheip-device` r3 are deployed.

> **THE ONE JOB NEXT: make Wi-Fi discovery/association reliable** (the
> full-band scan is erratic — 0–29 BSS, the AP vanishes for minutes) and
> finish the shell packaging/pin. §3 is the experiment.

## 0. Documents to follow (read these first)

* Cheip upstream porting docs — the device folder and build approach must
  follow them so `devices/blackberry-playbook/` can be upstreamed:
  `local/work/cheip-os/docs/PORTING.md` (or the GitHub copy), `docs/OTA.md`,
  `docs/PORT-WITH-CLAUDE.md`, `docs/DEVELOPMENT.md`; reference device folder
  `local/work/cheip-os/devices/samsung-jflte/`.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md` (current state), `docs/sessions/session-97.md`
  (full evidence), traps **497–502**, DECISIONS **§151**.

Our divergences from PORTING.md, all documented in the device README: no
fastboot/pmbootstrap-flash (CRC chainloader + pre-OS 0xF7 flasher,
`flash_method="none"`), kernel built by pmbootstrap but wrapped by
`tools/build_kernel_image.py`, initramfs embedded at kernel build time.

## 1. Bench state at the session-97 close (measured)

| item | value |
|---|---|
| region 0 | **crc `0x8A551A42`** — r5 kernel (`7.3.3 #6-winchester SMP`); LoadEnd `0x80B16654`, trailer magic `0xD7C82D1F` read at raw `0x8100000`. File: `local/work/build96/imgpmb5/kernel.img` |
| region 1 | **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** (64 MiB @ raw `0x29000000`; measured; unchanged) |
| hd3 | `cheip5` rootfs, sha256 **`ce71f4fe4b917d4c…`**, flashed at loader block `0x4915`; ext4 magic `53ef` at raw `0x49000438`. Way back: `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) |
| `BOOTCTR_FCTRY` | **`0x2a`** (`pbrpmb: topup: 0x2a >= threshold 0x1e, no write`) — health check; `/init` tops up below `0x1e` |
| OS/session | **Linux**, clean Cheip stack; shell patched 0.6.34 (`md5 fe2e9dca…`, A9) on the software renderer, 60 fps |
| `wlan0` | **connected** to `TeleCentro-AW` (`58:90:43:66:e8:77`, ch11/2462, -34 dBm), `192.168.0.232/24` |
| console | **SSH `172.16.42.1`** — served by a dropbear that `cheip-remote` (cheip-shell) launches (`-R -s -g -p 172.16.42.1:22`); there is **no dropbear runlevel service**, so it lives while the shell does (the ACM shell is the fallback). The host must add `172.16.42.2/24` to `enp8s0f3u1i2` (the RNDIS function). ACM shell on ttyGS1 (`/dev/ttyACM0`, `pkexec chmod 666`). No QNX door (Linux). Host keys: the project's `local/secrets/rsa` + the operator's `~/.ssh/id_ed25519` |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Full, 100 %, 3.917 V |

**No restore is needed.** To go to the catacomb hand stack: flash
`local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` at
`0x4915` **and** a matching region-0 kernel (`local/work/build96/img99`,
the sgx working source + USB guard; or a `region0-wayback` image). Or
leave the clean stack (recommended).

**Device-side files deployed this session** (the `cheip5` image was
re-flashed, so these were re-applied): `/usr/bin/cheip-shell` =
`local/work/build96/cheip-shell-r2` (`fe2e9dca…`); backups
`/root/cheip-shell-0.6.40-r0.bin` (the 0.6.40 binary), `/root/cheip-shell.old-r1`;
`/etc/hosts` pins `cheipstudio-cmyk.github.io` to `127.0.0.1`; the `AW`
NetworkManager profile (the operator's PSK); `cheip-device` r3 installed
(its post-install removed `cheip-firmware` from the default runlevel);
`99-playbook-wifi.conf` has `wifi.powersave=0`; SSH keys in
`/root/.ssh/authorized_keys`.

## 2. What session 97 established (do not re-derive)

* **The clean stack associates.** `nmcli`/UI activation retried for
  1–5 minutes: failed auths (3 tries/33 ms, `HW watchdog … pc 0xc0011d80`,
  firmware reload) then a later attempt lands (`authenticated` →
  `associated` → `wlcore: Association completed.`), DHCP, pings fine.
* **Not a build delta.** The same failure/recovery and eventual success
  reproduce on the catacomb hand rootfs + the sgx working kernel/config +
  its stock modules. Excluded by measurement: compiler (Alpine 15.2.0 vs
  Buildroot 14.3.0), the full 802.11 module set (host GCC), the exact
  working kernel source/config, both NVS files, the regulatory domain
  (ch11 active 20 dBm), the MAC (stable; trap-487 conf), PS
  (`wl1271_op_config` ignores `CONF_CHANGE_PS`), governor, cpuidle.
* **Stripped `.ko` files cannot load on 7.3.3** (`SHT_SYMTAB` required;
  `ENOEXEC`). Unstripped host modules force-load with `modprobe -f` (a
  retry is sometimes needed on the first insert).
* **A pre-guard kernel oopses in `eth_open` while holding RTNL** and wedges
  all later netlink users; it is untestable for Wi-Fi. The `composite.h`
  NULL guards are in `0003` (and were added to the `kernel-tree` and
  `kernel-tree-sgx` trees for this session's A/B builds).
* **Cheip globals**: `cheip-shell` installs `cheip-firmware` (Lumia
  wcn36xx loader) and `wifi.powersave=2`. The rootfs was on `cheip-shell`
  **0.6.40** (source not established — install-time repo vs OTA, §5);
  0.6.40 lacks the retry and is not our A9 0.6.34 build. The device pins
  the OTA host and runs the patched 0.6.34 binary.
* **Scan behaviour**: full-band scans are erratic (0–29 BSS; the AP absent
  for minutes); a directed scan (`iw … scan freq 2462`) is reliable.
* **No RPMB/NVRAM/MCT write by the agent** (boot-time `/init` top-up only);
  region 0 + hd3 were flashed through the documented loops.

## 3. THE NEXT EXPERIMENT — Wi-Fi discovery/association reliability (one variable)

**Question:** does a **directed/known-channel scan policy** (or a
supplicant `bgscan`) make discovery and association reliable, versus
NetworkManager's full-band scan?

**Inputs.**
* Current clean stack (r5 region 0, cheip5 hd3) — boots, SSH `172.16.42.1`.
* The operator's `TeleCentro-AW` profile (`AW`, PSK already on the unit)
  and/or a fresh profile; the AP must be confirmed up on ch11.
* Static ARM `iw`: `local/work/bin/iw` (push to `/tmp/iw`, `chmod +x`).
* Metrics: from a cold `nmcli con up`/UI tap, (a) BSS count in a full scan,
  (b) whether a directed scan on 2462 lists the AP, (c) time to
  `associated`/`wlcore: Association completed.`, (d) FW watchdog count.

**Steps.**
1. Confirm the AP is up with a directed scan on 2462; note signal.
2. Arm A (control): NM default full scan + `nmcli con up`; measure the
   metrics over ~5 runs.
3. Arm B: same, with a directed/known-channel scan policy. Options:
   `nmcli` scan config, a supplicant `bgscan`, or (cheapest) have the
   shell/NM scan the known channel before activation. Measure the same.
4. If a policy is better, implement it in `cheip-shell`/the device package
   and re-measure.

**What each result means.**
* **Directed/known-channel scan is reliable, full scan is not** → implement
  the directed scan (shell `wifi_scan`/NM config) and update ROADMAP
  `7a-wifi`; the FW watchdog is then only a failed-auth consequence.
* **Both are unreliable** → the wl12xx scan/PA marginality is the limit;
  keep the retry policy, document the 1–5 min expectation, and consider a
  `no_recovery` diagnostic or a `bgscan` tuning.
* **Association lands only after a FW reload** → confirm the retry policy
  is the right shape and keep `autoconnect-retries=0`; do not chase the
  firmware panic without a non-printk instrument.

**Also pending (separate, small):** build the `cheip-shell` **0.6.34-r2**
apk (the source + `0001-wifi-retry.patch` are in pmaports; the qemu Rust
build is slow — the binary is already deployed), and decide the version
pin (0.6.34-r2 as the port version vs the OTA's 0.6.40). The `cheip-device`
r3 apk is built at
`local/work/nura/work/packages/edge/armv7/cheip-device-blackberry-playbook-0.1-r3.apk`.

**Cost:** scan/A-B runs only; no flash needed.

## 4. Useful local extracts

* Device folder (canonical): `devices/blackberry-playbook/` — README,
  device.json, APKBUILD **r3** + files/ (incl. the new post-install/
  post-upgrade and the `wifi.powersave=0` conf), kernel/0001–0010 + 0900,
  bindings/.
* Build trees: `local/work/build96/linux-7.3.3` (host production),
  `local/work/build96/img97` (production + guard), `img98` (0900 + guard),
  `img99` (sgx working + guard), `local/work/build96/cheip-shell-r2`
  (patched shell binary); `local/kernel-tree-sgx` (the `0x02C1DDC2`
  source/config; its config matches the embedded one exactly).
* pmaports: vendored at `local/work/nura/pmbootstrap/` (3.12.1), config
  `local/work/nura/config/pmbootstrap-cheip.cfg`; runner scripts
  `local/work/build96/run-build-*.sh`. `main/cheip-shell` is 0.6.34-r2
  with the retry patch; `main/cheip-device-blackberry-playbook` r3.
* Cheip clone: `local/work/cheip-os/` — the retry is in
  `shell/src/system.rs` (`wifi_connect`), uncommitted locally.
* Ring reads: quiet image `local/work/kernel-readback-quiet.img`.
* Pristine tree: only the tarball counts (`local/pristine/linux-7.3.3.tar.xz`);
  verify `grep -c PlayBook … = 0` before trusting an extract (trap 491).

## 5. What could not be verified

* **The exact FW panic** (`pc 0xc0011d80`) after a failed auth; the retry
  makes it non-blocking. *Settle with:* a non-printk instrument or a
  controlled PA/thermal test.
* **The intermittent full-band scan** (0–29 BSS). *Settle with:* §3.
* **The 0.6.40 version drift** (how the rootfs got it; whether the 0.6.40 UI is
  expected on this port). *Settle with:* the pmbootstrap install log and the
  Cheip repo's 0.6.40 source (not in the local clone).
* **The shell r2 apk** was not packaged (the qemu `check()` was killed; the
  binary is deployed). *Settle with:* a completed `pmbootstrap build`.
* **The clean-stack shell's UI retry** was deployed but not observed
  end-to-end (the UI was already connected from the `AW` profile). *Settle
  with:* a UI connect from the Settings page after a disconnect.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 98 (absolute; Linux-era 92)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md (this file's source), SAFETY.md,
STATE.md, docs/sessions/session-97.md, and Cheip OS docs/PORTING.md
(local/work/cheip-os/docs/PORTING.md) — follow that guide's shape for
the device folder.

WHERE IT STANDS. The clean pmbootstrap stack (r5 kernel, region 0 crc
0x8A551A42; cheip5 rootfs on hd3) ASSOCIATES: NetworkManager needs 1-5
minutes and several attempts; failed auths (3 tries/33 ms, FW watchdog
pc 0xc0011d80, firmware reload) precede a successful
authenticated->associated; DHCP 192.168.0.232, AP TeleCentro-AW
(58:90:43:66:e8:77, ch11, -34 dBm). It is NOT a build delta: the
catacomb hand stack behaves the same; compiler/modules/config/NVS/
regulatory/MAC/PS/governor are excluded. Full-band scans are erratic
(0-29 BSS; the AP vanishes for minutes); directed scans are reliable.
Cheip globals: cheip-firmware (Lumia) disabled by cheip-device r3;
wifi.powersave overridden to 0; the OTA host is pinned and the A9 shell
is the patched 0.6.34 (retry up to 300 s, autoconnect-retries=0).
BOOTCTR 0x2a; battery 100%.

THE ONE JOB (HANDOFF §3): make Wi-Fi discovery/association reliable
(one variable).  A/B NetworkManager's full-band scan vs a
directed/known-channel scan (or bgscan) while TeleCentro-AW is confirmed
up: metrics = BSS count, directed-scan hit, time to
'wlcore: Association completed.', FW watchdog count.  Also finish the
cheip-shell 0.6.34-r2 apk build and the version pin.

BENCH: unit on Linux (clean stack).  SSH root@172.16.42.1 — the host
must add 172.16.42.2/24 to enp8s0f3u1i2 first; ACM shell on /dev/ttyACM0
after pkexec chmod 666.  Kernel printk goes to the panel; ask the
operator for visual checks.  Long flashes (hd3 1.5G) MUST run as tracked
background tasks.  SAFETY: read SAFETY.md first; an agent never writes
RPMB; NVRAM read-only.  One variable per boot.  Revert experiments and
prove it.

TRAPS FROM SESSION 97 (read KNOWN-ISSUES 497-502): association and scans
need MINUTES, never judge in 5 s; stripped .ko files cannot load on
7.3.3; pre-guard kernels leak RTNL; the Cheip OTA replaces the A9 shell;
full scans are erratic, directed scans reliable.

DO NOT: re-derive trap 487 (MAC fix is in); build device-skia before a
Ganesh prototype number (DECISIONS 148); stop tinydm-equivalents without
asking; unbind pvrsrvkm live (383); use /tmp for build trees
(local/work/build96/); build with -j2 (host has 12 cores).

WRAP-UP: only the operator decides when the session stops; then record
bench state (measured from media), write the session note, update
STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS, verify with
tools/docs_audit.py + tools/tests/test_offline.py, commit privately and
publish the snapshot (docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
