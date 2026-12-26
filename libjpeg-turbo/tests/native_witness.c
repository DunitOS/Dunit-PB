/* Native benign generated RGB JPEG witness: standard libjpeg 8-bit baseline
 * memory and file interfaces. No external images or malformed inputs. */
#define _POSIX_C_SOURCE 200809L
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>

#define W 47u
#define H 35u
#define CHANNELS 3u
#define N (W*H*CHANNELS)
#define STR1(x) #x
#define STR(x) STR1(x)
#if defined(WITH_SIMD)
#error Expected upstream generic non-SIMD build
#endif
#if !defined(MEM_SRCDST_SUPPORTED)
#error Expected upstream memory source/destination API
#endif
static void require(int ok, const char *step) {
    if (!ok) { fprintf(stderr, "[JPEG-WITNESS] FAIL %s\n",step); exit(1); }
}
static uint32_t checksum(const unsigned char *p, size_t n) {
    uint32_t h=2166136261u;
    for (size_t i=0;i<n;++i) h=(h^p[i])*16777619u;
    return h;
}
static void fill(unsigned char *p) {
    for (size_t y=0;y<H;++y) for (size_t x=0;x<W;++x) {
        size_t i=(y*W+x)*3;
        unsigned detail = ((x/8 + y/8)%2)*8;
        p[i]=(unsigned char)(24+3*x+2*y+detail);
        p[i+1]=(unsigned char)(36+x+4*y+detail);
        p[i+2]=(unsigned char)(210-2*x-3*y+detail);
    }
}
static void encode(const unsigned char *pixels,int quality,FILE *file,unsigned char **buffer,unsigned long *size) {
    struct jpeg_compress_struct c;
    struct jpeg_error_mgr err;
    c.err=jpeg_std_error(&err);
    jpeg_create_compress(&c);
    if(file) jpeg_stdio_dest(&c,file); else jpeg_mem_dest(&c,buffer,size);
    c.image_width=W; c.image_height=H;
    c.input_components=CHANNELS; c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);
    for(int i=0;i<c.num_components;++i) {
        c.comp_info[i].h_samp_factor=1; c.comp_info[i].v_samp_factor=1;
    }
    jpeg_set_quality(&c,quality,TRUE);
    c.dct_method=JDCT_ISLOW;
    jpeg_start_compress(&c,TRUE);
    while(c.next_scanline<c.image_height) {
        JSAMPROW row=(JSAMPROW)(pixels+c.next_scanline*W*CHANNELS);
        require(jpeg_write_scanlines(&c,&row,1)==1,"encode scanline");
    }
    jpeg_finish_compress(&c);
    require(err.num_warnings==0,"encode warnings");
    jpeg_destroy_compress(&c);
}
static void decode(FILE *file,const unsigned char *buffer,unsigned long size,unsigned char *pixels) {
    struct jpeg_decompress_struct d;
    struct jpeg_error_mgr err;
    d.err=jpeg_std_error(&err);
    jpeg_create_decompress(&d);
    if(file) jpeg_stdio_src(&d,file); else jpeg_mem_src(&d,buffer,size);
    require(jpeg_read_header(&d,TRUE)==JPEG_HEADER_OK,"decode header");
    require(d.image_width==W && d.image_height==H && d.data_precision==8,"header dimensions/precision");
    require(d.num_components==CHANNELS && d.jpeg_color_space==JCS_YCbCr,"header color components");
    for(int i=0;i<d.num_components;++i)
        require(d.comp_info[i].h_samp_factor==1 && d.comp_info[i].v_samp_factor==1,"header 4:4:4 sampling");
    d.out_color_space=JCS_RGB; d.dct_method=JDCT_ISLOW;
    require(jpeg_start_decompress(&d),"decode start");
    require(d.output_width==W && d.output_height==H && d.output_components==CHANNELS,"output dimensions/components");
    while(d.output_scanline<d.output_height) {
        JSAMPROW row=pixels+d.output_scanline*W*CHANNELS;
        require(jpeg_read_scanlines(&d,&row,1)==1,"decode scanline");
    }
    require(jpeg_finish_decompress(&d),"decode finish");
    require(err.num_warnings==0,"decode warnings");
    jpeg_destroy_decompress(&d);
}
static unsigned long test(const unsigned char *input,int quality,int max_limit,int mae_limit) {
    unsigned char *compressed=NULL,*decoded=malloc(N),*reopened=malloc(N);
    unsigned long bytes=0;
    require(decoded && reopened,"pixel allocations");
    encode(input,quality,NULL,&compressed,&bytes);
    require(compressed && bytes>4 && bytes<N,"memory JPEG encoded size");
    require(compressed[0]==0xff && compressed[1]==0xd8 && compressed[bytes-2]==0xff && compressed[bytes-1]==0xd9,"memory JPEG SOI/EOI");
    decode(NULL,compressed,bytes,decoded);
    unsigned long total=0; int maximum=0;
    for(size_t i=0;i<N;++i) {
        int delta=abs((int)input[i]-(int)decoded[i]);
        total+=(unsigned)delta; if(delta>maximum) maximum=delta;
    }
    require(maximum<=max_limit && total<=(unsigned long)mae_limit*N,"lossy quality tolerance");
    FILE *f=fopen("/tmp/native-jpeg-witness.jpg","wb");
    require(f!=NULL,"open guest JPEG file");
    encode(input,quality,f,NULL,NULL);
    require(fclose(f)==0,"close encoded file");
    f=fopen("/tmp/native-jpeg-witness.jpg","rb"); require(f!=NULL,"reopen guest JPEG file");
    decode(f,NULL,0,reopened); require(fclose(f)==0,"close decoded file");
    require(memcmp(decoded,reopened,N)==0,"file decode bytes equal memory decode");
    f=fopen("/tmp/native-jpeg-witness.jpg","rb"); require(f!=NULL,"reopen encoded byte stream");
    for(unsigned long i=0;i<bytes;++i) require(fgetc(f)==compressed[i],"encoded file matches memory stream");
    require(fgetc(f)==EOF && feof(f) && !ferror(f),"encoded file exact length");
    require(fclose(f)==0,"close encoded comparison file");
    require(remove("/tmp/native-jpeg-witness.jpg")==0,"remove generated guest JPEG file");
    printf("[JPEG-WITNESS] RGB %ux%u Q%d JPEG=%lu bytes; max_error=%d sum_abs=%lu/%u; decoded_fnv=%08x; file encoding and decoded rows match memory\n",
           W,H,quality,bytes,maximum,total,N,checksum(decoded,N));
    free(compressed); free(decoded); free(reopened); return bytes;
}
int main(void) {
    unsigned char *input=malloc(N); require(input!=NULL,"allocate input"); fill(input);
    printf("[JPEG-WITNESS] libjpeg-turbo %s ABI=%d generated 8-bit RGB 4:4:4 input_fnv=%08x\n",STR(LIBJPEG_TURBO_VERSION),JPEG_LIB_VERSION,checksum(input,N));
    unsigned long fine=test(input,95,12,2), medium=test(input,75,24,5);
    require(fine>medium,"Q95 larger than Q75 for witness pattern");
    free(input);
    puts("[JPEG-WITNESS] native RGB Q95/Q75 memory/file encode/decode complete");
    return 0;
}
