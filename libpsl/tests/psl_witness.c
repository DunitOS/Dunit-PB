#include <libpsl.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  const psl_ctx_t *ctx=psl_builtin();
  if(!ctx || !psl_is_public_suffix(ctx,"co.uk") || !psl_is_public_suffix(ctx,"公司.cn") || !psl_is_public_suffix(ctx,"xn--55qx5d.cn")) return 1;
  const char *a=psl_registrable_domain(ctx,"www.example.co.uk");
  const char *b=psl_registrable_domain(ctx,"www.食狮.公司.cn");
  const char *c=psl_registrable_domain(ctx,"www.xn--85x722f.xn--55qx5d.cn");
  if(!a || strcmp(a,"example.co.uk") || !b || strcmp(b,"食狮.公司.cn") || !c || strcmp(c,"xn--85x722f.xn--55qx5d.cn")) return 2;
  if(psl_registrable_domain(ctx,"公司.cn") || psl_registrable_domain(ctx,"xn--55qx5d.cn")) return 3;
  puts("LIBPSL_NATIVE_PASS ascii=1 idna=1");
  return 0;
}
