/* Native contract fixture only; not a renderer or a browser backend. */
#include <wpe/wpe.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>

struct state {
    struct wpe_view_backend *view;
    unsigned init, destroy, width, height, frames, rate, activity, events;
    unsigned changes, key, key_hardware, key_pressed;
    int x,y;
    float scale;
};
static struct state st;
static void *create(void *user, struct wpe_view_backend *view) {
    struct state *s = user ? user : &st;
    s->view = view;
    return s;
}
static void destroy(void *user) { ((struct state*)user)->destroy++; }
static void initialize(void *user) { ((struct state*)user)->init++; }
static int unavailable(void *user) { (void)user; errno = ENOTSUP; return -1; }
static struct wpe_view_backend_interface iface = {
    .create = create, .destroy = destroy, .initialize = initialize,
    .get_renderer_host_fd = unavailable,
};
static void *load(const char *name) {
    return strcmp(name, "_wpe_view_backend_interface") == 0 ? &iface : NULL;
}
struct wpe_loader_interface _wpe_loader_interface = { .load_object = load };
static void size(void *user, uint32_t w, uint32_t h) { struct state *s=user; s->width=w; s->height=h; }
static void frame(void *user) { ((struct state*)user)->frames++; }
static void activity(void *user, uint32_t a) { struct state *s=user; s->activity=a; s->changes++; }
static void scale(void *user, float x) { ((struct state*)user)->scale=x; }
static void refresh(void *user, uint32_t hz) { ((struct state*)user)->rate=hz; }
static void key(void *user, struct wpe_input_keyboard_event *e) {
    struct state *s=user; s->key=e->key_code; s->key_hardware=e->hardware_key_code;
    s->key_pressed=e->pressed; s->events++;
}
static void pointer(void *user, struct wpe_input_pointer_event *e) {
    struct state *s=user; s->x=e->x; s->y=e->y; s->events++;
}
static const struct wpe_view_backend_client client = {
    .set_size=size, .frame_displayed=frame, .activity_state_changed=activity,
    .set_device_scale_factor=scale, .target_refresh_rate_changed=refresh,
};
static const struct wpe_view_backend_input_client input = {
    .handle_keyboard_event=key, .handle_pointer_event=pointer,
};
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "WPE_NATIVE_PROBE_FAIL:%d %s\n", __LINE__, #expr); return 1; } } while (0)
int main(void) {
    CHECK(wpe_get_major_version()==1 && wpe_get_minor_version()==16 && wpe_get_micro_version()==3);
    CHECK(wpe_key_code_to_unicode(0x61)==0x61 && wpe_unicode_to_key_code(0x104)==0x1a1);
    CHECK(wpe_key_code_to_unicode(0x1a1)==0x104);
    CHECK(!wpe_process_provider_create() && wpe_process_launch(NULL, 0, NULL)==-1);
    struct wpe_view_backend *v=wpe_view_backend_create();
    CHECK(v && v==st.view);
    CHECK(wpe_view_backend_get_renderer_host_fd(v)==-1 && errno==ENOTSUP);
    wpe_view_backend_set_backend_client(v,&client,&st);
    wpe_view_backend_set_input_client(v,&input,&st);
    wpe_view_backend_initialize(v); CHECK(st.init==1);
    wpe_view_backend_dispatch_set_size(v,801,449); CHECK(st.width==801 && st.height==449);
    wpe_view_backend_dispatch_set_size(v,1003,651); CHECK(st.width==1003 && st.height==651);
    wpe_view_backend_dispatch_set_device_scale_factor(v,1.5f); CHECK(st.scale==1.5f);
    wpe_view_backend_dispatch_frame_displayed(v); wpe_view_backend_dispatch_frame_displayed(v);
    CHECK(st.frames==2);
    wpe_view_backend_add_activity_state(v, wpe_view_activity_state_visible);
    wpe_view_backend_add_activity_state(v, wpe_view_activity_state_focused);
    wpe_view_backend_add_activity_state(v, wpe_view_activity_state_focused);
    CHECK(st.activity==3 && st.changes==2 && wpe_view_backend_get_activity_state(v)==3);
    wpe_view_backend_remove_activity_state(v,wpe_view_activity_state_focused);
    CHECK(st.activity==1 && st.changes==3 && wpe_view_backend_get_activity_state(v)==1);
    wpe_view_backend_set_target_refresh_rate(v,60000);
    CHECK(st.rate==60000 && wpe_view_backend_get_target_refresh_rate(v)==60000);
    struct wpe_input_keyboard_event ke={.time=1,.key_code=0x1a1,.hardware_key_code=42,.pressed=true};
    struct wpe_input_pointer_event pe={.type=wpe_input_pointer_event_type_motion,.x=-7,.y=38};
    wpe_view_backend_dispatch_keyboard_event(v,&ke); CHECK(st.key==0x1a1 && st.key_hardware==42 && st.key_pressed);
    wpe_view_backend_dispatch_pointer_event(v,&pe); CHECK(st.x==-7 && st.y==38 && st.events==2);
    wpe_view_backend_destroy(v); CHECK(st.destroy==1);
    puts("WPE_NATIVE_PROBE_PASS 1.16.3 size=1003x651 frames=2 activity=3-to-1 refresh=60000 input=2 no_renderer=ENOTSUP");
    return 0;
}
