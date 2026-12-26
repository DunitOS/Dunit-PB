/* Ordinary, generated local two-channel PCM WAV readback. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/samplefmt.h>

static int consume(AVCodecContext *ctx, AVFrame *frame, unsigned *index) {
  int result;
  while ((result = avcodec_receive_frame(ctx, frame)) >= 0) {
    if (frame->format != AV_SAMPLE_FMT_S16 || frame->ch_layout.nb_channels != 2 || !frame->data[0]) return -1;
    const int16_t *samples = (const int16_t *)frame->data[0];
    for (int j=0; j<frame->nb_samples; ++j, ++*index) {
      if (*index >= 8000 || samples[2*j] != ((int)(*index % 101)-50)*200 || samples[2*j+1] != ((int)(*index % 67)-33)*300) return -1;
    }
    av_frame_unref(frame);
  }
  return result == AVERROR(EAGAIN) || result == AVERROR_EOF ? 0 : -1;
}
int main(void) {
  AVFormatContext *fmt=NULL;
  AVCodecContext *ctx=NULL;
  AVPacket *pkt=NULL;
  AVFrame *frame=NULL;
  unsigned index=0;
  int stream=-1, status=1, ret;
  const AVCodec *codec=NULL;
  if ((ret=avformat_open_input(&fmt,"/data/test.wav",NULL,NULL))<0) goto end;
  if ((ret=avformat_find_stream_info(fmt,NULL))<0) goto end;
  stream=av_find_best_stream(fmt,AVMEDIA_TYPE_AUDIO,-1,-1,&codec,0);
  if (stream<0 || !codec || codec->id != AV_CODEC_ID_PCM_S16LE) goto end;
  ctx=avcodec_alloc_context3(codec);
  if(!ctx || avcodec_parameters_to_context(ctx,fmt->streams[stream]->codecpar)<0 || avcodec_open2(ctx,codec,NULL)<0) goto end;
  if(ctx->sample_rate!=8000 || ctx->ch_layout.nb_channels!=2) goto end;
  pkt=av_packet_alloc(); frame=av_frame_alloc(); if(!pkt||!frame) goto end;
  while((ret=av_read_frame(fmt,pkt))>=0) {
    if(pkt->stream_index==stream && (avcodec_send_packet(ctx,pkt)<0 || consume(ctx,frame,&index)<0)) goto end;
    av_packet_unref(pkt);
  }
  if(ret!=AVERROR_EOF || avcodec_send_packet(ctx,NULL)<0 || consume(ctx,frame,&index)<0 || index!=8000) goto end;
  printf("[FFPROBE-DECODE] exact %u frames 32000 bytes\n",index);
  status=0;
end:
  av_packet_free(&pkt); av_frame_free(&frame); avcodec_free_context(&ctx); avformat_close_input(&fmt);
  if(status) fprintf(stderr,"[FFPROBE-DECODE] FAIL ret=%d frames=%u\n",ret,index);
  return status;
}
