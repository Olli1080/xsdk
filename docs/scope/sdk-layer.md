# The SDK layer

Split out of [SCOPE.md](../../SCOPE.md), section 2, unchanged: the section and milestone numbers stay, as other
documents cite them.

## 2. The SDK layer

### 2.1 Toolchain

- **The compiler.** The user has a modern GCC for libxenon. libxenon's own build script targets `xenon` with GCC 9.2,
  binutils with VMX128 patches, and newlib, configured `--with-cpu=cell`
  (xost:reference/libxenon/toolchain/build-xenon-toolchain:6, 11, 126-183). It produces ELF.
- **The executable it must feed.** The kernel loads a PE image inside the `.xex`. Xenia's loader checks for:
  - a DOS header (`MZ`) and an NT header (`PE\0\0`);
  - machine `0x01F2` (PowerPC big-endian) with `IMAGE_FILE_32BIT_MACHINE`;
  - a 32-bit optional header of standard size;
  - subsystem `IMAGE_SUBSYSTEM_XBOX` (14).

  Sources: xenia:src/xenia/cpu/xex_module.cc:776-815, xenia:third_party/pe/pe_image.h:233.
- **Recommendation.** Keep GCC and ELF, and write the SDK's own linker post-step (`elf2xex`). It lays the ELF's
  segments out as a PE image (headers, sections, base relocations if needed), then wraps that image in XEX2
  (section 2.2). That's simpler than teaching binutils a PE target for this machine type.
- **Unverified, ask the user:** the code model and ABI the kernel expects:
  - 32-bit addresses with 64-bit registers;
  - which register holds the processor control region pointer;
  - stack alignment and the calling convention used across kernel calls.

  Xenia's PowerPC frontend and kernel shims define these, and should be read before writing `crt0`.

### 2.2 The executable: XEX2

- **The header** (xenia:src/xenia/kernel/util/xex2_info.h:548-556):
  - magic `XEX2`;
  - module flags, header size, security-info offset;
  - a count of optional headers, each a key and a value or an offset (`xex2_opt_header`, xex2_info.h:539).
- **Optional headers a minimal title needs** (keys at xex2_info.h:279-308):
  - `ENTRY_POINT` (0x00010100);
  - `IMAGE_BASE_ADDRESS` (0x00010201);
  - `IMPORT_LIBRARIES` (0x000103FF);
  - `TLS_INFO` (0x00020104);
  - `DEFAULT_STACK_SIZE` (0x00020200);
  - `DEFAULT_HEAP_SIZE` (0x00020401);
  - `SYSTEM_FLAGS` (0x00030000);
  - `EXECUTION_INFO` (0x00040006): title ID, version, media;
  - `FILE_FORMAT_INFO` (0x000003FF).
- **System flags** are listed at xex2_info.h:124-153. A homebrew title may want `NO_FORCED_REBOOT` and
  `HANDLE_GAMEPAD_DISCONNECT`; which ones matter is unverified.
- **File format:**
  - encryption is none or normal, and compression is none, basic, normal (LZX) or delta
    (xex2_info.h:312-320, 364-372);
  - the security info (xex2_info.h:570-588) holds an RSA signature, section and header digests, the image size, the
    load address, and page descriptors that give each page range's type and digest (xex2_info.h:559-568).
- **Recommendation:** emit uncompressed (`XEX_COMPRESSION_NONE`), unencrypted (`XEX_ENCRYPTION_NONE`) basefiles, with
  correct digests and an empty signature.
- **Unverified, test first:** which checks a patched RGH/JTAG kernel still enforces (signature, header digest, page
  digests, media and region flags). Milestone 1 answers it on the user's console. Computing every digest correctly
  costs little and removes the guesswork.

### 2.3 Imports by ordinal

- **How the loader resolves imports.** The import-libraries header holds a string table and one record per library
  (xenia:src/xenia/kernel/util/xex2_info.h:502-519): ID, version, minimum version, name index, count, and the address
  of each import slot. Each slot's word encodes the import's type in its top byte and the ordinal in its low 16 bits
  (xenia:src/xenia/cpu/xex_module.cc:1123-1134):
  - **Type 0, a variable:** a word the loader overwrites with the export's address, for kernel variables such as
    `VdGlobalDevice` (xex_module.cc:1154-1197).
  - **Type 1, a function thunk:** 16 bytes of code. On load it reads `li r3, 0` / `li r4, ordinal` /
    `mtspr CTR, r11` / `bctr`, and the console rewrites it to load r11 with the export's address
    (xex_module.cc:1218-1240).
- **The SDK provides:**
  - a header of ordinals;
  - an assembler macro that emits the variable slot and the 16-byte thunk for each import;
  - the per-library records, emitted by `elf2xex`.
- **Minimal first set,** with ordinals from Xenia's export tables (xenia:src/xenia/kernel/xboxkrnl/xboxkrnl_table.inc
  and xenia:src/xenia/kernel/xam/xam_table.inc, lines given):

