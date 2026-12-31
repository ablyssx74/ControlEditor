#!/bin/sh
# make-hpkg.sh OUT: package the programs in OUT, on the OS they were built on.
# The look subclasses a private class, so a package is only for that OS and,
# through "requires", not for an older one.
set -e
cd "$(dirname "$0")/.."
out=$1
version=$(cat VERSION)-1
system=$(basename /boot/system/packages/haiku-r*.hpkg)
system=${system#haiku-}
system=${system%-*-*.hpkg}	# r1~beta6_hrev60531
arch=$(getarch)
# any update of a release branch (hrev59866_79, _105) has the same interfaces: ask for the branch
case $system in
	*hrev*_[0-9][0-9][0-9][0-9]*) ;;
	*hrev*_*) system=${system%_*} ;;
esac
# RenkuOS (revisions like hrev60072_4859) gets a package of its own name, so both fit in one release.
# (Haiku release branches have short suffixes, Beta 6 is hrev59866_79.)
name=controleditor
replaces=
case $system in
	*hrev*_[0-9][0-9][0-9][0-9]*)
		name=controleditor_renku
		replaces='replaces { controleditor }'
		;;
esac

rm -rf "$out/hpkg"
mkdir -p "$out/hpkg/apps/ControlEditor" "$out/hpkg/data/deskbar/menu/Applications" \
	"$out/hpkg/documentation/packages/controleditor"
cp "$out/ControlEditor" "$out/ControlEditorLook" "$out/hpkg/apps/ControlEditor/"
strip "$out/hpkg/apps/ControlEditor/"*
# strip drops the resources (icon, signature): put them back
xres -o "$out/hpkg/apps/ControlEditor/ControlEditor" "$out/ControlEditor.rsrc"
mimeset -f "$out/hpkg/apps/ControlEditor/ControlEditor"
ln -s ../../../../apps/ControlEditor/ControlEditor \
	"$out/hpkg/data/deskbar/menu/Applications/ControlEditor"
cp README.md LICENSE "$out/hpkg/documentation/packages/controleditor/"

cat > "$out/hpkg/.PackageInfo" <<EOF
name $name
version $version
architecture $arch
summary "Design your own control look"
description "Edit the colors, shapes, marks and animations of the controls and apply them
to the system. Press Revert in ControlEditor before uninstalling it."
packager "ablyssx74 <noreply@users.noreply.github.com>"
vendor "ablyssx74"
licenses { "MIT" }
copyrights { "2026 ablyssx74" }
provides { $name = $version }
$replaces
requires { haiku >= $system }
EOF
package create -q -C "$out/hpkg" "$out/$name-$version-$arch.hpkg"
rm -rf "$out/hpkg"
echo "$out/$name-$version-$arch.hpkg (haiku >= $system)"
