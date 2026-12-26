#!/bin/sh
# Host tic is used solely as a database data compiler; no host executable is
# shipped to Dunit. Input is this repository's benign fixed plain-text fixture.
set -eu
: "${OUT:?set OUT to private terminfo database destination}"
: "${TIC:=tic}"
source_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p "$OUT"
"$TIC" -V
"$TIC" -o "$OUT" "$source_dir/fixture.ti"
find "$OUT" -type f -print
