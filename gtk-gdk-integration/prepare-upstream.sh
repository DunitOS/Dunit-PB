#!/bin/sh
# Source-only experimental GDK raster port. Does not install a GTK package.
set -eu
: "${GTK_SRC:?set exact GTK 4.24.2 upstream tar.xz}"
: "${OUT:?set a new GTK source output directory}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
base=$(realpath "$here/../gtk-native-bootstrap")
bridge="$here/../qtgui/qpa/modal/plugin/dunit_qpa_private.h"
printf '%s  %s\n' 05561abc25d1b1400136bf79ab68830cb4b053d1922ae97e551b3f19755bf3cb "$GTK_SRC" | sha256sum -c -
printf '%s  %s\n' 125ebfc5c434484937f70461384faf74b83ae29dcea14e37a13c73fef73a1a90 "$bridge" | sha256sum -c -
[ ! -e "$OUT" ] && mkdir -p "$OUT"
tar -xJf "$GTK_SRC" --strip-components=1 -C "$OUT"
(cd "$OUT" && patch -p1 < "$here/gtk-4.24.2-dunit-raster.patch")
cp "$base/native_raster.c" "$base/native_raster.h" "$bridge" "$OUT/gdk/dunit/"
