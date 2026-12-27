/* Ordinary native test: original generated PNG/JPEG and in-memory roundtrips. */
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s (%s)\n", __LINE__, #x, error ? error->message : "no GError"); return 1; } } while (0)

static int png_pixels(GdkPixbuf *pix, int scale, int mirror)
{
    const int w=23*scale,h=17*scale;
    if (!pix || gdk_pixbuf_get_width(pix)!=w || gdk_pixbuf_get_height(pix)!=h ||
        gdk_pixbuf_get_n_channels(pix)!=4 || !gdk_pixbuf_get_has_alpha(pix) ||
        gdk_pixbuf_get_bits_per_sample(pix)!=8) return 0;
    const unsigned char *data=gdk_pixbuf_read_pixels(pix);
    const int stride=gdk_pixbuf_get_rowstride(pix);
    for (int row=0; row<h; ++row) for (int col=0; col<w; ++col) {
        int x=mirror ? (w-1-col)/scale : col/scale, y=row/scale;
        unsigned char expected[]={ (x*13+y*7)%256,(x*3+y*17)%256,(x*19+y*11)%256,(x*5+y*9)%256 };
        if (memcmp(data+row*stride+col*4,expected,sizeof expected)) return 0;
    }
    return 1;
}

static int large_pixels(GdkPixbuf *pix)
{
    const int w=97,h=67;
    if (!pix || gdk_pixbuf_get_width(pix)!=w || gdk_pixbuf_get_height(pix)!=h ||
        gdk_pixbuf_get_n_channels(pix)!=4 || !gdk_pixbuf_get_has_alpha(pix)) return 0;
    const unsigned char *data=gdk_pixbuf_read_pixels(pix);
    const int stride=gdk_pixbuf_get_rowstride(pix);
    uint32_t state=0x5eed1234;
    for (int y=0;y<h;++y) for (int x=0;x<w*4;++x) {
        state ^= state<<13; state ^= state>>17; state ^= state<<5;
        if (data[y*stride+x] != (uint8_t)state) return 0;
    }
    return 1;
}

static int jpeg_pixels(GdkPixbuf *pix, int max_error, double average_limit, int *peak, double *average)
{
    const int w=37,h=29;
    if (!pix || gdk_pixbuf_get_width(pix)!=w || gdk_pixbuf_get_height(pix)!=h ||
        gdk_pixbuf_get_n_channels(pix)!=3 || gdk_pixbuf_get_has_alpha(pix)) return 0;
    const unsigned char *data=gdk_pixbuf_read_pixels(pix);
    const int stride=gdk_pixbuf_get_rowstride(pix);
    long total=0; *peak=0;
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) for (int c=0;c<3;++c) {
        int d=abs((int)data[y*stride+x*3+c]-(16+x*4+y*3));
        if(d>*peak) *peak=d;
        total+=d;
    }
    *average=(double)total/(w*h*3);
    return *peak<=max_error && *average<=average_limit;
}

