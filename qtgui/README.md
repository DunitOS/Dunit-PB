# QtGui 6.12.1 native raster candidate

This is an experimental **static, x86_64 Dunit SDK build**, not an installed
Qt package or a platform plugin. It extends the pinned QtCore candidate; the
same verified musl, LLVM 23.1.5, static libc++ runtime, CMake 3.31.6 and Qt host
tools are required. Run `build-candidate.sh` with the environment documented
in [QtCore](../qtcore/README.md). The common builder retains the QtCore-only
default. The raster profile uses actual bundled FreeType, HarfBuzz and libpng;
OpenGL/EGL, Vulkan, X11/Wayland, QtWidgets and QtNetwork are off. No host
libraries or foreign binaries are linked.

The native witness is an ordinary spawned child, admitted by the same
read-only launch attestation as QtCore. It uses QCoreApplication plus QImage,
QPainter, clipped/translated fills and PNG encode/decode. All 2,881 pixels
are compared against an independent integer oracle and the decoded image.
It does **not** create a QGuiApplication, screen or window, so QPA and desktop
integration, actual font shaping, general image formats, printing, GPU,
dynamic packages, ARM and physical hardware are not qualified here.

Two QEMU BIOS/TCG runs with 1 and 2 vCPUs produced Exit0 and clean VFS handles.
The initial 2-vCPU run failed to deliver the shell command using the default
input/settle timings; the longer post-boot/settle windows were used on retry.
The successful runs encountered musl/Qt optional brk, readlink and statx
sentinels returned as unsupported by the kernel; these were not implemented
or impersonated to facilitate the witness. The result qualifies only the
observed raster operations, not general filesystem semantics.

All eight libraries/executable artifacts match a clean replay byte for byte.

A separately pinned [QtSvg/QtSvgWidgets candidate](../qtsvg/README.md)
adds verified native rendering of a small generated benign SVG.

A separately pinned [JPEG plugin candidate](../qtjpeg/README.md)
qualifies QImageReader/Writer native JPEG encode and decode of generated pixels.

A separately pinned [WebP static plugin candidate](../qtwebp/README.md)
qualifies lossless generated RGB/RGBA native image encode/decode.

A separately pinned [TIFF static plugin candidate](../qttiff/README.md)
qualifies uncompressed generated RGB/RGBA native image encode/decode.
