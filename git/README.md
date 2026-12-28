# Git 2.98.0 — experimental native qualification, not full Git readiness

This source-only recipe builds upstream Git commit
`dec13ab65fd1479d0d70a320aeac692fd289dcf2` from the official Git mirror.
Git is primarily GPL-2.0-only; the xdiff and portions of compat (including
the bundled regex implementation used here) have LGPL-2.1-or-later and
other individual notices. The recipe retains both upstream license texts;
the pinned source and downstream patch remain available. No compiled
binaries are part of this package-base directory.

Build against actual native static Dunit musl and the staged zlib package.
Supply `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DUNIT_ZLIB_PREFIX` (the dependency's
`system/` prefix), `DESTDIR`, optionally `GIT_SRC` and `JOBS`.
Git's documented C-only and bundled regex flags (`NO_RUST` and
`NO_REGEX`) avoid host ABI linkage. Networking/TLS, Perl/Python/Tcl
helpers and pthreads are intentionally not built in this profile.

The sole target-specific source patch replaces a config/exclude-file
**read** preflight with a real O_RDONLY open and close on Dunit. It
preserves the error and all write/execute and repository ownership checks.
A native file-read capability is not a fabricated POSIX permission result.
With this patch the actual CLI reports the upstream version and computes
exact Git blob hashes; the native read-only config operation is also tested.
The unpatched native ELF fails even --version because Dunit deliberately
rejects R_OK permission queries.

**Repository mutation remains blocked.** Non-bare init fails at a real
worktree X_OK directory check. Bare init fails at the W_OK read-only
config overwrite protection. Dunit does not implement chmod/ownership
metadata required by the existing upstream locking and config-update
logic; the recipe deliberately does not bypass those checks, fake them,
or treat a stat metadata placeholder as verified ownership. Do not
advertise init/add/commit/log, clone/pull/push, hooks, remote networking,
persistent repositories, or ARM support as working. The native evidence
receipt explicitly lists successes and retained errors.

A separate [experimental direct HTTPS helper](https-experimental/README.md)
has passed native controlled-peer TLS 1.3 ref-listing, unrelated-CA refusal,
and refusal of explicitly disabled verification. It is not the ordinary
Git executable's managed child transport, nor a working clone/fetch/push.

A [private workspace candidate](workspace-experimental/README.md) additionally
qualifies new ordinary and bare repositories using actual native ownership
and atomic file operations, on an isolated candidate kernel. This is not a
stock installable Git recipe or a complete local Git workflow.
