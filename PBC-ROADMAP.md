# PBC — Dunit Package Base client (design)

Status: **planned**, not yet an implemented installer or updater. Dunit-PB
is the first recipe repository, not a hard-coded list of every package. PBC
is a native Dunit client and a transaction coordinator. It should make
source-based packaging as convenient as an AUR helper while retaining the
Dunit SDK, contracts, and native application model.

Current host preview: `python3 tools/pbc.py -s QUERY` searches format-1
recipes in explicitly named local trees. It does not authenticate sources,
inspect installed state, install, or run natively in DunitOS. The separate
host `tools/verify_stage.py` verifies a complete externally pinned artifact
manifest against the current single-source plan, SDK/ABI identities and an
actual local staged tree. Its successful result does not activate packages or
qualify native installation. See FORMAT.md for the review contract.

## Command-line contract

| Command | Meaning |
| --- | --- |
| `pbc -i <package> [package ...]` | Resolve, obtain/build, verify and install the requested packages together with required dependencies. No partial installation. |
| `pbc -u` | Refresh configured indexes, calculate a coherent upgrade of DunitOS and all installed packages, stage and verify one transaction, then activate it. |
| `pbc -d <package> [package ...]` | Remove the specified packages if the remaining dependency graph is complete. Retain user data and configuration by default. |
| `pbc -s <query>` | Search all enabled local source indexes by package name, command, description and English keywords; show source, version, architecture and availability. |

Long equivalents: `--install`, `--update`, `--delete`, `--search`.
A search result is not a request to execute or install. Initially, searching
does not implicitly fetch from the network: `-u` refreshes indexes and a
future explicit index-refresh option can be added if needed.

Examples:

```sh
pbc -s calculator
pbc -i curl git
pbc -i community/another-calculator
pbc -u
pbc -d another-calculator
```

A successful command reports precisely the resulting state. Exit 0 means the
requested operation completed (or no update was available), not that an
unverified candidate was silently installed. Distinct nonzero results for
ambiguity, resolution failure, unavailable target, failed verification, failed
build, and transaction failure; establish stable numeric codes when implemented.

## Multiple sources

Proposed system configuration: `/cfg/pbc/sources.toml`. Each source is an
independent Git recipe catalog with a stable local ID, HTTPS repository URL,
enabled flag, priority, and explicit trust scope. Adding a source should be
as simple as adding an entry; it must not require changing PBC itself.

```toml
format = 1

[[source]]
id = "dunit"
url = "https://github.com/DunitOS/Dunit-PB.git"
ref = "main"
priority = 100
enabled = true
trust = "official"

[[source]]
id = "community"
url = "https://github.com/example/community-packages.git"
ref = "main"
priority = 50
enabled = true
trust = "review-required"
```

The example community URL is illustrative. A source URL/ref locates the
catalog, not a trustworthy package or build script. Resolve the mutable
repository ref to an exact commit; validate and index the recipe metadata
without executing it, then persist source ID, commit and digests in a local
snapshot. A failed refresh retains the last valid snapshot and shows its age.
A third-party catalog is untrusted until explicitly reviewed and associated
with a verified signing identity/trust rule. The official trust label alone
does not establish authenticity: verify the official trust root as well.

Package identity is `source-id/package-name`. Search results include both.
Unqualified names prefer the configured highest-priority eligible source;
if equally ranked, ambiguous, or switching the origin of an installed
package, require a qualified name or explicit decision. Never silently let
a lower-trust source replace an installed official package, even at a newer
version. Cross-source dependencies must resolve consistently under the same
source/trust policy. Catalog revisions, dependencies and architecture must
be locked for the whole transaction.

## Search metadata

Introduce optional `keywords` at the top level of `package.toml`, compatible
with existing format-1 recipes. Existing recipes without keywords remain valid.
Keywords are **English only**, lowercase ASCII words or hyphenated phrases;
prefer a small list of useful, distinct functional tags. Example for the
metadata of a hypothetical calculator (not a complete recipe):

```toml
keywords = ["calculator", "math", "science", "desktop", "education"]
```

