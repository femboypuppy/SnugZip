#!/bin/bash
# Builds the command line program and the window for this computer, and makes the package for Linux.
# usage: tools/package_linux.sh     The window needs cmake and the development files of Qt 6
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
case $(uname -m) in
  x86_64) arch=x64 ;;
  aarch64) arch=arm64 ;;
  *) echo "not supported: $(uname -m)" >&2; exit 1 ;;
esac
version=$(sed -n 's/^#define SNUG_VERSION "\(.*\)"/\1/p' "$root/CPP/7zip/UI/SnugZip/SnugZip.h")
name="SnugZip-$version-linux-$arch"
dist="$root/dist/linux-$arch"
rm -rf "$dist"
mkdir -p "$dist/o" "$dist/$name" "$root/dist/release"

# -static-libstdc++: older Linux systems have an older library
make -C "$root/CPP/7zip/Bundles/Alone2" -j"$(nproc)" -f ../../cmpl_gcc.mak O="$dist/o" LDFLAGS_STATIC_3='-static-libstdc++ -static-libgcc' > "$dist/make.log" ||
  { tail -20 "$dist/make.log"; exit 1; }

# the window, and the test of how it uses the command line program
{ cmake -S "$root/CPP/7zip/UI/SnugZipQt" -B "$dist/qt" -DCMAKE_BUILD_TYPE=Release -DSNUGZ="$dist/o/7zz" &&
  cmake --build "$dist/qt" -j"$(nproc)"; } > "$dist/cmake.log" 2>&1 || { tail -30 "$dist/cmake.log"; exit 1; }
ctest --test-dir "$dist/qt" --output-on-failure

cd "$dist/$name"
install -s -m 755 "$dist/qt/snugzip" .
install -m 755 "$dist/o/7zz" snugz
install -m 755 "$root/packaging/linux/install.sh" .
cp "$root/LICENSE" License.txt
cp "$root/THIRD_PARTY_NOTICES.md" ThirdPartyNotices.txt
cp "$root/DOC/copying.txt" LGPL-2.1.txt
cp "$root/DOC/unRarLicense.txt" .
cp "$root/packaging/linux/snugzip.desktop" .
cp "$root/assets/logo.png" snugzip.png
cd ..
tar --owner=0 --group=0 -czf "$root/dist/release/$name.tar.gz" "$name"
ls -l "$root/dist/release/$name.tar.gz"
