# Native source-only libwpe witness

Private, non-installing source-build qualification. Source and pinned SDK are
embedded in an isolated recovery ISO; no compiled libwpe, object, or C/C++
test executable is embedded. The runner uses ordinary native process spawn,
a fixed tool PATH and one exact recipe, never a downloaded script. It writes
only fresh volatile `/tmp` outputs; no update, network, storage grant or
protected filesystem rights are introduced.

The native Clang/LLD/ar tool versions and all 2,252 SDK inputs must match the
recorded compiler-bootstrap profile. The packer independently checks the
original upstream 1.16.3 archive and both Khronos headers before selecting
unmodified source bytes. The fixed static recipe compiles 11 C and 2 C++20
translation units, makes a deterministic archive, links and runs the existing
view contract witness and an additional in-process C++ pasteboard witness.
The latter exercises real std::map/std::string type order, copied data, lookup
and clear. It does not claim a system clipboard or an EGL provider.

The native auditor reads all 18 fixed fresh objects/archive/executables,
checks x86_64 ET_REL / static non-WX ET_EXEC / nonexecuting stack and emits
actual SHA-256 and sizes. The two QEMU boots produced the same artifact
identities; see the [receipt](../../proofs/x86_64-native-source.json).

## Replay (Dunit OS source and exact host bootstrap)

Use OS commit c9135e8da919292166d2c789c70f5208a8e83733 (or separately
requalify later revisions), the matching verified kernel/Minimal base archive,
its four fresh native base apps, Limine tools, pinned host Rust nightly,
vendor cache and compiler bootstrap tree. The base is exactly the stock
#827 root archive; it is not the latest released ISO. Build only the two
small fixture executables using the host-cross native target, not libwpe:

```sh
python3 build-witnesses.py --os-root "$OS" --out "$OUT/witnesses"
```

With the same native tools and SDK files admitted by the OS
`pack_pbc_source_live.py`, use the original pinned libwpe source archive and
the two pinned Khronos headers from the existing package recipe.

```sh
python3 pack.py --os-root "$OS" --stock-archive "$STOCK_ARCHIVE" \
  --native-apps "$NATIVE_APPS" --kernel "$KERNEL" --restore "$RESTORE" \
  --sdk-inventory "$SDK_INVENTORY" --source-archive "$LIBWPE_SOURCE" \
  --egl-header "$EGL_HEADER" --khr-header "$KHR_HEADER" \
  --runner "$OUT/witnesses/target/x86_64-unknown-none/release/wpe-native-build" \
  --audit "$OUT/witnesses/target/x86_64-unknown-none/release/wpe-native-audit" \
  --out "$OUT/wpe-source.iso" --receipt-dir "$OUT/fixture"
```

Run the ordinary OS harness with the generated markers in stock SeaBIOS and
again with OVMF (`--uefi`), using separate work directories:

```sh
python3 "$OS/tools/qemu_test.py" --iso "$OUT/wpe-source.iso" \
  --accel tcg --cpus 2 --mem 2G --qmp-transport stdio \
  --timeout 1200 --cmd-timeout 800 --boot-timeout 90 --settle 1 \
  --markers-file "$OUT/fixture/markers.json" --workdir "$OUT/bios" --json
```

Add `--uefi` and change workdir to `"$OUT/uefi"` for the second
boot. Compare every `WPE_NATIVE_FILE` line and the archive-list order,
every unique waited/reaped child step and both harness results. The actual
proof used only the prebuilt fixture runner/auditor; no host compiler built
any of the C/C++ package objects or the two executed probe binaries.
