D=/mnt/c/Code/xbox360_games/tools/xsdk/build/m79
mkdir -p $D/breaks
cp /root/m79x/build/xsdk_test.xex /root/m79x/build/probe_large_file.xex $D/
cp /root/m79x/build/breaks/xsdk_test_library_*.xex $D/breaks/
ls -l $D $D/breaks | awk '{print $5, $9}'
