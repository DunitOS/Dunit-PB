#include <FLAC/stream_decoder.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static unsigned offset, metadata_ok, failure;
static FLAC__StreamDecoderWriteStatus out(const FLAC__StreamDecoder *dec,const FLAC__Frame *frame,const FLAC__int32 * const data[],void *opaque) {
  (void)dec;(void)opaque;
  if(frame->header.channels!=2 || frame->header.sample_rate!=8000 || frame->header.bits_per_sample!=16) return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
  for(unsigned j=0;j<frame->header.blocksize;j++,offset++) {
    if(offset>=8000 || data[0][j]!=((int)(offset%101)-50)*200 || data[1][j]!=((int)(offset%67)-33)*300) return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
  }
  return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}
static void meta(const FLAC__StreamDecoder *dec,const FLAC__StreamMetadata *m,void *opaque) {
  (void)dec;(void)opaque;
  if(m->type==FLAC__METADATA_TYPE_STREAMINFO) {
    const FLAC__StreamMetadata_StreamInfo *x=&m->data.stream_info;
    metadata_ok=x->channels==2 && x->sample_rate==8000 && x->bits_per_sample==16 && x->total_samples==8000;
    for(int i=0;i<16;i++) if(x->md5sum[i]) {if(metadata_ok) metadata_ok=2;break;}
  }
}
static void err(const FLAC__StreamDecoder *d,FLAC__StreamDecoderErrorStatus s,void *opaque) {(void)d;(void)s;(void)opaque;failure=1;}
int main(void) {
  FLAC__StreamDecoder *d=FLAC__stream_decoder_new(); if(!d)return 1;
  if(!FLAC__stream_decoder_set_md5_checking(d,1))return 2;
  if(FLAC__stream_decoder_init_file(d,"/data/output.flac",out,meta,err,0)!=FLAC__STREAM_DECODER_INIT_STATUS_OK)return 3;
  int ok=FLAC__stream_decoder_process_until_end_of_stream(d);
  int finish=FLAC__stream_decoder_finish(d);
  FLAC__stream_decoder_delete(d);
  if(!ok||!finish||failure||metadata_ok!=2||offset!=8000) {printf("FLAC verify failed ok=%d finish=%d metadata=%u frames=%u\n",ok,finish,metadata_ok,offset);return 4;}
  puts("FFMPEG_FLAC_INDEPENDENT 8000 frames exact STREAMINFO MD5 EOF");return 0;
}
