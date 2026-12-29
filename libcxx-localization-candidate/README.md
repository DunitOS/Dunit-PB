# Opt-in native libc++ narrow locale and iostream profile

Experimental separate runtime for Dunit compiler bootstrap. **Not a replacement
for the existing strict default runtime and not a ready PBC package.**

LLVM 23.1.5 disables localization in the original SDK profile, so the real
basic_ostream, raw iostream, stringstream, and locale facets are absent.
The isolated source patch allows the existing upstream musl locale backend
for the real Dunit target through an explicit __DUNIT__ check. It does not
define __linux__, implement fake locales, or change any libc syscall behavior.
The underlying musl functions already perform actual builtin C/C.UTF-8
locale switching, TLS locale selection, ctype and langinfo operations.
External named locale files are not qualified; musl may fall back to builtin
data when no locale map is present.

The build enables localization, preserves filesystem-configured headers and
features, and leaves wide chars, random_device, timezone database disabled.
Pinned input source, libc archive, target CRT, selected sysroot headers,
strict ABI/unwind and builtins hashes are checked by build-candidate.sh.
The verified host LLVM package archive SHA256 is
5209ea242e3328691dc13c77067fc89ab896c9fa7255789ba9eaf4ea4140f132;
verify it before extracting host tools (version check alone is not identity).

Current QEMU acceptance:
* Kernel SHA256 74bb69c9736f2eaee754a7a30f4fd22b1288bf39c20af470717110bedfeea87d.
* Native libc++ archive 1,844,518 bytes, SHA256
  ca76e4cb5d4fff73a29cc6b7776859c4034edeb70fdb8642a6d1d20118e03c39.
* 53 audited native Dunit compile commands including actual locale.cpp,
  ios.cpp, iostream.cpp, ostream.cpp, regex.cpp. All use exact target and
  -nostdinc. No host C++ libraries linked.
* Witness SHA256 ddf24cc548efe37505d47e71832852fb3d69ddd04c2eda9003114d9feaacee63,
  static ET_EXEC x86_64, loader ELF gate passed, 4 load segments.
* Real libc C→UTF-8→original locale codeset transitions. Narrow C++ classic
  C locale facet and decimal/ctype checks. Genuine stringstream insertion
  and extraction, std::cout flush. Exact marker:
  DUNIT_REAL_IOSTREAM_PASS ascii=UTF-8 text=value=2a 19.25 input=42 green
  Exit 0, VFS handles clean. Full scoped receipt in proofs/current-qemu.json.

Use build-candidate.sh with isolated local inputs and empty BUILD_ROOT. Place
resulting locale-probe in a current Dunit test ISO as /app/locale-probe and
run the tests/qemu-markers.json manifest. Rebuilds need their own receipts;
the artifact above identifies this run only.

The scoped witness does not qualify every libc++ facility, arbitrary named
locales, wide-character streams, file streams, shared libraries, complete
C++23 standard library, or ARM64. It is not proof of native Clang or LLD
execution. No default-runtime mutation or automatic install is authorized.
