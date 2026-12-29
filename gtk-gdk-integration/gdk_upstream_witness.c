/* SPDX-License-Identifier: LGPL-2.1-or-later */
/* Direct upstream GDK/GSK witness; no GTK widget, fake display, or manual transport. */
#include <gdk/gdk.h>
#include "gdk/gdkprivate.h"
#include "gdk/gdkeventsprivate.h"
#include "gsk/gskprivate.h"
#include "gsk/gskrendernodeprivate.h"
#include "gsk/gskrendererprivate.h"
#include <gsk/gsk.h>
#include <gsk/gskcairorenderer.h>
#include <stdio.h>

typedef struct { GMainLoop *loop; GskRenderer *renderer; int seen_width,seen_height; gboolean closed,timed_out; } Witness;
static void size_cb(GdkToplevel *top,GdkToplevelSize *size,gpointer data){(void)top;(void)data;gdk_toplevel_size_set_size(size,320,200);gdk_toplevel_size_set_min_size(size,100,100);}
static gboolean render_cb(GdkSurface *surface,cairo_region_t *region,gpointer data){
 Witness*w=data;int width=gdk_surface_get_width(surface),height=gdk_surface_get_height(surface);
 if(width<=0||height<=0||!w->renderer)return FALSE;
 graphene_rect_t bg=GRAPHENE_RECT_INIT(0,0,width,height),rect=GRAPHENE_RECT_INIT(16,16,80,40);GdkRGBA c={.12,.18,.25,1.0},green={.2,.8,.4,1.0};
 GskRenderNode *nodes[2]={gsk_color_node_new(&c,&bg),gsk_color_node_new(&green,&rect)};
 GskRenderNode *root=gsk_container_node_new(nodes,2);gsk_render_node_unref(nodes[0]);gsk_render_node_unref(nodes[1]);
 gsk_renderer_render(w->renderer,root,region);gsk_render_node_unref(root);
 if(width!=w->seen_width||height!=w->seen_height){w->seen_width=width;w->seen_height=height;printf("UPSTREAM_GDK_RENDER_SUBMITTED %dx%d\n",width,height);fflush(stdout);}
 return TRUE;
}
static gboolean event_cb(GdkSurface*surface,GdkEvent*event,gpointer data){(void)surface;Witness*w=data;if(gdk_event_get_event_type(event)!=GDK_DELETE)return FALSE;w->closed=TRUE;puts("UPSTREAM_GDK_NATIVE_DELETE");fflush(stdout);g_main_loop_quit(w->loop);return TRUE;}
static gboolean timeout(gpointer data){Witness*w=data;w->timed_out=TRUE;g_main_loop_quit(w->loop);return G_SOURCE_REMOVE;}
int main(void){
 /* Backend-internal witness only: invoke actual upstream GDK initializer
  * used by gtkmain.c, preserving gdk_ensure_initialized() intact. */
 g_setenv("GSK_RENDERER","cairo",TRUE);
 gdk_pre_parse();
 gdk_event_init_types();
 gsk_ensure_resources();
 gsk_render_node_init_types();
 gdk_set_allowed_backends("dunit");GdkDisplay*display=gdk_display_open(NULL);if(!display){puts("UPSTREAM_GDK_DISPLAY_ERROR");return 1;}
 if(strcmp(gdk_display_get_name(display),"Dunit")||g_list_model_get_n_items(gdk_display_get_monitors(display))!=1)return 2;
 GdkMonitor*monitor=g_list_model_get_item(gdk_display_get_monitors(display),0);GdkRectangle geom;gdk_monitor_get_geometry(monitor,&geom);g_object_unref(monitor);printf("UPSTREAM_GDK_DISPLAY %dx%d\n",geom.width,geom.height);fflush(stdout);
 GdkSurface*surface=gdk_surface_new_toplevel(display);if(!surface||!GDK_IS_TOPLEVEL(surface))return 3;
 Witness w={0};w.loop=g_main_loop_new(NULL,FALSE);g_signal_connect(surface,"compute-size",G_CALLBACK(size_cb),NULL);g_signal_connect(surface,"render",G_CALLBACK(render_cb),&w);g_signal_connect(surface,"event",G_CALLBACK(event_cb),&w);
 GdkToplevelLayout*layout=gdk_toplevel_layout_new();gdk_toplevel_present(GDK_TOPLEVEL(surface),layout);gdk_toplevel_layout_unref(layout);
 if(!gdk_surface_get_mapped(surface))return 4;
 w.renderer=gsk_renderer_new_for_surface_full(surface,TRUE);if(!w.renderer||!GSK_IS_CAIRO_RENDERER(w.renderer)){puts("UPSTREAM_GDK_RENDERER_ERROR expected attached Cairo renderer");return 5;}
 guint timer=g_timeout_add_seconds(30,timeout,&w);gdk_surface_queue_render(surface);g_main_loop_run(w.loop);if(!w.timed_out)g_source_remove(timer);
 gsk_renderer_unrealize(w.renderer);g_clear_object(&w.renderer);gdk_surface_destroy(surface);g_main_loop_unref(w.loop);gdk_display_close(display);
 if(!w.closed||w.timed_out||w.seen_width<=320||w.seen_height<=200)return 6;
 puts("UPSTREAM_GDK_CAIRO_CLOSE_PASS");return 0;
}
