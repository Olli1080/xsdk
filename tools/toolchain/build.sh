#!/bin/bash
# Builds the SDK's cross toolchain (binutils, GCC for C and C++, newlib) for 32-bit PowerPC. Run on Linux:
# Debian, on its own or in WSL.
set -euo pipefail

TARGET=powerpc-xsdk-elf
PREFIX="${PREFIX:-$HOME/xsdk-gcc}"
WORK="${WORK:-$HOME/xsdk-gcc-work}"
JOBS="${JOBS:-$(nproc)}"
HERE="$(cd "$(dirname "$0")" && pwd)"

BINUTILS=binutils-2.47
GCC=gcc-15.3.0
NEWLIB=newlib-4.6.0.20260123

# Each source: archive, URL, SHA-256 of the archive as first downloaded on 2026-10-09.
SOURCES=(
	"$BINUTILS.tar.xz https://ftp.gnu.org/gnu/binutils/$BINUTILS.tar.xz 154ab23b60070e8f27013c22977f1129425d67d1e8acd6e13010e617811e4cff"
	"$GCC.tar.xz https://ftp.gnu.org/gnu/gcc/$GCC/$GCC.tar.xz fa59c1beef8995f27c4d71c1df227587189315d3e6faff1bb4306e61b0c530eb"
	"$NEWLIB.tar.gz https://sourceware.org/pub/newlib/$NEWLIB.tar.gz 6ff27e3bf022666f43f7802255be680eeff722ac181b1725d21e2e8318604ee3"
)

# Options every compile gets, the SDK's and titles' included.
SPECS=(
	-D__XSDK__                                  # turns on newlib's POSIX thread and dirent declarations (newlib-xsdk.patch)
	-D__DYNAMIC_REENT__                         # each thread gets its own errno and stdio state through __getreent
	# Whole 64-bit registers: the console's calling convention (-mcall-xsdk, the target's default) passes and keeps
	# them, and 64-bit atomics go inline with ldarx/stdcx.; libatomic doesn't build for *-elf.
	-mpowerpc64
	# Only CR0 and CR1 to allocate, so GCC rarely copies fields with mcrf, which Xenia skips; CR0 alone breaks GCC.
	-ffixed-cr2 -ffixed-cr3 -ffixed-cr4 -ffixed-cr5 -ffixed-cr6 -ffixed-cr7
	'%{!ftree-vectorize:-fno-tree-vectorize}'   # avoids AltiVec ops Xenon lacks (libxenon's gcc-9.2.0.diff)
	# Xenia misreads where tail-calling or split functions end (xenia:src/xenia/cpu/ppc/ppc_scanner.cc:204).
	-fno-optimize-sibling-calls -fno-reorder-blocks-and-partition
	# GCC 15.3's RTL PRE miscompiles 32-bit code with -mpowerpc64: it drops a copy and passes a pointer as 0.
	-fno-gcse
)

COMMON=(--target="$TARGET" --prefix="$PREFIX" --disable-nls --disable-multilib)
# Constructors go in .init_array, which start.c runs; a cross GCC otherwise falls back to .ctors.
GCC_COMMON=("${COMMON[@]}" --with-cpu=cell --with-newlib --disable-shared --disable-tls --with-specs="${SPECS[*]}"
	--enable-initfini-array
	--disable-libssp --disable-libquadmath --disable-libgomp --disable-libitm --disable-libsanitizer --disable-libvtv)

export PATH="$PREFIX/bin:$PATH"
mkdir -p "$WORK/src" "$WORK/build" "$WORK/logs"

step() {
	echo "== $1 ($(date +%H:%M:%S))"
}

