#!/bin/sh
# make-deb.sh OUT: a V\OS package of the programs in OUT.
set -e
cd "$(dirname "$0")/.."
out=$1
version=$(cat VERSION)-1
root=$out/deb

rm -rf "$root"
mkdir -p "$root/DEBIAN" "$root/system/apps/ControlEditor" \
	"$root/system/data/deskbar/menu/Applications" "$root/usr/share/doc/controleditor"
cp "$out/ControlEditor" "$out/ControlEditorLook" "$root/system/apps/ControlEditor/"
strip "$root/system/apps/ControlEditor/"*
# strip drops the resources (icon, signature): put them back
xres -o "$root/system/apps/ControlEditor/ControlEditor" "$out/ControlEditor.rsrc"
ln -s ../../../../apps/ControlEditor/ControlEditor \
	"$root/system/data/deskbar/menu/Applications/ControlEditor"
cp README.md LICENSE "$root/usr/share/doc/controleditor/"

# same range as the other V\OS packages: the look follows libbe's private class
cat > "$root/DEBIAN/control" <<EOF
Package: controleditor
Version: $version
Architecture: $(dpkg --print-architecture)
Maintainer: ablyssx74 <noreply@users.noreply.github.com>
Depends: vos (>= 0.7.0+git250), vos (<< 0.8~), libstdc++6
Section: x11
Priority: optional
Description: Design your own control look, for Vitruvian
 Edit the colors, shapes, marks and animations of the controls and apply them
 to the system. Press Revert in ControlEditor before uninstalling it.
EOF
chmod -R u=rwX,go=rX "$root"
dpkg-deb --root-owner-group -Zxz --build "$root" "$out/controleditor_${version}_$(dpkg --print-architecture).deb" >/dev/null
rm -rf "$root"
ls "$out"/controleditor_*.deb
