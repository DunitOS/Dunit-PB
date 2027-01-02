# Dunit-PB — Dunit Package Base

A source-recipe repository for native DunitOS software. Each top-level
program/package directory contains the reproducible instructions to obtain
pinned source, apply reviewed patches, build with the Dunit SDK or musl
toolchain, stage the declared commands and run normal acceptance tests.
Compiled packages are separate artifacts, not checked into this repository.

See [native Qt status](QT-PORT-STATUS.md) for verified module candidates, upstream applications and remaining gates.

Search this checkout offline: `python3 tools/pbc.py -s ffprobe`. The output
reports recipe metadata, not an installed or verified binary.

The planned native package manager is [PBC](PBC-ROADMAP.md), including
multi-source discovery, installation, removal, and coordinated upgrades.

Git and cURL are the initial network/development priorities, alongside a
small basic CLI set. FFmpeg and GUI applications are planned by dependency
families. A successful build alone is not a verified DunitOS port.

- `package.toml`: machine-readable recipe ([format](FORMAT.md)).
- `build.sh`: reviewed build/staging instructions for an isolated builder.
- `patches/`, `tests/`: optional source patches and native test fixtures.
- `proofs/<architecture>.json`: optional generated qualification receipts.
  Receipts reference exact artifact/guest evidence; they never contain binaries.

Directories with only a README are planned, not installable recipes. An
optional `planned.toml` explicitly adds a searchable development entry without
claiming a build or install route. [Wing](wing/README.md) is listed this way:
`python3 tools/pbc.py -s wing` shows `planned-not-installable`; the native PBC
client is not changed by this host-only search. A planned entry may not also
have `package.toml` and never participates in dependency resolution.
Run `python3 tools/check_recipes.py .` to validate current recipes and planned entries and
`python3 -m unittest discover -s tests` for the format tests.

Preview a target dependency plan without downloading or installing anything:
`python3 tools/resolve_graph.py --target x86_64 git curl libpng`.

Save a deterministic version-2 metadata plan (hashes all ordinary recipe files,
including patches and test inputs), then verify the exact plan against the
current source recipe graph:

```sh
python3 tools/resolve_graph.py --target x86_64 ffmpeg flac libvorbis > plan.json
python3 tools/resolve_graph.py --verify-plan plan.json
```

This remains an offline plan, not a package install, signature, artifact
verification or publisher trust check.
