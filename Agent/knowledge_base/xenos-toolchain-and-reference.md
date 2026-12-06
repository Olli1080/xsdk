# `xenos-toolchain/`, `tools/toolchain/` and the reference clones

Two different "toolchains" live here; don't mix them up.

## `tools/toolchain/`: the cross compiler build

- `build.sh` builds binutils 2.47, GCC 15.3.0 and newlib 4.6.0.20260123 for `powerpc-xsdk-elf`, with SHA-256-pinned source
  archives, the options every compile gets (`SPECS`), and closing checks (the linker refuses another calling convention and,
  in the working tree, another ABI version; no float load at unaligned memory; `__builtin___clear_cache` flushes).
- `binutils-xsdk.patch`, `gcc-xsdk.patch`, `newlib-xsdk.patch`: what differs from stock. They add the `-mcall-xsdk` calling
  convention, `__XSDK__`, POSIX declarations in newlib and so on. A patch change rebuilds only the stages that depend on it
  ([../agent_policies/toolchain-and-environment.md](../agent_policies/toolchain-and-environment.md)).
- Output: `~/xsdk-gcc` (`PREFIX`), work folder `~/xsdk-gcc-work` (`WORK`) with `src/`, `build/<stage>.done` stamps and `logs/`.
- **Milestone 79 has uncommitted edits to all four files in the working tree**
  ([../project_state/current-work.md](../project_state/current-work.md)).

## `xenos-toolchain/`: xost, the shader toolchain

xost joined xsdk on 2026-10-14. It is tracked in git (1,447 files). It compiles GLSL (through glslang) and HLSL (SM3) to
SPIR-V and then to a Xenos shader container, with no Microsoft tooling. Its README is
[xenos-toolchain/README.md](../../xenos-toolchain/README.md).

| Folder | What it is |
|---|---|
| `xsc/` | the compiler's Python side (`lower.py`, `resolve.py`, `native.py`, `spirv.py`, `templates.py`, test data). The compiler proper is C in `src/xsc_*.c`, built for the PC as `build/host/libxsc.so` in WSL |
| `xasm/` | encoders, program builder, text assembler, N64 colour-combiner compiler |
| `xdis/` | microcode decoder (ISA tables transcribed from Xenia's `ucode.h`, BSD-3), container parser/emitter, CPU simulator |
| `xcomb/` | the combiner compiler in C99 |
| `tools/` | `check_hlsl.py`, `check_optimize.py`, `copy_kinds.py`, `gen_templates.py`, `needless.py` |
| `tests/` | Python tests, one file at a time in WSL (`python3 tests/test_xsc_lower.py`); `test_xcomb_parity.py` needs MSVC on Windows |
| `docs/` | `xsc.md`, `container.md`, `textasm.md`, `builtin-lowering.md`, `xenosrecomp-oracle.md` |
| `assets/` | logo |

## What must stay out of git

`xenos-toolchain/.gitignore` (not the root `.gitignore`) ignores:

- **`reference/`**: the clones the docs cite: Xenia (`xenia:`), libxenon (`libxenon:`), XenosRecomp and mupen64-360. SCOPE.md
  pins Xenia at commit `95a5c3e` and says the clones came from `xenos-toolchain.zip`;
- `tools/glslang/` (the Windows glslang xost runs from WSL), `xsc/testdata/*.bin|*.hlsl|_*`, `xsc/samples/*.spv`,
  `tests/xcomb_parity/build/`, `__pycache__/`, `*.pyc`.

**State on this machine (2026-12-06):** `xenos-toolchain/reference/` and `xenos-toolchain.zip` are absent, so citations to
Xenia and libxenon cannot be re-read here ([../agent_policies/evidence-and-sources.md](../agent_policies/evidence-and-sources.md)).

## History to know

xost was a repository of its own (`xenosworks/xenos-toolchain`, last commit `4a785c6`) until it joined xsdk. xsdk's docs cite its
older commits by that repository's hashes. What did not come over: the Microsoft-compiled test vectors, the libxenon demo apps
and their binaries, and xost's old plans and notes.
