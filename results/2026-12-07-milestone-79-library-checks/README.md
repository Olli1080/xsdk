# Milestone 79: the C++ library checks on the console (2026-12-07)

Run on the owner's RGH console through the XbStore client's tests screen (R3 on the list, A downloads and starts one;
the log comes back over UDP 7371). Titles: `library_check` (tests/library_check.cpp, tests/test_cpp_stdlib.cpp),
`xsdk_test` and `probe_thread_local` (tests/probe_thread_local.cpp). Findings: docs/scope/79-findings.md, F23 to F25.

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

The per-process logs of `probe_thread_local` run 1 (73 permutations: 67 ok, 6 did not finish) and of the first
`library_check` run that stopped at "eight threads on one once_flag" were rotated off the server before they were copied.
What they showed is in F24 and F25: the `std::async` hang (permutations 62 and 63 of run 1) and the six that crashed or hung.

How to read a `probe_thread_local` log: every start prints "[k/N] name" and the result. A start that finds "running" in
the state file for the permutation before it prints "didn't finish, a crash or a hang" and marks it "crashed"; the end
prints one line per permutation and "N permutations: a ok, b failed, c crashed".

Not run: `probe_cpp_files` ("fstream and filesystem past 2 GiB"), the five `break_*` variants of `xsdk_test`, and `xsdk_test`
itself since the three `pthread.c` fixes.
