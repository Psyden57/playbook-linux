#!/bin/sh
# Cross-build the Cheip OS shell for the PlayBook (armv7, musl) on an x86_64
# host.  Reproduces upstream scripts/cross-shell.sh, with two deliberate
# differences:
#
#  * the feature set is `device-skia`: the PlayBook runs the Skia OpenGL
#    renderer on the closed SGX540 DDK (with the Skia patches in patches/
#    and the cheip-shell series, see README.md); `device` alone has only
#    FemtoVG + software.
#
#  * the sysroot is built by this script into a scratch directory, unprivileged
#    (apk --usermode), from Alpine edge.  Upstream's cross-sysroot.sh needs
#    root for apt/apk.  The packages are the same list.  Check the result
#    against the unit: /lib/ld-musl-armhf.so.1 must be byte-identical
#    (md5 4ae6780857d487dcd9e3e80a60ff09e3 as of session 94), and so should
#    libdrm/libinput/libxkbcommon.
#
# Usage:  build-shell.sh [CHECKOUT] [OUT]
#   CHECKOUT  cheip-os checkout (default: local/work/cheip-os, i.e. this repo's)
#   OUT       output binary   (default: /tmp/cheipbuild/cheip-shell-armv7)
#
# The checkout's shell/vendor/ is part of the build: shell/Cargo.toml patches
# i-slint-backend-linuxkms to it, so the PlayBook stencil-buffer fix in
# display/gbmdisplay.rs is what this compiles.
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
CO=${1:-$REPO/local/work/cheip-os}
OUT=${2:-/tmp/cheipbuild/cheip-shell-armv7}
WORK=${CHEIP_BUILD_DIR:-/tmp/cheipbuild}
SYSROOT=$WORK/sysroot
WRAP=$WORK/wrap
TARGET=armv7-unknown-linux-musleabihf
TRIPLE=armv7-alpine-linux-musleabihf
MIRROR=https://dl-cdn.alpinelinux.org/alpine/edge

# --- toolchain presence ------------------------------------------------------
need() { command -v "$1" >/dev/null 2>&1 || { echo "missing: $1" >&2; exit 1; }; }
need clang; need clang++; need lld; need llvm-ar; need pkg-config
rustup target list --installed | grep -qx "$TARGET" || {
	echo "adding rust target $TARGET"; rustup target add "$TARGET"; }

# --- sysroot (idempotent) ----------------------------------------------------
if [ ! -x "$SYSROOT/usr/bin/pkg-config" ]; then
	echo "== building the armv7 sysroot in $SYSROOT"
	mkdir -p "$WORK" "$SYSROOT"
	curl -fsSL "$MIRROR/main/x86_64/" \
		| grep -o 'apk-tools-static-[0-9][^"]*\.apk' | head -1 > "$WORK/apkname"
	curl -fsSL "$MIRROR/main/x86_64/$(cat "$WORK/apkname")" \
		| tar -xz -C "$WORK" sbin/apk.static
	"$WORK/sbin/apk.static" --usermode --arch armv7 \
		-X "$MIRROR/main" -X "$MIRROR/community" -U --allow-untrusted \
		--root "$SYSROOT" --initdb --no-scripts \
		add musl-dev gcc g++ libgcc libstdc++-dev eudev-dev libinput-dev \
		    libdrm-dev mesa-dev libxkbcommon-dev fontconfig-dev freetype-dev \
		    libseat-dev gstreamer-dev gst-plugins-base-dev
	# a --target= triple for the C++ headers and gcc dir, the way the
	# upstream script arranges them for Skia (harmless for the rest)
	C=$(dirname "$(dirname "$(find "$SYSROOT/usr/include/c++" -path '*/bits/c++config.h' | head -1)")")
	V=$(dirname "$C"); G=$(ls -d "$SYSROOT"/usr/lib/gcc/*/ | head -1)
	for t in "$TARGET" armv7-linux-musleabihf arm-unknown-linux-musleabihf; do
		[ -e "$V/$t" ] || ln -s "$(basename "$C")" "$V/$t"
	done
	for t in "$TARGET" armv7-linux-musleabihf; do
		[ -e "$SYSROOT/usr/lib/gcc/$t" ] || ln -s "$(basename "$G")" "$SYSROOT/usr/lib/gcc/$t"
	done
fi

# --- compiler wrappers -------------------------------------------------------
# The sysroot's own gcc is an ARM binary and cannot run here, so drive the
# host's clang with --target against it.
mkdir -p "$WRAP"
for c in clang clang++; do
	o="$WRAP/cc-armv7"; [ "$c" = clang++ ] && o="$WRAP/cxx-armv7"
	cat > "$o" <<EOF
#!/bin/sh
for a do shift; case "\$a" in --target=*|-march=*|-mfpu=*) ;; *) set -- "\$@" "\$a" ;; esac; done
exec $c --target=$TRIPLE --sysroot=$SYSROOT -mcpu=cortex-a9 -mfpu=neon-vfpv3 -mfloat-abi=hard -fuse-ld=lld "\$@"
EOF
	chmod +x "$o"
done

export CC_armv7_unknown_linux_musleabihf="$WRAP/cc-armv7"
export CXX_armv7_unknown_linux_musleabihf="$WRAP/cxx-armv7"
export AR_armv7_unknown_linux_musleabihf=llvm-ar
export CARGO_TARGET_ARMV7_UNKNOWN_LINUX_MUSLEABIHF_LINKER="$WRAP/cc-armv7"
export RUSTFLAGS="-C target-feature=-crt-static -C target-cpu=cortex-a9 -C target-feature=+neon,+vfp3"
export CARGO_PROFILE_RELEASE_STRIP=false
export PKG_CONFIG_ALLOW_CROSS=1
export PKG_CONFIG_SYSROOT_DIR="$SYSROOT"
export PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/pkgconfig:$SYSROOT/usr/share/pkgconfig"
export PKG_CONFIG=/usr/bin/pkg-config           # the sysroot's is an ARM binary
export SDKTARGETSYSROOT="$SYSROOT"
export BINDGEN_EXTRA_CLANG_ARGS="--target=$TRIPLE --sysroot=$SYSROOT"

# --- build -------------------------------------------------------------------
cd "$CO/shell"
cargo build --release --target "$TARGET" --no-default-features \
	--features device-skia --bin cheip-shell

B="target/$TARGET/release/cheip-shell"
mkdir -p "$(dirname "$OUT")"
cp "$B" "$OUT"
llvm-strip "$OUT"
echo "== built: $OUT"
ls -l "$OUT"
file "$OUT"
llvm-readelf -d "$OUT" | grep NEEDED
