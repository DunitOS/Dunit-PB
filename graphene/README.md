# Graphene 1.10.8 — native scalar graphics math

Official upstream release tag 1.10.8 peeled to pinned commit
4e2578450809c2099400cf85caf18eafcd7100aa; signature not independently checked.
Static native x86_64 Dunit musl build, no host library fallback. Meson
cross profile disables vector/SSE/NEON fast paths, GObject types, introspection
and tests. This is the scalar math foundation only, not the full GTK
integration. Two independent builds produced identical archive, headers
and pkg-config data.

Native QEMU BIOS x86_64, two CPUs, no NIC: independently linked witness
checks vector dot/cross, exact rectangle intersection and translation/inverse
matrix roundtrip to original point. Process exit0, clean VFS. No GObject,
display/GPU, SIMD, ARM or broad numerical conformance claim.
