#include <gcrypt.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
int main(int argc,char**argv){
 if(!gcry_check_version(GCRYPT_VERSION))return 1;
 unsigned char bytes[32]={0},first[32]={0},second[32]={0};
 errno=0;int rv=getentropy(bytes,sizeof(bytes));
 if(argc==2 && !strcmp(argv[1],"denied")){
  if(rv==0){puts("GCRYPT_UNTRUSTED_ENTROPY_UNEXPECTED");return 2;}
  printf("GCRYPT_UNTRUSTED_GETENTROPY_REFUSED errno=%d\n",errno);fflush(stdout);
  return 0;
 }
 if(rv!=0){printf("GCRYPT_TRUSTED_GETENTROPY_FAIL errno=%d\n",errno);return 3;}
 gcry_randomize(first,sizeof(first),GCRY_STRONG_RANDOM);gcry_randomize(second,sizeof(second),GCRY_STRONG_RANDOM);
 unsigned char zero[32]={0};if(!memcmp(first,zero,32)||!memcmp(second,zero,32)||!memcmp(first,second,32))return 4;
 puts("GCRYPT_TRUSTED_RANDOM_API_PASS");return 0;
}
