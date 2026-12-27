#include <stdint.h>
#include <stdio.h>
#include <cairo.h>
#include <cairo-ft.h>
#include <fontconfig/fontconfig.h>
#include <fontconfig/fcfreetype.h>
#include <ft2build.h>
#include FT_FREETYPE_H

enum { W=24, H=24 };
static uint32_t pixels[W*H];


int main(void)
{
    FcConfig *config=FcConfigCreate();
    if(!config || !FcConfigSetCurrent(config) || !FcInit()) return 8;
    FT_Library ft=NULL;
    FT_Face face=NULL;
    if(FT_Init_FreeType(&ft) || FT_New_Face(ft,"/testdata/dunit-grid.ttf",0,&face)) return 1;
    FT_UInt ix=FT_Get_Char_Index(face,'O');
    if(!ix) return 2;
    FcPattern *pattern=FcFreeTypeQueryFace(face,(const FcChar8 *)"/testdata/dunit-grid.ttf",0,NULL);
    if(!pattern) {puts("[CAIRO-FC] pattern unavailable");return 3;}
    FcPatternDel(pattern,FC_HINTING);FcPatternDel(pattern,FC_ANTIALIAS);
    if(!FcPatternAddBool(pattern,FC_HINTING,FcFalse) || !FcPatternAddBool(pattern,FC_ANTIALIAS,FcFalse)) return 3;
    cairo_font_face_t *font=cairo_ft_font_face_create_for_pattern(pattern);
    FcPatternDestroy(pattern);
    if(cairo_font_face_status(font)!=CAIRO_STATUS_SUCCESS){printf("[CAIRO-FC] face status=%d\n",cairo_font_face_status(font));return 3;}
    if(FT_Done_Face(face)) return 3;
    cairo_surface_t *surface=cairo_image_surface_create_for_data((unsigned char *)pixels,CAIRO_FORMAT_ARGB32,W,H,W*4);
    cairo_t *cr=cairo_create(surface);
    if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS) return 4;
    cairo_set_font_face(cr,font);
    cairo_set_font_size(cr,16);
    cairo_font_options_t *opt=cairo_font_options_create();
    cairo_font_options_set_antialias(opt,CAIRO_ANTIALIAS_NONE);
    cairo_font_options_set_hint_style(opt,CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(opt,CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(cr,opt);
    cairo_font_options_destroy(opt);
    cairo_set_source_rgb(cr,1,1,1);
    cairo_glyph_t glyph={ix,4,18};
    cairo_show_glyphs(cr,&glyph,1);
    cairo_surface_flush(surface);
    unsigned opaque=0;
    for(unsigned y=0;y<H;++y) for(unsigned x=0;x<W;++x) {
        int in_outer=x>=6 && x<18 && y>=4 && y<16;
        int in_hole=x>=10 && x<14 && y>=8 && y<12;
        uint32_t want=in_outer && !in_hole?0xffffffffu:0;
        if(pixels[y*W+x]!=want) {
            printf("[CAIRO-FC] mismatch %u %u %08x %08x\n",x,y,pixels[y*W+x],want);
            return 5;
        }
        opaque+=pixels[y*W+x]==0xffffffffu;
    }
    if(opaque!=128 || cairo_status(cr)!=CAIRO_STATUS_SUCCESS) return 6;
    cairo_destroy(cr); cairo_surface_destroy(surface); cairo_font_face_destroy(font);
    cairo_debug_reset_static_data();
    if(FT_Done_FreeType(ft)) return 7;
    FcConfigDestroy(config);FcFini();
    printf("[CAIRO-FC] 576 exact pixels, 128 opaque; real Fontconfig pattern to original unhinted O glyph OK\n");
    return 0;
}