# unpack <source> [patch]: unpacks a source tree and patches it, afresh whenever the patch changes.
unpack() {
	local name=$1 patch=${2:-} stamp="$1/.xsdk-patch" want=none
	[ -z "$patch" ] || want=$(sha256sum <"$HERE/$patch" | cut -d' ' -f1)
	if [ -d "$name" ] && [ "$(cat "$stamp" 2>/dev/null)" = "$want" ]; then
		return
	fi
	rm -rf "$name"
	tar xf "$name".tar.*
	[ -z "$patch" ] || patch -d "$name" -p1 <"$HERE/$patch" >/dev/null
	echo "$want" >"$stamp"
}

fetch() {
	cd "$WORK/src"
	for source in "${SOURCES[@]}"; do
		read -r archive url sha256 <<<"$source"
		[ -f "$archive" ] || curl -sSfL -o "$archive" "$url"
		echo "$sha256  $archive" | sha256sum -c --quiet
	done
	unpack "$BINUTILS" binutils-xsdk.patch
	unpack "$NEWLIB" newlib-xsdk.patch
	unpack "$GCC" gcc-xsdk.patch
}

# A stage's stamp holds a key: a hash of what the stage is made of (its patch, its configure options and the keys of the
# stages it builds on), so a changed patch or option rebuilds that stage and what depends on it, and nothing else. A
# stamp an older build.sh left, empty, counts as built once and gets its key.
patch_hash() {
	sha256sum <"$HERE/$1" | cut -d' ' -f1
}

stage_key() {
	printf '%s\n' "$@" | sha256sum | cut -d' ' -f1
}

# built <name> <key>: whether the stage's stamp says it is built as the key says; a stamp that holds another key is
# removed.
built() {
	local stamp="$WORK/build/$1.done" key=$2 have
	[ -f "$stamp" ] || return 1
	have=$(cat "$stamp")
	[ -n "$have" ] || echo "$key" >"$stamp"
	[ -z "$have" ] || [ "$have" = "$key" ] && return 0
	rm -f "$stamp"
	return 1
}

# Builds a stage unless its stamp says it is built; $DIR names the build directory where it isn't the stage's name.
configure_and_make() {
	local name=$1 source=$2 targets=$3 installs=$4 key=$5
	shift 6
	local build="$WORK/build/${DIR:-$name}"
	if built "$name" "$key"; then
		step "$name: already built"
		return
	fi
	step "$name"
	# A stage built before, to other settings, starts from nothing.
	[ ! -f "$build/.xsdk-key" ] || [ "$(cat "$build/.xsdk-key")" = "$key" ] || rm -rf "$build"
	mkdir -p "$build"
	cd "$build"
	echo "$key" >.xsdk-key
	[ -f Makefile ] || "$source/configure" "$@" >"$WORK/logs/$name-configure.log" 2>&1
	make -j"$JOBS" $targets >"$WORK/logs/$name-make.log" 2>&1
	make $installs >"$WORK/logs/$name-install.log" 2>&1
	echo "$key" >"$WORK/build/$name.done"
}

# Builds one more part of a configured GCC tree. The target libraries are configured against the newlib installed when
# they are built, so a stage that builds on a changed newlib has its directories under $WORK/build/gcc removed first,
# and make configures them again: libgcc and libstdc++ are rebuilt in minutes, the compiler isn't.
gcc_part() {
	local name=$1 key=$2 targets=$3 installs=$4
	shift 4
	if built "$name" "$key"; then
		step "$name: already built"
		return
	fi
	step "$name"
	cd "$WORK/build/gcc"
	for dir in "$@"; do
		rm -rf "$dir"
	done
	make -j"$JOBS" $targets >"$WORK/logs/$name-make.log" 2>&1
	make $installs >"$WORK/logs/$name-install.log" 2>&1
	echo "$key" >"$WORK/build/$name.done"
}

BINUTILS_KEY=$(stage_key "$BINUTILS" "$(patch_hash binutils-xsdk.patch)" "${COMMON[@]}" --disable-werror)
STAGE1_OPTIONS=("${GCC_COMMON[@]}" --enable-languages=c --without-headers --disable-threads --disable-libatomic)
STAGE1_KEY=$(stage_key "$GCC" "$(patch_hash gcc-xsdk.patch)" "$BINUTILS_KEY" "${STAGE1_OPTIONS[@]}")
NEWLIB_OPTIONS=("${COMMON[@]}" --enable-newlib-io-long-long --enable-newlib-io-long-double
	--enable-newlib-io-c99-formats --enable-newlib-retargetable-locking --disable-newlib-supplied-syscalls
	--enable-newlib-mb)
