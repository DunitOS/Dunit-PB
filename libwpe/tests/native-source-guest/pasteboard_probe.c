#include <wpe/wpe.h>
#include <stdio.h>
#include <string.h>
static void *load(const char *n) {(void)n;return NULL;}
struct wpe_loader_interface _wpe_loader_interface={.load_object=load};
#define NEED(x) do { if(!(x)){fprintf(stderr,"WPE_CPP_PASTEBOARD_FAIL line=%d\n",__LINE__);return 1;} } while(0)
int main(void){
 struct wpe_pasteboard *p=wpe_pasteboard_get_singleton();
 NEED(p && p==wpe_pasteboard_get_singleton());
 struct wpe_pasteboard_string_pair pairs[2]={0};
 static const char a[]="text/plain",b[]="text/html",one[]="Dunit C++ native",two[]="<b>native</b>";
 wpe_pasteboard_string_initialize(&pairs[0].type,a,sizeof a-1);
 wpe_pasteboard_string_initialize(&pairs[0].string,one,sizeof one-1);
 wpe_pasteboard_string_initialize(&pairs[1].type,b,sizeof b-1);
 wpe_pasteboard_string_initialize(&pairs[1].string,two,sizeof two-1);
 struct wpe_pasteboard_string_map map={.pairs=pairs,.length=2};
 wpe_pasteboard_write(p,&map);
 for(int i=0;i<2;i++){wpe_pasteboard_string_free(&pairs[i].type);wpe_pasteboard_string_free(&pairs[i].string);}
 struct wpe_pasteboard_string_vector types={0};wpe_pasteboard_get_types(p,&types);
 NEED(types.length==2 && types.strings[0].length==sizeof b-1 && !memcmp(types.strings[0].data,b,sizeof b-1) && types.strings[1].length==sizeof a-1 && !memcmp(types.strings[1].data,a,sizeof a-1));
 wpe_pasteboard_string_vector_free(&types);
 struct wpe_pasteboard_string x={0};wpe_pasteboard_get_string(p,a,&x);
 NEED(x.length==sizeof one-1 && !memcmp(x.data,one,sizeof one-1));wpe_pasteboard_string_free(&x);
 wpe_pasteboard_get_string(p,b,&x);NEED(x.length==sizeof two-1 && !memcmp(x.data,two,sizeof two-1));wpe_pasteboard_string_free(&x);
 wpe_pasteboard_get_string(p,"missing",&x);NEED(!x.data && !x.length);
 struct wpe_pasteboard_string_map empty={0};wpe_pasteboard_write(p,&empty);
 wpe_pasteboard_get_types(p,&types);NEED(!types.strings && !types.length);wpe_pasteboard_get_string(p,a,&x);NEED(!x.data && !x.length);
 puts("WPE_CPP_PASTEBOARD_PASS two_types copy_order read clear");return 0;
}