A program named differently (such as a calculator with a brand name) should
still appear for `pbc -s calculator`. Normalize case and whitespace; match
name, command, English description and exact/partial keyword tokens, ranking
exact name/command first, exact keyword next, then description/partial matches.
Show all relevant matches from all enabled sources rather than stopping at the
first source. Results must distinguish installable qualified targets from
unqualified/experimental or planned entries; keywords must not imply port
availability. Keep search deterministic (stable source/name tie-breaker).
Read-only candidate manifests can be indexed for discovery but are not ready
recipes until they meet the actual recipe and qualification requirements.

## Architecture, packages and storage

- A recipe is architecture-neutral where possible. The SDK selects x86_64 or
  AArch64 at build/installation, and each binary artifact is independently
  built and qualified for its target. Do not copy host Linux binaries into
  a native package or pretend that a recipe is a verified port.
- Prefer a verified prebuilt artifact for the active architecture when one
  exists. Otherwise build the pinned source with the Dunit SDK/musl profile,
  only in a declared isolated build environment.
- Store common architecture-independent assets once. Do not download both
  architectures merely to install on one machine; optional portable multi-arch
  export can reuse the same common assets and include separate executable
  payloads. Validate target ABI and dependencies before activation.
- Cache by immutable source/recipe digest, SDK/sysroot/ABI version, target and
  dependency identities, not merely by package name. A recipe snapshot and
  exact artifact manifest record installed files and normalized ownership.
- Use the existing [recipe format](FORMAT.md) and deterministic offline
  resolver as the first metadata foundation. They are not yet a full
  version solver, index trust layer or package installer.

## Trusted transaction model

One transaction resolves and locks package identity, versions, source commits,
architecture, ABI, dependency graph and expected artifact digests. Source
archives and commits, signatures, reviewed patches, builder inputs and staged
outputs are verified before installation. Recipe scripts run only in an
isolated builder, never with the package manager's system-write authority.
Installation works on an explicit file manifest; reject ownership conflicts,
invalid paths and unsupported targets. Treat recipe files as data until the
approved builder stage. A catalog signing identity is not an unlimited
privilege grant; constrain the builder and installed application's capabilities
separately.

Stage system and package changes in an inactive generation. Validate the entire
dependency and file-ownership graph, preserve user configuration/data, record
the transaction and activate through one atomic system-controlled operation.
If any stage fails, keep the current generation, logs and rollback target.
The updater must not leave the OS or applications on inconsistent ABI versions.
If generation activation requires reboot, say so and keep the previous bootable
generation. Require a successful normal-boot/service acceptance receipt before
retiring the rollback generation. This is a prerequisite, not a claim that
the existing filesystem supports all these operations today.

Deletion checks reverse dependencies and protected system packages; it does not
implicitly delete user data, manually installed dependents or shared resources
still in use. The manager should display the planned changes and support an
explicit plan-only mode before any system modification.

## Implementation milestones

1. **Metadata/index**: optional English keywords and validation; local index,
   multi-source snapshot identity and deterministic read-only `pbc -s`.
2. **Resolver**: exact origin/version/target/ABI lock, dependency constraints,
   conflict explanation, plan-only install/update/delete.
3. **Transport/trust**: verified source snapshots, explicit trust rules,
   artifact signatures/digests, offline cache; native Git/HTTPS support must be
   qualified before relying on it for network installations.
4. **Build/stage**: isolated SDK/musl builders, actual per-architecture outputs,
   reproducible manifests, ownership check and staged native acceptance.
5. **Transactions**: atomic install and delete, system+package upgrade,
   rollback, protected system state, native QEMU recovery tests.
6. **Usability**: progress/errors, installed state, cache cleanup and optional
   GUI integration. Search must remain usable without running code from a
   catalog.

Implement and qualify each milestone before promoting it; do not make a
placeholder command print success. Extend contracts only when an actual
operation requires them.

Host preview now also implements `pbc -u --plan` with two explicitly pinned
local release manifests, independent trusted sequence high-water, and a
rollback identity. Bare `-u`, native install/activation, publisher trust,
durable high-water, and boot-generation selection are not implemented by
this preview. Recipes remain the source of truth; an optional verified
release artifact cache may avoid repeated local builds without requiring
binary artifacts inside Git history.

The host artifact selector now prefers a complete locally verified prebuilt
bundle when independently advertised and pinned; otherwise it returns a
source-build-required plan. A corrupt or incomplete advertised bundle is an
error rather than an implicit source fallback. This is not a native installer,
network release client, or source executor.
