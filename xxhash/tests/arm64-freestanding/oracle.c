#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include "xxhash.h"
int main(void){
    unsigned char data[3072];
    if(fread(data,1,sizeof(data),stdin)!=sizeof(data))return 1;
    const size_t sizes[]={0,1,3,4,7,8,15,16,31,32,63,64,127,255,1024,3072};
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++)
        printf("%08" PRIx32 " %016" PRIx64 "\n",XXH32(data,sizes[i],0x12345678u),XXH64(data,sizes[i],UINT64_C(0x0123456789abcdef)));
}
