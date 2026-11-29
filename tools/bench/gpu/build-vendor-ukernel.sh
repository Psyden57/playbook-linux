#!/bin/sh
# build-vendor-ukernel.sh — build the SGX540 microkernel from the DDK's own source.
#
# WHY.  DECISIONS 115 said "the vendor binary is evidence, never a deployment
# target", because our firmware loader needs a mkukfw manifest the shipped blob
# lacks.  That reasoning only holds for the BLOB.  The DDK drop also ships the
# assembler (eurasia/tools/intern/useasm, ~60k lines) and the microkernel's USE
# assembly, so the vendor microkernel can be BUILT -- in any output format,
# including one our loader accepts -- from code we can read and modify.
#
# Verified session 87 (report 292): this reproduces the shipped
# ukernel.bin exactly -- ff69e400d5fd57c1e8afb3a58d1b8c5d, 19 984 bytes.
#
# USAGE
#   tools/bench/gpu/build-vendor-ukernel.sh [--ddk DIR] [--out DIR] [--check]
#
#   --ddk    the DDK drop (default /home/psyden/Pdrive/GFX_Linux_DDK-master)
#   --out    work/output directory (default a scratch dir under /tmp)
#   --check  after building, compare against the DDK's shipped ukernel.bin
#
# NEEDS: gcc, bison, flex, gawk.  Builds an x86-64 host tool; no cross compiler.
#
# FIVE THINGS THIS WORKS AROUND, all recorded so the build is repeatable:
#   1. main.c includes <io.h>, an MSVC header.  Under -DLINUX nothing from it is
#      needed (the only Windows call, _setmode, is already #if !defined(LINUX)),
#      so a shim providing <unistd.h> is enough.
#   2. sgxsupport.h and errata.h are gawk-generated; both scripts run clean.
#   3. sgxerrata.h hard-errors without a core+revision: -DSGX540 -DSGX_CORE_REV=120
#   4. userutils.c's g_asSupportedCores[] is gated per core; without
#      -DSUPPORT_SGX540 the tool builds and then fails at the END of a run with
#      "No default target for this build of useasm".
#   5. cparser.y defines YYLLOC_DEFAULT for bison 2.x (Rhs was the array); bison
#      3.x passes a pointer.  A forced-include header replaces the macro.
#
# AND ONE UPSTREAM BUG: the -O2 build segfaults in the post-assembly listing
# path, the -O0 build works and produces identical output.  So this script builds
# the assembler -O0.  Do not "optimise" it back to -O2 without re-checking.
set -eu

DDK=/home/psyden/Pdrive/GFX_Linux_DDK-master
OUT=
CHECK=0
while [ $# -gt 0 ]; do
	case $1 in
	--ddk) DDK=$2; shift 2 ;;
	--out) OUT=$2; shift 2 ;;
	--check) CHECK=1; shift ;;
	-h|--help) sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
	*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

E=$DDK/eurasia
U=$E/tools/intern/useasm
[ -d "$U" ] || { echo "no useasm source under $U" >&2; exit 1; }
[ -f "$E/services4/srvinit/env/linux/Linux.mk" ] || { echo "no Linux.mk" >&2; exit 1; }

: "${OUT:=/tmp/vendor-ukernel-build}"
G=$OUT/gen
D="-DLINUX -DUSER -DSGX540 -DSGX_CORE_REV=120 -DSUPPORT_SGX540"
INC="-I$U -I$OUT/shim -I$E/include4 -I$E/hwdefs \
     -I$G/sgxsupport -I$G/errata -I$G/useparser -I$G/cparser -I$G/uselexer -I$G/clexer"

mkdir -p "$OUT/shim" "$G"/{sgxsupport,errata,useparser,uselexer,cparser,clexer}

# 1. the io.h shim
cat > "$OUT/shim/io.h" <<'EOF'
#ifndef USEASM_IO_SHIM_H
#define USEASM_IO_SHIM_H
#include <unistd.h>
#endif
EOF

