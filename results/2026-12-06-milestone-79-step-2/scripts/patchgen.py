#!/usr/bin/env python3
"""Edits the unpacked toolchain sources for milestone 79 step 2 and writes new patch files.

Each patch is rebuilt as the old patch's blocks, with the blocks of the files edited here replaced by a diff of the
pristine file (from the source archive) against the edited one, and new blocks added for files not in the old patch.
"""
import difflib
import io
import os
import sys
import tarfile

SRC = '/root/xsdk-gcc-work/src'
OLD = '/mnt/c/Code/xbox360_games/tools/xsdk/tools/toolchain'
OUT = '/root/p79/out'
os.makedirs(OUT, exist_ok=True)


def edit(tree, path, old, new, marker):
    p = os.path.join(SRC, tree, path)
    s = open(p, encoding='utf-8').read()
    if marker in s:
        return
    assert s.count(old) == 1, (path, s.count(old), old[:60])
    open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))


# ---- binutils: a second flag bit, the SDK's ABI version
B = 'binutils-2.47'
edit(B, 'include/elf/ppc.h',
     "#define\tEF_PPC_XSDK\t\t0x00000100\n",
     "#define\tEF_PPC_XSDK\t\t0x00000100\n\n"
     "/* Xbox 360 SDK: built against the SDK's second ABI, which has a 64-bit off_t\n"
     "   and a mutex that holds its critical section.  Set with EF_PPC_XSDK by\n"
     "   -mxsdk; an object with the first bit and not this one is from before.  */\n"
     "#define\tEF_PPC_XSDK_ABI2\t0x00000200\n",
     'EF_PPC_XSDK_ABI2')
edit(B, 'gas/config/tc-ppc.c',
     "\tppc_flags |= EF_PPC_XSDK;",
     "\tppc_flags |= EF_PPC_XSDK | EF_PPC_XSDK_ABI2;",
     'EF_PPC_XSDK_ABI2')
edit(B, 'bfd/elf32-ppc.c',
     "\t  new_flags &= ~EF_PPC_XSDK;\n\t  old_flags &= ~EF_PPC_XSDK;\n\t}\n",
     "\t  new_flags &= ~(EF_PPC_XSDK | EF_PPC_XSDK_ABI2);\n"
     "\t  old_flags &= ~(EF_PPC_XSDK | EF_PPC_XSDK_ABI2);\n\t}\n"
     "\n"
     "      /* Xbox 360 SDK: the types and layouts the libraries share (off_t, FILE,\n"
     "\t pthread_mutex_t) changed once; an object built before reads them wrong.  */\n"
     "      if ((new_flags ^ old_flags) & EF_PPC_XSDK_ABI2)\n"
     "\t{\n"
     "\t  error = true;\n"
     "\t  if (new_flags & EF_PPC_XSDK_ABI2)\n"
     "\t    _bfd_error_handler\n"
     "\t      (_(\"%pB: built for the Xbox 360 SDK's second ABI (64-bit off_t), \"\n"
     "\t\t \"and modules before it for the first\"), ibfd);\n"
     "\t  else\n"
     "\t    _bfd_error_handler\n"
     "\t      (_(\"%pB: built for the Xbox 360 SDK's first ABI (32-bit off_t), \"\n"
     "\t\t \"which modules before it aren't; rebuild it with this toolchain\"),\n"
     "\t       ibfd);\n"
     "\t  new_flags &= ~EF_PPC_XSDK_ABI2;\n"
     "\t  old_flags &= ~EF_PPC_XSDK_ABI2;\n"
     "\t}\n",
     'EF_PPC_XSDK_ABI2')
edit(B, 'binutils/readelf.c',
     "\t    out = stpcpy (out, _(\", xsdk call\"));\n",
     "\t    out = stpcpy (out, _(\", xsdk call\"));\n\n"
     "\t  if (e_flags & EF_PPC_XSDK_ABI2)\n"
     "\t    out = stpcpy (out, _(\", xsdk abi 2\"));\n",
     'xsdk abi 2')

