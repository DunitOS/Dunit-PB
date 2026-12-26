#!/bin/sh
# Native static build of the exact source list declared by upstream src/CMakeLists.txt.
# No source modifications; only static export, version and pkg-config headers
# generated using the corresponding upstream templates.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DESTDIR:?set DESTDIR}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
rev=eec0eeba6d31189fd828314576494566d539b1e3
url=https://github.com/commonmark/cmark.git
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/src" "$work/generated" "$work/obj"
if [ -n "${CMARK_SRC:-}" ]; then upstream=$CMARK_SRC; else git clone --no-checkout "$url" "$work/upstream"; upstream=$work/upstream; fi
[ "$(git -C "$upstream" rev-parse --verify "$rev^{commit}")" = "$rev" ]
git -C "$upstream" archive "$rev" | tar -xf - -C "$work/src"
sed -e 's/@PROJECT_VERSION_MAJOR@/0/g' -e 's/@PROJECT_VERSION_MINOR@/31/g' -e 's/@PROJECT_VERSION_PATCH@/2/g' \
 "$work/src/src/cmark_version.h.in" >"$work/generated/cmark_version.h"
# GenerateExportHeader emits empty export/no-export macros for static builds.
cat >"$work/generated/cmark_export.h" <<'HEADER'
#ifndef CMARK_EXPORT_H
#define CMARK_EXPORT_H
#define CMARK_EXPORT
#define CMARK_NO_EXPORT
#endif
HEADER
sed -e 's|@CMAKE_INSTALL_PREFIX@|/system|g' -e 's|@CMAKE_INSTALL_FULL_LIBDIR@|/system/lib|g' \
 -e 's|@CMAKE_INSTALL_FULL_INCLUDEDIR@|/system/include|g' -e 's/@PROJECT_VERSION@/0.31.2/g' \
 "$work/src/src/libcmark.pc.in" >"$work/generated/libcmark.pc"
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@"
WRAPPER
chmod 755 "$work/target-cc"
(
 cd "$work/src/src"
 for f in blocks buffer cmark cmark_ctype commonmark houdini_href_e houdini_html_e houdini_html_u html inlines iterator latex man node references render scanners utf8 xml ; do
   "$work/target-cc" -std=c99 -O2 -fPIC -fvisibility=hidden -DCMARK_STATIC_DEFINE \
    -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux \
    -I"$work/generated" -I. -c "$f.c" -o "$work/obj/$f.o"
 done
)
"$DUNIT_SYSROOT/bin/x86_64-dunit-ar" crD "$work/libcmark.a" "$work/obj/"*.o
"$work/target-cc" -std=c99 -O2 -DCMARK_STATIC_DEFINE -ffunction-sections -fdata-sections \
 -U__linux__ -U__linux -Ulinux -I"$work/generated" -I"$work/src/src" \
 -static -Wl,--gc-sections "$work/src/src/main.c" "$work/libcmark.a" -o "$work/cmark"
install -d "$DESTDIR/app" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/cmark"
install -m 755 "$work/cmark" "$DESTDIR/app/cmark"
install -m 644 "$work/libcmark.a" "$DESTDIR/system/lib/libcmark.a"
install -m 644 "$work/src/src/cmark.h" "$work/generated/cmark_version.h" "$work/generated/cmark_export.h" "$DESTDIR/system/include/"
install -m 644 "$work/generated/libcmark.pc" "$DESTDIR/system/lib/pkgconfig/libcmark.pc"
install -m 644 "$work/src/COPYING" "$DESTDIR/system/share/licenses/cmark/COPYING"
