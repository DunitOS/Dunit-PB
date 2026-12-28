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
Old GUI/Widgets archives untouched. A separate fresh integration profile
rebuild also proved Core, Gui, Widgets, all five bundled archives, and six
RCC initializer objects byte-for-byte identical; exact full pins are in
recipe/full-candidate.sha256. Public/private module configs remained
identical, with only the legitimate global QtConcurrent flag change.

Actual trusted ordinary QEMU x86 DWM launch, no network device.
Native fixture mapped 64 values in original order on two distinct workers,
ordered reduced 64 values with sum=14432, separate run=151, pool completion,
actual worker exit, application Exit0 and WM reap. Independent unchanged
Core app regression passed Qt 6.12.1/version, UTF8/16/32, QByteArray,
case and numeric exactness, real queued callback and event loop timer,
Exit0 and WM reap. Bounded proof only, not complete QtConcurrent API,
conformance/security, ARM/physical, QtQuick, all GUI features, or all apps.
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

## Fresh Widgets integration baseline

After the original Concurrent/Core gates, build-widgets-integration.sh
rebuilds the same isolated native configuration's Gui/Widgets and actual
static RESOURCE initializer objects, validates exact full candidate pins
and byte-for-byte equivalence against the unchanged approved QtBase.
No new Qt target source patch or frozen-header edit. Actual native existing
CMake consumer sample rebuilt using the new profile's imports/headers,
with known pinned QPA/bridge because all binary dependencies were identical.
Real moc/rcc, loaded actual resource, ordinary QMP click invokes the slot,
1703 changed label pixels, close/Exit0 and WM reap (proofs/x86_64-widgets-integration.json).
This is a baseline of the combined profile, not all GUI app compatibility.

The isolated build was configured with the immutable QtGuiCandidate source
and separate path. Its platform export names that original native mkspec
outside the new project root; the SDK correctly refuses the external path.
The guarded consumer-only recipe/relocate-mkspec.cmake validates the original
and copied native qplatformdefs.h/qmake.conf SHA256, then relocates only
that exact include-list entry to the identical project-local mkspec files.
Include it after the existing explicit DunitQtPlatform.cmake imported-target
checks. It neither modifies the generated target feature definition nor
changes the SDK input guard. This helper assumes the exact approved source
directory is named QtGuiCandidate. The combined profile can now be used as
the starting point for individual native third-party app qualification.
