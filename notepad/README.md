# Notepad 0.5.1 native Qt6 candidate (x86-64)

This is the existing upstream GPL-3.0 Notepad text editor by zurg3, not a
rewritten demo. Upstream is derived from the Qt Notepad example and has
its own menus, toolbar, settings and original icons. The pinned **Qt6**
source is [commit 15756723441db956c385652f2da572a63efe70ef](https://github.com/zurg3/notepad/tree/15756723441db956c385652f2da572a63efe70ef);
the older v0.5.1 tag still uses Qt5 and is deliberately not selected.
Use the [official source archive](https://codeload.github.com/zurg3/notepad/tar.gz/15756723441db956c385652f2da572a63efe70ef)
with SHA-256 `80ed1ebbc71cbbc8ecd142cba58a8ce4585acd7375c0e83a02295102e06e9493`.

## Build

The unmodified original C++ source, UI and resource files are compiled using
the real Qt 6.12.1 host uic, moc and rcc with the native Dunit C++ profile.
The only additional compilation unit imports the qualified static QPA.
Use `build-candidate.sh` with:

- `CANDIDATE_DIR`: completed qualified [QtWidgets](../qtwidgets/README.md) build.
- `PRINTSUPPORT_BUILD`: separately qualified [QtPrintSupport](../qtprintsupport/README.md)
  module build inside the same Qt project build directory. Its actual
  exported generated feature headers take precedence over the unbuilt
  base-tree PrintSupport placeholders; no feature macro is overridden.
- `QPA_TITLE_PLUGIN` and `QPA_TITLE_BRIDGE`: exact archives from the
  [scoped-title QPA](../qtgui/qpa/title/README.md) candidate.
- `NOTEPAD_SRC`: pinned official upstream tar.gz above.
- `DUNIT_OS_ROOT`: clean SDK/integration checkout e67be02270214a561257acc76e6bdbd4564be46b.
- `DUNIT_LLVM_BIN`: exact qualified LLVM 23.1.5 tools.

The recipe verifies static Qt libraries/resource objects, separately built
PrintSupport library and feature config, QPA archives, all newly compiled app
objects and the final native ELF digest before staging. The real upstream
print method compiles with its existing feature guards: the qualified
PrintSupport profile does not include printdialog or CUPS. No printing or
dialog printing behavior is claimed for this application.
Output: `/app/notepad`, ordinary GUI manifest, original icon and GPL license.
No app installation or desktop configuration changes are carried out.

## Native tested scope

Real x86-64 BIOS QEMU on the exact native title compositor (Dunit-WM
497616921c5f00e937d5b082e8cfab0154ae10da) rendered the actual editor.
The real Open toolbar action opened the upstream QFileDialog; normal QMP
keyboard entry selected the generated local read-only file
`/assets/notepad-test.txt`. The app displayed its actual title path and
three original lines, verified by OCR. Ordinary text entry appended
`native edit ok` and the title displayed its modified marker. The real
Undo toolbar action restored the entire editor text crop pixel-for-pixel
and original OCR. Red close exited with code 0 and client reap.

See the exact [native receipt](proofs/x86_64-native.json) and
[link input pins](proofs/link-inputs.json). The optional musl syscall
diagnostics and QPA warning about unsupported size-hint propagation remain.
No general writable paths, file permission or metadata guarantees, printing,
clipboard, persistence, complex formatting,
arbitrary QFileDialog/permissions behavior, full POSIX or Qt, network,
GPU, ARM or physical hardware claim.


A [separate native Save As/reopen witness](proofs/x86_64-save-reopen.json)
uses the exact same executable and boot image. Real keyboard input created
the 22-byte ASCII text `native save witness 73`. The app's ordinary Save As
dialog wrote it to the fresh volatile path `/tmp/notepad-proof-out.txt`,
showing the File saved status. The actual New action cleared the document.
The real Open dialog's /tmp listing displayed the new file as 22 bytes,
text/plain. Selecting that file reopened the exact rendered text (OCR
matched, saved/reopened text pixels matched excluding the one-pixel caret).
The app exited with code 0 and client reap. No permissions were relaxed,
no pre-existing file overwritten and no host backing file was involved.
This is a narrow ordinary RAM-VFS Save As and reopen result, not a byte-level
checksum, persistence across reboot, arbitrary writable-path, general
file permissions, overwrite safety, print or broader Qt claim.

The [separate scoped clipboard witness](clipboard-witness/README.md)
qualifies actual copy/paste between two native instances on the later QPA.
