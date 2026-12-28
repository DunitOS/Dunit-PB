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
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"[GIT-NATIVE-FETCH] FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while(0)
#define PREFIX "/.dunit-private-workspace/"
#define HELPER "/system/libexec/git-remote-https"
static const char expected[]="0db2ca3b2cc54db7f1e6b820c69a5ce2a124fc9c\n";
static int launch(char *const args[],char *const env[],int expected_status){
    pid_t pid;int status;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,env)||pid<=0)return 0;
    return waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==expected_status;
}
static void append(char *block,size_t *len,const char *s){size_t n=strlen(s)+1;memcpy(block+*len,s,n);*len+=n;}
static void action(char *block,size_t *len,unsigned tag,unsigned dst,unsigned src){
    uint32_t v[]={tag,dst,src,0,0,0};for(unsigned i=0;i<6;i++)for(unsigned j=0;j<4;j++)block[(*len)++]=(char)(v[i]>>(8*j));
}
static long helper(void){
    int fd=open("/system/boot-services/git-commands.txt",O_RDONLY);if(fd<3)return -1;
    char block[2048];size_t len=0;
    append(block,&len,HELPER);append(block,&len,"origin");append(block,&len,"https://https.du.net.test/repository.git");
    append(block,&len,"GIT_SSL_CAINFO=/system/boot-services/git-test-ca.pem");append(block,&len,"GIT_CONFIG_NOSYSTEM=1");append(block,&len,"GIT_CONFIG_GLOBAL=/dev/null");append(block,&len,"HOME=/nonexistent-git-home");append(block,&len,"GIT_TERMINAL_PROMPT=0");append(block,&len,"DUNIT_PRIVATE_FETCH_WORKSPACE=" PREFIX "fetch");append(block,&len,"LANG=C");
    size_t boundary=len;action(block,&len,2,0,(unsigned)fd);action(block,&len,1,(unsigned)fd,0);action(block,&len,6,0,0);
    long pid=syscall(SYS_SPAWN_ARGS,HELPER,(long)strlen(HELPER),block,(long)(len|(UINT64_C(1)<<63)),3L,(long)boundary);int err=errno;close(fd);errno=err;return pid;
}
static int export_tree(const char *path){
    struct dunit_ws_meta m;char line[256];int rc;
    CHECK(dunit_ws_meta_path(path,&m)==0&&dunit_ws_owned_by_self(path)==1);
    if(m.kind==DUNIT_WS_DIRECTORY){
        CHECK(m.mode==0700);rc=snprintf(line,sizeof line,"[GIT-FETCH-EXPORT] D %s\n",path);CHECK(rc>0&&(size_t)rc<sizeof line&&write(STDOUT_FILENO,line,(size_t)rc)==rc);
        struct dunit_ws_dirent entries[16]; ssize_t n=dunit_ws_list(path,entries,16);CHECK(n>=0);
        for(ssize_t i=0;i<n;++i){char p[256];int len=snprintf(p,sizeof p,"%s/%s",path,entries[i].name);CHECK(len>0&&(size_t)len<sizeof p&&export_tree(p)==0);}
        return 0;
    }
    CHECK(m.kind==DUNIT_WS_REGULAR&&m.mode==0600&&m.size<=8192);
    rc=snprintf(line,sizeof line,"[GIT-FETCH-EXPORT] F %s %llu\n",path,(unsigned long long)m.size);CHECK(rc>0&&(size_t)rc<sizeof line&&write(STDOUT_FILENO,line,(size_t)rc)==rc);
    int fd=dunit_ws_open(path,O_RDONLY,0);CHECK(fd>=0);
    unsigned char buf[16];size_t off=0;ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0){char hex[33];for(ssize_t i=0;i<n;++i)snprintf(hex+2*i,3,"%02x",buf[i]);rc=snprintf(line,sizeof line,"[GIT-FETCH-EXPORT] B %s %zu %s\n",path,off,hex);CHECK(rc>0&&(size_t)rc<sizeof line&&write(STDOUT_FILENO,line,(size_t)rc)==rc);off+=(size_t)n;}
    CHECK(n==0&&off==m.size&&close(fd)==0);return 0;
}
int main(int argc,char **argv){
    CHECK(argc==2&&(!strcmp(argv[1],"trusted")||!strcmp(argv[1],"unrelated")));
    unsigned char go=0;uint32_t sender=0;long got=syscall(SYS_RECEIVE_MESSAGE_FROM,&go,1UL,&sender);
    if(got<0&&errno==EAGAIN){CHECK(syscall(SYS_WAIT_EVENT,5000UL)>=0);got=syscall(SYS_RECEIVE_MESSAGE_FROM,&go,1UL,&sender);}
    CHECK(got==1&&go==1&&sender>0);
    CHECK(syscall(SYS_NET_HELPER_CLAIM,0L,0L,0L,0L,0L,0L)<0&&errno==EPERM);
    char *env[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",NULL};
    char *init[]={"/app/git","init","--template=","-b","main",PREFIX "fetch",NULL};
    CHECK(dunit_ws_admit()==0&&launch(init,env,0));
    long pid=helper();int status;CHECK(pid>0&&waitpid((pid_t)pid,&status,0)==pid&&WIFEXITED(status));
    if(!strcmp(argv[1],"unrelated")){
        struct dunit_ws_meta m;struct dunit_ws_dirent e;
        CHECK(WEXITSTATUS(status)!=0&&dunit_ws_meta_path("fetch/.git/refs/heads/main",&m)<0&&errno==ENOENT&&dunit_ws_list("fetch/.git/objects/pack",&e,1)==0);
        puts("[GIT-NATIVE-FETCH] PASS unrelated CA refused and native repository empty");return 0;
    }
    CHECK(WEXITSTATUS(status)==0);
    int ref=dunit_ws_open("fetch/.git/refs/heads/main",O_RDONLY,0);char oid[42]={0};CHECK(ref>=0&&read(ref,oid,41)==41&&close(ref)==0&&!memcmp(oid,expected,41));
    char *log[]={"/app/git","--git-dir=" PREFIX "fetch/.git","log","-1","--format=%H%n%s",NULL};
    int pipes[2];CHECK(pipe(pipes)==0);posix_spawn_file_actions_t act;CHECK(posix_spawn_file_actions_init(&act)==0);
    CHECK(posix_spawn_file_actions_adddup2(&act,pipes[1],STDOUT_FILENO)==0&&posix_spawn_file_actions_addclose(&act,pipes[0])==0&&posix_spawn_file_actions_addclose(&act,pipes[1])==0);
    pid_t lp;int ls;CHECK(posix_spawn(&lp,log[0],&act,NULL,log,env)==0&&lp>0&&posix_spawn_file_actions_destroy(&act)==0&&close(pipes[1])==0);
    char actual[128]={0};size_t received=0;ssize_t n;while((n=read(pipes[0],actual+received,sizeof actual-1-received))>0){received+=(size_t)n;CHECK(received<sizeof actual-1);}
    CHECK(n==0&&close(pipes[0])==0&&waitpid(lp,&ls,0)==lp&&WIFEXITED(ls)&&WEXITSTATUS(ls)==0&&received==55&&!memcmp(actual,expected,41)&&!strcmp(actual+41,"Local fixture\n"));
    CHECK(export_tree("fetch")==0);
    puts("[GIT-NATIVE-FETCH] PASS actual upstream smart HTTPS helper fetch and native ref/log");return 0;
}
