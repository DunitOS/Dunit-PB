# libwpe 1.16.3 (native x86_64 static)
Experimental Dunit SDK dependency for WPE WebKit, **not WPE WebKit itself**. The official 1.16.3 release SHA256 matches the publisher's [release checksum](https://wpewebkit.org/releases/libwpe-1.16.3.tar.xz.sums). The build uses the upstream static translation-unit list and original source, with the upstream XKB option disabled. The two Khronos header byte pins come from the qualified libepoxy package; the Khronos opaque native-type option is used without claiming an EGL provider or X11/Wayland support.

The link requires a caller-owned static `_wpe_loader_interface` symbol as upstream specifies. The test only registers a view interface; unsupported renderer-host access explicitly fails with ENOTSUP and unregistered process provider launch returns -1. No guest EGL/GLES, compositor, WebKit WebProcess, Web page, media, clipboard, system keyboard policy, or browser sandbox is supplied by this package.

Native QEMU x86_64 qualification on 2026-12-29, d5b2f9c kernel SHA256 `74bb69c9736f2eaee754a7a30f4fd22b1288bf39c20af470717110bedfeea87d`: real upstream callback dispatch and lifecycle, two exact view resize notifications (final 1003x651), scale 1.5, two frame-displayed acknowledgments (not actual pixel rendering), activity transition with duplicate notification suppressed, exact refresh 60000, keyboard and pointer callbacks, keysym/Unicode conversion, no renderer and no process provider. The witness is static ET_EXEC (four checked load segments), exit 0 and clean VFS handles. The two existing refused brk ABI calls use the native allocator's fallback; no fault or panic. Initial archive SHA256 `d255ed46c48f6712b40fcc2e3835ecbe2021b5ba9ef4ebf5e55ae532cddb4786` (58,966 bytes), witness SHA256 `77b32ebfa2f47bc6685394d563a5247a13cc38ac92e87799e3e7f57478e373a4`. No AArch64 or physical hardware claim.

For a real browser milestone, WPEWebKit still needs an actual native software rendering backend and process provider; the kernel and browser IPC contracts are not replaced by this dependency. The absence of EGL is explicit.

Fresh standalone package replay: source checksum and both Khronos headers verified, fresh strict runtime profile generated and matched; installed archive 58,726 bytes SHA256 `cc7ae31747e5a17323360af73474f778d60e0b6215d2963a9db1305749081af2`, exact package witness SHA256 `281e2d9e88aa5ed63e07fc315fa76b01b255224f606f895d87f9531743bc6a61`. The compile's recorded source paths differ from the initial working-tree build, so this is not a byte-for-byte reproducibility claim. Packaged witness passed the same native QEMU test (4.25-second command, exit 0, VFS handles clean; zero missing markers and forbidden hits).

## Source compilation inside Dunit

2027-01-02: actual source-only guest builds in BIOS and UEFI ran native
Clang, LLD and LLVM ar on all 13 upstream C/C++ translation units. Both
produced identical 57,590-byte static archives (SHA-256
`11f3e1e97c68a03c302390b583c0cdea09e5a3dcea362626e9b4ce9784803dc1`)
and identical native view and real C++ pasteboard witness executables.
Both tests ran and exited 0; all 18 outputs were independently hashed in
the guest and all 24 child steps were reaped on each boot. The staged
source is the original pinned release, and the fixture input inventory
and witnesses reproduced exactly. This is native source compilation,
not a public `pbc -i libwpe` transaction or a complete browser.

See [source-only guest fixture](tests/native-source-guest/README.md)
and [qualification receipt](proofs/x86_64-native-source.json).
