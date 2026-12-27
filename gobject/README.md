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

## Current Dunit static non-instrumented compatibility revision
The explicit static Dunit build now sets G_DUNIT_STATIC_NO_RUNTIME_LSAN. The private upstream header excludes only optional dynamic discovery of LeakSanitizer weak hooks in this Dunit-specific non-instrumented profile. Actual ASAN-instrumented builds and other targets retain upstream behavior. No C++ runtime, ELF checker, loader, kernel, or permission policy changes and no fake symbols. The change removes the weak unresolved LSan symbols from native SDK-linked applications; exact canonical archives and updated dependency hashes are recorded in the current receipt. The previous ordinary native fixture was rebuilt through the genuine matching LLVM static C++ project linker and passes the unchanged ELF validator, then runs on two genuine x86 QEMU boots with Exit0/VFS clean. This supersedes older artifact hashes/proof IDs above. Any sanitizer qualification remains separate and untested.
