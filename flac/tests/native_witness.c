/* Private codec verification on non-musical generated technical PCM only.
 * Bounded in-memory read/write callbacks, no playback, files or host codecs. */
#include <FLAC/stream_encoder.h>
#include <FLAC/stream_decoder.h>
#include <FLAC/export.h>
#include <FLAC/format.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pcm_expected.h"

#define CAPACITY (1024u*1024u)
#define BLOCK 4096u
typedef struct {
    unsigned bits,channels,rate,frames;
    const unsigned char *expected_md5;
    uint32_t expected_fnv;
} Case;
typedef struct {
    unsigned char *data;
    size_t pos,used;
    unsigned encoded_frames,backward_seeks;
} Memory;
typedef struct {
    const Case *test;
    const FLAC__int32 *pcm;
    const unsigned char *encoded;
    size_t used,pos;
    unsigned frames,blocks,metadata,errors;
} Reader;

static void fail(const char *what) {
    fprintf(stderr,"[FLAC-WITNESS] FAIL %s\n",what);exit(1);
}
static void require(int ok,const char *what) {if(!ok)fail(what);}
static uint32_t mix(uint32_t s) {
    s^=s<<13;s^=s>>17;s^=s<<5;return s;
}
static FLAC__int32 sample(unsigned bits,unsigned i,unsigned c) {
    if(bits==16){
        if(i<16384u)return sine48[(i+12u*c)%48u];
        if(i<24576u)return 0;
        if(i<32768u){
            if(i%257u==0)return c?32767:-32768;
            if(i%257u==1)return c?-32768:32767;
            return (int32_t)((i*17u+c*7919u)&0xffffu)-32768;
        }
        return (int32_t)(mix(i^(c*0x85ebca6bu)^0x9e3779b9u)&0xffffu)-32768;
    }
    if(i<8192u)return sine48[i%48u]*512;
    if(i<16384u)return 0;
    if(i<24576u){
        if(i%257u==0)return -8388608;
        if(i%257u==1)return 8388607;
        return (int32_t)((i*521u)&0xffffffu)-8388608;
    }
    return (int32_t)(mix(i^0x7f4a7c15u)&0xffffffu)-8388608;
}
static uint32_t raw_fnv(const Case *test,const FLAC__int32 *pcm) {
    uint32_t h=2166136261u;
    size_t count=(size_t)test->frames*test->channels;
    for(size_t i=0;i<count;i++){
        uint32_t s=(uint32_t)pcm[i];
        for(unsigned b=0;b<test->bits/8;b++)h=(h^((s>>(b*8u))&255u))*16777619u;
    }
    return h;
}
static uint32_t encoded_fnv(const unsigned char *data,size_t n) {
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;i++)h=(h^data[i])*16777619u;
    return h;
}
static FLAC__StreamEncoderWriteStatus enc_write(const FLAC__StreamEncoder *enc,
        const FLAC__byte data[],size_t bytes,uint32_t samples,uint32_t current_frame,void *user) {
    (void)enc;(void)current_frame;
    Memory *m=user;
    if(m->pos>m->used||m->pos>CAPACITY||bytes>CAPACITY-m->pos)return FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
    memcpy(m->data+m->pos,data,bytes);
    m->pos+=bytes;
    if(m->pos>m->used)m->used=m->pos;
    if(samples!=0)m->encoded_frames++;
    return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
}
static FLAC__StreamEncoderSeekStatus enc_seek(const FLAC__StreamEncoder *enc,
        FLAC__uint64 offset,void *user) {
    (void)enc;
    Memory *m=user;
    if(offset>m->used)return FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;
    if(offset<m->pos)m->backward_seeks++;
    m->pos=(size_t)offset;
    return FLAC__STREAM_ENCODER_SEEK_STATUS_OK;
}
static FLAC__StreamEncoderTellStatus enc_tell(const FLAC__StreamEncoder *enc,
        FLAC__uint64 *offset,void *user) {
    (void)enc;Memory *m=user;*offset=m->pos;return FLAC__STREAM_ENCODER_TELL_STATUS_OK;
}
static uint64_t be64(const unsigned char *p) {
    uint64_t v=0;for(unsigned i=0;i<8;i++)v=(v<<8)|p[i];return v;
}
/* Independent bounded STREAMINFO field parser for our own generated native
 * stream only. Exact digest expected from Python's PCM-byte MD5 oracle. */