# 5. bison 3.x location-default fix
cat > "$G/cparser/yylloc_fix.h" <<'EOF'
#ifndef USEASM_YYLLOC_FIX_H
#define USEASM_YYLLOC_FIX_H
#define YYLLOC_DEFAULT(Current, Rhs, N)                        \
	do {                                                   \
		if ((N) > 0) {                                 \
			(Current).pszFilename = (Rhs)[1].pszFilename; \
			(Current).uLine       = (Rhs)[1].uLine;       \
		} else {                                       \
			(Current).pszFilename = NULL;          \
			(Current).uLine       = 0;             \
		}                                              \
	} while (0)
#endif
EOF

# 2. generated headers
echo "build-vendor-ukernel: gawk headers"
gawk -f "$U/gensgxsupport.gawk" < "$U/utils.c" > "$G/sgxsupport/sgxsupport.h"
gawk -f "$U/gensgxutils.gawk" "$E/hwdefs/sgxerrata.h" > "$G/errata/errata.h"

# parsers/lexers (-d: bison 3.x does not emit .tab.h by default)
echo "build-vendor-ukernel: bison/flex"
bison -d --verbose -o "$G/useparser/use.tab.c" "$U/use.y" 2>/dev/null
bison -d -pyz --verbose -o "$G/cparser/cparser.tab.c" "$U/cparser.y" 2>/dev/null
flex -i      -o "$G/uselexer/use.l.c"  "$U/use.l"  2>/dev/null
flex -s -Pyz -o "$G/clexer/clexer.l.c" "$U/clexer.l" 2>/dev/null

# compile the assembler (-O0: see the segfault note above)
mkdir -p "$OUT/obj"
echo "build-vendor-ukernel: compiling useasm"
for f in "$U"/useasm.c "$U"/usedisasm.c "$U"/userutils.c "$U"/useopt.c \
         "$U"/usetab.c "$U"/utils.c "$U"/specialregs.c "$U"/specialregs_vec.c \
         "$U"/main.c "$U"/ctree.c "$U"/scopeman.c \
         "$G"/useparser/use.tab.c "$G"/uselexer/use.l.c \
         "$G"/cparser/cparser.tab.c "$G"/clexer/clexer.l.c; do
	n=$(basename "$f" | tr '.' '_')
	gcc -c -g -O0 -w $D $INC -include "$G/cparser/yylloc_fix.h" \
		-o "$OUT/obj/$n.o" "$f"
done
gcc -g -o "$OUT/useasm" "$OUT"/obj/*.o -lm

echo "build-vendor-ukernel: building uselink"
gcc -O2 -w $D -I"$U" -I"$OUT/shim" -I"$E/include4" -I"$E/hwdefs" \
	-I"$G/sgxsupport" -I"$G/errata" \
	-o "$OUT/uselink" "$U/uselink.c" "$U/utils.c" \
	"$U/specialregs.c" "$U/specialregs_vec.c" -lm

# assemble the microkernel modules and link in the DDK's documented order.
# Linux.mk:74-79 for a non-monolithic core -- sgx_utils LAST.  The order is
# load-bearing: any other order gives the same size with different branch
# displacements.
INTER="$E/eurasiacon/binary2_540_omap4430_android_release/target/intermediates/ukernel"
mkdir -p "$OUT/mod"
for m in eventhandler.use sgx_init.use sgx_timer.use sgx_utils; do
	echo "build-vendor-ukernel: assemble $m"
	"$OUT/useasm" -obj -fixpairs -quiet "$INTER/$m.asm.preproc" "$OUT/mod/$m.obj" >/dev/null
done

"$OUT/uselink" -out="$OUT/ukernel.bin" \
	"$OUT/mod/eventhandler.use.obj" "$OUT/mod/sgx_init.use.obj" \
	"$OUT/mod/sgx_timer.use.obj"    "$OUT/mod/sgx_utils.obj"

echo "build-vendor-ukernel: wrote $OUT/ukernel.bin"
md5sum "$OUT/ukernel.bin"

if [ "$CHECK" = 1 ]; then
	want=ff69e400d5fd57c1e8afb3a58d1b8c5d
	got=$(md5sum "$OUT/ukernel.bin" | cut -d' ' -f1)
	if [ "$got" = "$want" ]; then
		echo "build-vendor-ukernel: MATCHES the shipped ukernel.bin"
	else
		echo "build-vendor-ukernel: DIFFERS from the shipped image" >&2
		echo "  want $want" >&2
		echo "  got  $got" >&2
		exit 1
	fi
fi
