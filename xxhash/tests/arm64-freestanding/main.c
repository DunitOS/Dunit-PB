#include <stddef.h>
#include <stdint.h>
#include "xxhash.h"
static const char hex[] = "0123456789abcdef";
static void emit_hex(char *out, uint64_t value, unsigned n) {
    for (unsigned i=0; i<n; i++) out[i]=hex[(value>>((n-i-1)*4))&15u];
}
static long native_call(unsigned n, long a, long b, long c, long d) {
    register long x0 __asm__("x0")=a;
    register long x1 __asm__("x1")=b;
    register long x2 __asm__("x2")=c;
    register long x3 __asm__("x3")=d;
    register long x8 __asm__("x8")=n;
    __asm__ volatile ("svc #0" : "+r"(x0) : "r"(x1),"r"(x2),"r"(x3),"r"(x8) : "memory","cc");
    return x0;
}
static __attribute__((noreturn)) void finish(int code) {
    native_call(0,code,0,0,0);
    for (;;) {}
}
void _start(void) {
    long mem=native_call(7,0,4096,3,34);
    if(mem<0)finish(10);
    char *data=(char*)mem;
    size_t off=0;
    while(off<3072) {
        long n=native_call(3,0,(long)(data+off),3072-off,0);
        if(n<=0 || (size_t)n>3072-off)finish(11);
        off+=(size_t)n;
    }
    const size_t sizes[]={0,1,3,4,7,8,15,16,31,32,63,64,127,255,1024,3072};
    char out[16*(8+1+16+1)]; size_t pos=0;
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++){
        emit_hex(out+pos,XXH32(data,sizes[i],0x12345678u),8); pos+=8;out[pos++]=' ';
        emit_hex(out+pos,XXH64(data,sizes[i],UINT64_C(0x0123456789abcdef)),16);pos+=16;out[pos++]='\n';
    }
    if(native_call(4,1,(long)out,pos,0)!=(long)pos)finish(12);
    finish(0);
}