# ---- GCC: a real __clear_cache, and libstdc++ told what newlib's library has
G = 'gcc-15.3.0'
edit(G, 'gcc/config/rs6000/xsdk.h',
     "#undef ASM_SPEC\n",
     "/* libgcc's __clear_cache, which __builtin___clear_cache calls once this is\n"
     "   defined, makes stores to code visible to instruction fetch: write the data\n"
     "   cache lines back, wait, drop the instruction cache lines, wait, and\n"
     "   resynchronize the pipeline.  PowerPC Book II v2.01 section 1.8; the\n"
     "   console's cache lines are 128 bytes, and tests/probe_exec.c in the SDK\n"
     "   ran this sequence on the console.  Without it the builtin does\n"
     "   nothing.  */\n"
     "#define CLEAR_INSN_CACHE(BEG, END) \\\n"
     "  do \\\n"
     "    { \\\n"
     "      unsigned long __xsdk_first = (unsigned long) (BEG) & ~127UL; \\\n"
     "      unsigned long __xsdk_end = (unsigned long) (END); \\\n"
     "      unsigned long __xsdk_line; \\\n"
     "      for (__xsdk_line = __xsdk_first; __xsdk_line < __xsdk_end; \\\n"
     "\t   __xsdk_line += 128) \\\n"
     "\t__asm__ volatile (\"dcbst 0,%0\" : : \"r\" (__xsdk_line) : \"memory\"); \\\n"
     "      __asm__ volatile (\"sync\" : : : \"memory\"); \\\n"
     "      for (__xsdk_line = __xsdk_first; __xsdk_line < __xsdk_end; \\\n"
     "\t   __xsdk_line += 128) \\\n"
     "\t__asm__ volatile (\"icbi 0,%0\" : : \"r\" (__xsdk_line) : \"memory\"); \\\n"
     "      __asm__ volatile (\"sync\" : : : \"memory\"); \\\n"
     "      __asm__ volatile (\"isync\" : : : \"memory\"); \\\n"
     "    } \\\n"
     "  while (0)\n\n"
     "#undef ASM_SPEC\n",
     'CLEAR_INSN_CACHE')

XSDK_ARM_AC = (
    "      *-xsdk*)\n"
    "        # newlib's library has these and its headers declare them (the SDK's libc adds\n"
    "        # timespec_get, src/time.c), but this branch doesn't look for them.  uselocale and\n"
    "        # strerror_l stay off: the SDK has the \"C\" and \"C.UTF-8\" locales, and the C\n"
    "        # locale's decimal point is the one from_chars wants anyway.\n"
    "        AC_DEFINE(HAVE_ALIGNED_ALLOC)\n"
    "        AC_DEFINE(HAVE_AT_QUICK_EXIT)\n"
    "        AC_DEFINE(HAVE_QUICK_EXIT)\n"
    "        AC_DEFINE(HAVE_TIMESPEC_GET)\n"
    "        # F20: set a file's time through utime, which the sysroot's <utime.h> declares.\n"
    "        AC_DEFINE(_GLIBCXX_USE_UTIME)\n"
    "        ;;\n")
edit(G, 'libstdc++-v3/configure.ac',
     "        glibcxx_cv_mkdir=yes\n        ;;\n    esac\n  elif test \"x$with_headers\" != \"xno\"; then\n",
     "        glibcxx_cv_mkdir=yes\n        ;;\n" + XSDK_ARM_AC + "    esac\n  elif test \"x$with_headers\" != \"xno\"; then\n",
     '_GLIBCXX_USE_UTIME)\n        ;;')
arm = XSDK_ARM_AC.replace('AC_DEFINE(', '$as_echo "#define ').replace(')\n', ' 1" >>confdefs.h\n\n')
arm = (arm.replace('        # newlib', '        # newlib'))
# the comment lines kept as shell comments; the replaced lines are the AC_DEFINEs
lines = []
for l in XSDK_ARM_AC.splitlines():
    if l.strip().startswith('AC_DEFINE('):
        name = l.strip()[len('AC_DEFINE('):-1]
        lines.append('        $as_echo "#define %s 1" >>confdefs.h\n' % name)
    else:
        lines.append(l)
arm = '\n'.join(lines)
arm = arm.replace('>>confdefs.h\n        $as_echo', '>>confdefs.h\n\n        $as_echo').rstrip('\n') + '\n'
edit(G, 'libstdc++-v3/configure',
     "        glibcxx_cv_mkdir=yes\n        ;;\n    esac\n  elif test \"x$with_headers\" != \"xno\"; then\n",
     "        glibcxx_cv_mkdir=yes\n        ;;\n" + arm.replace('        ;;\n', '        ;;\n') + "    esac\n  elif test \"x$with_headers\" != \"xno\"; then\n",
     '      *-xsdk*)')

# ---- newlib: 64-bit off_t and fpos_t, a mutex that holds its critical section
N = 'newlib-4.6.0.20260123'
edit(N, 'newlib/libc/include/sys/_types.h',
     "#ifndef __machine_off_t_defined\ntypedef long _off_t;\n#endif",
     "#ifndef __machine_off_t_defined\n#ifdef __XSDK__\n/* The Xbox 360 SDK's off_t is 64 bits, as its file systems' sizes are.  */\ntypedef long long _off_t;\n#else\ntypedef long _off_t;\n#endif\n#endif",
     'The Xbox 360 SDK\'s off_t')
