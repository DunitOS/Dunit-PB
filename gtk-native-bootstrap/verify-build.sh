#!/bin/sh
# Compile the candidate only; not a GTK or native runtime qualification.
set -eu
: "${DUNIT_NATIVE_CC:?set native Dunit compiler wrapper}"
: "${DUNIT_CAIRO_INCLUDE:?set native Cairo include directory}"
: "${OUT:?set output object pathname}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
bridge="$here/../qtgui/qpa/modal/plugin"
sha=125ebfc5c434484937f70461384faf74b83ae29dcea14e37a13c73fef73a1a90
printf '%s  %s\n' "$sha" "$bridge/dunit_qpa_private.h" | sha256sum -c -
"$DUNIT_NATIVE_CC" -std=c11 -O2 -Wall -Wextra -Werror -I"$DUNIT_CAIRO_INCLUDE" -I"$bridge" -c "$here/native_raster.c" -o "$OUT"
readelf -h "$OUT" | grep -E 'Type:.*REL|Machine:.*X86-64'