NEWLIB_KEY=$(stage_key "$NEWLIB" "$(patch_hash newlib-xsdk.patch)" "$STAGE1_KEY" "${NEWLIB_OPTIONS[@]}")
GCC_OPTIONS=("${GCC_COMMON[@]}" --enable-languages=c,c++ --enable-threads=posix)
# The compiler doesn't depend on newlib; libgcc and libstdc++ do.
COMPILER_KEY=$(stage_key "$GCC" "$(patch_hash gcc-xsdk.patch)" "$BINUTILS_KEY" "${GCC_OPTIONS[@]}")
LIBGCC_KEY=$(stage_key "$COMPILER_KEY" "$NEWLIB_KEY" libgcc)
# The SDK's own headers that libstdc++'s configure has to see to switch features on: newlib has no <sys/statvfs.h> and no
# <uchar.h>, and its <utime.h> declares no utime. They go into the sysroot over newlib's, after each newlib install; the
# SDK's include/ is their one copy, so a title sees the same files.
SDK_INCLUDE="$HERE/../../include"
SYSROOT_HEADERS=(sys/statvfs.h utime.h uchar.h)
HEADERS_KEY=$(stage_key "$NEWLIB_KEY" headers "$(cd "$SDK_INCLUDE" && cat "${SYSROOT_HEADERS[@]}" | sha256sum)")
LIBSTDCXX_KEY=$(stage_key "$LIBGCC_KEY" "$HEADERS_KEY" libstdc++)
ALL_KEY=$(stage_key "$LIBSTDCXX_KEY" all)

fetch
configure_and_make binutils "$WORK/src/$BINUTILS" all install "$BINUTILS_KEY" -- "${COMMON[@]}" --disable-werror
configure_and_make gcc-stage1 "$WORK/src/$GCC" "all-gcc all-target-libgcc" "install-gcc install-target-libgcc" \
	"$STAGE1_KEY" -- "${STAGE1_OPTIONS[@]}"
configure_and_make newlib "$WORK/src/$NEWLIB" all-target-newlib install-target-newlib "$NEWLIB_KEY" -- \
	"${NEWLIB_OPTIONS[@]}"
install_sysroot_headers() {
	if built xsdk-headers "$HEADERS_KEY"; then
		step "xsdk-headers: already installed"
		return
	fi
	step "xsdk-headers"
	for header in "${SYSROOT_HEADERS[@]}"; do
		install -D -m 644 "$SDK_INCLUDE/$header" "$PREFIX/$TARGET/include/$header"
	done
	echo "$HEADERS_KEY" >"$WORK/build/xsdk-headers.done"
}
install_sysroot_headers
# The final GCC, in three parts that each have a stamp: the compiler (about 28 minutes, as one with libstdc++ it
# was), then libgcc and libstdc++, which follow newlib.
DIR=gcc configure_and_make gcc-compiler "$WORK/src/$GCC" all-gcc install-gcc "$COMPILER_KEY" -- "${GCC_OPTIONS[@]}"
gcc_part gcc-libgcc "$LIBGCC_KEY" all-target-libgcc install-target-libgcc "$TARGET/libgcc"
gcc_part gcc-libstdc++ "$LIBSTDCXX_KEY" all-target-libstdc++-v3 install-target-libstdc++-v3 "$TARGET/libstdc++-v3"
# What `make all` builds besides: nothing more for this configuration, but a build that changes the languages or
# libraries finds out here.
gcc_part gcc "$ALL_KEY" all install

