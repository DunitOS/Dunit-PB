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

## Planned discovery (not a package recipe)

A development entry may have a separate `planned.toml` with exactly these
fields; it cannot coexist with `package.toml`. This is a stricter, read-only
catalog schema, not a new build mode or install manifest:

```toml
format = 1
kind = "planned"
name = "example"
version = "0.1.0"
description = "Experimental native application, not installable"
keywords = ["desktop"]
targets = ["x86_64"]
reason = "Native build and runtime qualification pending"
license_status = "unconfirmed"

[source]
kind = "git"
url = "https://example.org/project.git"
commit = "1111111111111111111111111111111111111111"
```

This illustrative pin is not a real package. The planned schema requires
an exact nonzero lowercase 40-hex commit, HTTPS URL without embedded
credentials/query/fragment, valid matching name, intended architecture(s),
keywords under the same rules as recipes, and nonempty bounded description,
reason and version. `license_status = "unconfirmed"` makes the unresolved
redistribution review explicit; a real recipe must establish actual licensing.
No commands, artifacts, build script, dependency lists or extra fields are
permitted in this manifest. `tools/pbc.py -s QUERY` reports matching entries as
`planned-not-installable`, distinct from `recipe-only`, with reason, license
status and upstream source pin. This is host-only metadata and does not change
the native PBC client. Resolver/stage/activation operations require actual
`package.toml`; a planned entry cannot satisfy a dependency or stage a file.
To promote, remove `planned.toml` and supply a genuine validated recipe.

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

## Offline staged artifact review (host only)

`tools/verify_stage.py` reviews an already staged, private, quiescent local tree against the complete current format-2 **single-source** metadata plan. It does not install, execute recipes, grant privileges, authenticate a publisher, verify machine-code ABI compatibility, or promise an immutable filesystem snapshot.

The review manifest is JSON `format=1`, `kind="offline-stage-review"`, with `plan_sha256`, `target`, `sdk_sha256`, `abi_sha256` and a `packages` array. Every package is `{ "name": "<package>", "files": [...] }`. Each file is `{ "path": "<relative declared artifact>", "size": <bytes>, "sha256": "<sha256>", "executable": <bool> }`. All dependency-plan packages must appear exactly once. Every stage child is one package directory; file paths are relative to that directory. The complete file list must cover every declared artifact, refuse extra/missing entries or ownership collisions, reject symlinks/hardlinks/nonregular files, and match SHA-256, size and normalized exact 0644/0755 mode. The expected manifest SHA-256 and SDK/ABI identities must be supplied from a separate trusted source, not a downloaded manifest's self-assertion. Review-only size/depth limits are not a native ABI contract.

```
python3 -B tools/verify_stage.py --root catalog --plan plan.json \
  --manifest review.json --manifest-sha256 <trusted> \
  --sdk-sha256 <trusted> --abi-sha256 <trusted> --stage stage/
```

The host review is a prerequisite for an eventual manager-owned generation. Recheck actual bytes after copy into that private generation. No active-system mutation, overwrite/rename assumption, package activation, transaction or rollback proof follows from this command. Actual host positive/negative controls exercise graph locks, local real files, exact metadata, wrong digest/mode, path collision, extra/missing files, symlinks/hardlinks and CLI input. `python3 -B -m unittest discover -s tests -p test_verify_stage.py -v`.

### Offline system-release plan

A complete local release manifest has exactly `format=1`,
`kind="offline-system-release"`, `system="dunit-os"`, `target`, `abi_sha256`,
`sdk_sha256`, positive integer `sequence`, exact 40-hex `source_commit`,
`kernel_sha256`, `system_sha256` (non-kernel system payload identity), and
`packages`. Package rows have exactly `{id,version,revision,artifact_sha256}`;
ID is `source/name`, revision is a positive publisher-monotonic integer
independent of the display version. No duplicate/ambiguous origins, implicit
removals or origin switching. Both manifests are byte-pinned by independent
trusted pins; target/system/ABI are explicit. A separately trusted highest
accepted release sequence is required and never lowered by rollback; candidate
sequence at or below high-water is refused, except byte-identical current-at-
high-water is a no-update result. Package revision comparison is against the
selected installed manifest, not protected history of all prior releases.

```
python3 -B tools/pbc.py -u --plan \
  --installed-manifest installed.json --installed-sha256 <trusted> \
  --available-manifest available.json --available-sha256 <trusted> \
  --system dunit-os --target x86_64 --abi-sha256 <trusted> \
  --highest-sequence <trusted-integer>
```

This produces a deterministic plan, candidate/rollback identities, changed
kernel/system/SDK, sorted package changes, and `reboot_required` iff the
kernel digest changes. False means no kernel digest change, not qualified hot
activation. A plan neither reads the active filesystem nor verifies artifact
bytes/dependency closure/publisher signatures, writes generations, refreshes
indexes, grants privileges, installs or modifies `/app` or `/system`.
Protected durable sequencing and activation/boot rollback remain separate
prerequisites. ABI transitions require separate compatible release policy.

### Offline binary-or-source selection (host only)

Recipes remain canonical; a reviewed prebuilt dependency-graph bundle is
optional. Large binary files should be stored as release assets, not in Git
history. Given an independently trusted catalog origin, exact plan digest,
SDK and ABI identities, and optional independently pinned review manifest:

```
python3 -B tools/select_artifact.py --root catalog --origin dunit \\
  --plan plan.json --plan-sha256 <trusted-canonical-plan-digest> \\
  --sdk-sha256 <trusted> --abi-sha256 <trusted> \\
  --binary-origin dunit --binary-manifest review.json \\
  --binary-manifest-sha256 <trusted> --binary-stage stage/
```

Omit **all** binary arguments only if the trusted candidate mapping has no
prebuilt bundle. This produces a source-build-required plan, not an actual
build. If a candidate is advertised, missing or tampered inputs, wrong
origin/graph/target/ABI/SDK, and missing/extra staged files fail hard; failure
never triggers source execution. The prebuilt stage must cover the complete
current dependency graph. A verified stage is not authenticated publisher
provenance, native ABI qualification or activation. Transport, safe archive
extraction, source isolation, persistent storage and activation are separate.
