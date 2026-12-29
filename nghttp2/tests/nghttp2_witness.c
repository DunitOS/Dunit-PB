#include <nghttp2/nghttp2.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define NV(n,v) {(uint8_t*)n,(uint8_t*)v,sizeof(n)-1,sizeof(v)-1,NGHTTP2_NV_FLAG_NONE}
int main(void) {
  const nghttp2_nv headers[] = {NV(":method","GET"), NV(":scheme","https"), NV(":path","/example"), NV(":authority","fixture.invalid"), NV("accept","text/html")};
  nghttp2_hd_deflater *def = NULL; nghttp2_hd_inflater *inf = NULL;
  if(nghttp2_hd_deflate_new(&def,4096)||nghttp2_hd_inflate_new(&inf)) return 1;
  uint8_t bytes[1024]; size_t totals[2]={0};
  for(int round=0;round<2;round++) {
    nghttp2_ssize n=nghttp2_hd_deflate_hd2(def,bytes,sizeof(bytes),headers,sizeof(headers)/sizeof(headers[0]));
    if(n<=0) return 2; totals[round]=(size_t)n; size_t off=0, seen=0;
    for(int tries=0;tries<20;tries++) {
      nghttp2_nv nv; int flags=0;
      nghttp2_ssize r=nghttp2_hd_inflate_hd2(inf,&nv,&flags,bytes+off,(size_t)n-off,1);
      if(r<0) return 3; off+=(size_t)r;
      if(flags & NGHTTP2_HD_INFLATE_EMIT) {
        if(seen>=sizeof(headers)/sizeof(headers[0]) || nv.namelen!=headers[seen].namelen || nv.valuelen!=headers[seen].valuelen || memcmp(nv.name,headers[seen].name,nv.namelen) || memcmp(nv.value,headers[seen].value,nv.valuelen)) return 4;
        ++seen;
      }
      if(flags & NGHTTP2_HD_INFLATE_FINAL) break;
      if(!r && !(flags & NGHTTP2_HD_INFLATE_EMIT)) return 5;
    }
    if(seen!=5 || off!=(size_t)n || nghttp2_hd_inflate_end_headers(inf)) return 6;
  }
  if(totals[1]>=totals[0]) return 7;
  printf("NGHTTP2_NATIVE_PASS version=%s headers=10 rounds=2 dynamic=1\n", nghttp2_version(0)->version_str);
  nghttp2_hd_inflate_del(inf); nghttp2_hd_deflate_del(def);
  return 0;
}
