# QtQuick 6.12.1 native x86 software scene candidate

Experimental static extension of exact QtQml interpreter native candidate
SHA d1cbfd7269a59abfa4bb30afb68f4f85f9e2269f3a0230391110e5c22e3868e6,
same pinned QtGui/QtCore and native SDK. Adds original QtDeclarative QmlModels,
QmlMeta and Quick sources and static QtQml/Models/QtQuick plugins, with Dunit
static exception compiler mode for those targets only. Built all modules,
actual QML registrar output, real shader assets and resource initializers.
Prior Qml and all prior QtBase archive/resource hashes exact unchanged; Qml
target dry-run had no work and original archive preserved separately.
Opengl/Vulkan remain disabled in target QtBase. The built-in upstream
QSGSoftwareAdaptation and QSGSoftwareRenderLoop use real QBackingStore;
no fake GPU backend, no JIT. Original Quick build generates shader assets
even for the software renderer, via exact official matching host qsb 6.12.1.
Host tool is only a build tool, no Qt shared libraries linked into target.

Supply original verified QtDeclarative source and original matching host
QtBase archive specified by QtQml candidate. Additional exact host package:
https://download.qt.io/online/qtsdkrepository/linux_x64/desktop/qt6_6121/qt6_6121/qt.qt6.6121.addons.qtshadertools.linux_gcc_64/6.12.1-0-202611180427qtshadertools-Linux-RHEL_9_6-GCC-Linux-RHEL_9_6-X86_64.7z
official HTTP SHA-256 digest verified:
2bedd95167d4af3ae0fde66bcf018cc464ebad151d4c9cbd6a085c1b807f43fb.
Exact Qt6DBus host library extracted from the already pinned matching host
QtBase solely because qsb's host QtGui requires it. No Dunit target DBus
implementation is made or qualified here.

Run interpreter candidate first in QUICK_WORK, then build-candidate.sh
applying only extra QmlModels/QmlMeta/Quick target selection & compiler flags.
The script preflights no Qml archive/object rebuild, and verifies unchanged
archives afterwards. Set exact original static modal-identity QPA plugin/bridge
pins and run tests/build-fixture.sh, pack-fixture.sh and live.py against
qualified ordinary native GUI overlay template, minimal base kernel,
and exact V3 compositor d52368e8ce6a5d1b1bc5abb73244b61b6f8aa1b94fa4ee77c5d744067cec2190.
Consolidated build recipe records successful steps; independent alternate-path
replay has not been performed.

Actual QEMU BIOS 2 vCPU/1024MiB/no NIC native scene: ordinary process entry
stack is 64KiB, less than QV4 unchanged stack safety margin. Fixture process
main thread does not call Qt; it creates a real guarded 2MiB pthread, queries
actual 2,099,832-byte stack plus 4096 guard, creates QGuiApplication as first
Qt application call on the worker, verifies QThread::isMainThread() and native
platform dunit. All GUI/QML work belongs to this single adopted Qt main thread,
original process-entry thread only joins. Requests explicit software backend
and basic render loop; checks QSGRendererInterface::Software, not merely
configuration. Genuine upstream QtQuick import from static plugin/resource,
real QQmlComponent Rectangle tree + MouseArea, QQuickWindow exposed on the
native desktop, frameSwapped events before/after actual input.
Host independent framebuffer reads four exact RGB pixels before and four after
ordinary QMP click (485,176). MouseArea QML property increments once, blue
(39,107,217) becomes green (49,203,120), other colors remain exact, native
thread joins, app GUI Exit0 and compositor reaps client.

The original diagnostic image already showed the four exact colors, but
QQuickWindow::grabWindow() returned empty because the pinned QPA does not yet
implement QPlatformBackingStore::toImage(). The initial strict readback
fixture timed out; diagnostic preserved. Final actual scene/input proof uses
real framebuffer pixel oracle, explicitly logs backing-store readback absent,
and would compare actual window readback against same colors if nonempty.
No claim of working window-grab API in this exact QPA pin, no fake readback.

No QtQuickControls, animations, general QtQuick/QML imports or apps, text
layout, device GPU/shader rendering, threaded renderer, screenshots API,
ARM, physical hardware, performance, hostile input or security certification.
Optional native unsupported syscall numbers remain diagnostic failures.
Source candidate only; the upstream Qt license terms remain applicable.

A [separate owned backing-store readback witness](readback/README.md)
qualifies actual grabWindow before/after input and immutable prior snapshot
using a later, separately pinned QPA profile.

A separately qualified [QtQuick Controls Basic and Layouts candidate](../qtquickcontrols/README.md)
uses the real original Button and RowLayout on the native software renderer.
