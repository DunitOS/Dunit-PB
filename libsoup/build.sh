#!/bin/sh
# Compile-only candidate. HTTPS is explicitly not qualified by this recipe.
set -eu
: "${DUNIT_TARGET_CC:?set exact native Clang target C wrapper}"
: "${DUNIT_TARGET_AR:?set native LLVM archiver}"
: "${DUNIT_TARGET_STRIP:?set a real target-compatible strip utility}"
: "${DUNIT_SOUP_DEPS:?set staged native dependency root}"
: "${DUNIT_HOST_GLIB_BIN:?set genuine host GLib code generator bin directory}"
: "${DESTDIR:?set install root}"
DUNIT_TARGET_CC=$(realpath "$DUNIT_TARGET_CC"); DUNIT_TARGET_AR=$(realpath "$DUNIT_TARGET_AR"); DUNIT_TARGET_STRIP=$(realpath "$DUNIT_TARGET_STRIP"); DUNIT_SOUP_DEPS=$(realpath "$DUNIT_SOUP_DEPS"); DESTDIR=$(realpath -m "$DESTDIR")
export PATH="$(realpath "$DUNIT_HOST_GLIB_BIN"):$PATH" PKG_CONFIG_PATH=
(cd "$DUNIT_SOUP_DEPS"; sha256sum -c - <<'DEPS'
04b66a99f6d4f766ade86a7e563ce0f8f0cc88e984278eee85c011594f42287a  system/lib/libgio-2.0.a
1781852ffdd8316e5cbb65e7d57aafc68432c6c9ed6ae3caa4c611d6e63a0425  system/lib/libglib-2.0.a
4bbaaedbfb4cdd11cebdf06dc6d934dc35dba4872559df7acd0986352260cf9d  system/lib/libgobject-2.0.a
b2ecd47370abebc7fbfbcbb0f0e2ffa643a03f289de0a23e80f9d997d0da5f3b  system/lib/libgmodule-2.0.a
f997391d598dfbf3bf3b8464d3a2879ad15267e6b7ce328f1f9f3a52ef5290a3  system/lib/libnghttp2.a
12f48dd58e6c5097bfea49a0710cdaad50a5e18f1183d1c104da5e988364d1ac  system/lib/libsqlite3.a
ce84096c418657b1054badecca66df9a75dd17f33da5970a56b3abb92c5f97c6  system/lib/libpsl.a
e9fd25d386bf5929e41076b7e785b2c53000846483c141fc69eec1dd7364f435  system/lib/libicuuc.a
0fb30f9583288c3e7bffd06e945f840fdfa3b3f41139bc6b8b2c0cac369beac9  system/lib/libicudata.a
16eb40b0363fbf80da187a3a8b937e664e88a0ec345ec73c38612c8689828209  system/lib/libz.a
DEPS
)
w=$(mktemp -d); trap 'rm -rf -- "$w"' EXIT HUP INT TERM
archive="$w/libsoup-3.8.2.tar.xz"
if [ -n "${LIBSOUP_SRC:-}" ]; then cp "$LIBSOUP_SRC" "$archive"; else curl --proto '=https' -fL 'https://download.gnome.org/sources/libsoup/3.8/libsoup-3.8.2.tar.xz' -o "$archive"; fi
printf '9e15633566bf262f052a7cd5b873538df83477b966ac5c7ca9705b2d0bad9570  %s\n' "$archive" | sha256sum -c -
tar xf "$archive" -C "$w"
cat > "$w/cross.ini" <<CROSS
[binaries]
c = '$DUNIT_TARGET_CC'
ar = '$DUNIT_TARGET_AR'
strip = '$DUNIT_TARGET_STRIP'
pkg-config = '/usr/bin/pkg-config'
[host_machine]
system = 'dunit'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
[properties]
needs_exe_wrapper = true
sys_root = '$DUNIT_SOUP_DEPS'
pkg_config_libdir = '$DUNIT_SOUP_DEPS/system/lib/pkgconfig'
CROSS
# Upstream documents this switch specifically for package compilation when
# a separate GIO TLS implementation is not yet runnable. It cannot certify TLS.
meson setup "$w/build" "$w/libsoup-3.8.2" --cross-file "$w/cross.ini" --prefix=/system --default-library=static -Dprefer_static=true -Dtls_check=false -Dtests=false -Dintrospection=disabled -Dvapi=disabled -Ddocs=disabled -Dgssapi=disabled -Dntlm=disabled -Dbrotli=disabled -Dzstd=disabled -Dautobahn=disabled -Dsysprof=disabled -Dpkcs11_tests=disabled --wrap-mode=nodownload
ninja -C "$w/build" -j"${JOBS:-2}" libsoup/libsoup-3.0.a
meson install -C "$w/build" --no-rebuild --destdir "$DESTDIR"
install -d "$DESTDIR/system/share/licenses/libsoup"
install -m 644 "$w/libsoup-3.8.2/COPYING" "$DESTDIR/system/share/licenses/libsoup/"
