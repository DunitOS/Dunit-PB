# Recipe format 1

Program directories live at the repository root, not in a shared recipes tree.
Each ready recipe has a UTF-8 TOML file named package.toml:

```toml
format = 1
name = "example"
version = "1.0"
description = "Example command"
license = "MIT"
commands = ["example"]

[source]
kind = "git"
url = "https://example.org/project.git"
commit = "0000000000000000000000000000000000000000"

[build]
mode = "musl-static"
script = "build.sh"
host_dependencies = []
target_dependencies = []
targets = ["x86_64"]
```

The example is illustrative, not a real package or a valid source pin.
For source.kind=archive specify an immutable archive URL and lowercase
SHA-256 in source.sha256 instead of commit. A git source requires an exact
40-digit commit ID, not a branch or mutable tag. Review and retain upstream
licenses and notices. Declared targets describe what the recipe is intended
to build, not what is qualified. A library package sets `package_type = "library"`, `commands = []` and an
explicit `artifacts` list of relative install paths (such as `lib/libz.a`).
Application packages default to `package_type = "application"` and require
nonempty commands; optional artifacts use the same normalized relative paths.
Supported initial modes are sdk-static,
musl-static, musl-dynamic and sdk-gui. A dependency list names other recipe
IDs or explicitly declared host tools at the build layer; actual version
resolution and toolchain receipts belong to the future package manager.

Build scripts use a future isolated builder with prepared pinned sources and
a declared Dunit SDK/sysroot; the manager must never run a downloaded recipe
with ambient host or kernel authority. A successful build stages only the
declared target files in a private package root. The current validator checks
metadata and recipe file presence; it does not fetch sources, execute build
scripts, install packages, authenticate publishers or establish security
properties.

The optional top-level `keywords` array contains up to 32 distinct lowercase
ASCII tags: words of letters separated by single hyphens, at most 64
characters per tag. Omission is equivalent to an empty list. Host-side
`python3 tools/pbc.py -s QUERY` searches a local working tree. Repeat
`--source ID=DIR` to replace the default tree with named local trees. Results
show metadata only: not authenticated snapshots, installed packages, verified
downloads, or proof of native compatibility. No query executes recipes.

A recipe is not a test result. Each architecture/mode must be qualified
separately. A native acceptance receipt identifies source, toolchain,
artifact hashes/sizes, ELF target and actual guest exit/output/test evidence.
A build-only or private ARM fixture result is not ordinary GUI/desktop
compatibility. Never copy a Linux host binary into the package as a port.

## Target recipe plans (not package installation)

`python3 tools/resolve_graph.py --target x86_64 git curl libpng` reads the
current catalog and produces a deterministic dependency-first plan. It
rejects missing recipes, cycles, undeclared architectures and duplicate
command ownership in the requested graph. A dependency's version and exact
source pin are the current catalog's entries, not a version solver. Each
version-2 plan row includes the immediate recipe and build-script SHA-256,
plus the sorted file paths, executable flags and SHA-256 of every ordinary
recipe file (including patches, fixtures and receipts). Non-regular inputs
are refused. `--verify-plan path.json` recomputes the requested graph from
the current catalog and requires exact equality. The plan checksum identifies
this metadata only; it is not a full build key or a
publisher signature. It never fetches a source, executes a script, installs
anything, or uses a native acceptance receipt to infer full compatibility.

Future package transactions must independently verify prepared source,
ordered patches, SDK/sysroot/ABI, dependencies and every staged output's
actual path ownership and digest. An install manifest may not be inferred
from declared directory prefixes. A qualified atomic generation/rollback is
necessary before advertising persistent installation; the present resolver
changes no system or filesystem semantics.
