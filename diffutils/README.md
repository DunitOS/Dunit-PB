# GNU Diffutils 3.12

Source: https://ftp.gnu.org/gnu/diffutils/diffutils-3.12.tar.xz
Exact SHA256 `7c8b7f9fc8609141fdea9cece85249d308624391ff61dedaf528fcb337727dfd`.
The release signature was cryptographically valid against the GNU-published
keyring, signer fingerprint `155D3FC500C834486D1EEA677FD9FCCB000BEEEE`;
the source archive and original detached signature are retained separately.
GPL-3.0-or-later; individual gnulib files have other GPL-compatible notices.

Set `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`, optionally
`DIFFUTILS_TARBALL` (cached exact official archive) and `JOBS`.
The source-only recipe verifies archive SHA256 and cross-builds actual
native static binaries. It installs only `/app/diff` and `/app/cmp` and the
upstream license. The other upstream commands, diff3 and sdiff, are not built
or claimed. No target test binary is executed on the build host.
A conservative gnulib cache selection avoids a locale test that otherwise
tries to execute target code during a cross-build. The host GCC's Linux
platform macros are disabled for the target; Dunit does not claim Linux's
fault-stack/mincore or file syscall behavior.

The native baseline exposed a serious false-equality shortcut: Dunit's
current stat ABI has no device/inode identity, so equal placeholder zeros
can wrongly label distinct same-size files as the same. The target-only
patch makes unknown identity ineligible for that shortcut. Diff also
attempted unsupported `openat(AT_FDCWD, ...)`; the target-only adapter uses
actual path-based open for precisely the equivalent AT_FDCWD/absolute forms,
passing flags unchanged. Real dirfd-relative requests remain unsupported
and never silently resolve against cwd. No ownership, permissions, unknown
metadata or kernel capabilities are synthesized.

The receipt qualifies regular-file text/binary comparisons, line and unified
diffs, equal/different exits, case-insensitivity, and selected failure paths
in a real x86_64 Dunit QEMU guest. It does not claim full GNU Diffutils suite,
recursive directory traversal, symbolic-link features, external pagination,
or ARM runtime support. Unknown native metadata (e.g. inode, permissions,
timestamps) stays unknown. Explicit labels are used for deterministic
unified headers.
