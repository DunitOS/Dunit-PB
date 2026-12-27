#include "dunit_qpa_private.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(dunit_qpa_size_t)==8, "QPA size layout");
_Static_assert(sizeof(dunit_qpa_rect_t)==16, "QPA rect layout");
_Static_assert(sizeof(dunit_qpa_screen_t)==36, "QPA screen layout");
_Static_assert(sizeof(dunit_qpa_event_t)==64, "QPA event layout");
_Static_assert(offsetof(dunit_qpa_event_t,screen)==28, "QPA event screen offset");

#define CHECK(cond,label) do { if (!(cond)) { fprintf(stderr,"[QPA-BRIDGE] FAIL %s\n",label);return 1; } } while(0)

int main(void) {
    dunit_qpa_screen_t native;
    dunit_qpa_event_t event;
    dunit_qpa_size_t actual,query;
    CHECK(dunit_qpa_init()==0,"init");
    CHECK(dunit_qpa_init()==-32,"duplicate init");
    CHECK(dunit_qpa_query_size(&query)==-22,"size before open");
    CHECK(dunit_qpa_connect(NULL)==-22,"invalid connect cannot consume");
    CHECK(dunit_qpa_connect(&native)==0,"connect actual screen");
    CHECK(native.screen.width>0 && native.screen.height>0 && native.scale_milli>0,"screen dimensions");
    CHECK(dunit_qpa_query_screen(&native)==0,"query actual screen");
    printf("[QPA-BRIDGE] screen=%ux%u scale=%u\n",native.screen.width,native.screen.height,native.scale_milli);
    int ev=dunit_qpa_next_event(&event);
    CHECK(ev==0 || (ev==1 && event.kind==DUNIT_QPA_SCREEN),"pre-surface event");
    CHECK(dunit_qpa_open(0,96,&actual)==-22,"invalid open cannot consume");
    CHECK(dunit_qpa_open(160,96,&actual)==0,"open");
    CHECK(dunit_qpa_query_size(&query)==0 && actual.width==query.width && actual.height==query.height,"actual size");
    CHECK(dunit_qpa_present(NULL,4,1,1,4)==-22,"null raster");
    uint32_t *pixels=NULL;
    size_t width=actual.width,height=actual.height;
    for(int attempt=0;attempt<8;attempt++) {
        CHECK(width>0 && width<=4096 && height>0 && height<=4096,"bound actual size");
        size_t stride=width<4096?width+1:width;
        size_t words=(height-1)*stride+width;
        pixels=malloc(words*sizeof(*pixels));
        CHECK(pixels,"alloc");
        CHECK(dunit_qpa_present(pixels,words*4-4,(uint32_t)width,(uint32_t)height,stride*4)==-22,"short raster");
        for(size_t y=0;y<height;y++) {
            for(size_t x=0;x<width;x++) pixels[y*stride+x]=(x&16)?0xff1144ddu:0xffddaa22u;
            if(y+1<height && stride>width) pixels[y*stride+width]=0xffee00eeu;
        }
        int p=dunit_qpa_present(pixels,words*4,(uint32_t)width,(uint32_t)height,stride*4);
        free(pixels);
        pixels=NULL;
        if(p==0) {
            printf("[QPA-BRIDGE] presented=%zux%zu stride=%zu FRAME_DONE\n",width,height,stride);
            break;
        }
        CHECK(p==1,"native present");
        CHECK(dunit_qpa_query_size(&query)==0,"retry size");
        width=query.width;height=query.height;
        CHECK(attempt<7,"bounded retry");
    }
    for(int n=0;n<16;n++) {
        ev=dunit_qpa_next_event(&event);
        CHECK(ev==0 || ev==1,"poll");
        if(ev==0) break;
    }
    CHECK(dunit_qpa_close()==0,"close");
    CHECK(dunit_qpa_close()==-32,"duplicate close");
    CHECK(dunit_qpa_open(160,96,&actual)==-32,"no reopen");
    puts("[QPA-BRIDGE] PASS");
    return 0;
}
