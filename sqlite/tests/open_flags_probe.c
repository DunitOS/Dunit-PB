/* Private native diagnostic. Ordinary open flags on a self-created regular
 * file; no SQLite VFS replacement or omission of safety flags in SQLite. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define PATH "/tmp/sqlite-proof-open-flags"
static const char bytes[]={'d','u',0,'p','b'};
static void need(int ok,const char *label) {
    if(!ok){fprintf(stderr,"[SQLITE-OPEN] FAIL %s errno=%d\n",label,errno);exit(1);}
}
static void open_probe(const char *label,int flags) {
    errno=0;
    int fd=open(PATH,flags,0600),saved=errno;
    int clo=-1;
    if(fd>=0) {
        char got[sizeof(bytes)]={0};
        need(read(fd,got,sizeof(got))==(ssize_t)sizeof(got)&&!memcmp(got,bytes,sizeof(got)),"regular file exact unchanged");
        clo=fcntl(fd,F_GETFD);
        need(clo>=0,"descriptor flags");
        if(flags&O_CLOEXEC)need((clo&FD_CLOEXEC)==FD_CLOEXEC,"close-on-exec");
        need(close(fd)==0,"close");
    }
    printf("[SQLITE-OPEN] %s flags=0%o result=%d errno=%d fdflags=%d\n",label,flags,fd>=0?0:-1,saved,clo);
    fflush(stdout);
}
int main(void) {
    int fd=open(PATH,O_RDWR|O_CREAT|O_EXCL,0600);
    need(fd>=0,"exclusive temporary file");
    need(write(fd,bytes,sizeof(bytes))==(ssize_t)sizeof(bytes)&&close(fd)==0,"create bytes");
    open_probe("plain",O_RDWR);
    open_probe("cloexec",O_RDWR|O_CLOEXEC);
    open_probe("nofollow",O_RDWR|O_NOFOLLOW);
    open_probe("largefile",O_RDWR|O_LARGEFILE);
    open_probe("sqlite-default",O_RDWR|O_CREAT|O_NOFOLLOW|O_LARGEFILE|O_CLOEXEC);
    need(unlink(PATH)==0,"remove own temporary file");
    puts("[SQLITE-OPEN] exact ordinary flag probe complete, private file removed");
    return 0;
}
