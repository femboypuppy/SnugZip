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
cp "$root/packaging/linux/snugzip.desktop" "$root"/packaging/linux/dolphin-*.desktop "$root/packaging/linux/snugzip-nautilus.py" .
cp "$root/assets/logo.png" snugzip.png
# the translations of 7-Zip, and of the words that only SnugZip has
cp -R "$root/packaging/Lang" "$root/packaging/SnugLang" .
cd ..
tar --owner=0 --group=0 -czf "$root/dist/release/$name.tar.gz" "$name"

# the packages for Debian, Ubuntu and Fedora, if their tools are installed
sh "$root/packaging/linux/system.sh" "$dist/system" "$dist/$name/snugz" "$dist/$name/snugzip"
if command -v dpkg-deb > /dev/null; then
  cp -R "$dist/system" "$dist/deb"
  mkdir "$dist/deb/DEBIAN"
  cat > "$dist/deb/DEBIAN/control" <<END
Package: snugzip
Version: $version
Architecture: $(dpkg --print-architecture)
Maintainer: femboypuppy <femboypuppy@users.noreply.github.com>
Depends: libc6 (>= 2.35), libqt6widgets6 (>= 6.2), libqt6network6 (>= 6.2)
Recommends: poppler-utils, qt6-wayland
Suggests: ffmpeg, python3-nautilus
Section: utils
Priority: optional
Homepage: https://github.com/femboypuppy/SnugZip
Description: File archiver with the compression of 7-Zip and a Qt 6 window
 An unofficial fork of 7-Zip.
END
  dpkg-deb --root-owner-group --build "$dist/deb" "$root/dist/release/$name.deb" > /dev/null
fi
if command -v rpmbuild > /dev/null; then
  cat > "$dist/snugzip.spec" <<END
Name: snugzip
Version: $version
Release: 1
Summary: File archiver with the compression of 7-Zip and a Qt 6 window
License: LGPL-2.1-or-later AND BSD-2-Clause AND BSD-3-Clause AND LicenseRef-UnRAR
URL: https://github.com/femboypuppy/SnugZip
Recommends: poppler-utils
Suggests: ffmpeg nautilus-python
# the files are built and stripped already
%global debug_package %{nil}
%global __os_install_post %{nil}
%global _build_id_links none

%description
An unofficial fork of 7-Zip.

%install
cp -a "$dist/system/." %{buildroot}

%files
/usr/bin/snugz
/usr/bin/snugzip
/usr/share/applications/snugzip.desktop
/usr/share/kio/servicemenus/snugzip-extract.desktop
/usr/share/kio/servicemenus/snugzip-compress.desktop
/usr/share/nautilus-python/extensions/snugzip.py
/usr/share/icons/hicolor/256x256/apps/snugzip.png
/usr/share/licenses/snugzip
/usr/share/snugzip
END
  rpmbuild -bb --define "_topdir $dist/rpm" "$dist/snugzip.spec" > "$dist/rpm.log" 2>&1 || { tail -30 "$dist/rpm.log"; exit 1; }
  cp "$dist"/rpm/RPMS/*/*.rpm "$root/dist/release/$name.rpm"
fi
ls -l "$root/dist/release/$name".*
