#!/bin/sh
# The breaks: xsdk_test, or the title a break names, built with each patch here applied, as
# build/breaks/<title>_<break>.xex. Run in WSL from anywhere: sh tests/breaks/build.sh. Each patch is taken back out
# after its build, even a failed one.
# Milestone 51's:
# - noflush: xsdk_save_unmount closes with no flush; fails "xam: a save is flushed before it's unmounted" alone.
# - nowait: xsdk_xam_wait never waits on the event; fails "xam: an overlapped call completes through its event" alone
#   on the console, and nothing in Xenia, which completes that call before it returns.
# Milestone 44 step 3's, each failing the checks results/2026-10-20-milestone-44-step-3/README.md names for it:
# - msaa_sample0: every resolve copies sample 0; the edge counts at 2 and 4 samples fail.
# - msaa_onesample: xsdk_gpu_set_targets_samples sets 1 sample; its edge counts and the tiled frames' references fail.
# - msaa_tiles64: a 64-bit target's tiles not doubled at 4 samples; the tile counts and four at once at 4 fail.
# - msaa_bands2: a 4-sample pass's bands sized as for 2 samples, its colour wrapping past eDRAM's end; the band counts
#   and the 4-sample tiled frame fail.
# Milestone 44 step 4's, each failing the checks results/2026-10-20-milestone-44-step-4/README.md names for it:
# - atoc_noenable: alpha to mask's enable bit left off; every alpha below 1 covers every sample, and the alpha to
#   coverage checks at 1, 2 and 4 samples fail.
# - atoc_offsets0: the offsets left at 0; each threshold moves up half a step, and the same three fail.
# Milestone 54's:
# - pwrite_position: pwrite writes at the descriptor's position, not the offset; fails "pwrite: writes at an offset,
#   read back by pread, the position and size unchanged" alone.
# - tz_sign: TZ's offsets get the wrong sign; fails "settings: localtime is UTC moved by the console's time zone, and
#   mktime takes it back" alone, wherever the console's time is off UTC as the test runs.
# - hdd_device: hdd: names the USB stick's device; fails "drives: hdd: lists its root and holds the .xex game: runs
#   from" alone, where the .xex runs from the hard disk.
# - terminate_noregister, of terminate_check: xsdk_on_terminate never registers; the read case after a run fails
#   "terminate check: the routine ran as the title was ended from outside" and "the routine that ran is the one
#   registered last". It takes nothing out, as a registration left in place freezes the console.
# - letterbox_row0: a letterboxed frame resolves at the front buffer's row 0, its bars all below it; fails "scale:
#   letterboxed, the front buffer is black above row 128 and from row 848, the frame between" alone.
# - ftruncate_nozeros: a file's size is set with no zeros written over what it adds; fails "ftruncate and truncate:
#   shorten a file, then lengthen it with zeros" alone.
# - fsync_socket: fsync of a socket returns 0; fails "fsync: flushes a file and fails on a socket" alone.
# - statvfs_sector: statvfs's block is the sector, not the allocation unit; fails "statvfs: a written file takes its
#   allocation units from the free ones, fstatvfs agreeing on the unit" alone.
# - language_zero: xsdk_system_language gives 0; fails "settings: the console's language and country read" alone.
# - letterbox_720: the 1280x960 front buffer's display and scaler planned for 720 rows; fails "scale: letterboxed, the
#   display shows a 1280x960 front buffer, the scaler planned for it" alone.
# - letterbox_kept: letterboxing's scaler isn't taken back as the present closes; fails "scale: letterboxing's scaler is
#   taken back as the present closes" alone. The scaler stays letterboxed until the dashboard sets its own.
# - usb_mass1: usb: names \Device\Mass1\; with a stick in the first port, fails "drives: usb: lists its root as
#   \Device\Mass0\ does, or fails with ENOENT where it does" alone.
# - write_gap: a write starting past a file's end leaves the gap unfilled; fails "pwrite: past the end, the gap before
#   it reads zeros" alone.
# Milestone 61's:
# - depth_clamp_off: XsdkRaster's depth_clamp kept but clip_disable never set; fails "depth clamp: on, a rectangle
#   across the near plane draws beyond it too", "depth clamp: on, a rectangle across the far plane draws past it too"
#   and "depth clamp: kept on by a clip plane set after it" alone.
# Milestone 79's, each failing the check named for it in tests/test_cpp_library.cpp. All but library_noflush are
# built into library_break (tests/library_break.cpp), the library checks alone, and tools/publish-tests.ps1 runs them as
# one test of eight processes:
# - library_mutex_leak: a mutex's first use leaks a block, as it did before; fails "library: 10,000 std::mutex locked and
#   let go leave the heap whole" alone.
# - library_mutex_race: no thread claims a mutex's set-up; fails "library: six threads racing a mutex's first use count
#   whole" (a count comes out short, or a round never finishes and its time limit ends it).
# - library_timespec_get_zero: timespec_get reports TIME_UTC and writes the epoch; fails "library: std::timespec_get
#   gives TIME_UTC and a time after 2020" alone.
# - library_uchar_nolow: mbrtoc16 never keeps a low surrogate; fails "library: mbrtoc16 gives U+1F600 as D83D, then DE00
#   with (size_t)-3" alone.
# - library_record_forms: one test of a long long reads a record form's CR0, as GCC compiled it before the toolchain's
#   fix; fails "library: a long long is tested whole, at 2^31 and at plus and minus 2^32".
# - library_filesystem, step 4's three: link and symlink fail with ENOSYS, a mode the drive dropped counts as kept, and
#   getenv leaves the temporary folder unmade; fails "library: links are refused with ENOTSUP...", "library: permissions
#   keeps the write bit..." and "library: temp_directory_path makes its folder when asked...".
# - library_zones, step 5's three: Berlin's row of the zone table has the wrong daylight offset, and readlink knows no
#   /etc/localtime; fails "library: every zone of xsdk's table keeps its rule...", "library: xsdk names Berlin..." and
#   "library: current_zone is the zone /etc/localtime names...".
# - library_locks, library_entropy and library_files, built into stdlib_break (tests/stdlib_break.cpp), one test of four
#   processes: one reader at a time and timeouts that come late; getentropy gives zeros; one identity for every file,
#   chdir and utime that do nothing and free space that never changes. The checks named for each are in
#   tests/library_break.cpp.
# - library_noflush, built into xsdk_test: __builtin___clear_cache does nothing in the test. On the console the rewritten
#   code may still run (milestone 55), so it is no sure failure there, and when its check did fail the title crashed;
#   the toolchain's build.sh checks the compiled sequence.
set -eu
cd "$(dirname "$0")/../.."
build_break()
{
	name=$1
	title=$2
	patch -p1 --forward --quiet < "tests/breaks/$name.patch"
	trap 'patch -p1 -R --quiet < "tests/breaks/$name.patch"' EXIT INT TERM
	make -j32 BUILD="build/breaks/$name" "build/breaks/$name/$title.xex"
	patch -p1 -R --quiet < "tests/breaks/$name.patch"
	trap - EXIT INT TERM
	cp "build/breaks/$name/$title.xex" "build/breaks/${title}_$name.xex"
}
for name in noflush nowait msaa_sample0 msaa_onesample msaa_tiles64 msaa_bands2 atoc_noenable atoc_offsets0 \
	pwrite_position tz_sign hdd_device letterbox_row0 ftruncate_nozeros fsync_socket statvfs_sector language_zero \
	letterbox_720 letterbox_kept usb_mass1 write_gap depth_clamp_off library_mutex_leak library_mutex_race 	library_timespec_get_zero library_uchar_nolow library_record_forms library_filesystem library_zones library_locks library_entropy library_files library_noflush; do
	case "$name" in
	library_noflush) build_break "$name" xsdk_test ;;
	library_locks | library_entropy | library_files) build_break "$name" stdlib_break ;;
	library_*) build_break "$name" library_break ;;
	*) build_break "$name" xsdk_test ;;
	esac
done
build_break terminate_noregister terminate_check
