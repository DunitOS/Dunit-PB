#include "dunit_qpa_private.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
_Static_assert(sizeof(dunit_qpa_multi_event_t)==272,"multi event ABI");
_Static_assert(offsetof(dunit_qpa_multi_event_t,text)==108,"multi text ABI");
#define CHECK(x,s) do { if(!(x)){fprintf(stderr,"[MULTI-C] FAIL %s\n",s);return 1;} }while(0)
static int present(uint64_t surface, uint32_t color){
    for(int tries=0;tries<8;++tries){
        dunit_qpa_size_t size;
        if(dunit_qpa_multi_query_size(surface,&size)!=0)return -1;
        size_t stride=size.width;
        size_t words=stride*size.height;
        uint32_t *pixels=malloc(words*sizeof(*pixels));
        if(!pixels)return -1;
        for(size_t i=0;i<words;++i)pixels[i]=color;
        int ret=dunit_qpa_multi_present(surface,pixels,words*4,size.width,size.height,stride*4);
        free(pixels);
        if(ret!=1)return ret;
    }
    return -1;
}
int main(void){
    dunit_qpa_screen_t screen;
    dunit_qpa_size_t actual;
    uint64_t a=0,b=0;
    CHECK(dunit_qpa_multi_init()==0,"init");
    CHECK(dunit_qpa_multi_connect(&screen)==0 && screen.scale_milli==1000,"actual screen");
    CHECK(dunit_qpa_multi_open(400,280,&a,&actual)==0,"A open");
    CHECK(present(a,0xffe05030)==0,"A frame");
    CHECK(dunit_qpa_multi_open(360,240,&b,&actual)==0 && a!=b,"B open");
    CHECK(present(b,0xff198fbc)==0,"B frame");
    printf("[MULTI-C] both pid=%ld A=%llu B=%llu\n",(long)getpid(),(unsigned long long)a,(unsigned long long)b);
    CHECK(dunit_qpa_multi_destroy(a)==0,"A close");
    CHECK(dunit_qpa_multi_query_size(a,&actual)==-22,"stale A local query");
    CHECK(present(b,0xff8cff81)==0,"B survives and repaints");
    printf("[MULTI-C] survivor B=%llu\n",(unsigned long long)b);
    CHECK(dunit_qpa_multi_destroy(b)==0,"B close");
    CHECK(dunit_qpa_multi_disconnect()==0,"disconnect");
    puts("[MULTI-C] PASS normal independent lifecycle");
    return 0;
}
