/* Benign generated-only technical PCM, bounded memory callbacks, no playback. */
#include <wavpack/wavpack.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pcm_expected.h"
#define CAPACITY (1024u*1024u)
#define CHUNK 3072u
typedef struct {
    unsigned bits,channels,rate,frames;
    const unsigned char *expected_md5;
    uint32_t expected_fnv;
} Case;
typedef struct {
    unsigned char *data;
    size_t used;
    unsigned writes;
} Output;
typedef struct {
    const unsigned char *data;
    size_t length,pos;
    unsigned reads,seeks,pushbacks,closes,forbidden;
} Reader;
static void fail(const char *what) {
    fprintf(stderr,"[WAVPACK-WITNESS] FAIL %s\n",what);exit(1);
}
static void require(int ok,const char *what) {if(!ok)fail(what);}
static uint32_t mix(uint32_t s) {
    s^=s<<13;s^=s>>17;s^=s<<5;return s;
}
static int32_t sample(unsigned bits,unsigned i,unsigned c) {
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
static uint32_t raw_fnv(const Case *test,const int32_t *pcm) {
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
static int output_block(void *id,void *data,int32_t count) {
    Output *m=id;
    if(count<=0||m->used>CAPACITY||(size_t)count>CAPACITY-m->used)return 0;
    memcpy(m->data+m->used,data,(size_t)count);
    m->used+=(size_t)count;m->writes++;
    return 1;
}
static int32_t read_bytes(void *id,void *data,int32_t count) {
    Reader *m=id;
    if(m->closes||m->pos>m->length||count<0)return 0;
    size_t take=(size_t)count,remaining=m->length-m->pos;
    if(take>remaining)take=remaining;
    memcpy(data,m->data+m->pos,take);m->pos+=take;m->reads++;
    return (int32_t)take;
}
static int32_t deny_write(void *id,void *data,int32_t count) {
    Reader *m=id;(void)data;(void)count;m->forbidden++;return 0;
}
static int64_t get_pos(void *id){return (int64_t)((Reader*)id)->pos;}
static int64_t get_length(void *id){return (int64_t)((Reader*)id)->length;}
static int set_pos_abs(void *id,int64_t p) {
    Reader *m=id;
    if(m->closes||p<0||(uint64_t)p>m->length)return -1;
    m->pos=(size_t)p;m->seeks++;return 0;
}
static int set_pos_rel(void *id,int64_t delta,int mode) {
    Reader *m=id;
    if(m->closes||m->pos>m->length)return -1;
    int64_t base;
    switch(mode){case SEEK_SET:base=0;break;case SEEK_CUR:base=(int64_t)m->pos;break;case SEEK_END:base=(int64_t)m->length;break;default:return -1;}
    if(delta< -base||delta>(int64_t)m->length-base)return -1;
    return set_pos_abs(id,base+delta);
}
static int push_back(void *id,int c) {
    Reader *m=id;
    if(m->closes||!m->pos||m->pos>m->length||c<0||c>255||m->data[m->pos-1]!=(unsigned char)c)return EOF;
    m->pos--;m->pushbacks++;return c;
}
static int can_seek(void *id){return ((Reader*)id)->closes==0;}
static int deny_truncate(void *id){((Reader*)id)->forbidden++;return -1;}
static int close_reader(void *id){Reader*m=id;if(m->closes)return -1;m->closes++;return 0;}
static WavpackStreamReader64 reader={read_bytes,deny_write,get_pos,set_pos_abs,set_pos_rel,push_back,get_length,can_seek,deny_truncate,close_reader};
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static unsigned verify_blocks(const Case *test,const Output *m) {
    size_t off=0;unsigned blocks=0,frames=0;
    while(off<m->used){
        unsigned char *p=m->data+off;
        require(m->used-off>=32&&!memcmp(p,"wvpk",4),"block signature/header");
        size_t len=(size_t)le32(p+4)+8;
        require(len>=32&&len<=m->used-off,"block extent");
        unsigned ver=(unsigned)p[8]+((unsigned)p[9]<<8);
        require(ver>=MIN_STREAM_VERS&&ver<=MAX_STREAM_VERS,"block version");
        unsigned count=le32(p+20),flags=le32(p+24);
        require((flags&(HYBRID_FLAG|FLOAT_DATA|DSD_FLAG))==0&&(flags&HAS_CHECKSUM),"non-hybrid checksummed PCM");
        require(WavpackVerifySingleBlock(p,1),"block checksum");
        if(count){
            require(!p[10]&&!p[11]&&le32(p+12)==test->frames&&le32(p+16)==frames,"independent block frame/index");
            require(count<=test->frames-frames&&(flags&(INITIAL_BLOCK|FINAL_BLOCK))==(INITIAL_BLOCK|FINAL_BLOCK),"frame bounds/channels");
            require((flags&BYTES_STORED)==test->bits/8-1,"PCM bytes per sample header");
            frames+=count;
        }
        off+=len;blocks++;
    }
    require(off==m->used&&frames==test->frames&&blocks==m->writes&&blocks>1,"block coverage");
    return blocks;
}
static void check_case(const Case *test) {
    size_t count=(size_t)test->frames*test->channels;
    int32_t *pcm=malloc(count*sizeof(*pcm));
    int32_t *buf=malloc(CHUNK*test->channels*sizeof(*buf));
    Output out={malloc(CAPACITY),0,0};
    require(pcm&&buf&&out.data,"allocation");
    for(unsigned i=0;i<test->frames;i++)for(unsigned c=0;c<test->channels;c++)pcm[(size_t)i*test->channels+c]=sample(test->bits,i,c);
    require(raw_fnv(test,pcm)==test->expected_fnv,"independent PCM FNV");
    char md5hex[33];
    for(unsigned i=0;i<16;i++)snprintf(md5hex+2*i,3,"%02x",test->expected_md5[i]);
    printf("PCM bits=%u ch=%u rate=%u frames=%u samples=%u bytes=%u fnv=%08x MD5=%s\n",test->bits,test->channels,test->rate,test->frames,(unsigned)count,(unsigned)(count*test->bits/8),test->expected_fnv,md5hex);
    WavpackContext *enc=WavpackOpenFileOutput(output_block,&out,NULL);
    require(enc!=NULL,"encoder");
    WavpackConfig cfg={0};
    cfg.bits_per_sample=(int)test->bits;cfg.bytes_per_sample=(int)test->bits/8;
    cfg.num_channels=(int)test->channels;cfg.channel_mask=test->channels==1?4:3;
    cfg.sample_rate=(int32_t)test->rate;cfg.block_samples=4096;
    cfg.flags=CONFIG_MD5_CHECKSUM;cfg.qmode=QMODE_NO_STORE_WRAPPER;
    require(WavpackSetConfiguration64(enc,&cfg,test->frames,NULL),"configuration");
    require(WavpackPackInit(enc),"pack init");
    for(unsigned pos=0;pos<test->frames;){
        unsigned n=test->frames-pos;if(n>CHUNK)n=CHUNK;
        /* Upstream may normalize its input in place. Preserve our PCM oracle. */
        memcpy(buf,pcm+(size_t)pos*test->channels,(size_t)n*test->channels*sizeof(*buf));
        require(WavpackPackSamples(enc,buf,n),"pack samples");pos+=n;
    }
    unsigned char md5[16];memcpy(md5,test->expected_md5,16);
    require(WavpackStoreMD5Sum(enc,md5),"store independent MD5");
    require(WavpackFlushSamples(enc),"flush samples");
    require(WavpackGetSampleIndex64(enc)==test->frames,"encode sample count");
    require(WavpackCloseFile(enc)==NULL,"encoder close");
    unsigned blocks=verify_blocks(test,&out);
    require(out.used<count*test->bits/8,"actual lossless compression");
    Reader r={.data=out.data,.length=out.used};char error[80]={0};
    WavpackContext *dec=WavpackOpenFileInputEx64(&reader,&r,NULL,error,0,0);
    if(!dec){fprintf(stderr,"decoder: %s\n",error);fail("open decoder");}
    int mode=WavpackGetMode(dec);
    require((mode&MODE_LOSSLESS)&&(mode&MODE_MD5)&&!(mode&(MODE_HYBRID|MODE_FLOAT)),"lossless mode");
    require(WavpackGetNumSamples64(dec)==test->frames&&WavpackGetSampleRate(dec)==test->rate,
        "decoder sample count/rate");
    require(WavpackGetBitsPerSample(dec)==(int)test->bits&&WavpackGetBytesPerSample(dec)==(int)test->bits/8&&
        WavpackGetNumChannels(dec)==(int)test->channels&&WavpackGetChannelMask(dec)==cfg.channel_mask,"decoder channels/bits");
    uint32_t h=2166136261u;
    for(unsigned pos=0;pos<test->frames;){
        unsigned n=test->frames-pos;if(n>CHUNK)n=CHUNK;
        require(WavpackUnpackSamples(dec,buf,n)==n,"decode samples");
        require(!memcmp(buf,pcm+(size_t)pos*test->channels,(size_t)n*test->channels*sizeof(*buf)),"every decoded sample exact");
        for(size_t j=0;j<(size_t)n*test->channels;j++){
            uint32_t s=(uint32_t)buf[j];
            for(unsigned b=0;b<test->bits/8;b++)h=(h^((s>>(b*8u))&255u))*16777619u;
        }
        pos+=n;require(WavpackGetSampleIndex64(dec)==pos,"decode sample index");
    }
    require(h==test->expected_fnv&&WavpackUnpackSamples(dec,buf,1)==0,"decoded FNV and EOS");
    require(WavpackGetNumErrors(dec)==0&&WavpackLossyBlocks(dec)==0,"valid CRC and no lossy blocks");
    memset(md5,0,sizeof md5);require(WavpackGetMD5Sum(dec,md5)&&!memcmp(md5,test->expected_md5,16),"independent MD5 stored/retrieved");
    /* Native library seeking through bounded callbacks: forward, backward and last sample. */
    const unsigned offsets[]={test->frames/2,17,test->frames-9};
    for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++){
        unsigned off=offsets[i];
        require(WavpackSeekSample64(dec,off)&&WavpackGetSampleIndex64(dec)==off,"sample seek");
        require(WavpackUnpackSamples(dec,buf,9)==9&&!memcmp(buf,pcm+(size_t)off*test->channels,9u*test->channels*sizeof(*buf)),"seek readback exact");
    }
    require(WavpackGetNumErrors(dec)==0&&WavpackUnpackSamples(dec,buf,1)==0,"seek/EOS errors");
    require(WavpackCloseFile(dec)==NULL&&r.closes==1&&r.reads&&r.seeks&&r.pushbacks&&!r.forbidden,"bounded read-only callbacks/close");
    printf("native WAVPACK bits=%u packed=%u fnv=%08x blocks=%u exact samples/MD5/CRC/seek/EOS OK\n",test->bits,(unsigned)out.used,encoded_fnv(out.data,out.used),blocks);
    free(out.data);free(buf);free(pcm);
}
int main(void) {
    require(WavpackGetLibraryVersion()==0x050900u&&!strcmp(WavpackGetLibraryVersionString(),"5.9.0"),"upstream version");
    puts("[WAVPACK-WITNESS] upstream WavPack 5.9.0 technical PCM");
    Case tests[]={{16,2,48000,65537,expected_md5_16,EXPECTED_FNV_16},{24,1,44100,32771,expected_md5_24,EXPECTED_FNV_24}};
    for(unsigned i=0;i<sizeof tests/sizeof tests[0];i++)check_case(&tests[i]);
    puts("[WAVPACK-WITNESS] complete: generated technical signals, no playback or file writes");
    return 0;
}
