/* Native normal-input fixture: no downloads or arbitrary file inputs. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <webp/decode.h>
#include <webp/demux.h>
#include <webp/encode.h>
#include <webp/mux.h>
enum {W=7,H=5,BYTES=W*H*4};
static void pixels(uint8_t *p, unsigned frame) {
 for (unsigned y=0;y<H;++y) for (unsigned x=0;x<W;++x) {
  unsigned k=(y*W+x)*4;
  p[k]=18+frame*91+x*6; p[k+1]=32+y*7; p[k+2]=210-frame*91-x; p[k+3]=255;
 }
}
int main(void) {
 assert(WebPGetMuxVersion()==0x010600 && WebPGetEncoderVersion()==0x010600 && WebPGetDemuxVersion()==0x010600);
 uint8_t input[2][BYTES], *still[2]={0,0}; WebPData encoded[2];
 for (unsigned i=0;i<2;++i) {
  pixels(input[i],i);
  encoded[i].size=WebPEncodeLosslessRGBA(input[i],W,H,4*W,&still[i]);
  encoded[i].bytes=still[i]; assert(encoded[i].size>0 && still[i]);
 }
 WebPMux* mux=WebPMuxNew(); assert(mux);
 assert(WebPMuxSetImage(mux,&encoded[0],1)==WEBP_MUX_OK);
 const uint8_t metadata[]="<x:xmpmeta>native mux witness</x:xmpmeta>";
 WebPData chunk={metadata,sizeof(metadata)-1};
 assert(WebPMuxSetChunk(mux,"XMP ",&chunk,1)==WEBP_MUX_OK);
 WebPData assembled; WebPDataInit(&assembled);
 assert(WebPMuxAssemble(mux,&assembled)==WEBP_MUX_OK);
 WebPMuxDelete(mux); mux=WebPMuxCreate(&assembled,1); assert(mux);
 WebPData got; assert(WebPMuxGetChunk(mux,"XMP ",&got)==WEBP_MUX_OK);
 assert(got.size==chunk.size && !memcmp(got.bytes,chunk.bytes,got.size));
 int w=0,h=0; uint8_t *image=WebPDecodeRGBA(assembled.bytes,assembled.size,&w,&h);
 assert(image && w==W && h==H && !memcmp(image,input[0],BYTES));
 WebPFree(image); WebPMuxDelete(mux); WebPDataClear(&assembled);
 puts("WEBPMUX_NATIVE_STILL_METADATA_PASS");
 mux=WebPMuxNew(); assert(mux); WebPMuxAnimParams params={0xff000000u,3};
 assert(WebPMuxSetAnimationParams(mux,&params)==WEBP_MUX_OK);
 assert(WebPMuxSetCanvasSize(mux,W,H)==WEBP_MUX_OK);
 for (int i=0;i<2;++i) {
  WebPMuxFrameInfo f={0}; f.bitstream=encoded[i]; f.duration=i?110:70;
  f.id=WEBP_CHUNK_ANMF; f.dispose_method=WEBP_MUX_DISPOSE_NONE; f.blend_method=WEBP_MUX_NO_BLEND;
  assert(WebPMuxPushFrame(mux,&f,1)==WEBP_MUX_OK);
 }
 assert(WebPMuxAssemble(mux,&assembled)==WEBP_MUX_OK); WebPMuxDelete(mux);
 WebPAnimDecoderOptions options; assert(WebPAnimDecoderOptionsInit(&options)); options.color_mode=MODE_RGBA; options.use_threads=0;
 WebPAnimDecoder *decoder=WebPAnimDecoderNew(&assembled,&options); assert(decoder);
 WebPAnimInfo info; assert(WebPAnimDecoderGetInfo(decoder,&info));
 assert(info.canvas_width==W && info.canvas_height==H && info.loop_count==3 && info.frame_count==2 && info.bgcolor==0xff000000u);
 for (int i=0;i<2;++i) {
  uint8_t* frame=NULL; int timestamp=-1;
  assert(WebPAnimDecoderHasMoreFrames(decoder) && WebPAnimDecoderGetNext(decoder,&frame,&timestamp));
  assert(timestamp==(i?180:70) && !memcmp(frame,input[i],BYTES));
 }
 assert(!WebPAnimDecoderHasMoreFrames(decoder)); WebPAnimDecoderDelete(decoder);
 WebPDataClear(&assembled); for (int i=0;i<2;++i) WebPFree(still[i]);
 puts("WEBPMUX_NATIVE_ANIMATION_PASS frames=2 rgba_bytes=280"); return 0;
}