int main(void)
{
    GError *error=NULL;
    GSList *formats=gdk_pixbuf_get_formats();
    int png=0,jpeg=0;
    for (GSList *link=formats;link;link=link->next) {
        GdkPixbufFormat *format=link->data;
        char *name=gdk_pixbuf_format_get_name(format);
        if (!strcmp(name,"png")) png++;
        if (!strcmp(name,"jpeg")) jpeg++;
        CHECK(gdk_pixbuf_format_is_writable(format));
        g_free(name);
    }
    CHECK(g_slist_length(formats)==2 && png==1 && jpeg==1);
    g_slist_free(formats);
    printf("PIXBUF formats=png,jpeg only\n");
    GdkPixbuf *image=gdk_pixbuf_new_from_file("/testdata/generated.png",&error);
    CHECK(!error && png_pixels(image,1,0));
    GdkPixbuf *copy=gdk_pixbuf_copy(image);
    CHECK(png_pixels(copy,1,0));
    g_object_unref(copy);
    GdkPixbuf *scaled=gdk_pixbuf_scale_simple(image,46,34,GDK_INTERP_NEAREST);
    CHECK(png_pixels(scaled,2,0));
    g_object_unref(scaled);
    GdkPixbuf *flipped=gdk_pixbuf_flip(image,TRUE);
    CHECK(png_pixels(flipped,1,1));
    g_object_unref(flipped);
    printf("PIXBUF png file=23x17 rgba=391 exact copy=391 scale=1564 flip=391\n");
    char *bytes=NULL;
    gsize size=0;
    CHECK(gdk_pixbuf_save_to_buffer(image,&bytes,&size,"png",&error,NULL));
    CHECK(!error && size>8 && !memcmp(bytes,"\211PNG\r\n\032\n",8));
    GMemoryInputStream *stream=G_MEMORY_INPUT_STREAM(g_memory_input_stream_new_from_data(bytes,size,g_free));
    GdkPixbuf *decoded=gdk_pixbuf_new_from_stream(G_INPUT_STREAM(stream),NULL,&error);
    CHECK(!error && png_pixels(decoded,1,0));
    g_object_unref(decoded);
    g_object_unref(stream);
    g_object_unref(image);
    CHECK(g_file_get_contents("/testdata/generated.png",&bytes,&size,&error));
    GdkPixbufLoader *loader=gdk_pixbuf_loader_new_with_type("png",&error);
    CHECK(loader && !error);
    for (gsize off=0;off<size;) {
        gsize n=MIN((gsize)17,size-off);
        CHECK(gdk_pixbuf_loader_write(loader,(const guchar*)bytes+off,n,&error));
        off+=n;
    }
    CHECK(gdk_pixbuf_loader_close(loader,&error));
    CHECK(png_pixels(gdk_pixbuf_loader_get_pixbuf(loader),1,0));
    g_object_unref(loader); g_free(bytes);
    printf("PIXBUF png save+GIO memory decode=391 exact incremental=391 exact\n");

    CHECK(g_file_get_contents("/testdata/generated-large.png",&bytes,&size,&error));
    CHECK(size>2*8192);
    stream=G_MEMORY_INPUT_STREAM(g_memory_input_stream_new_from_data(bytes,size,g_free));
    decoded=gdk_pixbuf_new_from_stream(G_INPUT_STREAM(stream),NULL,&error);
    CHECK(!error && large_pixels(decoded));
    printf("PIXBUF png large stream=%zu bytes 97x67 rgba=6499 exact multi-chunk\n",size);
    g_object_unref(decoded); g_object_unref(stream);

    int peak; double avg;
    image=gdk_pixbuf_new_from_file("/testdata/generated.jpg",&error);
    CHECK(!error && jpeg_pixels(image,3,1.0,&peak,&avg));
    printf("PIXBUF jpeg file=37x29 rgb=1073 peak-error=%d mean-error=%.6f\n",peak,avg);
    CHECK(gdk_pixbuf_save_to_buffer(image,&bytes,&size,"jpeg",&error,"quality","95",NULL));
    CHECK(!error && size>4 && (unsigned char)bytes[0]==0xff && (unsigned char)bytes[1]==0xd8);
    stream=G_MEMORY_INPUT_STREAM(g_memory_input_stream_new_from_data(bytes,size,g_free));
    decoded=gdk_pixbuf_new_from_stream(G_INPUT_STREAM(stream),NULL,&error);
    CHECK(!error && jpeg_pixels(decoded,5,1.5,&peak,&avg));
    printf("PIXBUF jpeg save+GIO decode=1073 peak-error=%d mean-error=%.6f\n",peak,avg);
    g_object_unref(decoded); g_object_unref(stream); g_object_unref(image);
    image=gdk_pixbuf_new_from_file("/testdata/not-present.png",&error);
    CHECK(!image && error && g_error_matches(error,G_FILE_ERROR,G_FILE_ERROR_NOENT));
    g_clear_error(&error);
    puts("PIXBUF missing file: real G_FILE_ERROR_NOENT");
    puts("GDK_PIXBUF_NATIVE_OK");
    return 0;
}
