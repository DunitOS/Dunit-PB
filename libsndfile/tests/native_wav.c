/* SPDX-License-Identifier: GPL-2.0-or-later
 * Generated non-musical laboratory tones and silence only. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sndfile.h>

enum { RATE=48000, FRAMES=2048, TONE_FRAMES=1920, MAX_SAMPLES=FRAMES*2, MAX_FILE=MAX_SAMPLES*2+1024 };
static short reference[MAX_SAMPLES], readback[MAX_SAMPLES];
static unsigned char raw[MAX_FILE];
static int fail(const char *msg) {
    fprintf(stderr,"[SNDFILE-NATIVE] FAIL %s errno=%d\n",msg,errno); return 0;
}
static uint32_t le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static uint16_t le16(const unsigned char *p) {
    return (uint16_t)p[0] | (uint16_t)p[1]<<8;
}
static void generated(int channels) {
    for (int n=0;n<FRAMES;++n) for (int c=0;c<channels;++c) {
        double hz=c?1999.0:997.0, amplitude=c?8500:14000;
        reference[n*channels+c] = n<TONE_FRAMES ? (short)lrint(amplitude*sin(6.2831853071795864769*hz*n/RATE)) : 0;
    }
}
/* Independently check the ordinary WAV bytes just emitted by this process.
   No external WAV data is opened. */
static int verify_wire(int fd,int channels) {
    struct stat st;
    if (fstat(fd,&st)<0 || st.st_size<44 || st.st_size>MAX_FILE || lseek(fd,0,SEEK_SET)!=0) return fail("own file size/seek");
    size_t size=(size_t)st.st_size, pos=0;
    while(pos<size) {
        ssize_t got=read(fd,raw+pos,size-pos);
        if (got<=0) return fail("own WAV bytes read");
        pos+=(size_t)got;
    }
    if (memcmp(raw,"RIFF",4) || memcmp(raw+8,"WAVE",4) || le32(raw+4)!=(uint32_t)(size-8)) return fail("normal RIFF/WAVE length");
    pos=12;
    int fmt=0,data=0;
    while(pos+8<=size) {
        size_t chunk=(size_t)le32(raw+pos+4),start=pos+8;
        if(chunk>size-start) return fail("own chunk length");
        const unsigned char *p=raw+start;
        if (!memcmp(raw+pos,"fmt ",4)) {
            if(fmt || chunk<16 || le16(p)!=1 || le16(p+2)!=channels || le32(p+4)!=RATE ||
               le32(p+8)!=(unsigned)(RATE*channels*2) || le16(p+12)!=channels*2 || le16(p+14)!=16) return fail("normal PCM16 fmt fields");
            fmt=1;
        } else if (!memcmp(raw+pos,"data",4)) {
            if(data || chunk!=(size_t)FRAMES*channels*2) return fail("normal PCM16 data length");
            for(int i=0;i<FRAMES*channels;++i) if(le16(p+2*i)!=(uint16_t)reference[i]) return fail("exact PCM16 wire bytes");
            data=1;
        }
        if ((chunk&1) && chunk==size-start) return fail("normal chunk padding");
        pos=start+chunk+(chunk&1);
    }
    if (pos!=size || !fmt || !data) return fail("normal WAV chunks");
    return 1;
}
static int one(const char *path,int channels) {
    int fd=-1,created=0,ok=0;
    SNDFILE *sf=NULL;
    SF_INFO info={0};
    generated(channels);
    info.samplerate=RATE; info.channels=channels; info.format=SF_FORMAT_WAV|SF_FORMAT_PCM_16;
    if (!sf_format_check(&info)) return fail("PCM format support");
    fd=open(path,O_CREAT|O_EXCL|O_RDWR,0600);
    if (fd<0) return fail("exclusive own file");
    created=1;
    sf=sf_open_fd(fd,SFM_WRITE,&info,SF_FALSE);
    if (!sf) { fail("sf_open_fd own write"); goto done; }
    if (sf_writef_short(sf,reference,63)!=63 || sf_writef_short(sf,reference+63*channels,FRAMES-63)!=FRAMES-63 || sf_error(sf)!=SF_ERR_NO_ERROR) { fail("exact frame write"); goto done; }
    { int rc=sf_close(sf); sf=NULL; if(rc!=0) { fail("close writer"); goto done; } }
    if (!verify_wire(fd,channels)) goto done;
    { int rc=close(fd); fd=-1; if (rc!=0) { fail("close owned fd"); goto done; } }
    memset(&info,0,sizeof(info));
    sf=sf_open(path,SFM_READ,&info);
    if (!sf) { fail("sf_open own WAV read"); goto done; }
    if(info.channels!=channels || info.samplerate!=RATE || info.frames!=FRAMES || !info.seekable ||
       (info.format&SF_FORMAT_TYPEMASK)!=SF_FORMAT_WAV || (info.format&SF_FORMAT_SUBMASK)!=SF_FORMAT_PCM_16) { fail("exact WAV metadata"); goto done; }
    if (sf_readf_short(sf,readback,73)!=73 || sf_readf_short(sf,readback+73*channels,FRAMES-73)!=FRAMES-73 ||
        memcmp(readback,reference,(size_t)FRAMES*channels*sizeof(short))) { fail("exact PCM readback"); goto done; }
    if (sf_readf_short(sf,readback,1)!=0 || sf_error(sf)!=SF_ERR_NO_ERROR) { fail("normal EOF"); goto done; }
    if (sf_seek(sf,793,SEEK_SET)!=793 || sf_readf_short(sf,readback,15)!=15 || memcmp(readback,reference+793*channels,(size_t)15*channels*sizeof(short))) { fail("seek readback"); goto done; }
    if (sf_seek(sf,FRAMES-128,SEEK_SET)!=FRAMES-128 || sf_readf_short(sf,readback,128)!=128) { fail("silence seek readback"); goto done; }
    for(int i=0;i<128*channels;++i) if(readback[i]!=0) { fail("exact silence"); goto done; }
    { int rc=sf_close(sf); sf=NULL; if(rc!=0) { fail("close reader"); goto done; } }
    if (unlink(path)!=0) { fail("remove own file"); goto done; }
    created=0;
    printf("[SNDFILE-NATIVE] %s WAV PCM16 48000Hz 2048 frames %d samples %d data bytes exact RIFF/readback/seek/128 silence frames/cleanup PASS\n",channels==1?"mono":"stereo",FRAMES*channels,FRAMES*channels*2);
    ok=1;
done:
    if(sf) sf_close(sf);
    if(fd>=0) close(fd);
    if(created) unlink(path);
    return ok;
}
int main(void) {
    const char *version=sf_version_string();
    if(!version || strcmp(version,"libsndfile-1.2.2")) { fail("version"); return 1; }
    printf("[SNDFILE-NATIVE] version=%s\n",version);
    if(!one("/tmp/sndfile-native-mono.wav",1) || !one("/tmp/sndfile-native-stereo.wav",2)) return 1;
    printf("[SNDFILE-NATIVE] ordinary generated lossless WAV witness PASS\n");
    return 0;
}
