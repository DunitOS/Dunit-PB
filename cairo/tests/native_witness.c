#include <stdint.h>
#include <stdio.h>
#include <cairo.h>

enum { W=19, H=11 };
static uint32_t pixels[W*H];
int main(void)
{
    cairo_surface_t *surface=cairo_image_surface_create_for_data(
        (unsigned char *)pixels,CAIRO_FORMAT_ARGB32,W,H,W*4);
    if (cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS) return 1;
    cairo_t *cr=cairo_create(surface);
    if (cairo_status(cr)!=CAIRO_STATUS_SUCCESS) return 2;
    cairo_set_antialias(cr,CAIRO_ANTIALIAS_NONE);
    cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgb(cr,0,0,1);
    cairo_paint(cr);
    cairo_save(cr);
    cairo_rectangle(cr,3,2,9,6);
    cairo_clip(cr);
    cairo_set_operator(cr,CAIRO_OPERATOR_OVER);
    cairo_set_source_rgba(cr,1,0,0,128.0/255.0);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_surface_flush(surface);
    for(unsigned y=0;y<H;++y) for(unsigned x=0;x<W;++x) {
        uint32_t want=(x>=3 && x<12 && y>=2 && y<8)?0xff80007fu:0xff0000ffu;
        if(pixels[y*W+x]!=want) {
            printf("[CAIRO] mismatch over %u %u %08x %08x\n",x,y,pixels[y*W+x],want);
            return 3;
        }
    }
    cairo_translate(cr,2,1);
    cairo_set_operator(cr,CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgb(cr,1,1,1);
    cairo_rectangle(cr,0,0,4,3);
    cairo_fill(cr);
    cairo_surface_flush(surface);
    for(unsigned y=0;y<H;++y) for(unsigned x=0;x<W;++x) {
        uint32_t want=(x>=2 && x<6 && y>=1 && y<4)?0xffffffffu:
            ((x>=3 && x<12 && y>=2 && y<8)?0xff80007fu:0xff0000ffu);
        if(pixels[y*W+x]!=want) {
            printf("[CAIRO] mismatch fill %u %u %08x %08x\n",x,y,pixels[y*W+x],want);
            return 4;
        }
    }
    if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS ||
       cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS) return 5;
    cairo_destroy(cr); cairo_surface_destroy(surface);
    surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,8,7);
    if(cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS ||
       cairo_image_surface_get_width(surface)!=8 ||
       cairo_image_surface_get_height(surface)!=7) return 6;
    cairo_surface_destroy(surface);
    printf("[CAIRO] 418 exact pixels: clipped OVER, translated fill, allocated surface OK\n");
    return 0;
}
