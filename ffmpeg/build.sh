#!/bin/sh
# Native threaded local WAV/PCM FFmpeg and ffprobe profile. No playback/network.
set -eu
: "${DUNIT_SYSROOT:?set DUNIT_SYSROOT}"
: "${DUNIT_NATIVE_CC:?set DUNIT_NATIVE_CC}"
: "${DESTDIR:?set DESTDIR}"
DUNIT_SYSROOT=$(realpath "$DUNIT_SYSROOT")
DUNIT_NATIVE_CC=$(realpath "$DUNIT_NATIVE_CC")
DESTDIR=$(realpath "$DESTDIR")
WORK=$(mktemp -d)
export DUNIT_SYSROOT DUNIT_NATIVE_CC WORK
trap 'rm -rf -- "$WORK"' EXIT HUP INT TERM
archive=${FFMPEG_SOURCE_ARCHIVE:-$WORK/ffmpeg-9.1.tar.xz}
if [ -z "${FFMPEG_SOURCE_ARCHIVE:-}" ]; then
  curl -fsSL --retry 2 -o "$archive" https://ffmpeg.org/releases/ffmpeg-9.1.tar.xz
fi
printf '%s  %s\n' 1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433 "$archive" | sha256sum -c -
mkdir -p "$WORK/src" "$WORK/compiler-include"
tar -xJf "$archive" -C "$WORK/src" --strip-components=1
# Only the genuine compiler-owned C11 atomic header from the validated GCC
# resource is copied; no host libc headers or fake atomic implementations.
header=$("${DUNIT_HOST_CC:-gcc}" -print-file-name=include)/stdatomic.h
printf '%s  %s\n' 0aefe7b9013b2fcb7020c41e97d03ff11439d9a0d5bc27bf1233cbd091283ac0 "$header" | sha256sum -c -
cp "$header" "$WORK/compiler-include/stdatomic.h"
cat >"$WORK/target-cc" <<'WRAPPER'
#!/bin/sh
exec env CC="$DUNIT_NATIVE_CC" "$DUNIT_SYSROOT/bin/dunit-cc" -isystem "$WORK/compiler-include" -U__linux__ -U__linux -Ulinux "-ffile-prefix-map=$WORK=/dunit-build/ffmpeg" "$@"
WRAPPER
chmod 755 "$WORK/target-cc"
(
cd "$WORK/src"
./configure --target-os=none --arch=x86_64 --enable-cross-compile --cc=../target-cc --ar="$DUNIT_SYSROOT/bin/x86_64-dunit-ar" --ranlib=ranlib --nm=nm --strip="$DUNIT_SYSROOT/bin/x86_64-dunit-strip" --disable-autodetect --disable-network --disable-devices --disable-asm --enable-pthreads --enable-ffmpeg --enable-ffprobe --disable-ffplay --disable-doc --disable-everything --disable-avdevice --enable-avfilter --enable-swscale --enable-swresample --enable-avformat --enable-avcodec --enable-avutil --enable-protocol=file --enable-demuxer=wav --enable-decoder=pcm_s16le --enable-encoder=pcm_s16le --enable-muxer=pcm_s16le --enable-demuxer=flac --enable-decoder=flac --enable-encoder=flac --enable-muxer=flac --enable-parser=flac --disable-shared --enable-static --extra-cflags=-O2 --prefix=/system
make -j"${JOBS:-2}" ffmpeg ffprobe
)
install -d "$DESTDIR/app" "$DESTDIR/system/share/licenses/ffmpeg"
install -m755 "$WORK/src/ffmpeg" "$WORK/src/ffprobe" "$DESTDIR/app/"
install -m644 "$WORK/src/COPYING.LGPLv2.1" "$WORK/src/config.h" "$WORK/src/config_components.h" "$DESTDIR/system/share/licenses/ffmpeg/"
