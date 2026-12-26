#include <stdio.h>
#include <stdint.h>
int main(int argc, char **argv) {
    FILE *f=fopen(argc == 2 ? argv[1] : "/data/output.pcm","rb");
    if(!f) { perror("open output"); return 1; }
    for(int i=0;i<8000;++i) {
       int a=(i%101-50)*200, b=(i%67-33)*300;
       unsigned char raw[4]; if(fread(raw,1,4,f)!=4) { printf("EOF early %d\n",i); return 2; }
       int16_t l=(int16_t)(raw[0]|raw[1]<<8), r=(int16_t)(raw[2]|raw[3]<<8);
       if(l!=a || r!=b) { printf("Mismatch %d: %d %d vs %d %d\n",i,l,r,a,b); return 3;}
    }
    if(fgetc(f)!=EOF || ferror(f)) return 4;
    if(fclose(f)!=0) return 5;
    puts("FFMPEG_PCM_NATIVE 8000 frames 32000 bytes exact EOF");
    return 0;
}
