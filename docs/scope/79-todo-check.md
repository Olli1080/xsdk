# TODO.md checked against the source, 2026-12-06

Every claim in TODO.md that the checkout (xsdk at `a416214`, GCC 15.3.0 and newlib 4.6 as the toolchain unpacked them)
can settle, set against the code. Part of milestone 79's step 1 (docs/scope/79-cpp-library.md); the findings that came
out of it are in docs/scope/79-findings.md.

**Verdicts.** *Confirmed*: the code, the headers or the library source say it. *Confirmed in part*: the main claim
holds and something around it differs or is missing. *Not checkable here*: it's a result from the console, or it
cites a repository or source tree this checkout doesn't have, so no verdict. Nothing came out *wrong*.

## References

- **In this repository and in GCC's tree:** every file named in TODO.md exists, and every line range lies within its
  file (24 checked; fs_dir.cc:492-506 and bits/std_mutex.h, whose contents matter, were read: both say what TODO.md
  says). A range inside a file means only that the lines exist, not that they say the same today.
- **Functions, constants and types** TODO.md names (20 `xsdk_*` and `XSDK_*` names): all are in the headers or the
  source. `xsdk_gpu_load_` is a prefix for `xsdk_gpu_load_*_constants`.
- **Sections and files it points to:** 19 section titles of docs/HARDWARE.md and one of xenos-toolchain/docs/xsc.md,
  `docs/PITFALLS.md`, `docs/scope/37-guide.md`, `55-windows-threads-and-memory.md`, `61-fast3d.md`, results folders
  `2026-10-12-gpu-allocations`, `2026-10-20-milestone-44-step-3` and `2026-10-21-milestone-56-acceptance`,
  `tests/guide_check.c` and `tests/probe_gpu_draw_cost.c`: all exist.
