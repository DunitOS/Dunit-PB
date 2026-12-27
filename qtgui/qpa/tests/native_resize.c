#include "dunit_qpa_private.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define CHECK(cond,label) do { if (!(cond)) { fprintf(stderr,"[QPA-RESIZE] FAIL %s\n",label);return 1; } } while(0)
static uint32_t *raster(dunit_qpa_size_t size){
    uint32_t *pixels=malloc((size_t)size.width*size.height*4);
    if(pixels) for(size_t i=0;i<(size_t)size.width*size.height;i++) pixels[i]=0xff1166bbu;
    return pixels;
}
int main(void){
    dunit_qpa_screen_t screen;
    dunit_qpa_size_t old,new_size;
    CHECK(dunit_qpa_init()==0,"init");
    CHECK(dunit_qpa_connect(&screen)==0,"screen");
    CHECK(dunit_qpa_open(320,200,&old)==0,"open");
    uint32_t *pixels=raster(old);
    CHECK(pixels,"allocate");
    size_t bytes=(size_t)old.width*old.height*4;
    CHECK(dunit_qpa_present(pixels,bytes,old.width,old.height,(size_t)old.width*4)==0,"initial present");
    printf("[QPA-RESIZE] initial=%ux%u\n",old.width,old.height);
    fflush(stdout);
    // QMP delivers the standard maximize shortcut while the application
    // remains idle. The stale image is submitted without pumping Configure.
    sleep(4);
    int status=dunit_qpa_present(pixels,bytes,old.width,old.height,(size_t)old.width*4);
    free(pixels);
    printf("[QPA-RESIZE] stale-return=%d\n",status);
    CHECK(status==1,"defer stale image");
    CHECK(dunit_qpa_query_size(&new_size)==0,"new size");
    CHECK(new_size.width!=old.width || new_size.height!=old.height,"geometry changed");
    int resize_seen=0;
    for(int i=0;i<32;i++){
        dunit_qpa_event_t event;
        int n=dunit_qpa_next_event(&event);
        CHECK(n==0||n==1,"event poll");
        if(n==1 && event.kind==DUNIT_QPA_RESIZE &&
            event.size.width==new_size.width && event.size.height==new_size.height) resize_seen=1;
        if(n==0) break;
    }
    CHECK(resize_seen,"native resize event");
    pixels=raster(new_size);
    CHECK(pixels,"allocate resized");
    status=dunit_qpa_present(pixels,(size_t)new_size.width*new_size.height*4,new_size.width,new_size.height,(size_t)new_size.width*4);
    free(pixels);
    CHECK(status==0,"resized present");
    printf("[QPA-RESIZE] recovered=%ux%u FRAME_DONE\n",new_size.width,new_size.height);
    CHECK(dunit_qpa_close()==0,"close");
    puts("[QPA-RESIZE] PASS");
    return 0;
}
