#!/bin/bash
# Puts PKGBUILD into the AUR. Run it on Arch Linux, after the release is on GitHub.
# It needs an AUR account with your SSH key, and: sudo pacman -S --needed base-devel git pacman-contrib
set -euo pipefail
here=$(dirname "$(readlink -f "$0")")
tmp=$(mktemp -d)
git clone ssh://aur@aur.archlinux.org/snugzip.git "$tmp/snugzip"
cp "$here/PKGBUILD" "$tmp/snugzip/"
cd "$tmp/snugzip"
updpkgsums
# builds and tests the package before anything is published
makepkg --syncdeps --cleanbuild --force
makepkg --printsrcinfo > .SRCINFO
git add PKGBUILD .SRCINFO
git commit -m "SnugZip $(sed -n 's/^pkgver=//p' PKGBUILD)"
# the AUR takes only the branch "master"
git push origin HEAD:master
echo 'Published: https://aur.archlinux.org/packages/snugzip'
