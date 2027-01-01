#!/bin/bash
# Add real GStreamer FFT to the independently built WebM developer prefix and run the actual WPE 2.54.5 component checks.
set -euo pipefail
: "${PROFILE_ROOT:?complete webm-av/build.sh build root}" "${WPE_CMAKE_DIR:?WPE 2.54.5 Source/cmake}" "${BUILD_ROOT:?new qualifying root}" "${DUNIT_SYSROOT:?}" "${DUNIT_NATIVE_CC:?}" "${DUNIT_BUILTINS:?}"
here=$(cd "$(dirname "$0")" && pwd); mkdir "$BUILD_ROOT"; root=$(realpath "$BUILD_ROOT"); profile=$(realpath "$PROFILE_ROOT"); prefix="$root/prefix"
check(){ printf '%s  %s\n' "$1" "$2" | sha256sum -c -; }
check 6430e59568060e89b183fd2df9fa607362db433e41578c442fc0541aa29c9863 "$WPE_CMAKE_DIR/GStreamerChecks.cmake"
check b7c79dee1d2b8a6b9575c74f9b78c7e32cf0bd0069c471dc6f8783c90caf805c "$WPE_CMAKE_DIR/FindGStreamer.cmake"
export DUNIT_BACKEND_CC="$profile/core/native-cc" DUNIT_CC_INTRINSICS="$profile/core/compiler-include" CC="$profile/core/native-cc"
export PATH="$profile/core/host-tools:$PATH" PKG_CONFIG_PATH=
cp -a "$profile/prefix" "$prefix"; ninja -C "$profile/build-base" -j2 gst-libs/gst/fft/libgstfft-1.0.a
python3 "$here/stage-extra.py" "$profile/build-base" "$prefix" fft
export PKG_CONFIG_SYSROOT_DIR="$prefix" PKG_CONFIG_LIBDIR="$prefix/system/lib/pkgconfig:$prefix/system/lib/gstreamer-1.0/pkgconfig"
mkdir -p "$root/src/Source/cmake"; cp "$WPE_CMAKE_DIR/GStreamerChecks.cmake" "$root/src/Source/cmake/"
(cd "$root/src"; patch -p1 < "$here/wpe-cpu-video-checks.patch")
configure(){ "${CMAKE:-cmake}" -S "$here" -B "$1" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$here/toolchain.cmake" -DENV_PREFIX="$prefix" -DWPE_CMAKE_DIR="$WPE_CMAKE_DIR" -DGSTREAMER_CHECKS_FILE="$2" "${@:3}"; }
for mode in original full gl mpegts; do
  checks="$root/src/Source/cmake/GStreamerChecks.cmake"; args=(); expect=
  case $mode in original) checks="$WPE_CMAKE_DIR/GStreamerChecks.cmake"; expect=GSTREAMER_MPEGTS;; full) args=(-DUSE_GSTREAMER_FULL=ON); expect=GSTREAMER_FULL;; gl) args=(-DUSE_GSTREAMER_GL=ON); expect=GSTREAMER_GL;; mpegts) args=(-DUSE_GSTREAMER_MPEGTS=ON); expect=GSTREAMER_MPEGTS;; esac
  if configure "$root/negative-$mode" "$checks" "${args[@]}" > "$root/negative-$mode.log" 2>&1; then echo "unexpectedly accepted $mode" >&2; exit 1; fi
  grep -q 'Could NOT find GStreamer' "$root/negative-$mode.log"
  grep -q "${expect}_LIBRARIES" "$root/negative-$mode.log"
done
configure "$root/build" "$root/src/Source/cmake/GStreamerChecks.cmake"
"${CMAKE:-cmake}" --build "$root/build" -j2
elf="$root/build/gstwpedeps"; test -z "$(nm -u "$elf")" || exit 1
if grep -Eq '^LOAD /usr/.*(\.a|\.o)$|^/usr/.*\.a\(' "$root/build/gstwpedeps.map"; then echo 'host library contamination' >&2;exit 1; fi
nm "$elf" > "$root/symbols.txt"
if grep -Eq ' _priv_gst_plugin_loader_funcs$| gst_plugin_loader_spawn$| gst_install_plugins_spawn_child$' "$root/symbols.txt"; then echo 'unexpected plugin loader'; exit 1; fi
mkdir -p "$root/overlay/app"; cp "$elf" "$root/overlay/app/"
