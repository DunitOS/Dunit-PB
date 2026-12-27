# SPDX-License-Identifier: BSD-3-Clause
# Actual Dunit compositor platform integration, isolated multiple raster top-level candidate.
qt_internal_add_plugin(QDunitIntegrationPlugin
    OUTPUT_NAME qdunit
    PLUGIN_TYPE platforms
    DEFAULT_IF "dunit" IN_LIST QT_QPA_PLATFORMS
    EXCEPTIONS
    SOURCES qdunit.cpp dunit_qpa_private.h
    LIBRARIES Qt::Core Qt::CorePrivate Qt::Gui Qt::GuiPrivate
)