- **Into Xenia and libxenon:** 14 groups of references, checked in the next section. The tree `xenos-toolchain/reference/`
  that SCOPE.md says holds them is not in the checkout, so on 2026-12-06 Xenia (xenia-project/xenia at `95a5c3e`, the
  commit PARITY.md names) and libxenon (Free60Project/libxenon, its head `6be28d9`, 2026-12-01, as the version TODO.md
  cites isn't named) were cloned into `/root/reference` of the WSL instance, outside the repository.
- **Not checkable here:** the reference to xenon-emu (`XenosRegisters.h:935`), whose repository wasn't cloned, and
  those into vulkan4xenon, aurora-melee, melee-pc and libultraship, which are other projects. Four commit hashes
  (`0579b93`, `2e94c05`, `77c7605`, `af5bb8b`) belong to vulkan4xenon and xost, not to this history; `aac0931` is
  here, a commit.

## Lines cited in Xenia and libxenon

Fourteen rows (some join two references); every one lies in the file named and says what TODO.md says. Two ranges,
`xenos.h` 299-313 and 450-532, end a few lines short of the enum they mean.

| TODO.md cites | Verdict | What is there |
|---|---|---|
| libxenon `drivers/xenos/xenos.c:391`: writes `AVIVO_D1MODE_DATA_FORMAT` 1 for interlaced modes | Confirmed | line 391: `xenos_write32(AVIVO_D1MODE_DATA_FORMAT, mode->is_progressive ? 0 : 1);` |
| `xenos.h:299-313`: colour target formats left out (`16_16`, `32_32_FLOAT`, `8_8_8_8_GAMMA`, the two `AS_`) | Confirmed in part | the enum starts at 299 and ends at 318: `k_32_FLOAT = 14` and `k_32_32_FLOAT = 15` and the second `AS_` format, `k_2_10_10_10_FLOAT_AS_16_16_16_16 = 12`, lie after 313 |
| `xenos.h:503-505`, `530`: `k_16_EXPAND` and the other `_EXPAND` formats; `k_2_10_10_10_AS_16_16_16_16` | Confirmed | 503-505 are the three `_EXPAND` entries, 530 is `k_2_10_10_10_AS_16_16_16_16 = 54` |
| `xenos.h:156-161`: two YCbCr black borders whose colours Xenia guesses | Confirmed | "Unknown precisely, but likely ..." with a TODO whether alpha is 0 or 1, for `k_ACBYCR_Black` and `k_ACBCRY_Black` |
| `xenos.h:450-532`: the texture formats | Confirmed | `enum class TextureFormat` begins at 450 and `k_11_11_10_AS_16_16_16_16` sits at 531; `k_32_32_32_FLOAT` and `k_DXT3A` follow at 533-534, so the range ends a few lines early |
| `xenos.h:944-955`: Direct3D 9 moves a resolve's destination address instead of the EDRAM base | Confirmed | the comment at 942-956 says so, naming 4D5307E6's scope rectangle |
| `registers.h:327`: the draw initiator's count is 16 bits | Confirmed | `uint32_t num_indices : 16; // +16` at 327 |
| `registers.h:343-360`: `VGT_MULTI_PRIM_IB_RESET_INDX` | Confirmed | the union, `reset_indx : 24`, with its note on which restart indices work |
| `registers.h:480`: `PA_SU_SC_MODE_CNTL`'s `multi_prim_ib_ena` | Confirmed | `multi_prim_ib_ena : 1 // +21` at 480 |
| `texture_util.cc:190-198`: 1x1 Z mips pack along z | Confirmed | "Pack 1x1 Z mipmaps along Z - not reached for 2D", `z_blocks` from `log2_depth` |
| `texture_util.cc:347-350`: a 3D texture's mips sized by the base's depth at every level | Confirmed | `array_slice_stride_bytes *= align(depth_or_array_size, kTextureTileDepth)`, the function's own depth argument, inside the level loop |
| `texture_util.cc:209-449`: mipped linear textures keep rows 256-byte aligned | Confirmed | `GetGuestTextureLayout` starts at 209 and ends before 450; mips other than the base are aligned to `kTextureLinearRowAlignmentBytes` (312, 330-337) |
| `vulkan_texture_cache.cc:333-337`, `384-388`: DXN and DXT5A read unsigned only | Confirmed | `k_DXN` maps to `VK_FORMAT_BC5_UNORM_BLOCK` and `k_DXT5A` to `BC4_UNORM_BLOCK`, no `SNORM` |
| `ucode.h:114-124`: an exec on the predicate runs for a whole group of 64 when any invocation needs it | Confirmed | the comment states it, citing the sequencer specification |

libxenon's line matched at its current head, so TODO.md's libxenon version is probably the same or close.

## Runtime and display

| Claim | Verdict | Where |
|---|---|---|
| `off_t` is 32 bits; `lseek`, `pread`, `pwrite`, `ftruncate`, `stat` stop at 2 GiB; `read`, `write` and the Nt calls are 64-bit | Confirmed in part | newlib sys/_types.h:46 `typedef long _off_t`; `pread`/`pwrite` take `off_t` (src/file.c:373, 439); `FileSlot::position` is `uint64_t` (file.c:33); tests/exfat_check.c:37-744 writes and reads 4 GiB + 1 MiB through Nt. `stat` doesn't stop at 2 GiB, it wraps without an error (file.c:277; findings F17) |
| A stack overflow hangs the console | Not checkable here | console; the cited HARDWARE.md section exists |
| Traps never reach the fault handler on the user's console | Not checkable here | console; same section |
| `std::stacktrace` gives addresses only; `elf2xex` would write a symbol map | Confirmed in part | tools/elf2xex.py has no symbol code (SCOPE.md section 2.5). "Addresses only" was never run: no test uses `std::stacktrace`, and it doesn't link as titles are built, since `-lstdc++exp` isn't passed (findings F19) |
| `thread_local` is GCC's emulated TLS over `KeTlsGetValue` | Confirmed in part | `--disable-tls` (tools/toolchain/build.sh:41); pthread keys and the thread's own slot use `KeTlsAlloc`/`KeTlsGetValue` (src/pthread.c:79-133); libgcc's emulation reaches them through pthread keys, one step further than the sentence says. Speed claim not measured here |
| 720p isn't tried on interlaced outputs | Confirmed in part | src/display.c:193-195 keeps the kernel's mode and logs it. The libxenon and xenon-emu register lines are not checkable here |
| A `pthread_mutex_t` is a word that is a pointer to a `malloc`ed critical section | Confirmed | src/pthread.c:426-431, `mutex_section`; `RTL_CRITICAL_SECTION` is `uint32_t opaque[7]`, 28 bytes (include/xsdk/kernel.h) |
| `std::mutex` has no destructor when its type has a static initializer, so each locked one leaks the section | Confirmed | newlib's `PTHREAD_MUTEX_INITIALIZER` is `0xFFFFFFFF` (sys/_pthreadtypes.h:172), so libstdc++ takes the `__GTHREAD_MUTEX_INIT` branch of `__mutex_base`, a `constexpr` constructor and no destructor (std_mutex.h:66-69). The leak itself not measured here |
| A mutex locked after its memory is freed corrupts the heap | Confirmed in part | follows from the layout above (the word becomes a pointer taken from freed memory); not run |
| `open` shares reading and writing but not deleting; removing or renaming opens sharing nothing | Confirmed | file.c:305-307 `FILE_SHARE_READ \| FILE_SHARE_WRITE`; path.c:221 share 0 for `open_resolved`, used by `unlinkat` (path.c:329) and `rename` (path.c:444) |
| libstdc++'s `remove_all` deletes an emptied folder within another with its own handle still open | Confirmed | fs_dir.cc:492-506: `dir` is opened by `open_subdir`, found empty, and `top.rmdir` runs before `dir` is closed. Only an entry that is itself a folder takes this path, so flat folders pass, as TODO.md says |
| The kernel refuses with `0xC0000043` | Not checkable here | console result |
| `xsdk_gpu_alloc` rounds each allocation to a 64 KiB large page; shaders share pages | Confirmed in part | src/gpu.c:23 `PAGE_BYTES = 0x10000` and :192 `MEM_LARGE_PAGES` at that alignment; the shaders' sharing and Dusklight's three small allocations (results/2026-10-12-gpu-allocations/ exists) not re-read |
| The Guide: `XN_SYS_UI` says when it opens and closes, `tests/guide_check.c` reads it | Confirmed | guide_check.c:27-30, 120 |
| The Guide hangs a title that ends by itself; XAM's surface isn't shown on interlaced outputs | Not checkable here | console |
| A sharper scaler filter at 1080p | Not checkable here | console; the register layout cites AMD's code (HARDWARE.md section exists) |
| A second text colour in a frame scatters it; `test_text.c` draws one colour a frame | Confirmed in part | the test draws one colour per frame (tests/test_text.c:215, 275); the scatter is a console result |

## Toolchain

| Claim | Verdict | Where |
|---|---|---|
| `__builtin___clear_cache` and libgcc's `__clear_cache` do nothing for this target; the fix is a gcc-xsdk.patch change | Confirmed | gcc-xsdk.patch has no `clear_cache` hunk; `xsdk_code_flush` is in src/jit.c:19; the built compiler turns `__builtin___clear_cache(p, q)` at `-O2` into `blr` alone (results/2026-12-06-milestone-79-step-1/macros-and-clear-cache.txt). libgcc's `__clear_cache` function not read separately |
| A bare scalar uniform on xost's OpenGL path is read as its whole register | Not checkable here | xost and the console |
| Vulkan recording is 10-12% slower since the calling-convention switch | Not checkable here | vkbench results are in vulkan4xenon |
| C code can't name `char16_t`; newlib has no `<uchar.h>` | Confirmed | no `uchar.h` in newlib 4.6's include directory. It reaches C++ too: `<cuchar>` declares nothing (findings F5) |
| xost's assembler, disassembler and simulator are Python; the compiler is C | Confirmed | xenos-toolchain/xasm, xdis (`xdis.py`, `simulate.py`), xsc/*.py; 22 `src/xsc_*.c`, include/xsdk/xsc.h; Makefile:32, 108 builds `libxsc.so` for the PC |

## GPU features and gaps

The code claims hold; the numbers and hardware results do not get a verdict here.

| Claim | Verdict | Where |
|---|---|---|
| The functions each item names exist: `xsdk_gpu_set_targets`, `_set_blends`, `_set_targets_samples`, `_resolve_target`, `_set_blend_constants`, `_begin_visibility`, `_end_visibility`, `_resolve_texture_rect`, `_stats`, `_set_vertices`, `xsdk_texture_signs`, `xsdk_texture_create`, `xsdk_present_close`, `xsdk_text_draw` | Confirmed | include/xsdk/gpu.h, texture.h, present.h, text.h |
| `texture.h` has 24 formats, and the groups TODO.md adds up (13, 2, `R32F`, `D24S8`, 4 of milestone 20) | Confirmed | 24 `XSDK_FORMAT_*` before `XSDK_FORMATS` (include/xsdk/texture.h:37-74), 13 + 2 + 1 + 1 + 2 + 3 + 2 |
| Mipped linear textures give `STATUS_NOT_IMPLEMENTED` | Confirmed | src/texture.c:290-297, `xsdk_texture_init`; `xsdk_texture_create` at :332 |
| Occlusion queries hung the GPU in every try; visibility queries instead | Not checkable here | console results; the functions exist |
| Destination alpha refused by Aurora's backend; Melee sets it | Not checkable here | aurora-melee and melee-pc |
| Primitive restart, draws over 65535 indices, YCbCr borders, view ranges, resolve rectangles, filtering of 10-10-10-2 and 16-bit floats, target formats and counts | Not checkable here | Xenia sources and the console; HARDWARE.md sections cited do exist |

## Costs, tried and reverted, questions

| Claim | Verdict | Where |
|---|---|---|
| A pushed draw costs 0.47 us more at submit; constants between draws hold the GPU; Starship's loads stall its audio | Not checkable here | measured on the console; `tests/probe_gpu_draw_cost.c` exists, the vulkan4xenon and Starship results are elsewhere |
| The ring for push constants was tried and reverted (four hashes) | Not checkable here | the hashes are vulkan4xenon's and xost's |
| The 5 s wait that timed out in milliseconds at `aac0931`, the console after a long session, depth-bias slope, point mip filtering, linear filter precision, execs on the predicate, partial constant writes, vertex-shader fetches, `FetchValidOnly`, quad derivatives | Not checkable here | console questions, by their own wording unanswered; `aac0931` is a commit here |

## What this leaves

- **One change to a claim:** `stat` doesn't stop at 2 GiB, it wraps silently (F17). That is the one place where the
  source says more than TODO.md, and it can do damage today.
- **Done with the reference trees:** Xenia and libxenon were cloned (the user agreed) and the lines checked above.
  What stays open is what those lines support: the GPU section's claims that Xenia's code *implies* (what
  `TextureFormat` entries do on the console, say) are Xenia's reading of the hardware, not the hardware.
- **Not checkable without the console:** the rows marked so, as results of runs. Their evidence is the logs under
  results/ and the HARDWARE.md sections, which exist where TODO.md cites them; what they say was not re-read.
