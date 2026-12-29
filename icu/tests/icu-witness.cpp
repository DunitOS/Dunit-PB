#include <cstdio>
#include <cstring>
#include <unicode/utypes.h>
#include <unicode/uclean.h>
#include <unicode/uchar.h>
#include <unicode/uidna.h>
#include <unicode/unorm2.h>
#include <unicode/ustring.h>
#include <unicode/uscript.h>
#include <hb.h>
#include <hb-icu.h>
int main() {
  UErrorCode status=U_ZERO_ERROR;
  u_init(&status);
  if(U_FAILURE(status)){std::printf("ICU_INIT_FAIL %s\n",u_errorName(status));return 1;}
  UVersionInfo version{};u_getUnicodeVersion(version);
  if(version[0]!=18||U_CHAR_CATEGORY_COUNT==0)return 2;
  UIDNA* idna=uidna_openUTS46(UIDNA_NONTRANSITIONAL_TO_ASCII,&status);
  if(U_FAILURE(status)) return 3;
  UIDNAInfo info=UIDNA_INFO_INITIALIZER;char out[64]{};
  const char* domain="b\xc3\xbc" "cher.example";
  int result=uidna_nameToASCII_UTF8(idna,domain,-1,out,sizeof(out),&info,&status);
  uidna_close(idna);
  if(U_FAILURE(status)||info.errors||result!=21||strcmp(out,"xn--bcher-kva.example")){std::printf("ICU_IDNA_FAIL %s %d %u %s\n",u_errorName(status),result,info.errors,out);return 4;}
  std::printf("ICU_NATIVE_IDNA_PASS %s\n",out);
  const UNormalizer2* norm=unorm2_getNFCInstance(&status);
  UChar decomposed[]={0x0065,0x0301}, composed[4]{};
  if(unorm2_normalize(norm,decomposed,2,composed,4,&status)!=1||composed[0]!=0xe9||U_FAILURE(status))return 5;
  std::puts("ICU_NATIVE_NFC_PASS");
  if(hb_icu_script_to_script(USCRIPT_ARABIC)!=HB_SCRIPT_ARABIC||hb_icu_script_from_script(HB_SCRIPT_CYRILLIC)!=USCRIPT_CYRILLIC)return 6;
  hb_unicode_funcs_t* funcs=hb_icu_get_unicode_funcs();
  if(hb_unicode_script(funcs,0x0416)!=HB_SCRIPT_CYRILLIC)return 7;
  std::puts("ICU_NATIVE_HARFBUZZ_PASS");
  return 0;
}