static void streaminfo(const Case *test,const Memory *m) {
    require(m->used>=42&&!memcmp(m->data,"fLaC",4),"ordinary native FLAC marker");
    const unsigned char *p=m->data+4;
    require((p[0]&0x7f)==0&&p[1]==0&&p[2]==0&&p[3]==34,"first STREAMINFO block");
    uint64_t packed=be64(p+14);
    require((packed>>44)==test->rate&&((packed>>41)&7u)+1==test->channels&&
            ((packed>>36)&31u)+1==test->bits&&
            (packed&0xfffffffffull)==test->frames,"actual STREAMINFO channel/rate/bits/count");
    require(!memcmp(p+22,test->expected_md5,16),"actual STREAMINFO independent PCM MD5");
}
static FLAC__StreamDecoderReadStatus dec_read(const FLAC__StreamDecoder *dec,
        FLAC__byte buffer[],size_t *bytes,void *user) {
    (void)dec;Reader *r=user;
    if(!bytes||!*bytes||r->pos>r->used)return FLAC__STREAM_DECODER_READ_STATUS_ABORT;
    size_t left=r->used-r->pos;
    if(!left){*bytes=0;return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;}
    size_t n=*bytes;
    if(n>left)n=left;
    if(n>1021u)n=1021u;
    memcpy(buffer,r->encoded+r->pos,n);r->pos+=n;*bytes=n;
    return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
}
static FLAC__StreamDecoderSeekStatus dec_seek(const FLAC__StreamDecoder *dec,
        FLAC__uint64 offset,void *user) {
    (void)dec;Reader *r=user;
    if(offset>r->used)return FLAC__STREAM_DECODER_SEEK_STATUS_ERROR;
    r->pos=(size_t)offset;return FLAC__STREAM_DECODER_SEEK_STATUS_OK;
}
static FLAC__StreamDecoderTellStatus dec_tell(const FLAC__StreamDecoder *dec,
        FLAC__uint64 *offset,void *user) {
    (void)dec;Reader *r=user;*offset=r->pos;return FLAC__STREAM_DECODER_TELL_STATUS_OK;
}
static FLAC__StreamDecoderLengthStatus dec_length(const FLAC__StreamDecoder *dec,
        FLAC__uint64 *length,void *user) {
    (void)dec;Reader *r=user;*length=r->used;return FLAC__STREAM_DECODER_LENGTH_STATUS_OK;
}
static FLAC__bool dec_eof(const FLAC__StreamDecoder *dec,void *user) {
    (void)dec;Reader *r=user;return r->pos==r->used;
}
static FLAC__StreamDecoderWriteStatus dec_write(const FLAC__StreamDecoder *dec,
        const FLAC__Frame *frame,const FLAC__int32 *const buffer[],void *user) {
    (void)dec;Reader *r=user;const Case *test=r->test;
    const FLAC__FrameHeader *h=&frame->header;
    if(h->sample_rate!=test->rate||h->channels!=test->channels||h->bits_per_sample!=test->bits||
       !h->blocksize||r->frames>test->frames||h->blocksize>test->frames-r->frames) {
        r->errors++;return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
    }
    for(unsigned i=0;i<h->blocksize;i++)for(unsigned c=0;c<test->channels;c++)
        if(buffer[c][i]!=r->pcm[((size_t)r->frames+i)*test->channels+c]) {
            r->errors++;return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;
        }
    r->frames+=h->blocksize;r->blocks++;
    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}
