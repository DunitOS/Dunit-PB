#include <stdio.h>
#include <hb.h>
#include <hb-ot.h>
#include <hb-subset.h>
#include "font_data.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"HB_SUBSET_FAIL:%d\n",__LINE__);return 1; } } while(0)
static int shape_av(hb_face_t *face) {
 hb_font_t *font=hb_font_create(face);hb_buffer_t *buf=hb_buffer_create();unsigned int n=0;
 hb_ot_font_set_funcs(font);hb_font_set_scale(font,1000,1000);
 hb_buffer_add_utf8(buf,"AV",2,0,2);hb_buffer_guess_segment_properties(buf);hb_shape(font,buf,NULL,0);
 hb_glyph_position_t *pos=hb_buffer_get_glyph_positions(buf,&n);
 int ok=n==2&&pos[0].x_advance==510&&pos[1].x_advance==600;
 hb_buffer_destroy(buf);hb_font_destroy(font);return ok;
}
int main(void){
 hb_blob_t *b=hb_blob_create((const char*)font_bytes,sizeof font_bytes,HB_MEMORY_MODE_READONLY,NULL,NULL);
 hb_face_t *base=hb_face_create(b,0);hb_subset_input_t *in=hb_subset_input_create_or_fail();
 CHECK(hb_face_get_glyph_count(base)==8 && in && shape_av(base));
 hb_set_t *chars=hb_subset_input_unicode_set(in);hb_set_add(chars,65);hb_set_add(chars,86);
 hb_face_t *sub=hb_subset_or_fail(base,in);CHECK(sub&&hb_face_get_glyph_count(sub)==3&&shape_av(sub));
 hb_blob_t *result=hb_face_reference_blob(sub);CHECK(hb_blob_get_length(result)>0&&hb_blob_get_length(result)<sizeof font_bytes);
 hb_face_t *reopened=hb_face_create(result,0);hb_font_t *font=hb_font_create(reopened);hb_ot_font_set_funcs(font);hb_codepoint_t gid=0;
 CHECK(hb_font_get_nominal_glyph(font,65,&gid)&&gid!=0);CHECK(hb_font_get_nominal_glyph(font,86,&gid)&&gid!=0);
 CHECK(!hb_font_get_nominal_glyph(font,102,&gid));CHECK(!hb_font_get_nominal_glyph(font,233,&gid));CHECK(shape_av(reopened));
 printf("HB_SUBSET_PASS base=8 subset=3 bytes=%u av=1110 missing=f,eacute\n",hb_blob_get_length(result));
 hb_font_destroy(font);hb_face_destroy(reopened);hb_blob_destroy(result);hb_face_destroy(sub);hb_subset_input_destroy(in);hb_face_destroy(base);hb_blob_destroy(b);return 0;
}