# Objects built for the console's calling convention link together, and the linker refuses one built for another with
# them (EF_PPC_XSDK, binutils-xsdk.patch).
step "check: the linker refuses objects of another calling convention"
check="$WORK/build/check"
rm -rf "$check"
mkdir -p "$check"
cd "$check"
echo 'int other(int x) { return x + 1; }' >other.c
echo 'int other(int x); int main(void) { return other(1); }' >main.c
"$TARGET-gcc" -c main.c -o main.o
"$TARGET-gcc" -c other.c -o other.o
"$TARGET-gcc" -mcall-sysv -c other.c -o other_sysv.o
"$TARGET-gcc" -nostdlib -Wl,-e,main -o same.elf main.o other.o
if "$TARGET-gcc" -nostdlib -Wl,-e,main -o mixed.elf main.o other_sysv.o 2>mixed.log; then
	echo "linked an object built with -mcall-sysv with -mcall-xsdk ones" >&2
	exit 1
fi
grep -q "calling convention" mixed.log

# An object built before the second ABI (its ELF flags have EF_PPC_XSDK and not EF_PPC_XSDK_ABI2: 0x100, not 0x300) and
# one built now don't link either way round, as they disagree on off_t, FILE and the mutex (binutils-xsdk.patch).
step "check: the linker refuses objects of another version of the SDK's ABI"
cp other.o other_v1.o
# e_flags is the 4 bytes at offset 36 of an ELF32 header, big-endian here.
printf '\000\000\001\000' | dd of=other_v1.o bs=1 seek=36 conv=notrunc status=none
"$TARGET-readelf" -h other.o | grep -q "xsdk abi 2"
"$TARGET-readelf" -h other_v1.o | grep -q "xsdk call"
if "$TARGET-gcc" -nostdlib -Wl,-e,main -o old_abi.elf main.o other_v1.o 2>abi.log; then
	echo "linked an object of the SDK's first ABI with second-ABI ones" >&2
	exit 1
fi
grep -q "first ABI" abi.log

# A float read from any byte goes through the integer registers: the console faults on a float register load at an
# address not aligned to its size, and -mcheck-fpr-alignment makes any such load an error (SCOPE.md, milestone 23).
step "check: no float register load at memory not known to be aligned"
printf '#include <string.h>\nfloat read_float(const unsigned char *p) { float f; memcpy(&f, p, 4); return f; }\n' >float.c
"$TARGET-gcc" -O2 -mcheck-fpr-alignment -c float.c -o float.o
# __builtin___clear_cache flushes: the call is there, and libgcc's __clear_cache holds the cache instructions (it was
# `blr` alone before gcc-xsdk.patch's CLEAR_INSN_CACHE).
step "check: __builtin___clear_cache flushes the instruction cache"
printf 'void flush(char *a, char *b) { __builtin___clear_cache(a, b); }\n' >flush.c
"$TARGET-gcc" -O2 -S -o - flush.c | grep -q "__clear_cache"
"$TARGET-objdump" -d "$PREFIX/lib/gcc/$TARGET/"*/libgcc.a 2>/dev/null | awk '/<__clear_cache>:/,/blr/' | grep -q icbi
# A record form sets CR0 from the low 32 bits on the console, so none may test a 64-bit value (gcc-xsdk.patch,
# docs/scope/79-findings.md, F26): a long long kept over a call and tested, and a 32-bit value zero-extended and tested.
step "check: no record form on a 64-bit value"
printf '%s\n' 'extern long long seek(void);' 'extern int error(void);' 'extern void use(unsigned long long);' \
	'long long kept(int *out) { long long at = seek(); if (at < 0) *out = error(); return at; }' \
	'int wide(unsigned v) { unsigned long long w = v; if (w) use(w); return w != 0; }' >record.c
"$TARGET-gcc" -O2 -S -o record.s record.c
if grep -P '\t(mr|rldicl)\. ' record.s; then
	echo "a 64-bit value is tested through a record form" >&2
	exit 1
fi
step "done: $PREFIX/bin/$TARGET-gcc"
