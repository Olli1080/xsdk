set -uo pipefail
SRC=/mnt/c/Code/xbox360_games/tools/xsdk
DST=/root/m79x
mkdir -p $DST
find $DST -mindepth 1 -maxdepth 1 ! -name build -exec rm -rf {} +
tar -C "$SRC" --exclude=./build --exclude=./.git --exclude=./results --exclude=./xenos-toolchain/reference -cf - . | tar -C $DST -xf -
cd $DST
git init -q 2>/dev/null || true
TARGET=${1:-build/libxsdk.a}
make -j8 $TARGET 2>&1 | tail -${2:-40}
