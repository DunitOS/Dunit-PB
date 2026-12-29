/* SPDX-License-Identifier: MIT */
#include "native_raster.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

_Static_assert(sizeof(dunit_qpa_multi_event_t) == 272, "native bridge event ABI drift");
_Static_assert(offsetof(dunit_qpa_multi_event_t, text) == 108, "native bridge text ABI drift");
_Static_assert(offsetof(dunit_qpa_multi_event_t, reserved) == 268, "native bridge reserved ABI drift");
static bool valid_size(uint32_t w, uint32_t h) { return w > 0 && h > 0 && w <= 4096 && h <= 4096; }
static bool connected(const DunitGdkSession *s) { return s && s->connected; }
static bool live(const DunitGdkSession *s, const DunitGdkSurface *w) { return connected(s) && w && w->id; }
int dunit_gdk_connect(DunitGdkSession *s) {
    if (!s || s->attempted) return -EINVAL;
    s->attempted = true;
    int rc = dunit_qpa_multi_init();
    if (rc) return rc;
    rc = dunit_qpa_multi_connect_modal(&s->screen, &s->related, &s->modal);
    if (rc) return rc;
    if (s->screen.scale_milli != 1000 || s->screen.screen.width == 0 || s->screen.screen.height == 0) {
        (void)dunit_qpa_multi_disconnect();
        return -EOPNOTSUPP;
    }
    s->connected = true;
    return 0;
}
int dunit_gdk_disconnect(DunitGdkSession *s) {
    if (!connected(s)) return -EINVAL;
    s->connected = false;
    return dunit_qpa_multi_disconnect();
}
static int created(DunitGdkSurface *w, uint64_t id, dunit_qpa_size_t size, int rc) {
    if (rc) return rc;
    if (!id || !valid_size(size.width,size.height)) {
        if (id) (void)dunit_qpa_multi_destroy(id);
        return -EIO;
    }
    w->id = id; w->size = size;
    return 0;
}
int dunit_gdk_create(DunitGdkSession *s, DunitGdkSurface *w, uint32_t width, uint32_t height) {
    if (!connected(s) || !w || w->id || !valid_size(width,height)) return -EINVAL;
    uint64_t id = 0; dunit_qpa_size_t actual = {0,0};
    int rc = dunit_qpa_multi_open(width,height,&id,&actual);
    return created(w,id,actual,rc);
}
int dunit_gdk_create_related(DunitGdkSession *s, DunitGdkSurface *w, const DunitGdkSurface *parent, uint32_t role, int32_t x, int32_t y, uint32_t width, uint32_t height) {
    if (!live(s,parent) || !w || w->id || w == parent || !valid_size(width,height) || role < DUNIT_RELATED_POPUP || role > DUNIT_RELATED_APPLICATION_MODAL) return -EINVAL;
    if (!s->related || (role >= DUNIT_RELATED_WINDOW_MODAL && !s->modal)) return -EOPNOTSUPP;
    uint64_t id = 0; dunit_qpa_size_t actual = {0,0};
    int rc = dunit_qpa_multi_open_related(parent->id,role,x,y,width,height,&id,&actual);
    return created(w,id,actual,rc);
}
int dunit_gdk_destroy(DunitGdkSession *s, DunitGdkSurface *w) {
    if (!live(s,w)) return -EINVAL;
    int rc = dunit_qpa_multi_destroy(w->id);
    if (!rc) memset(w,0,sizeof(*w));
    return rc;
}
int dunit_gdk_refresh(DunitGdkSession *s, DunitGdkSurface *w) {
    if (!live(s,w)) return -EINVAL;
    dunit_qpa_size_t actual = {0,0};
    int rc = dunit_qpa_multi_query_size(w->id,&actual);
    if (rc) return rc;
    if (!valid_size(actual.width,actual.height)) return -EIO;
    w->size = actual;
    return 0;
}
int dunit_gdk_next_event(DunitGdkSession *s, dunit_qpa_multi_event_t *e) {
    if (!connected(s) || !e) return -EINVAL;
    memset(e,0,sizeof(*e));
    int rc = dunit_qpa_multi_next_event(e);
    if (rc != 1) return rc;
    if (e->reserved || e->kind < DUNIT_MULTI_SCREEN || e->kind > DUNIT_MULTI_TEXT || e->text_len > sizeof(e->text) || (e->kind != DUNIT_MULTI_SCREEN && !e->surface)) return -EIO;
    if (e->kind == DUNIT_MULTI_SCREEN) {
        if (e->screen.scale_milli != 1000 || !e->screen.screen.width || !e->screen.screen.height) return -EOPNOTSUPP;
        s->screen = e->screen;
    }
    if (e->kind == DUNIT_MULTI_RESIZE && !valid_size(e->size.width,e->size.height)) return -EIO;
    return 1;
}
cairo_surface_t *dunit_gdk_begin_frame(DunitGdkSession *s, DunitGdkSurface *w) {
    if (dunit_gdk_refresh(s,w)) return NULL;
    cairo_surface_t *image = cairo_image_surface_create(CAIRO_FORMAT_RGB24,(int)w->size.width,(int)w->size.height);
    if (cairo_surface_status(image) != CAIRO_STATUS_SUCCESS) { cairo_surface_destroy(image); return NULL; }
    return image;
}
int dunit_gdk_present(DunitGdkSession *s, DunitGdkSurface *w, cairo_surface_t *image) {
    if (!live(s,w) || !image || cairo_surface_status(image) != CAIRO_STATUS_SUCCESS || cairo_surface_get_type(image) != CAIRO_SURFACE_TYPE_IMAGE || cairo_image_surface_get_format(image) != CAIRO_FORMAT_RGB24) return -EINVAL;
    int width = cairo_image_surface_get_width(image), height = cairo_image_surface_get_height(image), stride = cairo_image_surface_get_stride(image);
    if (width <= 0 || height <= 0 || !valid_size((uint32_t)width,(uint32_t)height) || stride < width*4 || stride > 4096*4 || stride%4) return -EINVAL;
    if ((uint32_t)width != w->size.width || (uint32_t)height != w->size.height) return -EINVAL;
    cairo_surface_flush(image);
    if (cairo_surface_status(image) != CAIRO_STATUS_SUCCESS) return -EIO;
    const uint32_t *pixels = (const uint32_t *)cairo_image_surface_get_data(image);
    if (!pixels) return -EIO;
    int rc = dunit_qpa_multi_present(w->id,pixels,(size_t)stride*(size_t)height,(uint32_t)width,(uint32_t)height,(size_t)stride);
    if (rc == 2) memset(w,0,sizeof(*w));
    return rc;
}
