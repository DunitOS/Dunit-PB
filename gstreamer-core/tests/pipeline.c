/* Trusted, four-byte data URI. This tests static pipeline transport, NOT media decoding. */
#include <gst/gst.h>
#include <stdio.h>
#include <string.h>

GST_PLUGIN_STATIC_DECLARE(coreelements);
void gst_init_static_plugins(void) { GST_PLUGIN_STATIC_REGISTER(coreelements); }

struct Sample { gint good, bad; };
static void on_handoff(GstElement *sink, GstBuffer *buf, GstPad *pad, gpointer data) {
    (void)sink; (void)pad;
    struct Sample *s = data;
    static const guint8 bytes[] = {1, 2, 3, 4};
    guint8 actual[sizeof(bytes)];
    gboolean good = gst_buffer_get_size(buf) == sizeof(bytes) &&
        gst_buffer_extract(buf, 0, actual, sizeof(actual)) == sizeof(bytes) &&
        memcmp(actual, bytes, sizeof(bytes)) == 0;
    g_atomic_int_inc(good ? &s->good : &s->bad);
}
int main(void) {
    struct Sample sample = {0, 0};
    GError *error = NULL;
    GstElement *p, *src, *identity, *sink;
    GstBus *bus;
    GstMessage *msg;
    guint major, minor, micro, nano;
    int rc = 0;
    setvbuf(stdout, NULL, _IONBF, 0);
    puts("[GST-NATIVE] begin");
    if (!gst_init_check(NULL, NULL, &error)) {
        fprintf(stderr, "init: %s\n", error ? error->message : "unknown"); return 1;
    }
    gst_version(&major, &minor, &micro, &nano);
    printf("[GST-NATIVE] core=%u.%u.%u.%u\n", major, minor, micro, nano);
    if (major != 1 || minor != 28 || micro != 10 || nano) return 2;
    gst_registry_fork_set_enabled(TRUE);
    if (gst_registry_fork_is_enabled() || gst_registry_scan_path(gst_registry_get(), "/system/lib")) return 3;
    if (gst_plugin_load_file("/nonexistent/dunit-gst-test.so", &error) || !error ||
            !g_error_matches(error, GST_PLUGIN_ERROR, GST_PLUGIN_ERROR_MODULE)) return 4;
    g_clear_error(&error);
    puts("[GST-NATIVE] dynamic-plugins=denied scanner=absent");
    p = gst_pipeline_new("bounded");
    src = gst_element_factory_make("dataurisrc", "bytes");
    identity = gst_element_factory_make("identity", "identity");
    sink = gst_element_factory_make("fakesink", "observe");
    if (!p || !src || !identity || !sink) return 5;
    g_object_set(src, "uri", "data:application/octet-stream;base64,AQIDBA==", NULL);
    g_object_set(sink, "sync", FALSE, "signal-handoffs", TRUE, NULL);
    g_signal_connect(sink, "handoff", G_CALLBACK(on_handoff), &sample);
    if (!gst_bin_add(GST_BIN(p), src) || !gst_bin_add(GST_BIN(p), identity) ||
            !gst_bin_add(GST_BIN(p), sink) || !gst_element_link_many(src, identity, sink, NULL)) return 6;
    bus = gst_element_get_bus(p);
    puts("[GST-NATIVE] linked dataurisrc -> identity -> fakesink");
    if (!bus || gst_element_set_state(p, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) return 7;
    msg = gst_bus_timed_pop_filtered(bus, 5*GST_SECOND, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
    if (!msg) {
        fputs("timed out waiting for EOS\n", stderr); rc = 8;
    } else if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
        gchar *detail = NULL; gst_message_parse_error(msg, &error, &detail);
        fprintf(stderr, "pipeline: %s %s\n", error->message, detail ? detail : "");
        g_clear_error(&error); g_free(detail); rc = 9;
    }
    if (msg) gst_message_unref(msg);
    gst_element_set_state(p, GST_STATE_NULL);
    if (!rc && (g_atomic_int_get(&sample.good) != 1 || g_atomic_int_get(&sample.bad) != 0)) rc = 10;
    gst_object_unref(bus); gst_object_unref(p); gst_deinit();
    if (!rc) puts("[GST-NATIVE] EOS exact=01020304 buffers=1 PASS");
    return rc;
}
