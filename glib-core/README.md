# GLib 2.90.3 — core utility library only

Official stable release with publisher SHA-256 manifest checked.
Static x86_64 Dunit musl build, exact interpreter-only PCRE2 and zlib.
The explicit build-profile patch omits GObject, GIO, GModule, GThread,
GIRepository, tools and their libffi dependency; the ordinary upstream
full-build default is not changed. The staged library is only
libglib-2.0 with its own headers and pkg-config data, not a complete GLib
distribution and not a sufficient GTK dependency.

Dunit target identity does not pretend to be Linux. Actual native C ABI
probes determine the cross properties (C99 snprintf/vsnprintf, positional
printf, strlcpy, downward stack, no proc cmdline; va_list assignment is
rejected by the real target compiler). Existing native poll and pipe
operations are used because eventfd and ppoll return ENOSYS. A file descriptor
path query returns G_FILE_ERROR_NOSYS, never fabricated paths. No host
libatomic fallback is used. The first native attempt emitted a ppoll warning;
the corrected real native guest has none and actually checks pipe readiness
and a timed main-context source with monotonic elapsed time, not just a timer
return.

In QEMU BIOS x86_64, two CPUs, no NIC, exact strict candidate kernel,
the independent fixture checks string formatting, dynamic array and hash,
PCRE2 interpreter, UTF-8, pipe poll readiness, timed main-context callback and
explicit unsupported descriptor path. Exit0, clean VFS, and no raw ppoll or
eventfd calls. Existing brk fallback diagnostics remain. Two clean builds
match the archive, generated and upstream headers, and pkg-config data.
No GObject/GIO, arbitrary inputs, broad event-loop coverage, ARM or security
guarantee.

## Current Dunit static non-instrumented compatibility revision
The explicit static Dunit build now sets G_DUNIT_STATIC_NO_RUNTIME_LSAN. The private upstream header excludes only optional dynamic discovery of LeakSanitizer weak hooks in this Dunit-specific non-instrumented profile. Actual ASAN-instrumented builds and other targets retain upstream behavior. No C++ runtime, ELF checker, loader, kernel, or permission policy changes and no fake symbols. The change removes the weak unresolved LSan symbols from native SDK-linked applications; exact canonical archives and updated dependency hashes are recorded in the current receipt. The previous ordinary native fixture was rebuilt through the genuine matching LLVM static C++ project linker and passes the unchanged ELF validator, then runs on two genuine x86 QEMU boots with Exit0/VFS clean. This supersedes older artifact hashes/proof IDs above. Any sanitizer qualification remains separate and untested.
An additional ordinary GThread/GMutex/GCond/GAsyncQueue worker/join witness passed both native runs. This qualifies only that fixed worker lifecycle, not general concurrency or threading support.
