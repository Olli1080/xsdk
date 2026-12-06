cd /root/m79x
make -j8 all >/tmp/all.log 2>&1
echo "make exit $?"
echo "lines with error: $(grep -ci 'error' /tmp/all.log)"
grep -n 'warning:' /tmp/all.log | head -5
echo "xex files: $(ls build/*.xex | wc -l)"
ls -l build/xsdk_test.xex build/probe_large_file.xex
