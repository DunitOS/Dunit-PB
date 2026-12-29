/* An ordinary two-frame animation made entirely from generated opaque pixels.
 * Each native encoder output is a valid standalone lossless RIFF/VP8L.
 * Wrap two complete full-canvas VP8L chunks in standard animation chunks.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/decode.h>
#include <webp/demux.h>
#include <webp/encode.h>
#include <webp/mux_types.h>

enum { W=8, H=6, PIX=4*W*H, CAP=16384 };
struct Buffer {uint8_t data[CAP]; size_t len;};
static void append(struct Buffer *b,const void *p,size_t n) { assert(n<=CAP-b->len);memcpy(b->data+b->len,p,n);b->len+=n; }
static void le24(uint8_t *p,uint32_t v) {p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);}
static void le32(uint8_t *p,uint32_t v) {le24(p,v);p[3]=(uint8_t)(v>>24);}
static void begin_chunk(struct Buffer *b,const char id[4],uint32_t n) { uint8_t bytes[4];le32(bytes,n);append(b,id,4);append(b,bytes,4); }
static void chunk(struct Buffer *b,const char id[4],const uint8_t *p,uint32_t n) { begin_chunk(b,id,n);append(b,p,n); if(n&1u){const uint8_t zero=0;append(b,&zero,1);} }
static void frame(struct Buffer *b,const uint8_t *still,size_t size,uint32_t duration) {
 assert(size>20 && size<4096 && (size&1u)==0 && !memcmp(still,"RIFF",4) && !memcmp(still+8,"WEBPVP8L",8));
 uint8_t hdr[16]={0};le24(hdr+6,W-1);le24(hdr+9,H-1);le24(hdr+12,duration);hdr[15]=2; /* no blend, no disposal */
 begin_chunk(b,"ANMF",(uint32_t)(16+size-12));append(b,hdr,sizeof hdr);append(b,still+12,size-12);
}
static void make_pixels(uint8_t pixels[PIX],int frame_index) {
 for(int y=0;y<H;y++) for(int x=0;x<W;x++) {size_t i=(size_t)(y*W+x)*4;pixels[i]=(uint8_t)(frame_index?12+x:180+x);pixels[i+1]=(uint8_t)(34+y);pixels[i+2]=(uint8_t)(frame_index?220-y:44-y);pixels[i+3]=255;}
}
static void check_fragment(const WebPIterator *iter,const uint8_t pixels[PIX],int frame_number,int duration) {
 int w=0,h=0;assert(iter->frame_num==frame_number && iter->num_frames==2 && iter->duration==duration);
 assert(iter->complete && !iter->has_alpha && iter->width==W && iter->height==H && iter->x_offset==0 && iter->y_offset==0);
 assert(iter->dispose_method==WEBP_MUX_DISPOSE_NONE && iter->blend_method==WEBP_MUX_NO_BLEND);
 uint8_t *decoded=WebPDecodeRGBA(iter->fragment.bytes,iter->fragment.size,&w,&h);assert(decoded && w==W && h==H);
 assert(!memcmp(decoded,pixels,PIX));WebPFree(decoded);
}
int main(void) {
 assert(WebPGetDemuxVersion()==0x010600 && WebPGetDecoderVersion()==0x010600 && WebPGetEncoderVersion()==0x010600);
 uint8_t pixels[2][PIX], *still[2]={NULL,NULL};size_t size[2];
 for(int i=0;i<2;i++){make_pixels(pixels[i],i);size[i]=WebPEncodeLosslessRGBA(pixels[i],W,H,4*W,&still[i]);assert(size[i]>20 && still[i]);}
 WebPData single={still[0],size[0]}; WebPDemuxer *simple=WebPDemux(&single);assert(simple);
 assert(WebPDemuxGetI(simple,WEBP_FF_FRAME_COUNT)==1 && WebPDemuxGetI(simple,WEBP_FF_CANVAS_WIDTH)==W && WebPDemuxGetI(simple,WEBP_FF_CANVAS_HEIGHT)==H); WebPDemuxDelete(simple);
 struct Buffer b={0};append(&b,"RIFF\0\0\0\0WEBP",12);
 uint8_t ext[10]={ANIMATION_FLAG,0,0,0,0,0,0,0,0,0};le24(ext+4,W-1);le24(ext+7,H-1);chunk(&b,"VP8X",ext,sizeof ext);
 const uint8_t anim[6]={0,0,0,255,3,0};chunk(&b,"ANIM",anim,sizeof anim);frame(&b,still[0],size[0],70);frame(&b,still[1],size[1],110);le32(b.data+4,(uint32_t)b.len-8);
 WebPData animation={b.data,b.len};WebPDemuxer *demux=WebPDemux(&animation);assert(demux);
 assert(WebPDemuxGetI(demux,WEBP_FF_FORMAT_FLAGS)==ANIMATION_FLAG && WebPDemuxGetI(demux,WEBP_FF_CANVAS_WIDTH)==W && WebPDemuxGetI(demux,WEBP_FF_CANVAS_HEIGHT)==H);
 assert(WebPDemuxGetI(demux,WEBP_FF_LOOP_COUNT)==3 && WebPDemuxGetI(demux,WEBP_FF_BACKGROUND_COLOR)==0xff000000u && WebPDemuxGetI(demux,WEBP_FF_FRAME_COUNT)==2);
 WebPIterator it;assert(WebPDemuxGetFrame(demux,1,&it));check_fragment(&it,pixels[0],1,70);assert(WebPDemuxNextFrame(&it));check_fragment(&it,pixels[1],2,110);assert(!WebPDemuxNextFrame(&it));assert(WebPDemuxPrevFrame(&it));check_fragment(&it,pixels[0],1,70);WebPDemuxReleaseIterator(&it);WebPDemuxDelete(demux);
 puts("WEBPDEMUX_NATIVE_METADATA_FRAGMENTS_PASS");
 WebPAnimDecoderOptions options;assert(WebPAnimDecoderOptionsInit(&options));options.color_mode=MODE_RGBA;options.use_threads=0;
 WebPAnimDecoder *decoder=WebPAnimDecoderNew(&animation,&options);assert(decoder);WebPAnimInfo info;assert(WebPAnimDecoderGetInfo(decoder,&info)); assert(info.canvas_width==W && info.canvas_height==H && info.loop_count==3 && info.frame_count==2 && info.bgcolor==0xff000000u);
 for(int pass=0;pass<2;pass++){for(int i=0;i<2;i++){uint8_t *out=NULL;int ts=-1;assert(WebPAnimDecoderHasMoreFrames(decoder));assert(WebPAnimDecoderGetNext(decoder,&out,&ts));assert(out && ts==(i?180:70));assert(!memcmp(out,pixels[i],PIX));}assert(!WebPAnimDecoderHasMoreFrames(decoder));WebPAnimDecoderReset(decoder);}
 WebPAnimDecoderDelete(decoder);WebPFree(still[0]);WebPFree(still[1]);
 puts("WEBPDEMUX_NATIVE_ANIMATION_PASS frames=2 reset=1 rgba_bytes=768");return 0;
}
