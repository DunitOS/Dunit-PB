# GNU libtasn1 4.21.0 — static native library

The package installs the PIC static archive, public header, upstream pkg-config metadata (`prefix=/system`) and license notices, not the GNU command-line tools. The only patch registers `dunit*` in the release's `config.sub`; it does not change library code, compiler feature tests, ABI or system policy. The upstream [release announcement](https://lists.gnu.org/archive/html/help-libtasn1/2026-01/msg00000.html) gives the source tarball SHA-256 in base64: `HYpESiI8xUZCQHdzRuEl3lHY5qvwuLrHQqyEYJFn3Ic=`. The recipe checks the corresponding hex digest before extraction.

From the Dunit-PB checkout, using the SDK built from the OS's pinned Dunit musl:

```sh
export DUNIT_SYSROOT=/absolute/path/to/dunit-sysroot
export DUNIT_NATIVE_CC=/absolute/path/to/dunit-os/tools/dunit-native-cc
export DESTDIR=/absolute/path/to/clean/stage
# Optional cached official archive; otherwise downloads and verifies the release.
# export LIBTASN1_SRC=/absolute/path/to/libtasn1-4.21.0.tar.gz
# Optional qualification ELF files, outside the installed library package.
export LIBTASN1_TEST_OVERLAY=/absolute/path/to/clean/overlay
./libtasn1/build.sh
```

The cross build uses `--host=x86_64-unknown-dunit`, the SDK CRT and libc, and the upstream library/gnulib build machinery. No target executables run on the build host. The optional overlay contains a public-API witness (version, known DER encoding/decoding of an OCTET STRING, truncated-input rejection) and four unmodified upstream tests. The release's test programs are GPL-3.0-or-later; they are not installed with the library.

## Run the native qualification

Use a separate development checkout of `dunit-os` with its pinned submodules and a working x86-64 build/QEMU environment. The harness rebuilds `build/microkernel.iso` as a development Minimal image with the test overlay; it does not modify the release Minimal ISO. The firmware option below matches the qualification environment. On a normal system with QEMU's firmware installed in its default path, omit **both** `--qemu-arg` options.

```sh
export PB=/absolute/path/to/Dunit-PB
export OS=/absolute/path/to/dunit-os
export QEMU_FIRMWARE=/absolute/path/to/qemu/firmware
cd "$OS"
python3 tools/check_userspace_elf.py "$LIBTASN1_TEST_OVERLAY"/app/*
python3 tools/qemu_test.py --build --image-profile minimal \
    --config limine_minimal.conf --initrd-overlay "$LIBTASN1_TEST_OVERLAY" \
    --markers-file "$PB/libtasn1/tests/markers.json" --accel tcg \
    --qmp-transport stdio --qemu-arg=-L --qemu-arg="$QEMU_FIRMWARE" \
    --mem 512M --boot-timeout 180 --timeout 360 --cmd-timeout 60 \
    --post-boot-delay 3 --settle 4 --forbid-marker '[PROCESS-RUN] VFS handles leaked' \
    --workdir "$(mktemp -d)"
```

## Verified scope

Two fresh builds of the x86-64 PIC static archive are byte-identical (138,962 bytes). In a DunitOS QEMU guest the witness printed `TASN1_PASS version=4.21.0 der=04036400ff truncated=rejected` and returned zero. The unmodified upstream `version`, `Test_strings`, `Test_errors`, and `object-id-encoding` executables also returned zero. Each process left clean VFS handles. See the [native receipt](proofs/x86_64.json) for exact revisions, hashes and limits.

The guest emitted four unsupported `__NR_brk` diagnostics during two upstream tests; neither failed. The kernel also reported compatibility-only `AT_RANDOM`. Compiler warnings remain. These bounded results do not establish full upstream test coverage, handling of arbitrary untrusted input, a working shared library, command-line tools, or WebKit/TLS integration. No kernel, libc or ABI behavior was changed for this package.
