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

A recipe is not a test result. Each architecture/mode must be qualified
separately. A native acceptance receipt identifies source, toolchain,
artifact hashes/sizes, ELF target and actual guest exit/output/test evidence.
A build-only or private ARM fixture result is not ordinary GUI/desktop
compatibility. Never copy a Linux host binary into the package as a port.
