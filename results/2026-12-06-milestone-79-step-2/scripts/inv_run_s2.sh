S=/mnt/c/Users/olive/AppData/Local/Temp/claude/s/633423567914/scratchpad
D=/mnt/c/Code/xbox360_games/tools/xsdk/results/2026-12-06-milestone-79-step-2
mkdir -p $D
{ echo "# Each C++17 to C++23 library feature compiled alone with the rebuilt toolchain (g++ -std=<c++17|20|23> -fsyntax-only)."
  echo "# Syntax level only. The same 71 cases as results/2026-12-06-milestone-79-step-1/inventory.txt."
  bash $S/inv_s2.sh 2>&1; } > $D/inventory.txt
{ echo "# The same cases compiled and linked against build/libxsdk.a of the rebuilt toolchain and the step 2 SDK (nothing run)."
  bash $S/link_s2.sh 2>&1; } > $D/link-inventory.txt
cp /root/xsdk-gcc/powerpc-xsdk-elf/include/c++/15.3.0/powerpc-xsdk-elf/bits/c++config.h $D/c++config.h
echo "syntax:"; grep -c '^ok' $D/inventory.txt; grep '^FAIL' $D/inventory.txt | cut -c1-170
echo "link:"; grep -c '^links' $D/link-inventory.txt; grep -E '^(UNDEF|skip)' $D/link-inventory.txt | cut -c1-200; tail -2 $D/link-inventory.txt
