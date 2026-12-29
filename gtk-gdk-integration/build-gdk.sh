#!/bin/sh
# Build upstream GDK and genuine GSK/CSS/SVG/snapshot closure, not full GTK.
set -eu
: "${GDK_SOURCE:?prepared GTK source directory}"
: "${GDK_BUILD:?new Meson build directory}"
: "${DUNIT_GDK_CROSS_FILE:?strict target-only Meson cross file}"
: "${DUNIT_NATIVE_BRIDGE:?exact qualified native multi-surface bridge archive}"
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
bridge=$(realpath "$DUNIT_NATIVE_BRIDGE")
printf '%s  %s\n' 980fede4310f47d640e2a8e054b6f3a67ee69cb8d657573dd2d6ffc9c7d22dd8 "$bridge" | sha256sum -c -
PKG_CONFIG_PATH= meson setup "$GDK_BUILD" "$GDK_SOURCE" --cross-file "$DUNIT_GDK_CROSS_FILE" --prefix=/system --libdir=lib --buildtype=release --default-library=static --wrap-mode=nofallback \
  -Ddunit-backend=true -Ddunit-native-bridge="$bridge" -Dx11-backend=false -Dwayland-backend=false -Dbroadway-backend=false -Dwin32-backend=false -Dmacos-backend=false -Dandroid-backend=false -Dvulkan=disabled -Dmedia-gstreamer=disabled -Dprint-cups=disabled -Dprint-cpdb=disabled -Df16c=disabled -Dintrospection=disabled -Dbuild-demos=false -Dbuild-tests=false -Dbuild-testsuite=false -Dbuild-examples=false
ninja -C "$GDK_BUILD" -j "${JOBS:-2}" gtk/gtkmarshalers.h
ninja -C "$GDK_BUILD" -j "${JOBS:-2}" gdk/libgdk.a gsk/libgsk.a gtk/css/libgtk_css.a gtk/svg/libgtk_svg.a gtk/libgtk.a.p/gtksnapshot.c.o gtk/libgtk.a.p/gtkdebug.c.o gtk/libgtk.a.p/gtkrendernodepaintable.c.o
python3 "$here/flatten_gdk_archives.py" "$GDK_BUILD" "$GDK_BUILD/regular-archives"
