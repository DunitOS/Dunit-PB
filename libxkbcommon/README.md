# Native libxkbcommon 1.13.2

Official tagged upstream source, pinned archive, real native `x86_64-unknown-dunit` static C compilation with strict Dunit musl. Upstream Bison 3.8.2 generates the original parser; the host never supplies a runtime library. X11, Wayland utilities, registry and CLI tools are disabled.

The native guest fixture confirms exact keysym name/Unicode conversion, a standalone two-key XKB map, Shift press/release, serialized map roundtrip and UTF-8 compose (`dead_acute` + `e` -> `é`). QEMU completed with exit 0 and clean VFS handles. Existing unsupported musl `brk` probes fall back successfully. No claim for installed xkeyboard-config layouts, filesystem include lookup, interactive compositor input, ARM64, or a full WebKit runtime. The fixture uses no external files or network.

The native archive consists of 608834 bytes, SHA-256 `11a371f9b98fdbfebf145a992ba701c39483ef1f1b389558028eb4b4ab6447c7`. The original QEMU witness is a 413104-byte native ELF, SHA-256 `2319bfd235ae122ef83c50bad262b0de60d130f159b63471f6e2a8cdf4fbcaef`. See `tests/` and `proofs/` for the scoped regression.

A clean independent recipe replay produced the identical raw archive SHA-256 above. Actual installed-data qualification with the original, pinned Debian xkeyboard-config 2.42 data (archive `196ff18533382f64e057ea49df2bb486bd4275a4cc0917361edb560b8756dada`) failed the existing effective directory access check: no success claim for `xkb_keymap_new_from_names` with filesystem includes. The library did not weaken or remove that check.
