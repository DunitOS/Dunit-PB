#!/bin/sh
set -eu
: "${GST_WORK:?}" "${DUNIT_DEPS:?}" "${DUNIT_SYSROOT:?}" "${DUNIT_BUILTINS:?}" "${DUNIT_NATIVE_CC:?}" "${OUT:?}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export CC="$GST_WORK/native-cc" DUNIT_NATIVE_CC DUNIT_BUILTINS
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$DUNIT_DEPS/system/lib/pkgconfig" PKG_CONFIG_SYSROOT_DIR="$DUNIT_DEPS"
lib="$GST_WORK/build"
mkdir -p "$OUT"
"$DUNIT_SYSROOT/bin/dunit-cc" -std=gnu11 -O2 -U__linux__ -U__linux -Ulinux -D__dunit__ -DGST_STATIC_COMPILATION \
  -I"$GST_WORK/compiler-include" -I"$GST_WORK/src" -I"$lib" $(pkg-config --cflags gobject-2.0) "$here/pipeline.c" \
  -Wl,--gc-sections,-Map="$OUT/pipeline.map" -Wl,--start-group \
  "$lib/plugins/elements/libgstcoreelements.a" "$lib/libs/gst/base/libgstbase-1.0.a" "$lib/gst/libgstreamer-1.0.a" \
  $(pkg-config --static --libs gmodule-no-export-2.0 gobject-2.0 gio-2.0) -Wl,--end-group -o "$OUT/gstpipe"
test -z "$(nm -u "$OUT/gstpipe")"
if readelf -lW "$OUT/gstpipe" | grep -Eq 'INTERP|GNU_STACK +[^ ]+ +[^ ]+ +[^ ]+ +[^ ]+ +[^ ]+ +RWE'; then exit 1; fi
if grep -E '^LOAD /usr/.*(\.a|\.o)$|^/usr/.*\.a\(' "$OUT/pipeline.map"; then echo 'host link input!' >&2; exit 1; fi
if nm "$OUT/gstpipe" | grep -Eq ' _priv_gst_plugin_loader_funcs$| gst_plugin_loader_spawn$'; then exit 1; fi
