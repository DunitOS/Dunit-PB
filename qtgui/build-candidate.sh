#!/bin/sh
# Native raster candidate; the Dunit compositor plugin is a separate milestone.
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export DUNIT_QT_COMPONENT=Gui
exec sh "$here/../qtcore/build-candidate.sh"
