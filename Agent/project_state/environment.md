# Environment facts for this machine

**This is the old machine** (a laptop); the work moved to a faster PC on 2026-12-06. What changes is in [../../docs/HANDOFF.md](../../docs/HANDOFF.md), sections 3 and 5.

Checked 2026-12-06 by listing and reading; no build was run.

| Thing | Value |
|---|---|
| Checkout | `C:\Code\xbox360_games\tools\xsdk`, a submodule of `C:\Code\xbox360_games` (`.gitmodules`: `https://github.com/Olli1080/xsdk`, branch `xbstore`). In WSL: `/mnt/c/Code/xbox360_games/tools/xsdk` |
| WSL instances | `Ubuntu` (default), `xbox360-dev`, and others; **use `-d xbox360-dev`**. All were *Stopped* when listed |
| In `xbox360-dev` (read-only look, 2026-12-06, with the user's OK) | Debian 13 (trixie), user root, `HOME=/root`. Present: `/root/xsdk`, `/root/xsdk-gcc` (`powerpc-xsdk-elf-gcc` reports GCC 15.3.0; `bin/glslang`), `/root/xsdk-gcc-work` (`build/` holds stage stamps `binutils`, `gcc-stage1`, `newlib`, `xsdk-headers`, `gcc-compiler`, `gcc-libgcc`, `gcc-libstdc++`, `gcc`), `/root/glslang-xenon`, `/root/imgui-xenon`, `/root/vcpkg`. **`/root/xsdk` is a clone at `28ef67f`**, six commits behind this checkout's HEAD and without the working-tree changes, so building there is not building this tree. **Until it is updated, it stays at `28ef67f`**; the parent session will update it after the M79 rebuild finishes (the user's decision, 2026-12-06). The M79 toolchain rebuild was running there (since about 16:12, per the parent session), so stamps may change. Builds in the instance's own file system are much faster than on `/mnt/c`. See the parent repository's `Agent/project_state/environments.md` |
| Toolchain in the checkout | `build/` exists (git-ignored) from earlier builds; not inspected |
| clang-format | `C:\Program Files\LLVM\bin\clang-format.exe` present |
| Xenia Canary | CLAUDE.md's `C:\Users\Mena\Downloads\xenia_canary\xenia_canary.exe` is **absent** |
| Reference clones | `xenos-toolchain/reference/` and `xenos-toolchain.zip` **absent**; `local/` absent |
| The console | the user's RGH Xbox 360; the user does the FTP copy and launch. Aurora is its dashboard per the parent notes. The PC's address for `net_host.txt` is the user's to give |
| PC tools | Python 3 in Git Bash/WSL (standard library only is all xsdk's tools need); PowerShell 5.1 |

Parent-repository relation: the XbStore client (`xex-client/`) is built against this SDK; xsdk's CLAUDE.md applies to any work
inside this folder. Changes here move the submodule pointer in the parent only when the user asks.
