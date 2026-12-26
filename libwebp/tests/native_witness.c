/* Native benign generated 8-bit RGB/RGBA memory lossless WebP witness.
 * Explicit exact=1 preserves invisible RGB values below zero alpha. */
#define _POSIX_C_SOURCE 200809L
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/encode.h>
#include <webp/decode.h>
#include <webp/sharpyuv/sharpyuv.h>

#define W 53
#define H 39
#define PAD 11
static void require(int ok,const char *step) {
    if(!ok){fprintf(stderr,"[WEBP-WITNESS] FAIL %s\n",step);exit(1);}
}
static uint32_t fill(unsigned char *p,int components,int stride,unsigned *hidden) {
    uint32_t h=2166136261u; *hidden=0;
    for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
        unsigned char *v=p+y*stride+x*components;
        v[0]=(unsigned char)(13*x+7*y+19);
        v[1]=(unsigned char)(19*x+11*y+37);
        v[2]=(unsigned char)(3*x+29*y+71);
        if(components==4) {
            v[3]=(unsigned char)((x+y)%5 == 0 ? 0 : (103+23*x+17*y)%256);
            if(!v[3] && (v[0]||v[1]||v[2])) ++*hidden;
        }
        for(int c=0;c<components;++c) h=(h^v[c])*16777619u;
    }
    return h;
}
static void test(int components,const char *name) {
    int row=W*components,stride=row+PAD;
    size_t input_size=(size_t)stride*H;
    unsigned char *input=malloc(input_size), *padded=malloc(input_size);
    require(input && padded,"allocate generated and padded images");
    memset(input,0x55,input_size); memset(padded,0xab,input_size);
    unsigned hidden; uint32_t digest=fill(input,components,stride,&hidden);
    require(components==3 ? hidden==0 : hidden>0,"generated transparent nonzero RGB samples");
    WebPConfig c; require(WebPConfigInit(&c),"config ABI");
    require(WebPConfigLosslessPreset(&c,5),"lossless preset");
    c.exact=1;c.near_lossless=100;c.thread_level=0;
    require(c.lossless==1 && WebPValidateConfig(&c),"exact lossless config");
    WebPPicture pic; require(WebPPictureInit(&pic),"picture ABI");
    pic.use_argb=1; pic.width=W;pic.height=H;
    require(components==3 ? WebPPictureImportRGB(&pic,input,stride) : WebPPictureImportRGBA(&pic,input,stride),"import strided generated image");
    WebPMemoryWriter wr; WebPMemoryWriterInit(&wr);
    pic.writer=WebPMemoryWrite;pic.custom_ptr=&wr;
    require(WebPEncode(&c,&pic),"lossless memory encode");
    require(wr.mem && wr.size>16 && !memcmp(wr.mem,"RIFF",4) && !memcmp(wr.mem+8,"WEBP",4),"WebP header");
    WebPBitstreamFeatures f; require(WebPGetFeatures(wr.mem,wr.size,&f)==VP8_STATUS_OK,"encoded features");
    require(f.width==W && f.height==H && f.format==2 && !f.has_animation && f.has_alpha==(components==4),"lossless dimensions and alpha");
    int width=0,height=0;
    unsigned char *plain=components==3 ? WebPDecodeRGB(wr.mem,wr.size,&width,&height) : WebPDecodeRGBA(wr.mem,wr.size,&width,&height);
    require(plain && width==W && height==H,"allocated decode dimensions");
    unsigned char *into=components==3 ? WebPDecodeRGBInto(wr.mem,wr.size,padded,input_size,stride) : WebPDecodeRGBAInto(wr.mem,wr.size,padded,input_size,stride);
    require(into==padded,"strided buffer decode");
    for(int y=0;y<H;++y) {
      require(!memcmp(input+y*stride,plain+y*row,(size_t)row),"allocated decode exact pixels");
      require(!memcmp(input+y*stride,padded+y*stride,(size_t)row),"strided decode exact pixels");
      for(int x=row;x<stride;++x) {
        require(input[y*stride+x]==0x55,"input padding unchanged");
        require(padded[y*stride+x]==0xab,"output padding unchanged");
      }
    }
    printf("[WEBP-WITNESS] %s %dx%d exact %d pixel bytes; input_fnv=%08x; hidden_rgb=%u; WebP=%zu bytes; padded decode equal\n",name,W,H,row*H,digest,hidden,wr.size);
    WebPFree(plain);WebPMemoryWriterClear(&wr);WebPPictureFree(&pic);free(padded);free(input);
}
int main(void) {
    int enc=WebPGetEncoderVersion(),dec=WebPGetDecoderVersion();
    require(enc==0x010600 && dec==0x010600,"linked libwebp 1.6.0 version");
    require(SharpYuvGetVersion()==SHARPYUV_VERSION,"linked SharpYUV version");
    printf("[WEBP-WITNESS] linked encoder=%06x decoder=%06x SharpYUV=%08x\n",enc,dec,SharpYuvGetVersion());
    test(3,"RGB");test(4,"RGBA");
    puts("[WEBP-WITNESS] native exact RGB/RGBA lossless memory roundtrip complete");
    return 0;
}
