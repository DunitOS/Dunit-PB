# SQLite 3.55.0 — native in-memory qualification

Official 2026-12-07 release amalgamation and upstream shell, built through
the Dunit musl static toolchain. The source and archive are independently
checked against the upstream published SHA3-256 values as well as the
recipe's immutable SHA-256. The upstream public-domain dedication
("blessing") is preserved with the staged headers and license notice.

Upstream: [release 3.55.0](https://sqlite.org/releaselog/3_55_0.html),
[official download hashes](https://sqlite.org/download.html), and
[public-domain status](https://sqlite.org/copyright.html).

## Qualified scope

- x86_64 native static `sqlite3` CLI and `libsqlite3.a`, built from the
  same reviewed source/configuration, with exact byte-identical fresh
  rebuild.
- Actual single-process in-memory SQL via library prepared/bound
  statements, transaction commit/rollback, exact binary values, SELECT,
  `PRAGMA integrity_check` and close. Actual SQLite CLI child process
  executes ordinary SQL with exact two ordered output rows and integrity
  result, exit zero.
- **File databases are not yet qualified.** Actual ordinary Unix VFS
  open returns SQLITE_CANTOPEN (14), system EOPNOTSUPP (95), with no
  database file created; actual CLI exits 1 with the expected error.
  Native regular-file diagnostics isolate `O_NOFOLLOW` (the safe open
  flag used by upstream SQLite). Plain regular-file open, O_CLOEXEC and
  O_LARGEFILE pass; O_NOFOLLOW alone and the exact SQLite open flags fail.
  F_GETLK/F_SETLK independently return EOPNOTSUPP; pread, pwrite, and
  fdatasync return ENOSYS. Ordinary fsync returned success on volatile
  MemFS only, not a persistent storage or power-loss guarantee.

No no-lock VFS, sync-off, custom VFS or weakened open flags are used to
claim unsupported file operation. WAL, mmap, external extension loading,
and the shell's system-command integration are deliberately omitted in
this build; ordinary rollback-journal/sync behavior remains upstream.
No persistent file commit/close/reopen, multi-process database,
physical storage, ARM or whole upstream suite claim is made.

See [x86_64 receipt](proofs/x86_64.json). Tests are opt-in private
fixtures, not installed program payload. The memory CLI witness passes
multiple normal SQL arguments of at most 128 bytes each, honoring the
existing native SpawnArgs contract.

The package also stages `system/lib/pkgconfig/sqlite3.pc`, generated from the
exact upstream release template with the actual native static configuration
(`/system` prefix, `-lsqlite3`, private `-lm -pthread`; no optional zlib,
dlopen or ICU linkage). This metadata names the same real archive/header;
it does not enable any additional SQLite feature or change the prior native
in-memory qualification. Use a target-only pkg-config root rather than host
SQLite metadata when consuming the library.

See [metadata-only exact rebuild receipt](proofs/metadata-2026-12-31.json).
