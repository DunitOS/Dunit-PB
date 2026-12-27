# Graphene 1.10.8 — native scalar graphics math and GObject boxed types

Official upstream release tag 1.10.8 peeled to pinned commit
4e2578450809c2099400cf85caf18eafcd7100aa; signature not independently checked.
The native static x86_64 Dunit musl build enables real upstream GObject
integration, scalar math only; no SIMD, introspection or target tools. This
supersedes the scalar-only recipe rather than installing conflicting archives.
The original scalar receipt is preserved in proofs/x86_64-scalar-prior.json.

Set DUNIT_SYSROOT to the exact qualified f183d7fb… musl SDK,
DUNIT_NATIVE_CC to the native C build compiler, DUNIT_GRAPHENE_DEPS to the
verified merged dependency stage, DESTDIR to an empty target stage, and
optionally GRAPHENE_SRC to the pinned upstream repository. The recipe
verifies the exact 129 target dependency files and copies only those files
into its private pkg-config root (GLib/GObject, call-only libffi, PCRE2,
zlib). No host GLib or other host libraries; no fallback to disabled
GObject support. The standard upstream graphene-1.0 and
graphene-gobject-1.0 pkg-config modules resolve the same archive and its real
GObject dependency. There is no separate duplicate math archive.

Two clean full build stages and both independently linked fixture ELF pairs
match byte-for-byte. The earlier scalar-only archive was also rebuilt with
the exact same original SHA-256; all 18 original scalar object members are
byte-identical in the integrated 19-member archive. Only the real upstream
graphene-gobject.c.o is added. No upstream source patch required.

Native QEMU BIOS x86_64, two CPUs, no NIC, exact known strict candidate kernel
(first-party prior proof, not a claim about latest main): original vector
dot/cross, rectangle intersection, and matrix translation/inverse witness
unchanged. New witness registers all 17 actual distinct boxed GTypes by name,
checks ordinary GValue point copies survive source mutation and value
destruction, explicit boxed duplication/free, rectangle copy and boxed
property spec, actual matrix copy and inverse transform. Both witnesses
exit zero and leave VFS handles clean. Historical brk and compatibility-only
initial-stack entropy diagnostics are retained; this is a narrow trusted-local
functional qualification, not an entropy or security assurance test.

No GTK application or renderer, GPU, introspection, dynamic libraries,
language-binding closures, hostile inputs, full GObject/Graphene conformance,
concurrent type registration, physical hardware or AArch64 claim.
