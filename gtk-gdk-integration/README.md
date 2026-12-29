# GTK 4.24.2: experimental native Dunit GDK/GSK raster integration

**Status: genuine GDK/GSK rendering and close lifecycle qualified in current DunitOS x86-64 QEMU. Not a complete GTK port, not a Gtk widget application, not an installed package or GUI toolkit distribution.** The backend is opt-in (`-Ddunit-backend=true`) and only admitted for the actual `dunit` target. It implements concrete GdkDisplay, GdkSurface/GdkToplevel/GdkPopup and GdkCairoContext subclasses using the already qualified `gtk-native-bootstrap` native raster boundary and the existing sealed authenticated Dunit Rust transport. No Qt libraries, foreign display backend, fake GPU or fake POSIX identity.

## Exact source and build

Official GNOME GTK 4.24.2 source tarball: `https://download.gnome.org/sources/gtk/4.24/gtk-4.24.2.tar.xz`, SHA-256 `05561abc25d1b1400136bf79ab68830cb4b053d1922ae97e551b3f19755bf3cb` (GNOME release checksum). `prepare-upstream.sh` verifies the tarball and previously qualified bridge header, applies `gtk-4.24.2-dunit-raster.patch`, and copies only the already verified `gtk-native-bootstrap/native_raster.*` and existing bridge private C header. The new Meson configuration resolved all mandatory target dependencies and reports `Display backends: dunit`; see `configure-evidence.txt`.

The native candidate compiled the entire upstream GDK core, GSK/GTK CSS/SVG archive closure, plus genuine GTK snapshot/debug/paintable implementation objects. The regular archive receipts (not Meson thin path tables) and individual ELF member hashes are in `regular-archives.json`: libgdk (78 objects, 1,538,852 bytes), libgdk-dunit (2 objects, 39,026 bytes), libgsk (131 objects, 2,773,358 bytes), libgtk_css (8 objects, 100,788 bytes), libgtk_svg (1 unity object, 1,074,428 bytes). Two real staging issues were resolved using existing qualified inputs: copy the matching native Cairo-GObject headers whose corresponding Cairo libraries are byte-identical to the already staged archives, and include the exact original HarfBuzz subset public header `hb-subset-depend.h`. SVG's actual upstream marshaller header was generated through its Ninja rule. No fabricated features or symbols. Cairo PNG-support macro warnings reflect the existing CPU Cairo package, not claimed PNG support in Cairo itself (GdkPixbuf/PNG are genuine separate dependencies).

Build from repository root with exact inputs:

```
GTK_SRC=/path/to/gtk-4.24.2.tar.xz OUT=/path/to/new-source ./gtk-gdk-integration/prepare-upstream.sh
GDK_SOURCE=/path/to/new-source GDK_BUILD=/path/to/new-build \
DUNIT_GDK_CROSS_FILE=/path/to/target-only-meson-cross.ini \
DUNIT_NATIVE_BRIDGE=/path/to/qualified/libdunit_qpa_private.a \
./gtk-gdk-integration/build-gdk.sh
```

Cross file must point at genuine Dunit compiler/target-only pkg-config stage and include no host target libraries. Use the qualified native dependencies recorded in the existing Dunit-PB package receipts and actual host GLib generation tools; those programs are build-only, never linked to target. The test used the restored 2.84.4 host GLib generators, target GLib 2.90.3. The compiled C objects used the native f183 sysroot; final link uses the separately verified strict SDK runtime profile (native libc 4c018503…, libc++/libc++abi/libunwind/compiler-rt provided by that profile), as in the HarfBuzz subset qualification. Use `flatten_gdk_archives.py` to convert genuine Meson thin archives to normal deterministic archives and record all object hashes.

`gdk_upstream_witness.c` is an **internal GDK-only acceptance fixture** using genuine upstream private initialization functions in the sequence used by GTK (`gdk_pre_parse`, `gdk_event_init_types`, `gsk_ensure_resources`, `gsk_render_node_init_types`) followed by `gdk_display_open`, actual `GdkToplevel`, real attached `GskCairoRenderer` and upstream GSK color nodes. It is not a public GTK application's initialization sequence. No guard was disabled. The initial direct GDK attempt failed upstream's GTK initializer guard, and the second attempt rendered and resized but failed during event type generation at close; the final v3 uses the complete genuine internal initializer and passed strict QEMU. Final static Dunit ELF SHA-256 `f89bfd278abbf7fc2295947df6e57e0e43e821c8f7c40eb94585a2cb71078551` (4 loads, 50,168 symbols); only the usual local hidden `_DYNAMIC` sentinel also present in the previously qualified strict native HarfBuzz witness remains in nm output.

## Actual current native test

`upstream-native-proof.json` and `upstream-native-proof-markers.txt` record the exact artifact hashes, result and pixel evidence. The current kernel (`d5b2f9c`) and current DWM (`12d7702`) booted authentic `init`, compositor and shared-buffer peer, then admitted the upstream witness as an ordinary real application. The genuine GDK display reported 1024×768; a real native top-level painted at 320×200 with actual GSK Cairo, then repainted at 1022×628 on a real compositor maximize. QEMU byte-read screenshots each contained exactly 3,200 opaque #33cc66 pixels (80×40), zero after real compositor close. The real GDK_DELETE event arrived, witness returned code 0 and DWM reaped it with zero remaining clients. Strict marker gate: zero missing and zero forbidden (no user fault, GDK/GSK/GLib error or critical, dropped frame or fake provider). Old-musl sentinel ENOSYS probes and GLib UID/home warnings were observed; no fake POSIX user or filesystem home is claimed. The exact private initializer used for this test does not qualify public `gtk_init`.

## Explicit remaining platform work

- GDK seat/device, HID→GdkKeymap and actual pointer/key/text events, IME/compose/clipboard/DnD and user/home integration. The current GDK-only backend processes actual screen/geometry/resize/close; raw input was validated in the lower raster witness, but the current GDK candidate does not map it to GDK seat/key events. In this test the compositor itself handled the keyboard shortcuts. Do not treat it as keyboard-capable GTK.
- Programmatic move/resize/maximize/minimize/fullscreen, decoration/title/platform settings, input shapes, popup reposition and autohide; native related popup create is compiled, not runtime-qualified. Hide retires this narrow surface and requires explicitly constructing a new GdkSurface; no silently recreated surface or fake success. No GL/EGL driver/Vulkan or ARM claim.
- Complete `libgtk` static/shared widget library and a real `gtk_init`-using upstream native GtkWidget application: window, buttons, text input, menus/popups, resize/close. This is the next acceptance checkpoint, not already done.

Do **not** package or present this as completed GTK. This is the first actual upstream native rendering checkpoint; source-only so the next work can test and extend the same contract.
