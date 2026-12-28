# QtConcurrent 6.12.1 native x86 static candidate

Resolves the previous feature-off blocker, without editing frozen headers.
Approved upstream QtBase 6.12.1 release archive SHA256
cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53 plus
existing PB QtCore/Gui/Widgets native profile patches. The isolated
configuration is identical to QtGuiCandidate except FEATURE_concurrent=ON.
QtCore public/private generated module configs byte-identical; global
qconfig.h only changes concurrent -1→1 and removes QT_NO_CONCURRENT.
All feature cache booleans compare identical except concurrent.
Exact previously qualified old Dunit C++ profile; no strict successor
musl mixing.

Fresh 307-step build yielded real libQt6Concurrent.a SHA256
bbe8d2106916ff156f4d64e32da8dd9feb5b4cc0c6d344ca8077920cdd504709.
Core + bundled PCRE2/ZLIB rebuilt and byte-identical to frozen archives.
Old GUI/Widgets archives untouched; no new Gui/Widgets claim made here.

Actual trusted ordinary QEMU x86 DWM launch, no network device.
Native fixture mapped 64 values in original order on two distinct workers,
ordered reduced 64 values with sum=14432, separate run=151, pool completion,
actual worker exit, application Exit0 and WM reap. Independent unchanged
Core app regression passed Qt 6.12.1/version, UTF8/16/32, QByteArray,
case and numeric exactness, real queued callback and event loop timer,
Exit0 and WM reap. Bounded proof only, not complete QtConcurrent API,
conformance/security, ARM/physical, QtQuick, GUI, or all apps.
Exact future strict/new-musl ABI requires separate requalification.

Build: prepare pinned exact QtGuiCandidate via existing PB QtBase recipe,
set CANDIDATE_DIR to immutable checkout, CONCURRENT_WORK to fresh directory,
source approved runtime env and run build-candidate.sh. For native fixture
generate a new approved project profile (source-root CONCURRENT_WORK,
identical runtime-inputs) and copy exact mkspecs and double-conversion
source headers into CONCURRENT_WORK/mkspecs and
CONCURRENT_WORK/fixture/thirdparty/double-conversion, respectively.
Copy tests sources/scripts to fixture directory; execute build-witnesses.sh
CANDIDATE_DIR CONCURRENT_WORK DunitOS-root. QEMU runner uses actual
reconstructed native desktop template, no historical fixture replacement.
