# The scripts of step 2, as they were used

Kept so the work can be redone on another machine. They are **not** part of the build: the paths are those of the
first machine (a laptop; the repo at `C:\Code\xbox360_games`, WSL instance `xbox360-dev`, the scratch folder of a
Claude session). Read them, copy the idea, change the paths.

| Script | What it does |
|---|---|
| `patchgen.py` | Edits the unpacked toolchain sources (`/root/xsdk-gcc-work/src`) and writes the new `binutils`, `gcc` and `newlib` patch files as a diff against the pristine archives. **Its edit step skips a file when its "already applied" marker occurs anywhere in it**: that is how `libstdc++-v3/configure` missed its arm the first time (README.md, "The first rebuild missed the generated `configure`"). Markers must be text only the edit adds |
| `mkbreaks.py` | Writes the five `tests/breaks/library_*.patch` files from the sources |
| `sync_build.sh` | Copies the checkout to `/root/m79x` (builds on `/mnt/c` are several times slower) and runs `make` for a target; `bash sync_build.sh build/xsdk_test.xex 25` |
| `mk_all.sh` | `make all` there, with exit code, error and warning counts |
| `run_breaks.sh` | Builds `xsdk_test` with each new break applied, into `build/breaks/<name>/` |
| `export.sh` | Copies the `.xex` files the console needs to `build/m79/` in the checkout |
| `inv_s2.sh`, `link_s2.sh`, `inv_run_s2.sh` | The 71-case inventory: syntax only, compiled and linked, and the runner that writes `inventory.txt`, `link-inventory.txt` and `c++config.h` |
| `cfg.sh` | Greps `c++config.h`, libstdc++'s `config.h` and `config.log` for the macros the step cares about |

Call WSL from PowerShell with a script file, not an inline `bash -c '...'`: PowerShell strips the inner double quotes and
turns `\|` into a pipe. Git Bash rewrites absolute paths in `wsl.exe` arguments.
