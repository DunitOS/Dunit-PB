/* Ordinary synthetic laboratory signals, no media or external corpus. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <opus/opus.h>

enum { RATE=48000, FRAME=960, FRAMES=24, TOTAL=FRAME*FRAMES, PACKET_MAX=1276 };
static int fail(const char *what) {
    fprintf(stderr,"[OPUS-NATIVE] FAIL %s\n",what);
    return 0;
}
static float signal_at(int n, int channel) {
    const double hz = channel ? 1999.0 : 997.0;
    const double amp = channel ? 0.23 : 0.35;
    return (float)(amp * sin((6.2831853071795864769*hz/RATE)*n));
}
static int tones(int channels) {
    int enc_err = -1, dec_err = -1, delay = 0, ok = 0;
    OpusEncoder *enc = opus_encoder_create(RATE,channels,OPUS_APPLICATION_AUDIO,&enc_err);
    OpusDecoder *dec = opus_decoder_create(RATE,channels,&dec_err);
    float *out = calloc((TOTAL+FRAME)*(size_t)channels,sizeof(*out));
    float in[FRAME*2];
    unsigned char packet[PACKET_MAX];
    size_t packet_bytes=0;
    if (!enc || !dec || !out || enc_err!=OPUS_OK || dec_err!=OPUS_OK) { fail("create tone stream"); goto done; }
    if (opus_encoder_ctl(enc,OPUS_SET_BITRATE(64000*channels))!=OPUS_OK ||
        opus_encoder_ctl(enc,OPUS_SET_VBR(0))!=OPUS_OK ||
        opus_encoder_ctl(enc,OPUS_SET_FORCE_CHANNELS(channels))!=OPUS_OK ||
        opus_encoder_ctl(enc,OPUS_GET_LOOKAHEAD(&delay))!=OPUS_OK || delay<=0 || delay>=FRAME) {
        fail("tone controls and lookahead"); goto done;
    }
    /* Flush one additional *ordinary zero input* frame to include codec delay. */
    for (int f=0; f<=FRAMES; ++f) {
        for (int n=0;n<FRAME;++n) for(int c=0;c<channels;++c)
            in[n*channels+c] = f<FRAMES ? signal_at(f*FRAME+n,c) : 0.0f;
        int bytes=opus_encode_float(enc,in,FRAME,packet,sizeof(packet));
        if (bytes!=160*channels || opus_packet_get_nb_samples(packet,bytes,RATE)!=FRAME ||
            opus_packet_get_nb_channels(packet)!=channels) { fail("normal tone packet"); goto done; }
        packet_bytes+=(size_t)bytes;
        float *frame=out+(size_t)f*FRAME*channels;
        int decoded=opus_decode_float(dec,packet,bytes,frame,FRAME,0);
        if (decoded!=FRAME) { fail("normal tone decoded frame length"); goto done; }
        for (int i=0;i<FRAME*channels;++i)
            if (!isfinite(frame[i]) || fabsf(frame[i])>1.0f) { fail("finite bounded PCM"); goto done; }
    }
    /* Compare each channel independently after reported algorithmic delay,
       outside startup/tail; no search for a convenient alignment. */
    double worst=0;
    for (int c=0;c<channels;++c) {
        double sig=0, err=0;
        for (int n=3*FRAME;n<TOTAL-3*FRAME;++n) {
            double x=signal_at(n,c), y=out[(size_t)(n+delay)*channels+c];
            double d=x-y; sig+=x*x; err+=d*d;
        }
        if (!(sig>0)) { fail("reference energy"); goto done; }
        double relative=sqrt(err/sig);
        if (!isfinite(relative) || relative>0.25) { fail("tone relative RMS tolerance"); goto done; }
        if (relative>worst) worst=relative;
    }
    printf("[OPUS-NATIVE] %s tone 25 packets %zu bytes 24000 samples/channel delay=%d relative_rms_ppm=%u PASS\n",
           channels==1?"mono":"stereo",packet_bytes,delay,(unsigned)(worst*1000000+0.5));
    ok=1;
done:
    if (dec) opus_decoder_destroy(dec);
    if (enc) opus_encoder_destroy(enc);
    free(out);
    return ok;
}
static int silence(void) {
    int enc_err=-1,dec_err=-1,ok=0;
    OpusEncoder *enc=opus_encoder_create(RATE,1,OPUS_APPLICATION_AUDIO,&enc_err);
    OpusDecoder *dec=opus_decoder_create(RATE,1,&dec_err);
    opus_int16 in[FRAME]={0}, out[FRAME];
    unsigned char packet[PACKET_MAX];
    int peak=0;
    if (!enc || !dec || enc_err!=OPUS_OK || dec_err!=OPUS_OK) { fail("create silence stream"); goto done; }
    if (opus_encoder_ctl(enc,OPUS_SET_BITRATE(64000))!=OPUS_OK || opus_encoder_ctl(enc,OPUS_SET_VBR(0))!=OPUS_OK) { fail("silence controls"); goto done; }
    for (int f=0;f<6;++f) {
        int bytes=opus_encode(enc,in,FRAME,packet,sizeof(packet));
        if (bytes!=160 || opus_packet_get_nb_samples(packet,bytes,RATE)!=FRAME ||
            opus_decode(dec,packet,bytes,out,FRAME,0)!=FRAME) { fail("normal silence packet"); goto done; }
        for (int n=0;n<FRAME;++n) {
            int a=abs(out[n]); if (a>peak) peak=a;
        }
    }
    if (peak>2) { fail("16-bit silence tolerance"); goto done; }
    printf("[OPUS-NATIVE] integer silence 6 packets 5760 samples peak=%d PASS\n",peak);
    ok=1;
done:
    if (dec) opus_decoder_destroy(dec);
    if (enc) opus_encoder_destroy(enc);
    return ok;
}
int main(void) {
    const char *version=opus_get_version_string();
    if (!version || strcmp(version,"libopus 1.6.1")) { fail("version"); return 1; }
    printf("[OPUS-NATIVE] version=%s\n",version);
    if (!tones(1) || !tones(2) || !silence()) return 1;
    printf("[OPUS-NATIVE] ordinary generated tone/silence roundtrip PASS\n");
    return 0;
}
