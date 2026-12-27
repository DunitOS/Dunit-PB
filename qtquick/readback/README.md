# QtQuick software backing-store readback follow-up

Separate ordinary native x86 QEMU witness for exact new readback QPA plugin
c296b898122c4931fcf1beba97b1e13d441892650fc6474780a74e4b4024bfad,
bridge 72440cc9b7e23e23ac7d6e5d51ea56482b4f70d639ddf6cb1c00076b585b946a,
and clipboard-enabled production WM de358716d30ca636146c7b1a169192433266ba19f0f6bbffaaab88b8abbffaeb.
Existing exact QtQuick and QtQml libraries unchanged; no module rebuild.

Use the same software-renderer fixture workflow with the new exact pins.
The added QPA QPlatformBackingStore::toImage implementation returns an owned
copy of its one local raster image. Actual QQuickWindow::grabWindow() returns
320×240 images before and after the real QMP click, compares same four exact
RGB values as the original real framebuffer witness, and retains the initial
QImage while updating the scene. The original snapshot's exact four pixels
remain unchanged after the second readback. Host independently checks the
same four exact framebuffer pixels before and after the click. First run's
initial native window image was exact but host screenshot caught the normal
compositor fade; same exact ISO and binary rerun with 700ms screenshot settle.
Native 2MiB guarded adopted GUI worker joined, client Exit0 and reaped. This
qualifies only ordinary owned software backing-store readback in the observed
single-window scene, not global screen capture, GPU, ARM, hostile input or
broad performance/security behavior.
