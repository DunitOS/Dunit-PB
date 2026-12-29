/* SPDX-License-Identifier: MIT */
/* Real GUI fixture, no mock bridge. Must run inside a Dunit desktop session. */
#define _POSIX_C_SOURCE 200809L
#include "native_raster.h"
#include <stdio.h>
#include <time.h>

static int paint(DunitGdkSession *s,DunitGdkSurface *w) {
    cairo_surface_t *image=dunit_gdk_begin_frame(s,w);
    if (!image) return -1;
    cairo_t *cr=cairo_create(image);
    cairo_set_source_rgb(cr,0.12,0.18,0.25); cairo_paint(cr);
    cairo_set_source_rgb(cr,0.2,0.8,0.4); cairo_rectangle(cr,16,16,80,40); cairo_fill(cr);
    int rc=cairo_status(cr)==CAIRO_STATUS_SUCCESS?dunit_gdk_present(s,w,image):-1;
    cairo_destroy(cr); cairo_surface_destroy(image);
    return rc;
}
int main(void) {
    DunitGdkSession session={0}; DunitGdkSurface window={0};
    int rc=dunit_gdk_connect(&session); if (rc) {printf("GDK_RASTER_CONNECT_ERROR=%d\n",rc);return 1;}
    rc=dunit_gdk_create(&session,&window,320,200); if (rc) {printf("GDK_RASTER_CREATE_ERROR=%d\n",rc);return 2;}
    rc=paint(&session,&window); if (rc) {printf("GDK_RASTER_PRESENT_ERROR=%d\n",rc);return 3;}
    printf("GDK_RASTER_PRESENT_PASS surface=%llu size=%ux%u\n",(unsigned long long)window.id,window.size.width,window.size.height); fflush(stdout);
    const struct timespec delay={0,10000000L};
    bool input=false,close=false;
    for (unsigned i=0;i<3000 && !close;i++) {
        dunit_qpa_multi_event_t e; rc=dunit_gdk_next_event(&session,&e);
        if (rc<0) return 4;
        if (rc==0) {nanosleep(&delay,NULL);continue;}
        if (e.surface!=window.id) continue;
        if (e.kind==DUNIT_MULTI_POINTER_BUTTON || e.kind==DUNIT_MULTI_KEY) {
            input=true;printf("GDK_RASTER_INPUT kind=%u value=%u\n",e.kind,e.value);fflush(stdout);
        }
        if (e.kind==DUNIT_MULTI_RESIZE) {
            rc=paint(&session,&window); if(rc) return 5;
            printf("GDK_RASTER_RESIZE size=%ux%u\n",window.size.width,window.size.height);fflush(stdout);
        }
        if (e.kind==DUNIT_MULTI_CLOSE) close=true;
    }
    if (dunit_gdk_destroy(&session,&window)||dunit_gdk_disconnect(&session)) return 6;
    if (!input||!close) return 7;
    puts("GDK_RASTER_INPUT_CLOSE_PASS");return 0;
}
