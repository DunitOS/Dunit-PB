#!/bin/sh
# Minimal, single-thread FFmpeg library/ffprobe build. Not ffmpeg or playback.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(realpath "$DESTDIR")
export DUNIT_SYSROOT DUNIT_NATIVE_CC
work=$(mktemp -d)
DUNIT_FFMPEG_BUILD_ROOT=$work
export DUNIT_FFMPEG_BUILD_ROOT
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
archive=${FFMPEG_SOURCE_ARCHIVE:-$work/ffmpeg-9.1.tar.xz}
if [ -z "${FFMPEG_SOURCE_ARCHIVE:-}" ]; then
  curl -fsSL --retry 2 -o "$archive" https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
fi
printf '%s  %s\n' 1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433 "$archive" | sha256sum -c -
mkdir "$work/src"
tar -xJf "$archive" -C "$work/src" --strip-components=1
cat >"$work/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" -U__linux__ -U__linux -Ulinux "-ffile-prefix-map=$DUNIT_FFMPEG_BUILD_ROOT=/dunit-build/ffmpeg" "$@"
WRAPPER
cat >"$work/target-ar" <<'WRAPPER'
#!/bin/sh
exec "$DUNIT_SYSROOT/bin/x86_64-dunit-ar" "$@"
WRAPPER
cat >"$work/target-strip" <<'WRAPPER'
#!/bin/sh
exec "$DUNIT_SYSROOT/bin/x86_64-dunit-strip" "$@"
WRAPPER
chmod 755 "$work/target-cc" "$work/target-ar" "$work/target-strip"
(cd "$work/src"; ./configure --target-os=none --arch=x86_64 --enable-cross-compile --cc=../target-cc --ar=../target-ar --ranlib=ranlib --nm=nm --strip=../target-strip --disable-autodetect --disable-network --disable-devices --disable-asm --disable-pthreads --disable-ffmpeg --disable-ffplay --disable-doc --disable-everything --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --enable-avformat --enable-avcodec --enable-avutil --enable-ffprobe --enable-protocol=file --enable-demuxer=wav --enable-decoder=pcm_s16le --disable-shared --enable-static --extra-cflags=-O2 --prefix=/system; make -j"${JOBS:-2}" ffprobe)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/ffmpeg"
install -m755 "$work/src/ffprobe" "$DESTDIR/app/ffprobe"
install -m644 "$work/src/COPYING.LGPLv2.1" "$DESTDIR/system/share/licenses/ffmpeg/"
# Retain the exact selected configure features; the libraries are intentionally
# not exported for general multithreaded SDK clients in this profile.
install -m644 "$work/src/config.h" "$work/src/config_components.h" "$DESTDIR/system/share/licenses/ffmpeg/"