edit(N, 'newlib/libc/include/sys/_types.h',
     "#ifndef __machine_fpos_t_defined\ntypedef long _fpos_t;\t\t/* XXX must match off_t in <sys/types.h> */\n\t\t\t\t/* (and must be `long' for now) */\n#endif",
     "#ifndef __machine_fpos_t_defined\n#ifdef __XSDK__\ntypedef long long _fpos_t;\n#else\ntypedef long _fpos_t;\t\t/* XXX must match off_t in <sys/types.h> */\n\t\t\t\t/* (and must be `long' for now) */\n#endif\n#endif",
     'typedef long long _fpos_t;')
edit(N, 'newlib/libc/include/sys/_pthreadtypes.h',
     "#else /* !defined(__XMK__) */\ntypedef __uint32_t pthread_mutex_t;      /* identify a mutex */\n",
     "#else /* !defined(__XMK__) */\n#ifdef __XSDK__\n"
     "/* The Xbox 360 SDK's mutex holds its critical section: a state word and the\n"
     "   kernel's 28 bytes (src/pthread.c in the SDK).  All zeros is an unlocked\n"
     "   mutex, so PTHREAD_MUTEX_INITIALIZER needs no code, and a mutex that goes\n"
     "   away leaves nothing behind.  */\n"
     "typedef struct {\n  __uint32_t state;\n  __uint32_t section[7];\n} pthread_mutex_t;\n"
     "#else\n"
     "typedef __uint32_t pthread_mutex_t;      /* identify a mutex */\n#endif\n",
     'critical section: a state word')
edit(N, 'newlib/libc/include/sys/_pthreadtypes.h',
     "#define _PTHREAD_MUTEX_INITIALIZER ((pthread_mutex_t) 0xFFFFFFFF)\n",
     "#ifdef __XSDK__\n#define _PTHREAD_MUTEX_INITIALIZER { 0, { 0 } }\n#else\n#define _PTHREAD_MUTEX_INITIALIZER ((pthread_mutex_t) 0xFFFFFFFF)\n#endif\n",
     '{ 0, { 0 } }')


# ---- the patches
def archive(tree):
    for ext in ('.tar.xz', '.tar.gz'):
        p = os.path.join(SRC, tree + ext)
        if os.path.exists(p):
            return tarfile.open(p)
    raise SystemExit('no archive for ' + tree)


def pristine(tar, tree, path):
    try:
        return tar.extractfile(tree + '/' + path).read().decode('utf-8').splitlines(keepends=True)
    except KeyError:
        return []


def diff_block(tar, tree, path):
    old = pristine(tar, tree, path)
    new = open(os.path.join(SRC, tree, path), encoding='utf-8').read().splitlines(keepends=True)
    a = 'a/' + path if old else '/dev/null'
    d = list(difflib.unified_diff(old, new, a, 'b/' + path, n=3, lineterm='\n'))
    out = []
    for line in d:
        if not line.endswith('\n'):
            line += '\n\\ No newline at end of file\n'
        out.append(line)
    return ''.join(out)


def split_blocks(text):
    lines = text.splitlines(keepends=True)
    starts = [i for i in range(len(lines) - 1) if lines[i].startswith('--- ') and lines[i + 1].startswith('+++ ')]
    blocks = []
    for n, s in enumerate(starts):
        e = starts[n + 1] if n + 1 < len(starts) else len(lines)
        path = lines[s + 1][len('+++ b/'):].rstrip('\n')
        blocks.append((path, ''.join(lines[s:e])))
    return blocks


def rebuild(patch, tree, files):
    tar = archive(tree)
    text = open(os.path.join(OLD, patch), encoding='utf-8').read()
    blocks = dict()
    order = []
    for path, block in split_blocks(text):
        blocks[path] = block
        order.append(path)
    for path in files:
        if path not in blocks:
            order.append(path)
        blocks[path] = diff_block(tar, tree, path)
    open(os.path.join(OUT, patch), 'w', encoding='utf-8', newline='').write(''.join(blocks[p] for p in order))
    print(patch, len(order), 'files')


rebuild('binutils-xsdk.patch', B, ['include/elf/ppc.h', 'gas/config/tc-ppc.c', 'bfd/elf32-ppc.c', 'binutils/readelf.c'])
rebuild('gcc-xsdk.patch', G, ['gcc/config/rs6000/xsdk.h', 'libstdc++-v3/configure.ac', 'libstdc++-v3/configure'])
rebuild('newlib-xsdk.patch', N, ['newlib/libc/include/sys/_types.h', 'newlib/libc/include/sys/_pthreadtypes.h'])
