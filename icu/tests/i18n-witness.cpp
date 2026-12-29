#include <cstdio>
#include <cstring>
#include <unicode/utypes.h>
#include <unicode/unum.h>
#include <unicode/ucol.h>
#include <unicode/ustring.h>
int main() {
  UErrorCode status=U_ZERO_ERROR;
  UNumberFormat* fmt=unum_open(UNUM_DECIMAL,nullptr,0,"en",nullptr,&status);
  if(U_FAILURE(status)||!fmt){std::printf("ICU_I18N_FORMAT_OPEN_FAIL %s\n",u_errorName(status));return 1;}
  unum_setAttribute(fmt,UNUM_MIN_FRACTION_DIGITS,2);unum_setAttribute(fmt,UNUM_MAX_FRACTION_DIGITS,2);
  UChar formatted[48]{};int32_t n=unum_formatDouble(fmt,1234.5,formatted,48,nullptr,&status);
  char out[48]{};u_strToUTF8(out,sizeof(out),nullptr,formatted,n,&status);unum_close(fmt);
  if(U_FAILURE(status)||strcmp(out,"1,234.50")){std::printf("ICU_I18N_FORMAT_FAIL %s %s\n",u_errorName(status),out);return 2;}
  std::printf("ICU_I18N_NUMBER_PASS %s\n",out);
  status=U_ZERO_ERROR;UCollator* coll=ucol_open("en",&status);
  if(U_FAILURE(status)||!coll){std::printf("ICU_I18N_COLLATE_OPEN_FAIL %s\n",u_errorName(status));return 3;}
  ucol_setStrength(coll,UCOL_PRIMARY);
  UCollationResult r1=ucol_strcollUTF8(coll,"apple",-1,"banana",-1,&status);
  UCollationResult r2=ucol_strcollUTF8(coll,"caf\xc3\xa9",-1,"cafe",-1,&status);
  ucol_close(coll);if(U_FAILURE(status)||r1!=UCOL_LESS||r2!=UCOL_EQUAL){std::printf("ICU_I18N_COLLATE_FAIL %s %d %d\n",u_errorName(status),r1,r2);return 4;}
  std::puts("ICU_I18N_COLLATION_PASS");return 0;
}
