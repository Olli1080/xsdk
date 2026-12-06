F=/root/xsdk-gcc/powerpc-xsdk-elf/include/c++/15.3.0/powerpc-xsdk-elf/bits/c++config.h
C=/root/xsdk-gcc-work/build/gcc/powerpc-xsdk-elf/libstdc++-v3/config.h
P='QUICK_EXIT|ALIGNED_ALLOC|TIMESPEC_GET|STATVFS|USE_UTIME|UCHAR|USE_C99_STDLIB|HAVE_MBSTATE'
echo "== c++config.h"; grep -nE "$P" $F
echo "== config.h"; grep -nE "$P" $C
echo "== config.log"; grep -nE "quick_exit|aligned_alloc" /root/xsdk-gcc-work/build/gcc/powerpc-xsdk-elf/libstdc++-v3/config.log | head -20