static void dec_meta(const FLAC__StreamDecoder *dec,const FLAC__StreamMetadata *metadata,void *user) {
    (void)dec;Reader *r=user;const Case *test=r->test;
    if(metadata->type==FLAC__METADATA_TYPE_STREAMINFO) {
        const FLAC__StreamMetadata_StreamInfo *s=&metadata->data.stream_info;
        r->metadata++;
        if(s->channels!=test->channels||s->sample_rate!=test->rate||s->bits_per_sample!=test->bits||
           s->total_samples!=test->frames||memcmp(s->md5sum,test->expected_md5,16))
            r->errors++;
    }
}
static void dec_error(const FLAC__StreamDecoder *dec,FLAC__StreamDecoderErrorStatus status,void *user) {
    (void)dec;Reader *r=user;r->errors++;
    fprintf(stderr,"[FLAC-WITNESS] unexpected decoder error %d\n",(int)status);
}
static void run(const Case *test) {
    size_t count=(size_t)test->frames*test->channels;
    FLAC__int32 *pcm=malloc(count*sizeof(*pcm));Memory m={malloc(CAPACITY),0,0,0,0};
    require(pcm&&m.data,"bounded generated PCM/output buffers");
    for(unsigned i=0;i<test->frames;i++)for(unsigned c=0;c<test->channels;c++)
        pcm[(size_t)i*test->channels+c]=sample(test->bits,i,c);
    uint32_t pcm_fnv=raw_fnv(test,pcm);
    require(pcm_fnv==test->expected_fnv,"cross-checked generated PCM digest");

    FLAC__StreamEncoder *enc=FLAC__stream_encoder_new();
    require(enc!=NULL,"encoder allocation");
    require(FLAC__stream_encoder_set_num_threads(enc,2)==FLAC__STREAM_ENCODER_SET_NUM_THREADS_NOT_COMPILED_WITH_MULTITHREADING_ENABLED,"explicitly disabled parallel encoder");
    require(FLAC__stream_encoder_get_num_threads(enc)==1,"single encoder thread");
    require(FLAC__stream_encoder_set_verify(enc,true)&&FLAC__stream_encoder_get_verify(enc)&&
            FLAC__stream_encoder_set_streamable_subset(enc,true)&&
            FLAC__stream_encoder_set_channels(enc,test->channels)&&
            FLAC__stream_encoder_set_bits_per_sample(enc,test->bits)&&
            FLAC__stream_encoder_set_sample_rate(enc,test->rate)&&
            FLAC__stream_encoder_set_compression_level(enc,5)&&
            FLAC__stream_encoder_set_blocksize(enc,BLOCK)&&
            FLAC__stream_encoder_set_total_samples_estimate(enc,test->frames),"standard encoder settings");
    FLAC__StreamEncoderInitStatus init=FLAC__stream_encoder_init_stream(enc,enc_write,enc_seek,enc_tell,NULL,&m);
    if(init!=FLAC__STREAM_ENCODER_INIT_STATUS_OK){
        fprintf(stderr,"[FLAC-WITNESS] encoder init %d %s\n",(int)init,FLAC__stream_encoder_get_resolved_state_string(enc));
        fail("native encoder init");
    }
    for(unsigned i=0;i<test->frames;){
        unsigned n=test->frames-i;if(n>733u)n=733u;
        if(!FLAC__stream_encoder_process_interleaved(enc,pcm+(size_t)i*test->channels,n)){
            fprintf(stderr,"[FLAC-WITNESS] encoder state %s\n",FLAC__stream_encoder_get_resolved_state_string(enc));
            fail("bounded PCM encode");
        }
        i+=n;
    }
    require(FLAC__stream_encoder_finish(enc),"encoder verified finish");
    FLAC__stream_encoder_delete(enc);
    require(m.used>42&&m.used<CAPACITY&&m.encoded_frames>1&&m.backward_seeks>0,"bounded seekable completed stream");
    streaminfo(test,&m);

    Reader r={test,pcm,m.data,m.used,0,0,0,0,0};
    FLAC__StreamDecoder *dec=FLAC__stream_decoder_new();
    require(dec!=NULL&&FLAC__stream_decoder_set_md5_checking(dec,true)&&
            FLAC__stream_decoder_get_md5_checking(dec),"decoder MD5 enabled");
    require(FLAC__stream_decoder_init_stream(dec,dec_read,dec_seek,dec_tell,dec_length,dec_eof,
            dec_write,dec_meta,dec_error,&r)==FLAC__STREAM_DECODER_INIT_STATUS_OK,"native decoder init");
    require(FLAC__stream_decoder_process_until_end_of_stream(dec)&&
            FLAC__stream_decoder_get_state(dec)==FLAC__STREAM_DECODER_END_OF_STREAM,"complete native decode EOS");
    require(r.errors==0&&r.frames==test->frames&&r.metadata==1&&r.pos==r.used&&
            r.blocks==m.encoded_frames,"exact native decoded sample/frame counts");
    require(FLAC__stream_decoder_finish(dec),"decoder STREAMINFO MD5 check and cleanup");
    FLAC__stream_decoder_delete(dec);
    char md5[33];for(unsigned i=0;i<16;i++)sprintf(md5+2*i,"%02x",test->expected_md5[i]);
    printf("[FLAC-WITNESS] PCM bits=%u ch=%u rate=%u frames=%u samples=%zu bytes=%zu fnv=%08x MD5=%s\n",
            test->bits,test->channels,test->rate,test->frames,count,count*(test->bits/8),pcm_fnv,md5);
    printf("[FLAC-WITNESS] native FLAC bits=%u packed=%zu fnv=%08x frames=%u exact samples/STREAMINFO/MD5/EOS OK\n",
            test->bits,m.used,encoded_fnv(m.data,m.used),r.blocks);
    fflush(stdout);free(m.data);free(pcm);
}
int main(void) {
    require(!strcmp(FLAC__VERSION_STRING,"1.5.0")&&!FLAC_API_SUPPORTS_OGG_FLAC,"upstream native FLAC without Ogg");
    puts("[FLAC-WITNESS] libFLAC 1.5.0 scalar single-thread technical PCM; Ogg absent");
    const Case sixteen={16,2,48000,65537,expected_md5_16,EXPECTED_FNV_16};
    const Case twentyfour={24,1,44100,32771,expected_md5_24,EXPECTED_FNV_24};
    run(&sixteen);run(&twentyfour);
    puts("[FLAC-WITNESS] complete: generated technical signals, no playback or file writes");
    return 0;
}
