set -u
bash /mnt/c/Users/olive/AppData/Local/Temp/claude/s/633423567914/scratchpad/sync_build.sh build/xsdk_test.xex 3 | grep -v "^xenia_scan"
cd /root/m79x
for name in library_mutex_leak; do
	echo "== break $name"
	if ! patch -p1 --forward --quiet < tests/breaks/$name.patch; then echo "PATCH FAILED $name"; continue; fi
	make -j8 BUILD=build/breaks/$name build/breaks/$name/xsdk_test.xex > /tmp/brk_$name.log 2>&1
	echo "make exit $?  warnings: $(grep -c 'warning:' /tmp/brk_$name.log)  errors: $(grep -c 'error' /tmp/brk_$name.log)"
	patch -p1 -R --quiet < tests/breaks/$name.patch
	cp build/breaks/$name/xsdk_test.xex build/breaks/xsdk_test_$name.xex 2>/dev/null && ls -l build/breaks/xsdk_test_$name.xex | awk '{print $5, $9}'
done
echo "== tree restored: $(git -C /root/m79x status --short 2>/dev/null | wc -l) entries (git init'd copy; informational)"
