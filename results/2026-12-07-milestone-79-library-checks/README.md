# Milestone 79: the C++ library checks on the console (2026-12-07)

Run on the owner's RGH console through the XbStore client's tests screen (R3 on the list, A downloads and starts one;
the log comes back over UDP 7371). Titles: `library_check` (tests/library_check.cpp, tests/test_cpp_stdlib.cpp),
`xsdk_test`, `probe_thread_local` (tests/probe_thread_local.cpp), `probe_cpp_files` and `library_break`. Findings:
docs/scope/79-findings.md, F23 to F27.

| Log | What it shows |
|---|---|
| `library_check-1-first-run-pool-leak.log` | First run: every check passes but "a `synchronized_pool_resource` gives its heap back": 112 bytes stay |
| `library_check-2-shared_mutex-leaks-112-bytes.log` | The same checks per primitive: 1,000 `shared_mutex` leave the heap 112,000 bytes larger (14,376 to 126,376), the other primitives none (F23) |
| `library_check-3-after-rwlock-fix-57-of-57.log` | After the rwlock holds its state: 57 of 57 |
| `library_check-4-68-of-68.log` | After the `pthread_once` and key destructor order fixes, with the new async, `call_once`, key order and `thread_local` checks: 68 of 68 |
| `xsdk_test-776-passed-0-failed.log` | `xsdk_test` before the `pthread_once` and key order fixes: 776 passed, 0 failed, GPU tests included |
| `xsdk_test-crash-1-first-thread_local-thread.log`, `xsdk_test-crash-2-with-slot-count.log` | `xsdk_test` ends at the first thread that uses a `thread_local std::string`, twice; the second log has the slot count (60 free) and the steps that narrowed it (F25) |
| `thread_local-2-tail-of-run-with-9-crashes.log` | The end of `probe_thread_local` run 2 (96 permutations) with its summary: 86 ok, 1 failed (the test's own), 9 crashed, all `thread_local` objects with destructors at two or eight threads (F25) |
| `thread_local-3-key-order-fixed-95-of-96.log` | After newest-key-first destructors: 95 ok, 1 failed (the test made no key for one permutation), 0 crashed |
| `thread_local-4-96-of-96.log` | After the test's own fix: 96 of 96 |
| `library_check-5-console-clock-68-of-68.log`, `library_check-6-after-unlinkat-and-truncate-68-of-68.log` | 68 of 68 with the console's own clock in the gaps (the 1 to 2 s were the UDP log, F24), and again after the `unlinkat` and `truncate` fixes |
| `xsdk_test-786-passed-0-failed.log`, `...-worker-thread.log`, `...-after-unlinkat-and-truncate.log` | `xsdk_test` 786 of 0: before the status screen's clock, with its checks on a thread of their own, and after F26 and F27 |
| `cpp_files-1-remove_all-never-returns-128000-unlinkat.log` | `probe_cpp_files`: `remove_all` with a file open does not return in 5 s, `unlinkat` ran 128,000 times on it; the file can be moved while open (F27); `truncate` fails past 2 GiB where `ftruncate` doesn't |
| `cpp_files-2-remove_all-fixed-record-forms-low-word.log` | After `unlinkat` moves a held file: `remove_all` returns in 50 ms; `or.` of 0x90000000 gives CR0 8 and of 0x100000000 gives 2 (F26) |
| `cpp_files-3-remove_all-and-resize_file-fixed-1-failed.log` | After `truncate`'s fix: `resize_file` down to 2.25 GiB and up to 2.5 GiB pass; the one failure is the record-form check, which became a log line |

The per-process logs of `probe_thread_local` run 1 (73 permutations: 67 ok, 6 did not finish) and of the first
`library_check` run that stopped at "eight threads on one once_flag" were rotated off the server before they were copied.
What they showed is in F24 and F25: the `std::async` hang (permutations 62 and 63 of run 1) and the six that crashed or hung.

How to read a `probe_thread_local` log: every start prints "[k/N] name" and the result. A start that finds "running" in
the state file for the permutation before it prints "didn't finish, a crash or a hang" and marks it "crashed"; the end
prints one line per permutation and "N permutations: a ok, b failed, c crashed".

## The step 2 checks, each broken on purpose once

`tests/library_break.cpp` runs `xsdk_test`'s step 2 checks in six processes: unchanged, then built with one of
`tests/breaks/library_*.patch` each. Each file here is one run, its processes' logs in order.

| Log | What it shows |
|---|---|
| `library_breaks-1-race-and-noflush-not-caught.log` | `mutex_leak`, `timespec_get_zero` and `uchar_nolow` fail their check; `mutex_race` passed all 24 (the race check then ran its threads on one hardware thread, 100 rounds), and so did `noflush` |
| `library_breaks-2-race-check-without-a-time-limit-hangs.log` | With six placed threads and 20,000 rounds, the `mutex_race` build never comes back from the check: a critical section set up twice leaves a thread waiting |
| `library_breaks-3-race-caught-noflush-stops-the-title.log` | With a 3 s limit a round: `mutex_race` fails in round 0. `noflush` fails its check, then the title stops before its summary |
| `library_breaks-4-all-five-caught.log` | `noflush` moved to the end: all five fail their own check (`mutex_race` in round 30), the unchanged build 24 of 24; `noflush` stops the title again |
| `xsdk_test-786-passed-0-failed-with-timed-race-check.log` | `xsdk_test` 786 of 0 with the changed race check |
| `xsdk_test-786-passed-1-failed-record-form-fix-one-late-flip.log` | First run with the record-form fix (F26): the new check passes; one late flip on a first frame |
| `xsdk_test-787-passed-0-failed-record-form-fix.log` | The next run: 787 of 0 |
| `cpp_files-4-record-form-fix-0-failed.log` | `probe_cpp_files` with the new compiler and `truncate` back to `length_bytes < 0`: 0 failed, `truncate` to 2.25 GiB returns 0 |
| `library_check-7-after-record-form-fix-68-of-68.log` | `library_check` 68 of 68 with the new compiler |
| `library_breaks-5-record-forms-caught-noflush-crashes.log` | The breaks with the new compiler and `library_record_forms`: all fail their check; `noflush`, last, crashes the title, and was taken out of the test after this |

Why `noflush` stops the title is not established. It runs code that was written and not flushed, and the stop came only
in the runs where that check failed.

## Step 4: links, permissions and the temporary folder

Four checks more in tests/test_cpp_library.cpp, and a seventh break process, `library_filesystem`, which undoes
all three at once.

| Log | What it shows |
|---|---|
| `library_breaks-6-step-4-all-seven-as-wanted.log` | Unchanged build 29 of 29: `create_symlink` and `create_hard_link` give 134 (`ENOTSUP`), `read_symlink` of a file 22 (`EINVAL`), the write bit can't be dropped (`EPERM`), the temporary folder is `hdd:/.xsdk_tmp/58534456`. Each broken build fails its own checks, `library_filesystem` its three. That run's table marks it "more failed with it", which was the table's own mistake, fixed since |
| `xsdk_test-780-passed-11-failed-step-4-no-net-echo.log` | `xsdk_test` with the four checks passing (folder `5853444B`): 780 passed, 11 failed, all `net:` and `getifaddrs` checks that ran before `tools/net_echo.py` was started |
| `xsdk_test-791-passed-0-failed-step-4.log` | The next run, with the echo running from the start: 791 passed, 0 failed |

## Step 5: the console's time zone

The XbStore client, built once with this SDK, put the console's zone on its tests screen and sent it along with a
request to the test server. The log is those request lines. `std` and `dst` are the name, the extra bias and the change
as month.week.weekday-hour; `zone` is `current_zone()`'s name, offset and time, then newlib's time.

| Log | What it shows |
|---|---|
| `time-zone-unset-and-berlin.log` | No zone set: XAM answers 0 with zeros, `current_zone()` is `Etc/UTC`. Berlin set: answers 1 (standard time), bias -60, "WEST" from month 10, week 5, 3:00 and "WEDT", -60, from month 3, week 5, 2:00; `current_zone()` is `Europe/Berlin` at +01:00, and its time is newlib's and the console's |
| `library_breaks-7-step-5-zone-checks-32-of-32.log` | Unchanged build, Berlin set: 32 of 32. All 45 zones of the table keep their rule in libstdc++'s data, and `current_zone()` has `localtime`'s offsets, +1 h and +2 h |
| `library_breaks-8-step-5-all-eight-as-wanted.log` | The `library_zones` break fails its three checks (Berlin becomes `Etc/GMT-1`, `current_zone()` UTC), and its table has 0 of 8 variants not as wanted |

## Step 6 through CMake

| Log | What it shows |
|---|---|
| `stacktrace-4-built-by-cmake.log` | `make cmake_stacktrace` (tests/cmake_stacktrace, `-DXSDK_STACKTRACE=elf`): every frame of the title has function, file and line, in `main` and in a `std::thread`; the kernel's frame below has none. The first name took 544 ms and left 2.6 MB on the heap |

## The rest of the inventory

Checks added on 2026-12-07 for what the milestone's list names and nothing had run, and five in `probe_stacktrace`.

| Log | What it shows |
|---|---|
| `library_check-8-84-of-84.log` | `shared_timed_mutex`, the TAI, GPS and file clocks, `float32_t` and `float64_t`, a 128-byte interference size, and the `std::filesystem` operations not run before: 84 of 84 |
| `library_check-9-91-of-91.log` | `monotonic_buffer_resource`, `scoped_lock`, `stop_token`, `clamp`, `gcd`, `sample`, `numbers`, `flat_set`, `inout_ptr`, `to_underlying`, `unreachable`: 91 of 91 |
| `stacktrace-5-checks-by-cmake-5-of-5.log`, `stacktrace-6-checks-5-of-5.log` | `probe_stacktrace`'s checks, built by CMake and by make |
| `stacktrace-7-without-the-elf-3-fail-as-wanted.log` | The same title with no `.elf` beside it: the two address checks pass, the three on names and lines fail |

## The breaks under the library checks, and `xsdk_test` whole

| Log | What it shows |
|---|---|
| `stdlib_breaks-1-entropy-not-caught.log` | The table of the first run: as they are 123 of 123, the lock and file breaks fail their checks, and `getentropy` giving zeros fails none. libstdc++'s default `random_device` is newlib's `arc4random`, which `getentropy` only seeds |
| `xsdk_test-817-passed-0-failed.log` | `xsdk_test` with every check of the milestone to that point: 817 passed, 0 failed |
| `library_check-10-92-of-92.log` | With a check that draws from `random_device("getentropy")`: 92 of 92 |
| `stdlib_break_entropy-2-caught.log` | `getentropy` giving zeros again: that check fails, and only it (123 passed, 1 failed) |
