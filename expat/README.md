# Expat 2.11.0 (experimental native library)

Official November 23, 2026 [Expat release](https://github.com/libexpat/libexpat/releases/tag/R_2_11_0), pinned signed release commit `bbdb35e85b68284cb20ad8876c56e9b80175babb`. MIT/X Consortium library license retained. Upstream explicitly [warns of unresolved security issues](https://github.com/libexpat/libexpat/blob/R_2_11_0/expat/README.md); this recipe is **experimental for trusted, local, benign XML only**, not a production or untrusted-input security endorsement. Revisit upstream releases and maintenance before changing that scope.

## Build and link

Supply a prepared Git checkout (`EXPAT_SRC`), the native musl SDK (`DUNIT_SYSROOT`), OS-owned baseline compiler wrapper (`DUNIT_NATIVE_CC`) and private stage (`DESTDIR`). The build validates the immutable commit, uses upstream CMake with real target feature-link checks and the native sysroot only, and installs the static library, upstream public headers, CMake/pkg-config metadata and MIT license notices under `DESTDIR/system`. Normal upstream parser configuration is unmodified. Tests, examples and tools are not distributed by this library package. Native `getentropy`/`getrandom` and `SYS_getrandom` must link successfully; no weak-source definition or alternate entropy implementation is added.

```sh
EXPAT_SRC=/path/upstream DUNIT_SYSROOT=/path/dunit-sysroot \
DUNIT_NATIVE_CC=/path/dunit-native-cc DESTDIR=/path/package-stage ./build.sh
```

Use the explicit dependency prefix `PREFIX=/path/package-stage/system`, `-DXML_STATIC -I$PREFIX/include -L$PREFIX/lib -lexpat -lm`, or `PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_SYSROOT_DIR=${PREFIX%/system} pkg-config --static --cflags --libs expat`. Upstream CMake package `find_package(expat CONFIG REQUIRED)` exposes `expat::expat`. No host binaries are installed.

## Native witness and scope

The private witness reads only the known local generated `tests/local.xml` document and checks ordinary tags, attributes, UTF-8 character data and chunked parsing. The caller must first obtain real trusted entropy from native `getentropy`, then explicitly set the per-parser salt using official [`XML_SetHashSalt16Bytes`](https://libexpat.github.io/doc/api/latest/) before parsing. In unavailable entropy conditions the witness does not call the parser. The upstream library itself is unmodified and retains its own historical entropy-fallback behavior; this package makes **no claim of unavailable-source safety** or untrusted XML ingestion. Native positive qualification uses an explicitly available trusted-source kernel lane. No hostile XML, external-input test, fuzzing, security audit, production handling, or ARM/hardware claim.

To reproduce the positive native witness, compile `tests/native_local.c` with
the same SDK wrapper and static link flags, stage it at
`/app/expat_native_local`, and stage only `tests/local.xml` at
`/data/expat-local.xml`. Use the actual strict-readiness kernel and either
`-cpu max` (successful emulated CPU source) or a host-backed modern VirtIO-RNG
with `-cpu qemu64`. Run Dunit `tools/qemu_test.py` and the included
`tests/native-markers.json`. The fixture checks the entire generated 170-byte
file matches its known local bytes before parsing, then verifies whole-buffer
(1 parse call), seven-byte (25 calls), and one-byte (170 calls) parsing in
separate seeded parsers. See `proofs/x86_64.json` for actual target hashes and
the two positive native results. Full upstream test/fuzz suites were not run.
