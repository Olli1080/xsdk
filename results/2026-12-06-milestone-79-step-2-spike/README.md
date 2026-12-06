# Milestone 79, step 2: the `off_t` spike

Taken on 2026-12-06 in the WSL instance `xbox360-dev`, in `/root/spike`, a copy of the toolchain (`/root/xsdk-gcc`)
whose newlib was rebuilt with a 64-bit `off_t`. The built toolchain in `/root/xsdk-gcc` is untouched. Nothing here ran on
the console; the run is `build/spike/probe_large_file.xex`'s, made from tests/probe_large_file.c.

- `off_t-64.patch`: the hunk, against newlib 4.6.0.20260123's `newlib/libc/include/sys/_types.h`: `_off_t` and
  `_fpos_t` are `long long` where `__XSDK__` is defined (the toolchain's specs define it for every compile). The final
  form goes into tools/toolchain/newlib-xsdk.patch. newlib alone was reconfigured with build.sh's options and
  installed over the copy; libxsdk was built from scratch against it, with no change to its sources.
- `lseek-disassembly.txt`: libxsdk's `lseek` as built, the 64-bit offset arriving whole in one register.

What was checked, all by the compiler and linker:

| Check | Result |
|---|---|
| `sizeof(off_t)`, `sizeof(fpos_t)`, `sizeof(st_size)` | 8, 8, 8 (`_Static_assert`s compiled); `size_t`, pointers and `long` stay 4 |
| `struct stat` | 88 bytes before and after; `st_size` at offset 16 in both, 4 bytes wide before, 8 after: the new field takes what was padding |
| `FILE` | 104 bytes before, 112 after: `_offset` widens, so every object that touches a `FILE`'s fields must be rebuilt |
| newlib's seek chain | `__sseek` calls `_lseek_r`, which calls libxsdk's `lseek` (`U lseek` in libc.a), so `fseeko` and `ftello` reach it with 64 bits (`fgetpos` and `fsetpos` do not: F22 in docs/scope/79-findings.md) |
| libxsdk | builds with no change to its sources, no warnings (`-Wall -Wextra -Werror`) |
| newlib's own build | no warnings at all |
| a title using `lseek`, `pread`, `fstat`, `ftruncate`, `fseeko`, `ftello`, `fgetpos`, `fsetpos` | compiles, links, packs to a `.xex` |
| the same title on the old toolchain | compiles (its first checks then say `off_t is 64 bits: FAIL`) |

An object built before this change reads `st_size` as the 4 bytes at offset 16, which are the *high* word of the new
64-bit field (big-endian), so it sees 0 for any file under 4 GiB and a smaller number beyond: that is why the linker
must refuse it (draft decision 2, the second ELF flag bit).

Not checked: any run. The console run writes a 3 GiB file on `hdd:` (FATX holds up to 4 GiB less one byte, so no exFAT
stick is needed), seeks past 2 GiB, and reads back; docs/scope/79-findings.md, F10, says what it settles.
