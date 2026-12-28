#!/usr/bin/env bash
# Independent new keyboard WM over the already pinned reconstructed native base.
set -euo pipefail
[ "$#" -eq 3 ]
base=$(realpath "$1"); wm=$(realpath "$2"); out=$(realpath -m "$3")
[ ! -e "$out" ]
[ "$(sha256sum "$base/template.sha256"|cut -d' ' -f1)" = 0ceeba6fa70b6bb1bf37efddaacce1c49241ebf519ee2e2036d25ee6a15cf549 ]
(cd "$base"; sha256sum --quiet -c template.sha256)
[ "$(sha256sum "$wm"|cut -d' ' -f1)" = 44a7b865d3e90a5ad4403e8be0a24acccee3e2e7cb91d5626d65966741948f01 ]
cp -a "$base" "$out"
install -m755 "$wm" "$out/overlay/app/gui_server"
(cd "$out"; find overlay iso -type f -print0 | sort -z | xargs -0 sha256sum >template.sha256)
[ "$(sha256sum "$out/template.sha256"|cut -d' ' -f1)" = bbf50113759a592ed7d22382141f0dc061daf61495b86f8a8db8c184b4a86c84 ]
