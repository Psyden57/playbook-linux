#!/bin/sh
# Reversible launch wrapper: start the system compositor with the pvr bridge
# ioctl logger preloaded, so catacomb's own SGX_DOKICK / EVENT_OBJECT_WAIT are
# recorded AFTER ioctl() returns.  Session 93.
#
# WHY.  The live /proc probe (pvr-bridge-probe.py) can only read an in-flight
# OUT buffer, which is the PREVIOUS call's result (trap 479).  The kick's real
# eError — "was it refused, and with what" — needs a read after the call, which
# means the logger must be in the process from its own start.  A pvr client
# cannot be restarted in-session (trap 472: closing one wedges the GPU), so the
# desktop's Exec= is repointed to this wrapper for one boot and reverted after.
#
# SETUP (one boot):
#   tools/bench/gpu/build-libdbm.sh is NOT needed — the logger is standalone.
#   $MUSL_CC -shared -fPIC -O2 -o pvrbridgelog-file.so pvrbridgelog-file.c -ldl
#   tools/pbssh.sh 'cat > /tmp/pvrbridgelog-file.so' < pvrbridgelog-file.so
#   install -m755 this-file /usr/local/bin/catacomb-pvrlog
#   cp -p /usr/share/wayland-sessions/catacomb.desktop{,.s93-backup}
#   sed -i 's#^Exec=catacomb$#Exec=/usr/local/bin/catacomb-pvrlog#' \
#          /usr/share/wayland-sessions/catacomb.desktop
#   reboot -f
#
# REVERT (proven in session 93; the .orig md5 is f9b48fc5…):
#   mv /usr/share/wayland-sessions/catacomb.desktop.s93-backup \
#      /usr/share/wayland-sessions/catacomb.desktop
#   rm -f /usr/local/bin/catacomb-pvrlog
#   reboot -f
#
# ENV (read by the logger): PVRL_LOG (default /tmp/pvrbridge.log), PVRL_IDS
# (default 90,73), PVRL_MAX (default 400 lines/s).
#
# Pin the exact binary: tinydm's PATH resolves a bare `catacomb` to
# /usr/sbin/catacomb, while the running desktop client is /usr/bin/catacomb
# (same md5).  Exec the one that is known to be the desktop client.
LD_PRELOAD=/tmp/pvrbridgelog-file.so${LD_PRELOAD:+:$LD_PRELOAD}
export LD_PRELOAD
exec /usr/bin/catacomb "$@"
