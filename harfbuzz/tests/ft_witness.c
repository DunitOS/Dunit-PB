/* Native hb-ft with original small CC0 geometric TTF, known text and scale. */
#include <hb.h>
#include <hb-ot.h>
#include <hb-ft.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <string.h>
#include "font_data.h"
#define CHECK(x) do { if (!(x)) { printf("[HB-FT] FAIL line=%d\n",__LINE__); return 1; } } while (0)

static int shape(hb_font_t *font,const char *label,const char *text,
                 const hb_feature_t *features,unsigned count,
                 const unsigned *glyphs,const unsigned *clusters,const int *advances,unsigned length) {
    hb_buffer_t *b=hb_buffer_create();
    CHECK(hb_buffer_allocation_successful(b));
    hb_buffer_add_utf8(b,text,-1,0,-1);
    hb_buffer_set_direction(b,HB_DIRECTION_LTR);
    hb_buffer_set_script(b,HB_SCRIPT_LATIN);
    hb_buffer_set_language(b,hb_language_from_string("en",-1));
    hb_shape(font,b,features,count);
    CHECK(hb_buffer_allocation_successful(b));
    unsigned n=0,pn=0;
    hb_glyph_info_t *info=hb_buffer_get_glyph_infos(b,&n);
    hb_glyph_position_t *pos=hb_buffer_get_glyph_positions(b,&pn);
    CHECK(n==length&&pn==length);
    printf("[HB-FT] %s:",label);
    for(unsigned i=0;i<n;++i) {
        printf(" %u@%u:%d",info[i].codepoint,info[i].cluster,pos[i].x_advance);
        CHECK(info[i].codepoint==glyphs[i] && info[i].cluster==clusters[i] && pos[i].x_advance==advances[i] && pos[i].y_advance==0 && pos[i].x_offset==0 && pos[i].y_offset==0);
    }
    puts("");
    hb_buffer_destroy(b);
    return 0;
}

int main(void) {
    CHECK(!strcmp(hb_version_string(),"15.2.0"));
    FT_Library library=NULL;
    FT_Face ft_face=NULL;
    CHECK(FT_Init_FreeType(&library)==0);
    CHECK(FT_New_Memory_Face(library,font_bytes,sizeof(font_bytes),0,&ft_face)==0);
    CHECK(ft_face->units_per_EM==1000 && ft_face->num_glyphs==8);
    CHECK(FT_Select_Charmap(ft_face,FT_ENCODING_UNICODE)==0);
    CHECK(FT_Set_Pixel_Sizes(ft_face,0,100)==0);
    FT_UInt a_gid=FT_Get_Char_Index(ft_face,'A');
    CHECK(a_gid==1);
    const int flags=FT_LOAD_NO_HINTING|FT_LOAD_NO_BITMAP;
    CHECK(FT_Load_Glyph(ft_face,a_gid,flags)==0&&ft_face->glyph->advance.x==3840);
    hb_font_t *font=hb_ft_font_create_referenced(ft_face);
    CHECK(hb_ft_font_get_ft_face(font)==ft_face);
    hb_ft_font_set_load_flags(font,flags);
    CHECK(hb_ft_font_get_load_flags(font)==flags);
    int sx=0,sy=0;
    hb_font_get_scale(font,&sx,&sy);
    CHECK(sx==6400&&sy==6400);
    hb_codepoint_t gid=0;
    CHECK(hb_font_get_nominal_glyph(font,'A',&gid)&&gid==a_gid&&hb_font_get_glyph_h_advance(font,gid)==3840);
    hb_face_t *face=hb_font_get_face(font);
    CHECK(hb_face_get_upem(face)==1000&&hb_face_get_glyph_count(face)==8);
    CHECK(hb_ot_layout_has_substitution(face)&&hb_ot_layout_has_positioning(face));
    /* Release the caller's FT reference. The documented hb-ft referenced
       constructor keeps its own reference until hb_font_destroy. */
    CHECK(FT_Done_Face(ft_face)==0);
    ft_face=NULL;
    const unsigned g0[]={1,2,3,6},c0[]={0,1,2,3}; const int a0[]={3264,3840,1920,3520};
    CHECK(shape(font,"ligature+kerning","AV fi",NULL,0,g0,c0,a0,4)==0);
    hb_feature_t off[2];
    CHECK(hb_feature_from_string("liga=0",-1,&off[0])&&hb_feature_from_string("kern=0",-1,&off[1]));
    const unsigned g1[]={1,2,3,4,5},c1[]={0,1,2,3,4}; const int a1[]={3840,3840,1920,2048,1664};
    CHECK(shape(font,"features-off","AV fi",off,2,g1,c1,a1,5)==0);
    const unsigned g2[]={7,1},c2[]={0,2}; const int a2[]={3200,3840};
    CHECK(shape(font,"utf8","\xc3\xa9" "A",NULL,0,g2,c2,a2,2)==0);
    hb_font_destroy(font);
    CHECK(FT_Done_FreeType(library)==0);
    puts("[HB-FT] PASS scale=6400 real-FT-face referenced-lifetime");
    return 0;
}
