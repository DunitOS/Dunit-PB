#include <gst/gst.h>
#include <gst/allocators/gstfdmemory.h>
#include <gst/app/gstappsrc.h>
#include <gst/app/gstappsink.h>
#include <gst/base/gstbytereader.h>
#include <gst/audio/audio.h>
#include <gst/video/video.h>
#include <gst/tag/tag.h>
#include <gst/pbutils/pbutils.h>
#include <gst/fft/gstfftf32.h>
#include <stdio.h>
#include <string.h>
#define CHECK(e) do { if (!(e)) {puts("[GST-WPE-COMP] FAIL: " #e); return 1;} } while(0)
int main(void) {
    GError *err=NULL;
    CHECK(gst_init_check(NULL,NULL,&err));
    const char *names[]={"vp8dec","vp9dec","opusdec","matroskademux","appsrc","appsink","tee"};
    for (unsigned i=0;i<G_N_ELEMENTS(names);++i) {
        GstElementFactory *f=gst_element_factory_find(names[i]); CHECK(f); gst_object_unref(f);
    }
    CHECK(!gst_element_factory_find("glimagesink") && !gst_element_factory_find("souphttpsrc"));
    GstElement *tee=gst_parse_bin_from_description("tee name=audioTee",FALSE,&err);
    CHECK(tee && !err); gst_object_unref(tee);
    GstAllocator *fd_alloc=gst_fd_allocator_new(); CHECK(fd_alloc); gst_object_unref(fd_alloc); /* no fd */
    GstCaps *a=gst_caps_from_string("audio/x-raw,format=S16LE,layout=interleaved,rate=48000,channels=2");
    GstAudioInfo ai; CHECK(gst_audio_info_from_caps(&ai,a) && GST_AUDIO_INFO_BPF(&ai)==4); gst_caps_unref(a);
    GstCaps *v=gst_caps_from_string("video/x-raw,format=I420,width=128,height=96,framerate=8/1");
    GstVideoInfo vi; CHECK(gst_video_info_from_caps(&vi,v) && GST_VIDEO_INFO_SIZE(&vi)==18432); gst_caps_unref(v);
    GstCaps *coded=gst_caps_from_string("video/x-vp9");
    GList *list=gst_element_factory_list_get_elements(GST_ELEMENT_FACTORY_TYPE_DECODER,GST_RANK_MARGINAL);
    GList *matched=gst_element_factory_list_filter(list,coded,GST_PAD_SINK,FALSE); CHECK(matched && g_list_length(matched)==1);
    CHECK(!strcmp(GST_OBJECT_NAME(matched->data),"vp9dec")); gst_plugin_feature_list_free(matched); gst_plugin_feature_list_free(list);
    gchar *desc=gst_pb_utils_get_codec_description(coded); CHECK(desc && strstr(desc,"VP9")); g_free(desc); gst_caps_unref(coded);
    CHECK(gst_tag_check_language_code("en"));
    puts("[GST-WPE-COMP] static registry caps parser and component APIs PASS");
    const int n=gst_fft_next_fast_length(8); CHECK(n==8);
    GstFFTF32 *f=gst_fft_f32_new(n,FALSE),*i=gst_fft_f32_new(n,TRUE); CHECK(f && i);
    gfloat signal[8]={1},restored[8]={0}; GstFFTF32Complex freq[5]; gst_fft_f32_fft(f,signal,freq);
    for(unsigned j=0;j<5;j++) CHECK(freq[j].r==1 && freq[j].i==0);
    gst_fft_f32_inverse_fft(i,freq,restored); CHECK(restored[0]==8);
    for(unsigned j=1;j<8;j++) CHECK(restored[j]==0);
    gst_fft_f32_free(f); gst_fft_f32_free(i);
    puts("[GST-WPE-COMP] FFT forward and inverse exact PASS");
    GstElement *pipe=gst_pipeline_new(NULL),*src=gst_element_factory_make("appsrc",NULL),*sink=gst_element_factory_make("appsink",NULL);
    CHECK(pipe && src && sink); g_object_set(sink,"sync",FALSE,NULL);
    gst_bin_add_many(GST_BIN(pipe),src,sink,NULL); CHECK(gst_element_link(src,sink));
    CHECK(gst_element_set_state(pipe,GST_STATE_PLAYING)!=GST_STATE_CHANGE_FAILURE);
    const guint8 bytes[4]={0x44,0x55,0x4e,0x49};
    GstBuffer *buf=gst_buffer_new_allocate(NULL,4,NULL); CHECK(buf && gst_buffer_fill(buf,0,bytes,4)==4);
    CHECK(gst_app_src_push_buffer(GST_APP_SRC(src),buf)==GST_FLOW_OK && gst_app_src_end_of_stream(GST_APP_SRC(src))==GST_FLOW_OK);
    GstSample *sample=gst_app_sink_try_pull_sample(GST_APP_SINK(sink),5*GST_SECOND); CHECK(sample);
    guint8 copy[4]; CHECK(gst_buffer_extract(gst_sample_get_buffer(sample),0,copy,4)==4); gst_sample_unref(sample);
    GstByteReader *reader=gst_byte_reader_new(copy,4); guint32 value=0; CHECK(gst_byte_reader_get_uint32_be(reader,&value) && value==0x44554e49); gst_byte_reader_free(reader);
    GstBus *bus=gst_element_get_bus(pipe); GstMessage *msg=gst_bus_timed_pop_filtered(bus,5*GST_SECOND,GST_MESSAGE_EOS|GST_MESSAGE_ERROR);
    CHECK(msg && GST_MESSAGE_TYPE(msg)==GST_MESSAGE_EOS); gst_message_unref(msg); gst_object_unref(bus);
    gst_element_set_state(pipe,GST_STATE_NULL); gst_object_unref(pipe);
    puts("[GST-WPE-COMP] appsrc appsink bytes and EOS PASS");
    return 0;
}
