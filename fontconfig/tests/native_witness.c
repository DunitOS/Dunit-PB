#include <stdio.h>
#include <string.h>
#include <fontconfig/fontconfig.h>
#include <fontconfig/fcfreetype.h>
#include <ft2build.h>
#include FT_FREETYPE_H

static int family_is(FcPattern *p,const char *want)
{
    FcChar8 *v=NULL;
    return FcPatternGetString(p,FC_FAMILY,0,&v)==FcResultMatch &&
        v && !strcmp((const char *)v,want);
}
int main(void)
{
    const char xml[]="<fontconfig><match target=\"pattern\"><test name=\"family\" compare=\"eq\"><string>Native Alias</string></test><edit name=\"family\" mode=\"assign\"><string>Dunit Grid Witness</string></edit></match></fontconfig>";
    FcConfig *config=FcConfigCreate();
    if(!config || !FcConfigParseAndLoadFromMemory(config,(const FcChar8 *)xml,FcTrue)) return 1;
    FcPattern *query=FcPatternCreate();
    if(!query || !FcPatternAddString(query,FC_FAMILY,(const FcChar8 *)"Native Alias") ||
       !FcConfigSubstitute(config,query,FcMatchPattern) || !family_is(query,"Dunit Grid Witness")) return 2;
    FT_Library lib=NULL; FT_Face face=NULL;
    if(FT_Init_FreeType(&lib) || FT_New_Face(lib,"/testdata/dunit-grid.ttf",0,&face)) return 3;
    FcPattern *font=FcFreeTypeQueryFace(face,(const FcChar8 *)"/testdata/dunit-grid.ttf",0,NULL);
    if(!font || !family_is(font,"Dunit Grid Witness")) return 4;
    FcCharSet *charset=NULL;
    if(FcPatternGetCharSet(font,FC_CHARSET,0,&charset)!=FcResultMatch ||
       !FcCharSetHasChar(charset,'O') || !FcCharSetHasChar(charset,'A') ||
       FcCharSetHasChar(charset,'Z')) return 5;
    FcFontSet *set=FcFontSetCreate();
    if(!set || !FcFontSetAdd(set,font)) return 6;
    FcConfigSetDefaultSubstitute(config,query);
    FcResult result=FcResultNoMatch;
    FcPattern *matched=FcFontSetMatch(config,&set,1,query,&result);
    if(!matched || result!=FcResultMatch || !family_is(matched,"Dunit Grid Witness")) return 7;
    FcChar8 *file=NULL;
    if(FcPatternGetString(matched,FC_FILE,0,&file)!=FcResultMatch ||
       !file || strcmp((const char *)file,"/testdata/dunit-grid.ttf")) return 8;
    FcPatternDestroy(matched); FcPatternDestroy(query); FcFontSetDestroy(set);
    FT_Done_Face(face); FT_Done_FreeType(lib); FcConfigDestroy(config);
    FcFini();
    puts("[FONTCONFIG] exact local XML substitution, original font charset and explicit font-set match OK");
    return 0;
}
