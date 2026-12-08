#!/bin/sh
# Push one .apk to the unit's /tmp/apk95/ over usb0 (the unit has no sftp-server, trap 391).
# Usage: tools/bench/push-apk95.sh <file.apk> [...]
set -e
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
export PB_LINK=${PB_LINK:-usb}
"$ROOT/tools/pbssh.sh" 'mkdir -p /tmp/apk95'
for f in "$@"; do
    b=$(basename "$f")
    echo "push $b ($(stat -c %s "$f") B)"
    cat "$f" | "$ROOT/tools/pbssh.sh" "cat > /tmp/apk95/$b"
    local_sum=$(md5sum "$f" | cut -d' ' -f1)
    rem_sum=$("$ROOT/tools/pbssh.sh" "md5sum /tmp/apk95/$b" | cut -d' ' -f1)
    [ "$local_sum" = "$rem_sum" ] || { echo "MD5 MISMATCH $b: $local_sum != $rem_sum" >&2; exit 1; }
done
echo "all pushed and md5-verified"
