#!/usr/bin/env python3
"""Writes the milestone 79 step 2 break patches into tests/breaks/ (a/ b/ headers, -p1 from the xsdk root)."""
import difflib
import os
import sys

ROOT = sys.argv[1]


def read(path):
    return open(os.path.join(ROOT, path), encoding='utf-8', newline='').read()


def patch(name, path, old, new):
    text = read(path)
    assert text.count(old) == 1, (name, text.count(old))
    broken = text.replace(old, new)
    diff = difflib.unified_diff(text.splitlines(keepends=True), broken.splitlines(keepends=True),
                                'a/' + path, 'b/' + path, n=3)
    open(os.path.join(ROOT, 'tests', 'breaks', name + '.patch'), 'w', encoding='utf-8', newline='').write(''.join(diff))
    print(name)


patch('library_mutex_leak', 'src/pthread.c',
      "\t\t\tRtlInitializeCriticalSection(&mutex->section);\n",
      "\t\t\tRtlInitializeCriticalSection(&mutex->section);\n"
      "\t\t\t// Broken on purpose: a block per mutex, never freed, as the mutex was before milestone 79.\n"
      "\t\t\tstatic void *volatile leaked;\n"
      "\t\t\tleaked = malloc(sizeof(RTL_CRITICAL_SECTION));\n"
      "\t\t\t(void)leaked;\n")

patch('library_mutex_race', 'src/pthread.c',
      "\t\tif (state == MUTEX_FREE &&\n"
      "\t\t\t__atomic_compare_exchange_n(\n"
      "\t\t\t\t&mutex->state, &state, MUTEX_INITIALIZING, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) {\n",
      "\t\t// Broken on purpose: no thread claims the set-up, so every thread that finds the mutex free sets it up,\n"
      "\t\t// including over a critical section another already holds.\n"
      "\t\tif (state == MUTEX_FREE) {\n")

patch('library_timespec_get_zero', 'src/time.c',
      "\treturn base == TIME_UTC && clock_gettime(CLOCK_REALTIME, time) == 0 ? base : 0;\n",
      "\t// Broken on purpose: the base is reported and the time is the epoch.\n"
      "\tif (base != TIME_UTC)\n"
      "\t\treturn 0;\n"
      "\ttime->tv_sec = 0;\n"
      "\ttime->tv_nsec = 0;\n"
      "\treturn base;\n")

patch('library_uchar_nolow', 'src/uchar.c',
      "\t\tstate->__count = LOW_SURROGATE_WAITS;\n\t\tstate->__value.__wch = (wint_t)(LOW_SURROGATE_FIRST + (offset & 0x3FF));\n",
      "\t\t// Broken on purpose: the low surrogate is never kept for the next call.\n"
      "\t\tstate->__count = 0;\n\t\tstate->__value.__wch = (wint_t)(LOW_SURROGATE_FIRST + (offset & 0x3FF));\n")

patch('library_noflush', 'tests/test_cpp_library.cpp',
      "namespace fs = std::filesystem;\n",
      "namespace fs = std::filesystem;\n\n"
      "// Broken on purpose: the flushes do nothing. Rewritten code may still run the new instructions on the console, as\n"
      "// the milestone 55 probe saw (results/2026-10-20-milestone-55/); toolchain's build.sh checks the compiled sequence.\n"
      "#define __builtin___clear_cache(first, last) ((void)(first), (void)(last))\n")
