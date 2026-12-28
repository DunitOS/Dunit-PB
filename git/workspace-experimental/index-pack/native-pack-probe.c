#define _GNU_SOURCE
#include "dunit-workspace-adapter.h"
#include <dunit/abi_query.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "pack-fixture/fixture.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"[GIT-NATIVE-PACK] FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while(0)
#define PREFIX "/.dunit-private-workspace/"
extern char **environ;
static int launch(char *const args[],char *const env[],int expected){
    pid_t pid;int status;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,env)||pid<=0)return 0;
    return waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==expected;
}
static int absent(const char *p){struct dunit_ws_meta m;return dunit_ws_meta_path(p,&m)<0&&errno==ENOENT;}
static int export_index(void){
    struct dunit_ws_meta m;CHECK(dunit_ws_meta_path("fixture.idx",&m)==0&&dunit_ws_owned_by_self("fixture.idx")==1&&m.mode==0600&&m.size==1184);
    int fd=dunit_ws_open("fixture.idx",O_RDONLY,0);CHECK(fd>=0);
    char line[128];unsigned char buf[32];size_t off=0;ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0){char hex[65];for(ssize_t i=0;i<n;++i)snprintf(hex+2*i,3,"%02x",buf[i]);int rc=snprintf(line,sizeof line,"[GIT-PACK-INDEX] %zu %s\n",off,hex);CHECK(rc>0&&(size_t)rc<sizeof line&&write(STDOUT_FILENO,line,(size_t)rc)==rc);off+=(size_t)n;}
    CHECK(n==0&&off==m.size&&close(fd)==0);return 0;
}
static int check_pack(void){
    int fd=dunit_ws_open("fixture.pack",O_RDONLY,0);struct dunit_ws_meta m;CHECK(fd>=0&&dunit_ws_meta_fd(fd,&m)==0&&m.size==sizeof pack_fixture&&m.mode==0600);
    CHECK(syscall(SYS_ABI_QUERY,DUNIT_ABI_QUERY_DESCRIPTOR_KIND_V1,fd)==DUNIT_DESCRIPTOR_KIND_REGULAR);
    unsigned char buf[256];size_t off=0;ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0){CHECK(off+(size_t)n<=sizeof pack_fixture&&!memcmp(buf,pack_fixture+off,(size_t)n));off+=(size_t)n;}
    CHECK(n==0&&off==sizeof pack_fixture&&close(fd)==0);return 0;
}
int main(int argc,char **argv){
    (void)argv;
    if(argc==1){char *args[]={"/app/git_ws_probe","ordinary",NULL};CHECK(launch(args,environ,0));puts("[GIT-NATIVE-PACK] ROOT PASS ordinary parent reaped");return 0;}
    CHECK(dunit_ws_admit()==0);
    int fd=dunit_ws_open("fixture.pack",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);CHECK(fd>=0);size_t written=0;while(written<sizeof pack_fixture){ssize_t w=write(fd,pack_fixture+written,sizeof pack_fixture-written);CHECK(w>0);written+=(size_t)w;}CHECK(close(fd)==0&&check_pack()==0);
    char *env[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",NULL};
    char *normal[]={"/app/git","index-pack","--object-format=sha1","--threads=1","--no-rev-index","-o",PREFIX "fixture.idx",PREFIX "fixture.pack",NULL};
    char *bad[]={"/app/git","index-pack","--object-format=sha1","--threads=2","--no-rev-index","-o",PREFIX "bad.idx",PREFIX "fixture.pack",NULL};
    CHECK(launch(bad,env,128)&&absent("bad.idx"));
    int pipes[2];CHECK(pipe(pipes)==0);posix_spawn_file_actions_t actions;CHECK(posix_spawn_file_actions_init(&actions)==0);
    CHECK(posix_spawn_file_actions_adddup2(&actions,pipes[1],STDOUT_FILENO)==0&&posix_spawn_file_actions_addclose(&actions,pipes[0])==0&&posix_spawn_file_actions_addclose(&actions,pipes[1])==0);
    pid_t pid;int status;CHECK(posix_spawn(&pid,normal[0],&actions,NULL,normal,env)==0&&pid>0&&posix_spawn_file_actions_destroy(&actions)==0&&close(pipes[1])==0);
    char actual[80]={0};size_t received=0;ssize_t n;while((n=read(pipes[0],actual+received,sizeof actual-1-received))>0){received+=(size_t)n;CHECK(received<sizeof actual-1);}
    CHECK(n==0&&close(pipes[0])==0&&waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0&&received==strlen(expected_pack_hash)&&!memcmp(actual,expected_pack_hash,received));
    printf("[GIT-NATIVE-PACK] exact upstream pack hash %s",actual);
    struct dunit_ws_meta before,after;CHECK(dunit_ws_meta_path("fixture.idx",&before)==0&&absent("fixture.idx.lock"));
    CHECK(launch(normal,env,128)&&dunit_ws_meta_path("fixture.idx",&after)==0&&before.inode==after.inode&&before.size==after.size&&check_pack()==0);
    CHECK(export_index()==0);
    puts("[GIT-NATIVE-PACK] PASS actual upstream index-pack offset-delta and immutable input");return 0;
}
