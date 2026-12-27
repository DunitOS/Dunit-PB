# GObject 2.90.3 — native static call-only profile

Built from the same official checksummed GLib 2.90.3 release as glib-core.
The explicit Dunit profile builds GLib and GObject using the isolated
libffi-call 3.8.3 dependency, not standard full libffi. Its plain SysV
call path does not include runtime-generated closure/trampoline APIs.
No GIO, GIRepository, GModule, GThread, introspection or target tools
are built or qualified. The reproduced GLib core archive is byte-equal
to the existing glib-core recipe and is not staged twice.
GObject archive, public headers and pkg-config data matched two independent
builds. Compiler warnings in upstream code remain in the proof logs.

Native QEMU BIOS x86_64, two CPUs, no NIC, exact strict candidate kernel.
An independent application creates an actual GObject subclass, sets and
reads an integer property, connects a known local C callback to a generic
mixed int/double signal, checks two results via ordinary emission and
explicit GValue emission, disconnects, and verifies weak-pointer clearing
after object unref. Process exit0, clean VFS. Existing brk fallback
diagnostics retained. No language-binding closure allocation, full
GObject conformance, GIO/GTK itself, ARM or security claim.
