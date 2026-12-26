# utf8proc 2.12.0

The official [utf8proc v2.12.0 release](https://github.com/JuliaStrings/utf8proc/releases/tag/v2.12.0) provides Unicode 18.0.0 UTF-8 normalization, casefold, grapheme-break and codepoint-width functions. Pinned release commit `79cdd5ab40c79afa559f689ffc13b76812dee1ac`. Upstream library MIT license and the license for its shipped derived Unicode data are included unchanged in `LICENSE.md`; no Unicode tables are regenerated or modified in this native port.

## Build and consume

Supply the prepared official Git checkout (`UTF8PROC_SRC`), Dunit musl SDK (`DUNIT_SYSROOT`), OS-owned baseline compiler wrapper (`DUNIT_NATIVE_CC`) and private `DESTDIR`. The script verifies the exact source pin and uses upstream CMake to build only the static target library against the native sysroot. No host executables are installed, and no upstream test data is downloaded.

```sh
UTF8PROC_SRC=/path/upstream DUNIT_SYSROOT=/path/dunit-sysroot \
DUNIT_NATIVE_CC=/path/dunit-native-cc DESTDIR=/path/package-stage ./build.sh
```

The library, public header, pkg-config/CMake metadata and license notices are staged under `DESTDIR/system`. Set `PREFIX=/path/package-stage/system` and link `-DUTF8PROC_STATIC -I$PREFIX/include -L$PREFIX/lib -lutf8proc`, or use the isolated `PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_SYSROOT_DIR=${PREFIX%/system} pkg-config --static --cflags --libs libutf8proc`. Upstream `find_package(utf8proc CONFIG REQUIRED)` provides `utf8proc::utf8proc`.

## Qualification

The private native witness covers only ordinary generated valid UTF-8 strings: exact canonical and compatibility normalization, Unicode casefold, encoding/decoding, ordered stateful grapheme boundaries, and individual character widths. It uses the library's new `utf8proc_free` API for allocated results. It does not claim whole-terminal grapheme width/font shaping, full Unicode conformance, hostile input/fuzz coverage, security assurance, or ARM/hardware support. See [upstream API documentation](https://juliastrings.github.io/utf8proc/doc/) and `proofs/x86_64.json` for actual native target results.

To reproduce, compile `tests/native_unicode.c` with the native musl wrapper and
static dependency flags above, stage the resulting test ELF at
`/app/utf8proc_native_unicode`, and use Dunit `tools/qemu_test.py` with the
included `tests/native-markers.json`. The qualified strict-readiness kernel
was booted in two ordinary native lanes: `-cpu max` and qemu64 plus explicitly
host-backed modern VirtIO-RNG, so the existing ELF startup received trusted
AT_RANDOM (utf8proc itself does not require entropy for these operations).
All expected input/output bytes and grapheme-boundary decisions are specified
in the fixture source. No external files or corpora are parsed.
