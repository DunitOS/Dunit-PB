#!/bin/sh
# Native explicit in-memory font configuration and matching profile.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DUNIT_FONT_DEPS:?set DUNIT_FONT_DEPS to merged qualified FreeType/zlib/Expat DESTDIR}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DUNIT_FONT_DEPS=$(CDPATH= cd -- "$DUNIT_FONT_DEPS" && pwd)
DESTDIR=$(realpath -m "$DESTDIR")
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_NATIVE_CC" ]
(cd "$DUNIT_FONT_DEPS"; sha256sum -c - <<'DEPS'
918d74e5c65a700df492628c8b9c7c2a535b6b3166801ca62b232a3292383806  system/lib/libfreetype.a
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
1e8028d455a85db4dd19b2019a721d56409f802c2223e78ab5199c22f8b33397  system/include/freetype2/ft2build.h
7a343a0240598631b53adea94284d376979f42cf215e6ad7cfe932d96762497b  system/include/freetype2/freetype/freetype.h
6d603cf93792ded201785e32aa113ed175251a61725acf11af7887025aa44413  system/lib/pkgconfig/freetype2.pc
19efb0a412bc821426b6e50e94f5a2001011aa7c0ddce9b9fb3aa2ff717f4794  system/lib/pkgconfig/zlib.pc
d44cdaa6a46f52c626b8252d8d0e1883af84c536a2de2019123135253fe0ad9d  system/lib/libexpat.a
8dfdb5b7d0392391e74cd9cdb74455fcbebfdcfa75c5d7c6ac59fb5855af31fe  system/include/expat.h
24bed28e7cbc1cbc5f1cda6b918b978f252495c12ddf83fd792c9d6e67bc7119  system/include/expat_external.h
31cb41389187a31677e3490b32861578164ec7a45b20e3038dd510fc66d8c812  system/include/expat_config.h
212636a5bd051ec7f9867fef292cdd778de8e56dc105a83917b0d346b39b9cc0  system/lib/pkgconfig/expat.pc
DEPS
)
export CC="$DUNIT_NATIVE_CC" PKG_CONFIG_PATH=
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
mkdir "$work/fontconfig-2.19.0" "$work/install"
sha=726aa8ef573c08ae3a721ed537dea45070bd23f531b369a5b65034f4e3553227
url=https://gitlab.freedesktop.org/api/v4/projects/890/packages/generic/fontconfig/2.19.0/fontconfig-2.19.0.tar.xz
if [ -n "${FONTCONFIG_SRC:-}" ]; then
    cp -- "$FONTCONFIG_SRC" "$work/source.tar.xz"
else
    curl --proto '=https' -fL "$url" -o "$work/source.tar.xz"
fi
printf '%s  %s\n' "$sha" "$work/source.tar.xz" | sha256sum -c -
tar -xJf "$work/source.tar.xz" --strip-components=1 -C "$work/fontconfig-2.19.0"
cat > "$work/cross.ini" <<CROSS
[binaries]
c = '$DUNIT_SYSROOT/bin/dunit-cc'
ar = 'ar'
strip = 'strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
pkg_config_libdir = '$DUNIT_FONT_DEPS/system/lib/pkgconfig'
sys_root = '$DUNIT_FONT_DEPS'
CROSS
meson setup "$work/build" "$work/fontconfig-2.19.0" --cross-file "$work/cross.ini" \
    --wrap-mode=nofallback --prefix=/system --libdir=lib --buildtype=release --default-library=static \
    -Dtests=disabled -Dtests-external-fonts=disabled -Ddoc=disabled -Dnls=disabled \
    -Dtools=disabled -Dcache-build=disabled -Dfontations=disabled -Dfreetype=enabled \
    -Dxml-backend=expat -Dwoff=disabled -Dwoff2=disabled -Diconv=disabled
meson compile -C "$work/build" -j "${JOBS:-2}"
DESTDIR="$work/install" meson install -C "$work/build" --no-rebuild
# Do not install unqualified default configuration, symlinks, cache or CLI.
install -d "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include/fontconfig" "$DESTDIR/system/share/licenses/fontconfig"
install -m 644 "$work/install/system/lib/libfontconfig.a" "$DESTDIR/system/lib/"
install -m 644 "$work/install/system/lib/pkgconfig/fontconfig.pc" "$DESTDIR/system/lib/pkgconfig/"
install -m 644 "$work/install/system/include/fontconfig/"*.h "$DESTDIR/system/include/fontconfig/"
install -m 644 "$work/fontconfig-2.19.0/COPYING" "$DESTDIR/system/share/licenses/fontconfig/COPYING"
