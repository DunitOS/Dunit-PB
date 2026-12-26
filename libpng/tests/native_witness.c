/* Native benign PNG encode/decode witness; generated RGB/RGBA only. No external
 * image input, malformed corpus, or GUI/hardware claim. */
#define _POSIX_C_SOURCE 200809L
#include <png.h>
#include <zlib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 37u
#define H 23u

static void fail(const char *step, const char *detail) {
    fprintf(stderr, "[PNG-WITNESS] FAIL %s: %s\n", step, detail ? detail : "unexpected result");
    exit(1);
}
static void require(int ok, const char *step) { if (!ok) fail(step, NULL); }

static uint32_t fill(unsigned char *pixels, size_t components) {
    uint32_t digest = 2166136261u;
    for (size_t y=0; y<H; ++y) {
        for (size_t x=0; x<W; ++x) {
            size_t i=(y*W+x)*components;
            pixels[i]=(unsigned char)(13*x + 7*y);
            pixels[i+1]=(unsigned char)(19*x + 11*y + 37);
            pixels[i+2]=(unsigned char)(3*x + 29*y + 71);
            if (components==4) pixels[i+3]=(unsigned char)(23*x + 17*y);
            for (size_t c=0;c<components;++c) digest=(digest ^ pixels[i+c])*16777619u;
        }
    }
    return digest;
}

static png_image image_options(unsigned int format) {
    png_image image;
    memset(&image, 0, sizeof(image));
    image.version = PNG_IMAGE_VERSION;
    image.width=W;
    image.height=H;
    image.format=format;
    return image;
}

/* Cross-check the simplified write path with the standard row read API, from
 * a genuinely reopened guest file. No color transforms, exact 8-bit channels. */
static void read_file_rows(const char *path, int color, size_t components,
                           const unsigned char *expected, unsigned char *decoded) {
    FILE *file=fopen(path,"rb");
    require(file != NULL,"reopen guest PNG file");
    png_structp png=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL);
    require(png != NULL,"create standard read struct");
    png_infop info=png_create_info_struct(png);
    require(info != NULL,"create standard info struct");
    if (setjmp(png_jmpbuf(png))) fail("standard PNG read","upstream reader threw error on generated image");
    png_init_io(png,file);
    png_read_info(png,info);
    require(png_get_image_width(png,info)==W && png_get_image_height(png,info)==H,"file dimensions");
    require(png_get_color_type(png,info)==color && png_get_bit_depth(png,info)==8,"file color type/bit depth");
    require(png_get_interlace_type(png,info)==PNG_INTERLACE_NONE,"generated file non-interlaced");
    png_read_update_info(png,info);
    require(png_get_rowbytes(png,info)==W*components,"file exact row stride");
    png_bytep rows[H];
    for (size_t y=0;y<H;++y) rows[y]=decoded+y*W*components;
    png_read_image(png,rows);
    png_read_end(png,info);
    require(memcmp(decoded,expected,W*H*components)==0,"reopened PNG exact pixels including alpha");
    png_destroy_read_struct(&png,&info,NULL);
    require(fclose(file)==0,"file read close");
}

static void test_color(const char *name, const char *path, unsigned int format, int color, size_t components) {
    size_t count=W*H*components;
    unsigned char *expected=malloc(count), *decoded=malloc(count);
    require(expected && decoded,"native pixel allocations");
    uint32_t digest=fill(expected,components);

    png_image write=image_options(format);
    png_alloc_size_t bytes=0;
    if (!png_image_write_to_memory(&write,NULL,&bytes,0,expected,0,NULL)) fail("memory PNG size",write.message);
    require(bytes>8 && bytes<1024*1024,"bounded generated PNG size");
    unsigned char *memory=malloc(bytes);
    require(memory != NULL,"native compressed allocation");
    png_alloc_size_t written=bytes;
    if (!png_image_write_to_memory(&write,memory,&written,0,expected,0,NULL)) fail("memory PNG encode",write.message);
    require(written==bytes && png_sig_cmp(memory,0,8)==0,"actual PNG memory signature and size");
    png_image_free(&write);

    png_image read;
    memset(&read,0,sizeof(read));
    read.version=PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&read,memory,written)) fail("memory PNG read header",read.message);
    require(read.width==W && read.height==H,"memory dimensions");
    require((read.format & PNG_FORMAT_FLAG_COLOR)!=0,"memory color channels");
    require((read.format & PNG_FORMAT_FLAG_ALPHA)==(format & PNG_FORMAT_FLAG_ALPHA),"memory alpha channels");
    read.format=format;
    require(PNG_IMAGE_SIZE(read)==count,"memory exact allocation size");
    memset(decoded,0x55,count);
    if (!png_image_finish_read(&read,NULL,decoded,0,NULL)) fail("memory PNG decode",read.message);
    require(memcmp(decoded,expected,count)==0,"memory exact pixel equality including alpha");
    png_image_free(&read);

    write=image_options(format);
    if (!png_image_write_to_file(&write,path,0,expected,0,NULL)) fail("guest PNG file encode",write.message);
    png_image_free(&write);
    memset(decoded,0x33,count);
    read_file_rows(path,color,components,expected,decoded);
    printf("[PNG-WITNESS] %s %ux%u exact %zu pixel bytes checksum=%08x; memory PNG=%zu; reopened file rows equal\n", name,W,H,count,digest,(size_t)written);
    fflush(stdout);
    free(memory); free(decoded); free(expected);
}

int main(void) {
    require(!strcmp(png_get_libpng_ver(NULL),"1.6.59"),"actual linked upstream libpng version");
    require(!strcmp(zlibVersion(),"1.4"),"actual linked qualified zlib version");
    test_color("RGB","/tmp/libpng-proof-rgb.png",PNG_FORMAT_RGB,PNG_COLOR_TYPE_RGB,3);
    test_color("RGBA","/tmp/libpng-proof-rgba.png",PNG_FORMAT_RGBA,PNG_COLOR_TYPE_RGB_ALPHA,4);
    puts("[PNG-WITNESS] libpng 1.6.59 + zlib 1.4 native RGB/RGBA memory encode/decode and actual guest file readback complete");
    return 0;
}