| Area | xboxkrnl.exe | Ordinal (line) |
|---|---|---|
| Debug | `DbgPrint` | 0x003 (17) |
| Exit | `HalReturnToFirmware` | 0x028 (54) |
| Threads | `ExCreateThread`, `ExTerminateThread` | 0x00D (27), 0x019 (39) |
| | `KeDelayExecutionThread` | 0x05A (104) |
| | `KeSetAffinityThread`, `KeSetBasePriorityThread` | 0x097 (165), 0x099 (167) |
| Sync | `NtCreateEvent`, `NtSetEvent` | 0x0D1 (223), 0x0F6 (260) |
| | `NtCreateSemaphore`, `NtReleaseSemaphore` | 0x0D5 (227), 0x0F3 (257) |
| | `KeWaitForSingleObject` | 0x0B0 (190) |
| | `NtWaitForSingleObjectEx`, `NtWaitForMultipleObjectsEx` | 0x0FD (267), 0x0FE (268) |
| | `RtlInitializeCriticalSection`, `RtlEnterCriticalSection`, `RtlLeaveCriticalSection` | 0x12E, 0x125, 0x130 |
| TLS | `KeTlsAlloc`, `KeTlsGetValue`, `KeTlsSetValue` | 0x152, 0x154, 0x155 |
| Memory | `NtAllocateVirtualMemory`, `NtFreeVirtualMemory` | 0x0CC (218), 0x0DC (234) |
| | `MmAllocatePhysicalMemoryEx`, `MmFreePhysicalMemory`, `MmGetPhysicalAddress` | 0x0BA, 0x0BD, 0x0BE |
| Files | `NtCreateFile`, `NtOpenFile`, `NtReadFile`, `NtWriteFile`, `NtClose` | 0x0D2, 0x0DF, 0x0F0, 0x0FF, 0x0CF |
| | `NtQueryInformationFile`, `NtQueryFullAttributesFile`, `NtQueryDirectoryFile` | 0x0E8, 0x0E7, 0x0E4 |
| | `ObCreateSymbolicLink` (device paths to drive letters) | 0x103 (273) |
| Time | `KeQueryPerformanceFrequency`, `KeQuerySystemTime` | 0x083 (145), 0x084 (146) |
| Audio | `XAudioRegisterRenderDriverClient`, `XAudioUnregisterRenderDriverClient` | 0x1F3 (513), 0x1F4 (514) |
| | `XAudioSubmitRenderDriverFrame`, `XAudioGetSpeakerConfig` | 0x1F5 (515), 0x1FF (525) |
| Video | the `Vd*` set | section 3.1 |

| Area | xam.xex | Ordinal (line) |
|---|---|---|
| Input | `XamInputGetCapabilities`, `XamInputGetState`, `XamInputSetState` | 0x190 (197), 0x191 (198), 0x192 (199) |
| Exit | `XamLoaderTerminateTitle` | 0x1A9 (222) |
| Launch | `XamLoaderLaunchTitle` | 0x1A4 (217) |
| UI | `XamShowMessageBoxUI` | 0x2CA (510) |

- **Audio** goes through the kernel's render-driver client: register a callback, then submit PCM frames. Xenia's
  `xboxkrnl_audio.cc` is the reference, with `xboxkrnl_audio_xma.cc` for XMA hardware decoding.
- **Unverified:** the exact PCM frame format and rate. Read those files before milestone 2.

### 2.4 Runtime and startup

- **What the loader provides:**
  - the entry point from `ENTRY_POINT`;
  - the main thread's stack from `DEFAULT_STACK_SIZE`;
  - a heap size from `DEFAULT_HEAP_SIZE`;
  - TLS from `TLS_INFO` (slot count, raw data address and size; xenia:src/xenia/kernel/util/xex2_info.h:419-424).
- **What the SDK supplies:**
  - **`crt0`:** set up TLS for the main thread, run C++ static constructors, call `main`, then exit to the dashboard
    with `XamLoaderTerminateTitle`.
  - **newlib's system calls on the kernel:** `read`/`write`/`open`/`close`/`lseek`/`stat` on `Nt*File`, `sbrk` on
    `NtAllocateVirtualMemory`, `gettimeofday` on `KeQuerySystemTime`, and the time base for timing.
  - **A small threads library:** `ExCreateThread` and the events, semaphores and critical sections above.
- **Recommendation:** C with newlib first, then the C++23 runtime (section 2.5).

### 2.5 The C++23 runtime

**Target: C++23 (`-std=c++23`), with libstdc++.** The language features need only the compiler. The work is in
libstdc++'s dependencies on the platform, which C++20 already needs; the rest of C++23's library is header-only:
`std::expected`, `std::mdspan`, the ranges additions, `std::flat_map` and others. GCC supports most of C++23 from
version 13 on, so the user's GCC version decides the reach (section 5). libxenon's own script stops at GCC 9.2
(xost:reference/libxenon/toolchain/build-xenon-toolchain:11).

