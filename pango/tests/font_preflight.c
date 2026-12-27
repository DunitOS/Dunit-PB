/* Preflight the public Fontconfig APIs used by Pango's application-font path. */
#include <fontconfig/fontconfig.h>
#include <fontconfig/fcfreetype.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) {printf("[PANGO-FONT-PREFLIGHT] FAIL line=%d\n",__LINE__);return 1;} } while(0)
int main(void) {
    const char xml[]="<fontconfig></fontconfig>";
    FcConfig *config=FcConfigCreate();
    CHECK(config&&FcConfigParseAndLoadFromMemory(config,(const FcChar8*)xml,FcTrue));
    CHECK(FcConfigSetCurrent(config)&&FcInit()&&FcConfigGetCurrent()==config);
    FcFontSet *fontset=FcFontSetCreate();
    CHECK(fontset);
    CHECK(FcFreeTypeQueryAll((const FcChar8*)"/testdata/dunit-geometry.ttf",-1,NULL,NULL,fontset)==1);
    CHECK(fontset->nfont==1);
    FcPattern *font=fontset->fonts[0];
    FcChar8 *family=NULL,*format=NULL; FcCharSet *charset=NULL;
    CHECK(FcPatternGetString(font,FC_FAMILY,0,&family)==FcResultMatch&&!strcmp((const char*)family,"Dunit Geometry Fixture"));
    CHECK(FcPatternGetString(font,FC_FONTFORMAT,0,&format)==FcResultMatch&&!strcmp((const char*)format,"TrueType"));
    CHECK(FcPatternGetCharSet(font,FC_CHARSET,0,&charset)==FcResultMatch&&FcCharSetHasChar(charset,'A')&&FcCharSetHasChar(charset,'V')&&FcCharSetHasChar(charset,0xe9)&&!FcCharSetHasChar(charset,'Z'));
    FcPattern *q=FcPatternCreate();CHECK(q);
    CHECK(FcPatternAddString(q,FC_FAMILY,(const FcChar8*)"Dunit Geometry Fixture")&&FcConfigSubstitute(config,q,FcMatchPattern));
    FcConfigSetDefaultSubstitute(config,q); FcResult match_result=FcResultNoMatch;
    FcPattern *match=FcFontSetMatch(config,&fontset,1,q,&match_result);CHECK(match&&match_result==FcResultMatch);
    CHECK(FcPatternGetString(match,FC_FILE,0,&family)==FcResultMatch&&!strcmp((const char*)family,"/testdata/dunit-geometry.ttf"));
    FcPatternDestroy(match);FcPatternDestroy(q);FcFontSetDestroy(fontset);
    CHECK(FcConfigSetCurrent(NULL));FcConfigDestroy(config);FcFini();
    puts("[PANGO-FONT-PREFLIGHT] explicit current config + FcFreeTypeQueryAll + exact font family/format/file OK");return 0;
}
