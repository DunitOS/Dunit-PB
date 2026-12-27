/* Explicit app-owned config and original geometric TTF, ordinary Pango text layout. */
#include <pango/pangocairo.h>
#include <pango/pangofc-fontmap.h>
#include <fontconfig/fontconfig.h>
#include <cairo.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { printf("[PANGO] FAIL line=%d\n",__LINE__);return 1;} } while(0)

static int check_run(PangoLayout *layout,const char *label,const char *text,
                     const unsigned *glyphs,const int *clusters,const int *advances,
                     int count,int expected_width) {
    pango_layout_set_text(layout,text,-1);
    CHECK(pango_layout_get_line_count(layout)==1);
    CHECK(pango_layout_get_unknown_glyphs_count(layout)==0);
    int w,h;pango_layout_get_size(layout,&w,&h);
    CHECK(w==expected_width*PANGO_SCALE&&h>0);
    PangoLayoutIter *iter=pango_layout_get_iter(layout);
    PangoLayoutRun *run=pango_layout_iter_get_run_readonly(iter);
    CHECK(run&&run->glyphs&&run->item&&run->item->analysis.font);
    CHECK(run->glyphs->num_glyphs==count);
    PangoFontDescription *loaded=pango_font_describe(run->item->analysis.font);
    CHECK(!strcmp(pango_font_description_get_family(loaded),"Dunit Geometry Fixture"));
    pango_font_description_free(loaded);
    printf("[PANGO] %s width=%dpx glyphs:",label,w/PANGO_SCALE);
    for(int i=0;i<count;++i) {
        PangoGlyphInfo info=run->glyphs->glyphs[i];
        printf(" %u@%d:%d",info.glyph,run->glyphs->log_clusters[i],info.geometry.width/PANGO_SCALE);
        CHECK(info.glyph==glyphs[i]&&run->glyphs->log_clusters[i]==clusters[i]&&info.geometry.width==advances[i]*PANGO_SCALE&&info.geometry.x_offset==0&&info.geometry.y_offset==0);
    }
    puts("");
    pango_layout_iter_free(iter);
    return 0;
}

int main(void) {
    CHECK(pango_version()==PANGO_VERSION_ENCODE(1,58,3));
    const char xml[]="<fontconfig></fontconfig>";
    FcConfig *config=FcConfigCreate();
    CHECK(config&&FcConfigParseAndLoadFromMemory(config,(const FcChar8*)xml,FcTrue));
    CHECK(FcConfigSetCurrent(config));
    PangoFontMap *fontmap=pango_cairo_font_map_new_for_font_type(CAIRO_FONT_TYPE_FT);
    CHECK(fontmap&&PANGO_IS_FC_FONT_MAP(fontmap));
    pango_fc_font_map_set_config(PANGO_FC_FONT_MAP(fontmap),config);
    FcConfigDestroy(config); /* map/current config own their references */
    GError *error=NULL;
    if(!pango_font_map_add_font_file(fontmap,"/testdata/dunit-geometry.ttf",&error)) {
        printf("[PANGO] fontadd: %s\n",error?error->message:"no error");g_clear_error(&error);return 2;
    }
    CHECK(!error);
    CHECK(pango_font_map_get_family(fontmap,"Dunit Geometry Fixture")!=NULL);
    PangoContext *context=pango_font_map_create_context(fontmap);
    CHECK(context!=NULL);
    pango_context_set_language(context,pango_language_from_string("en"));
    pango_context_set_base_dir(context,PANGO_DIRECTION_LTR);
    pango_context_set_round_glyph_positions(context,FALSE);
    PangoLayout *layout=pango_layout_new(context);
    CHECK(layout!=NULL);
    PangoFontDescription *desc=pango_font_description_new();
    pango_font_description_set_family(desc,"Dunit Geometry Fixture");
    pango_font_description_set_absolute_size(desc,100*PANGO_SCALE);
    pango_layout_set_font_description(layout,desc);
    pango_layout_set_auto_dir(layout,FALSE);
    pango_layout_set_width(layout,-1);
    const unsigned g0[]={1,2,6};const int c0[]={0,1,2},a0[]={51,60,55};
    CHECK(check_run(layout,"liga+kern","AVfi",g0,c0,a0,3,166)==0);
    PangoAttrList *attrs=pango_attr_list_new();
    pango_attr_list_insert(attrs,pango_attr_font_features_new("liga=0,kern=0"));
    pango_layout_set_attributes(layout,attrs);
    pango_attr_list_unref(attrs);
    const unsigned g1[]={1,2,4,5};const int c1[]={0,1,2,3},a1[]={60,60,32,26};
    CHECK(check_run(layout,"features-off","AVfi",g1,c1,a1,4,178)==0);
    pango_layout_set_attributes(layout,NULL);
    const unsigned g2[]={7,1};const int c2[]={0,2},a2[]={50,60};
    CHECK(check_run(layout,"utf8","\xc3\xa9" "A",g2,c2,a2,2,110)==0);
    pango_layout_set_width(layout,100*PANGO_SCALE);
    pango_layout_set_wrap(layout,PANGO_WRAP_WORD_CHAR);
    pango_layout_set_text(layout,"A A A A",-1);
    CHECK(pango_layout_get_line_count(layout)==4);
    int width=0,height=0;pango_layout_get_size(layout,&width,&height);
    CHECK(width>0&&width<=100*PANGO_SCALE&&height>0);
    printf("[PANGO] wrap lines=4 width=%d units\n",width);
    pango_layout_set_width(layout,-1);
    pango_layout_set_text(layout,"AVfi",-1);
    cairo_surface_t *surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,256,180);
    CHECK(cairo_surface_status(surface)==CAIRO_STATUS_SUCCESS);
    cairo_t *cr=cairo_create(surface);
    CHECK(cairo_status(cr)==CAIRO_STATUS_SUCCESS);
    cairo_set_source_rgba(cr,1,1,1,1);
    cairo_move_to(cr,10,10);
    pango_cairo_show_layout(cr,layout);
    CHECK(cairo_status(cr)==CAIRO_STATUS_SUCCESS);
    cairo_surface_flush(surface);
    CHECK(cairo_surface_status(surface)==CAIRO_STATUS_SUCCESS);
    unsigned char *pixels=cairo_image_surface_get_data(surface);
    int stride=cairo_image_surface_get_stride(surface),nonzero=0;
    CHECK(pixels&&stride>=256*4);
    for(int y=0;y<180;++y)for(int x=0;x<256;++x) if(pixels[y*stride+x*4+3])++nonzero;
    CHECK(nonzero>0 && nonzero<256*180);
    printf("[PANGO] Cairo CPU image painted alpha pixels=%d\n",nonzero);
    cairo_destroy(cr);cairo_surface_destroy(surface);
    pango_font_description_free(desc);g_object_unref(layout);g_object_unref(context);g_object_unref(fontmap);
    /* Fontconfig current state is this private process's app configuration.
       Pango's worker has asynchronous finalization; avoid global FcFini racing
       it. Normal kernel process retirement reclaims its private ownership. */
    puts("[PANGO] PASS 1.58.3 explicit-font shaping measurement wrap Cairo");
    return 0;
}