What the SDK supplies, piece by piece:
- **Static initialisation.** `elf2xex` keeps `.init_array`/`.fini_array`, and `crt0` runs them through newlib's
  `__libc_init_array` before `main`.
- **Allocation.** newlib's `malloc` with `memalign` and `aligned_alloc` working, so aligned `operator new` serves
  VMX128's 16-byte vectors.
- **Threads, mutexes, condition variables** (`std::thread`, `std::mutex`, `std::condition_variable`, `std::jthread`,
  `std::stop_token`).
  - libstdc++ reaches threads through its gthreads layer. The SDK supplies one built on `ExCreateThread`, critical
    sections and kernel events (section 2.3).
  - Either write a small POSIX threads layer over those and use libstdc++'s POSIX gthreads, or write a gthreads file
    for this target. **Recommendation:** the POSIX layer, since newlib and other libraries can use it too.
- **`thread_local`.** Static TLS doesn't match GCC's PowerPC TLS models.
  - Under the retail kernel, r13 holds the thread's processor control region (xenia:src/xenia/cpu/thread_state.cc:55).
  - The region's `tls_ptr` points to the thread's TLS block, which holds the XEX's TLS data and slots
    (xenia:src/xenia/kernel/xthread.cc:303-321, 361-364). Titles reach their static TLS through it
    (xthread.cc:303-304).
  - GCC instead expects a variable at a fixed offset from the thread pointer register itself.
  - **Recommendation:** start with GCC's emulated TLS (`-femulated-tls`), whose runtime hooks map onto `KeTlsAlloc`,
    `KeTlsGetValue` and `KeTlsSetValue` (0x152, 0x154, 0x155). A native TLS model, a GCC change that loads `tls_ptr`
    from `0(r13)` first, can come later if emulated TLS is too slow.
- **Atomics** (`std::atomic`, including 64-bit). GCC emits the CPU's load-reserved/store-conditional pairs inline,
  `lwarx`/`stwcx.` and `ldarx`/`stdcx.`. libatomic covers anything wider.
- **`std::atomic::wait` and `notify`** (C++20). libstdc++ implements them over a futex on Linux and over its own
  mutex and condition variable elsewhere. The SDK gets the latter through gthreads. That path can spin and yield
  before sleeping, which costs real CPU, so test that it sleeps promptly.
- **Exceptions and RTTI.** RTTI needs only the compiler. Exceptions need libgcc's DWARF unwinder, and that needs:
  - `elf2xex` keeping `.eh_frame` and `.gcc_except_table`;
  - `crt0` registering the frames with `__register_frame_info`, since there's no `dl_iterate_phdr` without an ELF
    loader.

  Whether the kernel's own exception dispatch gets in the way of libgcc's unwinding is unverified. The test title
  checks a throw across threads and across a kernel callback.
- **`std::chrono`.**
  - `system_clock` comes from `KeQuerySystemTime` (0x084), NT time: 100 ns since 1601.
  - `steady_clock` comes from the CPU's time base (`mftb`), scaled by its frequency: 49.875 MHz, the CPU's 3192 MHz
    over 64, measured against the display on the console. `KeQueryPerformanceFrequency` (0x083) reports 50 MHz, 0.25%
    fast (docs/HARDWARE.md, "The time base runs at 49.875 MHz").
- **`std::filesystem`.** libstdc++'s implementation sits on POSIX calls. The SDK maps `stat`, `opendir`/`readdir` and
  `mkdir` onto `NtQueryFullAttributesFile`, `NtQueryDirectoryFile` and `NtCreateFile` (section 2.3), and drive
  letters onto device paths with `ObCreateSymbolicLink`.
- **`std::print` and `std::println`** (C++23) write to stdout. The SDK points stdout and stderr at the log file
  (section 2.6), and at `DbgPrint` if that channel turns out to work.
- **`std::stacktrace`** (C++23) is the one hard piece: libstdc++ builds it on libbacktrace reading DWARF from an ELF on
  disk, and a XEX carries none. **Later item:** have `elf2xex` write a symbol map beside the `.xex` and symbolise
  addresses on the host. Until then, `std::stacktrace` returns addresses only, or is left out.

### 2.6 Deploying and testing

- **To settle with the user before milestone 1:** how a `.xex` gets onto their console and runs. Likely options are a
  dashboard's FTP server and launcher, or a USB drive.
- **Logging:** how logs come back without a debug kit. `DbgPrint` output needs a debug channel that a retail kernel
  may not expose, which is unverified. A log file on USB or HDD always works, and is the recommended first channel.
- **Recommendation:** a host-side script that uploads, launches and fetches the log in one step, through FTP and a
  command port.
