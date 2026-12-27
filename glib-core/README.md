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
