# Mbed TLS 4.1.2 LTS (DunitOS x86_64)

Native static library dependency for HTTPS-capable applications, including the
cURL port. This recipe builds the official release archive, which includes
TF-PSA-Crypto 1.1.2 and generated source files. It does not import host/Linux
binaries. The [4.1 LTS branch](https://github.com/Mbed-TLS/mbedtls/blob/development/BRANCHES.md)
is supported through March 2029; see the [4.1.2 upstream release](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-4.1.2)
and [cURL dependency policy](https://curl.se/dev/dependencies.html). Upstream
build instructions are in its pinned `README.md`. The receipt is for this exact
release, not a promise that it will remain current; update and requalify LTS
security patches as they are published.

## Build and consume

The isolated builder supplies the exact downloaded archive (`MBEDTLS_SRC_ARCHIVE`),
Dunit musl SDK (`DUNIT_SYSROOT`), OS-owned baseline ISA compiler wrapper
(`DUNIT_NATIVE_CC`), and a private empty staging root (`DESTDIR`). CMake 3.20.2
or newer, make, GCC/binutils and the declared host tools are required. No runtime
installation or downloaded-script execution is performed by the metadata checker.
The script verifies the archive SHA-256, compiles through the native compiler
wrapper, keeps target search roots separate, and stages libraries, public headers,
CMake/pkg-config metadata and license notices under `DESTDIR/system`.

```sh
DUNIT_SYSROOT=/path/dunit-sysroot DUNIT_NATIVE_CC=/path/dunit-native-cc \
MBEDTLS_SRC_ARCHIVE=/path/mbedtls-4.1.2.tar.bz2 DESTDIR=/path/package-stage \
JOBS=4 ./build.sh
```

For cURL and other consumers, use an explicit dependency prefix, **not** host
pkg-config search paths:

```sh
PREFIX=/path/package-stage/system
export PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="${PREFIX%/system}"
pkg-config --static --cflags --libs mbedtls
# cURL's configured backend: --with-mbedtls="$PREFIX"
```

Canonical link order is `-lmbedtls -lmbedx509 -ltfpsacrypto`. The upstream
`libmbedcrypto.a` compatibility archive is a byte-identical copy of
`libtfpsacrypto.a`. CMake exports the upstream targets. No shared objects or new
CLI commands are in this library package. Source TLS/crypto configuration is
unmodified, including certificate validity checks and default entropy integration.
The only additional compilation policy is the native x86-64 baseline compiler
wrapper, section flags and normalized compiler source paths. Apache-2.0 is the
selected distribution license; the upstream dual-license notices and bundled
TF-PSA-Crypto and third-party notices are retained.

## Native witness and boundaries

`tests/build_native_witness.sh` compiles the **unmodified upstream self-test**
program and a positive PSA/X.509 witness into an isolated Dunit boot overlay.
It generates a temporary local test CA plus `localhost` leaf with proper SAN,
server usage and date checks. Only the public certificates are installed into
the test overlay. Run both binaries in the actual native terminal under the
QEMU harness, with `tests/native-markers.json`, using the qualified kernel and
stock archive. The witness verifies the actual native PSA hash/RNG API, real RTC,
certificate signature/hostname/date chain and required-verification TLS context.
It does not establish a network connection; the cURL recipe has a separate
end-to-end transport witness. See `proofs/x86_64.json` for actual artifact and
native results. No ARM runtime or hardware qualification, full upstream test
suite, entropy strength, production security audit or broad Internet TLS claim.

The native OS `getrandom` path is used by the unmodified upstream platform
backend. QEMU default CPU has no RDSEED/RDRAND and the current Dunit kernel can
use timing/jitter fallback; successful RNG calls do **not** establish adequate
entropy on that configuration. The additional CPU-max QEMU lane reports
RDSEED/RDRAND available via emulation, not real hardware. A strong native entropy
readiness policy and system trust-store management remain deployment gates;
never disable certificate verification or downgrade TLS to work around them.
