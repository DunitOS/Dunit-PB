#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
static int vprobe(char *s,...) {
    va_list ap; va_start(ap,s);
    char b[1]; int n=vsnprintf(b,0,s,ap);
    va_end(ap); return n;
}
__attribute__((noinline)) static int grow(uintptr_t parent) {
    volatile int v=1; return (uintptr_t)&v>parent;
}
int main(void) {
    char p[32], q[10]; volatile int local=1;
    int a=vprobe("%s","1234567")==7;
    int b=snprintf(p,5,"%s","1234567")==7 &&
          snprintf(p,0,"%s","1234567")==7 && snprintf(NULL,0,"%s","1234567")==7;
    sprintf(p,"%2$d %3$d %1$d",1,2,3);
    int c=!strcmp(p,"2 3 1");
    int d=strlcpy(q,"hi",sizeof q)==2 && strlcat(q,"bye",0)==3;
    int e=grow((uintptr_t)&local);
    int fd=open("/proc/self/cmdline",O_RDONLY);
    int f=0; if(fd>=0){char x;f=read(fd,&x,1)==1;close(fd);}
    printf("[GLIB-CROSS] vsnprintf=%d snprintf=%d positional=%d strlcpy=%d growing_stack=%d proc_cmdline=%d\n",a,b,c,d,e,f);
    return !(a&&b&&c&&d&&!e&&!f);
}
