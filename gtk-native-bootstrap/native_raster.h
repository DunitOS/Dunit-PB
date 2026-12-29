/* SPDX-License-Identifier: MIT */
#ifndef DUNIT_GDK_NATIVE_RASTER_H
#define DUNIT_GDK_NATIVE_RASTER_H
#include "dunit_qpa_private.h"
#include <cairo.h>
#include <stdbool.h>

typedef struct {
    bool attempted, connected;
    dunit_qpa_screen_t screen;
    uint32_t related, modal;
} DunitGdkSession;

typedef struct {
    uint64_t id;
    dunit_qpa_size_t size;
} DunitGdkSurface;

/* Caller zero-initializes session and surface records; all calls on the GUI owner thread. */
int dunit_gdk_connect(DunitGdkSession *session);
int dunit_gdk_disconnect(DunitGdkSession *session);
int dunit_gdk_create(DunitGdkSession *session, DunitGdkSurface *surface, uint32_t width, uint32_t height);
int dunit_gdk_create_related(DunitGdkSession *session, DunitGdkSurface *surface, const DunitGdkSurface *parent, uint32_t role, int32_t x, int32_t y, uint32_t width, uint32_t height);
int dunit_gdk_destroy(DunitGdkSession *session, DunitGdkSurface *surface);
int dunit_gdk_refresh(DunitGdkSession *session, DunitGdkSurface *surface);
/* Real native event stream; 0 no event, 1 event, negative errno. Translate only in GDK seat implementation. */
int dunit_gdk_next_event(DunitGdkSession *session, dunit_qpa_multi_event_t *event);
/* Returns owned XRGB Cairo image, or NULL on invalid/stale geometry/allocation failure. */
cairo_surface_t *dunit_gdk_begin_frame(DunitGdkSession *session, DunitGdkSurface *surface);
/* Does not retain or destroy image. Returns actual bridge result, including resize (1) / retired (2). */
int dunit_gdk_present(DunitGdkSession *session, DunitGdkSurface *surface, cairo_surface_t *image);
#endif
