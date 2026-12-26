#!/bin/sh
# Original upstream jq and libjq, local-only JSON profile without regex.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT to the native Dunit musl SDK}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC to DunitOS tools/dunit-native-cc}"
: "${DESTDIR:?set DESTDIR to an isolated package staging root}"
version=1.8.2
sha=71b8d6e8f5fe81f6c6d0d110e3892251f6ce76ed095abd315e26e6e1193af3af
url=https://github.com/jqlang/jq/releases/download/jq-$version/jq-$version.tar.gz
DUNIT_SYSROOT=$(CDPATH= cd -- "$DUNIT_SYSROOT" && pwd)
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
mkdir -p "$DESTDIR"; DESTDIR=$(CDPATH= cd -- "$DESTDIR" && pwd)
DUNIT_HOST_CC=${DUNIT_HOST_CC:-cc}
export DUNIT_SYSROOT DUNIT_NATIVE_CC DUNIT_HOST_CC
[ -x "$DUNIT_SYSROOT/bin/dunit-cc" ] && [ -x "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" ] && [ -x "$DUNIT_NATIVE_CC" ]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=$work/jq-$version.tar.gz
if [ -n "${JQ_SOURCE_ARCHIVE:-}" ]; then
    cp -- "$JQ_SOURCE_ARCHIVE" "$archive"
else
    curl --fail --location --proto '=https' --tlsv1.2 "$url" -o "$archive"
fi
printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --strict
tar -xzf "$archive" -C "$work"
cd "$work/jq-$version"
# jq exposes configure options in its binary; use stable relative wrapper
# names, never embed random build paths or host SDK locations in those options.
cat > target-cc <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" "$@" -x none
WRAPPER
cat > target-ar <<'WRAPPER'
#!/bin/sh
exec "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" "$@"
WRAPPER
chmod 755 target-cc target-ar
# GNU config.sub does not know Dunit: the musl cross tuple selects the normal
# POSIX source branch. Actual feature probes compile/link with the Dunit SDK;
# configure never runs target ELFs. Use released parser/lexer and decNumber.
CC=./target-cc AR=./target-ar RANLIB=ranlib \
 CFLAGS='-O2 -ffunction-sections -fdata-sections -U__linux__ -U__linux -Ulinux' \
 LDFLAGS='-static -Wl,--gc-sections' \
 ./configure --build="$(sh config/config.guess)" --host=x86_64-pc-linux-musl --prefix=/system \
 --enable-static --disable-shared --enable-all-static --disable-docs --disable-maintainer-mode --without-oniguruma
make -j"${JOBS:-2}" src/builtin.inc src/config_opts.inc src/version.h
make -j"${JOBS:-2}" jq libjq.la
install -d "$DESTDIR/app" "$DESTDIR/system/lib/pkgconfig" "$DESTDIR/system/include" "$DESTDIR/system/share/licenses/jq"
install -m 755 jq "$DESTDIR/app/jq"
install -m 644 .libs/libjq.a "$DESTDIR/system/lib/libjq.a"
install -m 644 src/jq.h src/jv.h "$DESTDIR/system/include/"
# The upstream static library actually links libm; advertise that private
# native libc dependency for pkg-config --static, not a Linux library path.
cat libjq.pc > "$DESTDIR/system/lib/pkgconfig/libjq.pc"
printf '\nLibs.private: -lm\n' >> "$DESTDIR/system/lib/pkgconfig/libjq.pc"
install -m 644 COPYING "$DESTDIR/system/share/licenses/jq/COPYING"
