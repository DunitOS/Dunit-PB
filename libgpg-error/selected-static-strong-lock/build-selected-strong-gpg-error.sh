#!/usr/bin/env bash
# Genuine upstream static-thread mode for selected static roles only.
# No modification of the historical shared/PIC dependency prefix.
set -euo pipefail
[[ $# == 4 ]] || { echo "Usage: $0 SDK_ROOT GPG_ERROR_SOURCE_ARCHIVE ORIGINAL_NATIVE_TARGET_CC FRESH_OUT_UNDER_SDK" >&2; exit 2; }
SDK=$(realpath "$1"); A=$(realpath "$2"); WRAPPER=$(realpath "$3"); F=$(realpath -m "$4")
[[ "$F" == "$SDK/"* && ! -e "$F" ]] || { echo 'Refuse existing/outside output' >&2; exit 2; }
export DUNIT_SYSROOT="$SDK/sysroot-strict-sdk" DUNIT_LLVM_BIN="$SDK/llvm-host/llvm/LLVM-23.1.5-Linux-X64/bin" DUNIT_BUILTINS="$SDK/runtime/packages/builtins/libclang_rt.builtins-x86_64.a"
unset DUNIT_DEP_PREFIX CPATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH OBJC_INCLUDE_PATH LIBRARY_PATH PKG_CONFIG_PATH gl_cv_have_weak
printf '%s  %s\n' d83366a8b18ed79fcd8225bf5711bf7091edde40728b6a490b8ad0a7c012efd7 "$A" 94c2e44181d655d34bd5bf89d7e7ad7c6c2a1a231438a0f578f8f61ef463fdff "$WRAPPER" eb29b923b8aa88ef19c141c26805a790a09a7e25929e4aa4237f76b35d2fcd53 "$DUNIT_SYSROOT/lib/libc.a" 510e2761d5daef95e1471638cc59062e848461755715c26cb8be0c2113fb8030 "$DUNIT_BUILTINS" | sha256sum -c -
"$DUNIT_LLVM_BIN/clang" --version | grep -q '23.1.5'
mkdir -p "$F"; tar -xjf "$A" -C "$F"
# Same native triplet recognition changes as the existing Dunit-PB recipe.
python3 - "$F" <<'PY'
import pathlib,sys
f=pathlib.Path(sys.argv[1])/'libgpg-error-1.62';p=f/'build-aux/config.sub';s=p.read_text();assert '| fiwix* )' in s;p.write_text(s.replace('| fiwix* )','| fiwix* | dunit* )'))
for n in ('configure','configure.ac'):
 p=f/n;s=p.read_text();needle='*-*-gnu* | *-*-linux-gnu* | *-*-linux-musl* | wasm*-*-emscripten)';assert needle in s;p.write_text(s.replace(needle,'*-*-dunit | '+needle,1))
PY
install -m 755 "$WRAPPER" "$F/target-cc"
mkdir -p "$F/build";cd "$F/build"
# Upstream m4/threadlib.m4 explicitly disables imported weak symbols when
# LDFLAGS contains -static. The native compiler wrapper also links statically,
# but without this literal argument the cross test guesses weak=yes and its
# pthread detection branch can silently skip actual mutexes.
env CC="$F/target-cc" AR="$DUNIT_LLVM_BIN/llvm-ar" RANLIB="$DUNIT_LLVM_BIN/llvm-ranlib" NM=nm CC_FOR_BUILD=/usr/bin/gcc CFLAGS='-g -O2 -fPIC' LDFLAGS=-static ../libgpg-error-1.62/configure --host=x86_64-unknown-dunit --build=x86_64-pc-linux-gnu --prefix=/system --disable-shared --enable-static --disable-doc --disable-tests --disable-nls > "$F/configure.log" 2>&1
grep -q 'whether imported symbols can be declared weak... no' "$F/configure.log"
grep -q 'size of pthread_mutex_t... 40' "$F/configure.log"
grep -q '^#define USE_POSIX_THREADS 1' config.h
grep -q '^/\* #undef USE_POSIX_THREADS_WEAK \*/' config.h
make -j"${JOBS:-1}" > "$F/make.log" 2>&1
grep -q 'lock-obj-pub.x86_64-unknown-dunit.h' src/lock-obj-pub.native.h
grep -q '_priv\[40\]' src/lock-obj-pub.native.h
mkdir -p "$F/stage/system/lib/pkgconfig" "$F/stage/system/include" "$F/stage/system/share/licenses/libgpg-error"
install -m 644 src/.libs/libgpg-error.a "$F/stage/system/lib/libgpg-error.a"
strip -g -D "$F/stage/system/lib/libgpg-error.a"
install -m 644 src/gpg-error.h src/gpgrt.h "$F/stage/system/include/"
install -m 644 src/gpg-error.pc "$F/stage/system/lib/pkgconfig/"
install -m 644 ../libgpg-error-1.62/COPYING.LIB "$F/stage/system/share/licenses/libgpg-error/"
nm -A -u "$F/stage/system/lib/libgpg-error.a" > "$F/undefined-symbols.log"
if grep -E ' (w|v) |pthread_cancel' "$F/undefined-symbols.log"; then echo 'Unexpected weak/cancel dependency' >&2; exit 1; fi
for sym in pthread_mutex_init pthread_mutex_lock pthread_mutex_trylock pthread_mutex_unlock pthread_mutex_destroy; do grep -q " U $sym\$" "$F/undefined-symbols.log"; done
if readelf -rW "$F/stage/system/lib/libgpg-error.a" | grep -E 'R_X86_64_32(S)? '; then echo 'Unexpected absolute non-PIC relocation' >&2; exit 1; fi
(cd "$F/stage" && find . -type f -print0 | sort -z | xargs -0 sha256sum > "$F/stage.sha256")
cat "$F/stage.sha256"
