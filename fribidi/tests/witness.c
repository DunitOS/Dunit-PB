/* Ordinary, fixed Unicode text; no hostile input or vulnerability fixture. */
#include <fribidi.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { printf("[FRIBIDI] FAIL line=%d\n",__LINE__);return 1;} } while(0)

static int test(const char *label,const char *utf8,int length,FriBidiParType base,
                const FriBidiLevel *levels,const FriBidiStrIndex *order,const char *expected) {
    FriBidiChar text[32]; FriBidiCharType types[32]; FriBidiBracketType brackets[32]; FriBidiLevel actual[32]; FriBidiStrIndex map[32]; char result[128];
    CHECK(length <= 32);
    FriBidiStrIndex n=fribidi_charset_to_unicode(FRIBIDI_CHAR_SET_UTF8,utf8,strlen(utf8),text);
    CHECK(n==length);
    fribidi_get_bidi_types(text,n,types);
    fribidi_get_bracket_types(text,n,types,brackets);
    FriBidiParType resolved=base;
    CHECK(fribidi_get_par_embedding_levels_ex(types,brackets,n,&resolved,actual)>0 && resolved==base);
    for(int i=0;i<length;++i){ CHECK(actual[i]==levels[i]); map[i]=i; }
    CHECK(fribidi_reorder_line(FRIBIDI_FLAGS_DEFAULT,types,n,0,resolved,actual,text,map)>0);
    for(int i=0;i<length;++i) CHECK(map[i]==order[i]);
    FriBidiStrIndex bytes=fribidi_unicode_to_charset(FRIBIDI_CHAR_SET_UTF8,text,n,result);
    CHECK(bytes==(FriBidiStrIndex)strlen(expected)&&memcmp(result,expected,bytes)==0);
    printf("[FRIBIDI] %s levels=",label);for(int i=0;i<length;++i) printf("%d",levels[i]);
    printf(" map="); for(int i=0;i<length;++i) printf("%s%d",i?",":"",map[i]); puts(" OK");
    return 0;
}
int main(void) {
    CHECK(!strcmp(fribidi_unicode_version,"18.0.0"));
    const FriBidiLevel l[]={0,0,0,0,1,1,1,1,2,2,2};
    const FriBidiStrIndex m[]={0,1,2,3,8,9,10,7,6,5,4};
    CHECK(test("mixed", "ABC \xd7\x90\xd7\x91\xd7\x92 123",11,FRIBIDI_PAR_LTR,l,m,"ABC 123 \xd7\x92\xd7\x91\xd7\x90")==0);
    const FriBidiLevel ltr[]={0,0,0,0,0,0};const FriBidiStrIndex ml[]={0,1,2,3,4,5};
    CHECK(test("LTR", "abc123",6,FRIBIDI_PAR_LTR,ltr,ml,"abc123")==0);
    const FriBidiLevel rtl[]={1,1,1};const FriBidiStrIndex mr[]={2,1,0};
    CHECK(test("RTL", "\xd7\x90\xd7\x91\xd7\x92",3,FRIBIDI_PAR_RTL,rtl,mr,"\xd7\x92\xd7\x91\xd7\x90")==0);
    FriBidiChar mirror=0; CHECK(fribidi_get_mirror_char('(',&mirror)&&mirror==')');
    FriBidiBracketType left=fribidi_get_bracket('('),right=fribidi_get_bracket(')');
    CHECK(FRIBIDI_IS_BRACKET_OPEN(left)&& !FRIBIDI_IS_BRACKET_OPEN(right)&&FRIBIDI_BRACKET_ID(left)==FRIBIDI_BRACKET_ID(right));
    puts("[FRIBIDI] PASS Unicode=18.0.0 bracket/mirroring");return 0;
}
