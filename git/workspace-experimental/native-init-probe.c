#define _GNU_SOURCE
#include "dunit-workspace-adapter.h"
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"[GIT-NATIVE-INIT] FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while(0)
#define PREFIX "/.dunit-private-workspace/"
extern char **environ;
static int launch(char *const args[],char *const env[],int expected){
    pid_t pid;int status;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,env)||pid<=0)return 0;
    return waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==expected;
}
static int absent(const char *p){struct dunit_ws_meta m;return dunit_ws_meta_path(p,&m)<0&&errno==ENOENT;}
static int export_tree(const char *path){
    struct dunit_ws_meta m;
    CHECK(dunit_ws_meta_path(path,&m)==0&&dunit_ws_owned_by_self(path)==1);
    if(m.kind==DUNIT_WS_DIRECTORY){
        CHECK(m.mode==0700);
        printf("[GIT-EXPORT] D %s\n",path);
        struct dunit_ws_dirent entries[16]; ssize_t n=dunit_ws_list(path,entries,16);CHECK(n>=0);
        for(ssize_t i=0;i<n;++i){char p[256];int len=snprintf(p,sizeof p,"%s/%s",path,entries[i].name);CHECK(len>0&&(size_t)len<sizeof p&&export_tree(p)==0);}
        return 0;
    }
    CHECK(m.kind==DUNIT_WS_REGULAR&&m.mode==0600&&m.size<=512);
    printf("[GIT-EXPORT] F %s %llu\n",path,(unsigned long long)m.size);
    int fd=dunit_ws_open(path,O_RDONLY,0);CHECK(fd>=0);
    unsigned char buf[16];size_t off=0;ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0){char hex[33];for(ssize_t i=0;i<n;++i)snprintf(hex+2*i,3,"%02x",buf[i]);printf("[GIT-EXPORT] B %s %zu %s\n",path,off,hex);off+=(size_t)n;}
    CHECK(n==0&&off==m.size&&close(fd)==0);return 0;
}
int main(int argc,char **argv){
    (void)argv;
    if(argc==1){char *args[]={"/app/git_ws_probe","ordinary",NULL};CHECK(launch(args,environ,0));puts("[GIT-NATIVE-INIT] ROOT PASS ordinary parent reaped");return 0;}
    CHECK(dunit_ws_admit()==0&&dunit_ws_mkdir("work",0700)==0);
    char *env[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",NULL};
    char *work[]={"/app/git","init","--template=","--initial-branch=dev/example",PREFIX "work",NULL};
    char *bare[]={"/app/git","init","--bare","--template=","-b","main",PREFIX "bare",NULL};
    CHECK(launch(work,env,0)&&launch(bare,env,0));
    char *invalid[]={"/app/git","init","--template=","-b","bad..branch",PREFIX "invalid",NULL};
    char *shared[]={"/app/git","init","--template=","-b","main","--shared",PREFIX "shared",NULL};
    char *no_template[]={"/app/git","init","-b","main",PREFIX "no-template",NULL};
    char *no_branch[]={"/app/git","init","--template=",PREFIX "no-branch",NULL};
    char *envbad[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_DIR=/unqualified-gitdir","LANG=C",NULL};
    char *override[]={"/app/git","init","--template=","-b","main",PREFIX "override",NULL};
    CHECK(launch(invalid,env,128)&&absent("invalid"));
    CHECK(launch(shared,env,128)&&absent("shared"));
    CHECK(launch(no_template,env,128)&&absent("no-template"));
    CHECK(launch(no_branch,env,128)&&absent("no-branch"));
    CHECK(launch(override,envbad,128)&&absent("override"));
    struct dunit_ws_meta old,after;
    CHECK(dunit_ws_meta_path("work/.git/HEAD",&old)==0);
    CHECK(launch(work,env,128)&&dunit_ws_meta_path("work/.git/HEAD",&after)==0&&old.inode==after.inode&&old.size==after.size);
    CHECK(launch(bare,env,128));
    CHECK(export_tree("work")==0&&export_tree("bare")==0);
    puts("[GIT-NATIVE-INIT] PASS actual upstream CLI native backend worktree/bare and refusal without replacement");return 0;
}
