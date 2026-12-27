/* Ordinary, original generated font and trusted fixed text. */
#include <hb.h>
#include <hb-ot.h>
#include <stdio.h>
#include <string.h>
#include "font_data.h"
#define CHECK(x) do { if (!(x)) { printf("[HB] FAIL line=%d\n",__LINE__); return 1; } } while (0)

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
    printf("[HB] %s:",label);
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
    hb_blob_t *blob=hb_blob_create((const char*)font_bytes,sizeof(font_bytes),HB_MEMORY_MODE_READONLY,NULL,NULL);
    CHECK(hb_blob_get_length(blob)==sizeof(font_bytes));
    hb_face_t *face=hb_face_create(blob,0);
    CHECK(hb_face_get_upem(face)==1000&&hb_face_get_glyph_count(face)==8);
    CHECK(hb_ot_layout_has_substitution(face)&&hb_ot_layout_has_positioning(face));
    hb_font_t *font=hb_font_create(face);
    hb_ot_font_set_funcs(font);
    hb_font_set_scale(font,1000,1000);
    hb_codepoint_t gid=0;
    CHECK(hb_font_get_nominal_glyph(font,'A',&gid)&&gid==1);
    CHECK(hb_font_get_glyph_h_advance(font,gid)==600);
    hb_glyph_extents_t ext;
    CHECK(hb_font_get_glyph_extents(font,gid,&ext)&&ext.width==480&&ext.height==-700);
    const unsigned g0[]={1,2,3,6},c0[]={0,1,2,3}; const int a0[]={510,600,300,550};
    CHECK(shape(font,"ligature+kerning","AV fi",NULL,0,g0,c0,a0,4)==0);
    hb_feature_t off[2];
    CHECK(hb_feature_from_string("liga=0",-1,&off[0])&&hb_feature_from_string("kern=0",-1,&off[1]));
    const unsigned g1[]={1,2,3,4,5},c1[]={0,1,2,3,4}; const int a1[]={600,600,300,320,260};
    CHECK(shape(font,"features-off","AV fi",off,2,g1,c1,a1,5)==0);
    const unsigned g2[]={7,1},c2[]={0,2}; const int a2[]={500,600};
    for(unsigned i=0;i<32;++i) CHECK(shape(font,"utf8","\xc3\xa9" "A",NULL,0,g2,c2,a2,2)==0);
    hb_font_destroy(font);
    hb_face_destroy(face);
    hb_blob_destroy(blob);
    puts("[HB] PASS version=15.2.0 glyphs=8 upem=1000 repeats=32");
    return 0;
}
