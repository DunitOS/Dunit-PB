#!/bin/bash
set -euo pipefail
b=$(cd "$(dirname "$0")" && pwd); : "${DUNIT_LLVM_BIN:?}"; [ "$(rustc --version --verbose | sed -n 's/^commit-hash: //p')" = 6f5af70d544a37fcfaffeca6e18b7dd13ba9deaf ]; export DUNIT_LLD="$DUNIT_LLVM_BIN/ld.lld"; cargo test --manifest-path "$b/Cargo.toml" --lib --locked --offline; sysroot=$(rustc --print sysroot); cargo_home=$(realpath "${CARGO_HOME:-$HOME/.cargo}"); export RUSTFLAGS="--remap-path-prefix=$b=/dunit/qpa-clipboard --remap-path-prefix=$sysroot=/rust-toolchain --remap-path-prefix=$cargo_home=/cargo" CARGO_INCREMENTAL=0; (cd "$b"; cargo build --manifest-path Cargo.toml --release --target snapshot/userspace/x86_64-unknown-none.json -Z build-std=core,alloc -Z build-std-features=compiler-builtins-mem -Z json-target-spec --locked --offline -j3); "$b/seal.sh"; (cd "$b/out"; sha256sum -c <<'PIN'
72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a  libdunit_qpa_private.a
PIN
)
