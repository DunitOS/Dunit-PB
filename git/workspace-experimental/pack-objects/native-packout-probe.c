#define _GNU_SOURCE
#include "dunit-workspace-adapter.h"
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"[GIT-NATIVE-PACKOUT] FAIL line=%d errno=%d\n",__LINE__,errno); return 1; } } while(0)
#define PREFIX "/.dunit-private-workspace/"
extern char **environ;
static int launch(char *const args[],char *const env[],int expected){
    pid_t pid;int status;
    if(posix_spawn(&pid,args[0],NULL,NULL,args,env)||pid<=0)return 0;
    return waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==expected;
}
static int absent(const char *p){struct dunit_ws_meta m;return dunit_ws_meta_path(p,&m)<0&&errno==ENOENT;}
static int create(const char *p,const void *data,size_t len){
    int fd=dunit_ws_open(p,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    CHECK(fd>=0&&write(fd,data,len)==(ssize_t)len&&close(fd)==0);return 0;
}
static int emit(const char *line){size_t n=strlen(line);return write(STDOUT_FILENO,line,n)==(ssize_t)n?0:-1;}
static int generate_pack(char *const env[]){
    struct dunit_ws_dirent fanout[16],objects[16];ssize_t a=dunit_ws_list("work/.git/objects",fanout,16);CHECK(a>=0);
    char list[1024];size_t used=0;unsigned count=0;
    for(ssize_t i=0;i<a;i++){
        if(fanout[i].name_len!=2||fanout[i].kind!=DUNIT_WS_DIRECTORY)continue;
        char dir[64];int rc=snprintf(dir,sizeof dir,"work/.git/objects/%s",fanout[i].name);CHECK(rc>0&&(size_t)rc<sizeof dir);
        ssize_t b=dunit_ws_list(dir,objects,16);CHECK(b>=0);
        for(ssize_t j=0;j<b;j++){
            CHECK(objects[j].name_len==38&&objects[j].kind==DUNIT_WS_REGULAR&&used+41<sizeof list);
            rc=snprintf(list+used,sizeof list-used,"%s%s\n",fanout[i].name,objects[j].name);CHECK(rc==41);used+=41;count++;
        }
    }
    CHECK(count==5);
    int in[2],out[2];CHECK(pipe(in)==0&&pipe(out)==0&&write(in[1],list,used)==(ssize_t)used&&close(in[1])==0);
    posix_spawn_file_actions_t actions;CHECK(posix_spawn_file_actions_init(&actions)==0);
    CHECK(posix_spawn_file_actions_adddup2(&actions,in[0],STDIN_FILENO)==0&&posix_spawn_file_actions_adddup2(&actions,out[1],STDOUT_FILENO)==0&&posix_spawn_file_actions_addclose(&actions,in[0])==0&&posix_spawn_file_actions_addclose(&actions,out[0])==0&&posix_spawn_file_actions_addclose(&actions,out[1])==0);
    char *args[]={"/app/git","--git-dir=" PREFIX "work/.git","pack-objects","--stdout","--window=0","--no-reuse-delta","--no-reuse-object",NULL};
    pid_t pid;int status;CHECK(posix_spawn(&pid,args[0],&actions,NULL,args,env)==0&&pid>0&&posix_spawn_file_actions_destroy(&actions)==0&&close(in[0])==0&&close(out[1])==0);
    int fd=dunit_ws_open("roundtrip.pack",O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);CHECK(fd>=0);
    unsigned char buf[256];size_t total=0;ssize_t n;
    while((n=read(out[0],buf,sizeof buf))>0){size_t off=0;while(off<(size_t)n){ssize_t w=write(fd,buf+off,(size_t)n-off);CHECK(w>0);off+=(size_t)w;}total+=(size_t)n;CHECK(total<=8192);}
    CHECK(n==0&&total>32&&close(fd)==0&&close(out[0])==0&&waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
    printf("[GIT-NATIVE-PACKOUT] actual upstream pack-objects pipe bytes=%zu\n",total);
    char *index[]={"/app/git","index-pack","--object-format=sha1","--threads=1","--no-rev-index","-o",PREFIX "roundtrip.idx",PREFIX "roundtrip.pack",NULL};
    CHECK(launch(index,env,0)&&absent("roundtrip.idx.lock"));return 0;
}
static int export_tree(const char *path){
    struct dunit_ws_meta m;char line[256];int rc;
    CHECK(dunit_ws_meta_path(path,&m)==0&&dunit_ws_owned_by_self(path)==1);
    if(m.kind==DUNIT_WS_DIRECTORY){
        CHECK(m.mode==0700);rc=snprintf(line,sizeof line,"[GIT-PACKOUT-EXPORT] D %s\n",path);CHECK(rc>0&&(size_t)rc<sizeof line&&emit(line)==0);
        struct dunit_ws_dirent entries[16]; ssize_t n=dunit_ws_list(path,entries,16);CHECK(n>=0);
        for(ssize_t i=0;i<n;++i){char p[256];int len=snprintf(p,sizeof p,"%s/%s",path,entries[i].name);CHECK(len>0&&(size_t)len<sizeof p&&export_tree(p)==0);}
        return 0;
    }
    CHECK(m.kind==DUNIT_WS_REGULAR&&m.mode==0600&&m.size<=8192);
    rc=snprintf(line,sizeof line,"[GIT-PACKOUT-EXPORT] F %s %llu\n",path,(unsigned long long)m.size);CHECK(rc>0&&(size_t)rc<sizeof line&&emit(line)==0);
    int fd=dunit_ws_open(path,O_RDONLY,0);CHECK(fd>=0);
    unsigned char buf[16];size_t off=0;ssize_t n;
    while((n=read(fd,buf,sizeof buf))>0){char hex[33];for(ssize_t i=0;i<n;++i)snprintf(hex+2*i,3,"%02x",buf[i]);rc=snprintf(line,sizeof line,"[GIT-PACKOUT-EXPORT] B %s %zu %s\n",path,off,hex);CHECK(rc>0&&(size_t)rc<sizeof line&&emit(line)==0);off+=(size_t)n;}
    CHECK(n==0&&off==m.size&&close(fd)==0);return 0;
}
int main(int argc,char **argv){
    (void)argv;
    if(argc==1){char *args[]={"/app/git_ws_probe","ordinary",NULL};CHECK(launch(args,environ,0));puts("[GIT-NATIVE-PACKOUT] ROOT PASS ordinary parent reaped");return 0;}
    CHECK(dunit_ws_admit()==0);
    char *env[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",NULL};
    char *init[]={"/app/git","init","--template=","-b","main",PREFIX "work",NULL};
    CHECK(launch(init,env,0));
    static const char alpha[]="Native Git workspace\nactual upstream hash\n";
    static const unsigned char beta[]={0,1,2,0xff,0x80,'g','i','t',0x0a};
    CHECK(create("work/alpha.txt",alpha,sizeof alpha-1)==0);
    CHECK(create("work/beta.bin",beta,sizeof beta)==0);
    CHECK(create("work/same.txt",alpha,sizeof alpha-1)==0);
    CHECK(create("work/empty","",0)==0);
    char *unsupported[]={"/app/git","add","-f","--",PREFIX "work/alpha.txt",NULL};
    char *duplicate[]={"/app/git","add","--",PREFIX "work/alpha.txt",PREFIX "work/alpha.txt",NULL};
    char *normal[]={"/app/git","add","--",PREFIX "work/same.txt",PREFIX "work/beta.bin",PREFIX "work/empty",PREFIX "work/alpha.txt",NULL};
    char *missing[]={"/app/git","add","--",PREFIX "work/missing",NULL};
    CHECK(launch(unsupported,env,128)&&absent("work/.git/index"));
    CHECK(launch(duplicate,env,128)&&absent("work/.git/index"));
    CHECK(launch(missing,env,128)&&absent("work/.git/index"));
    CHECK(create("work/.gitignore","*\n",2)==0);
    CHECK(launch(normal,env,128)&&absent("work/.git/index")&&dunit_ws_unlink("work/.gitignore")==0);
    CHECK(launch(normal,env,0));
    struct dunit_ws_meta before,after;
    CHECK(dunit_ws_meta_path("work/.git/index",&before)==0&&before.size>0&&absent("work/.git/index.lock"));
    CHECK(launch(normal,env,128)&&dunit_ws_meta_path("work/.git/index",&after)==0&&before.inode==after.inode&&before.size==after.size);
    char *commit[]={"/app/git","--git-dir=" PREFIX "work/.git","commit","-m","First native commit",NULL};
    char *amend[]={"/app/git","--git-dir=" PREFIX "work/.git","commit","--amend","-m","Not allowed",NULL};
    char *good[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",
        "GIT_AUTHOR_NAME=Dunit Fixture","GIT_AUTHOR_EMAIL=fixture@example.invalid","GIT_AUTHOR_DATE=@1760000000 +0500",
        "GIT_COMMITTER_NAME=Dunit Fixture Committer","GIT_COMMITTER_EMAIL=committer@example.invalid","GIT_COMMITTER_DATE=@1760000060 +0000",NULL};
    char *bad[]={"HOME=/nonexistent-git-home","GIT_CONFIG_NOSYSTEM=1","GIT_CONFIG_GLOBAL=/dev/null","LANG=C",
        "GIT_AUTHOR_NAME=Dunit Fixture","GIT_AUTHOR_EMAIL=fixture@example.invalid","GIT_AUTHOR_DATE=tomorrow",
        "GIT_COMMITTER_NAME=Dunit Fixture Committer","GIT_COMMITTER_EMAIL=committer@example.invalid","GIT_COMMITTER_DATE=@1760000060 +0000",NULL};
    CHECK(launch(commit,env,128)&&absent("work/.git/refs/heads/main"));
    CHECK(launch(commit,bad,128)&&absent("work/.git/refs/heads/main"));
    CHECK(launch(amend,good,128)&&absent("work/.git/refs/heads/main"));
    CHECK(launch(commit,good,0)&&absent("work/.git/refs/heads/main.lock"));
    struct dunit_ws_meta ref_before,ref_after;
    CHECK(dunit_ws_meta_path("work/.git/refs/heads/main",&ref_before)==0&&ref_before.size==41);
    CHECK(launch(commit,good,128)&&dunit_ws_meta_path("work/.git/refs/heads/main",&ref_after)==0&&ref_before.inode==ref_after.inode&&ref_before.size==ref_after.size);
    int ref=dunit_ws_open("work/.git/refs/heads/main",O_RDONLY,0);char wanted[128]={0};
    CHECK(ref>=0&&read(ref,wanted,41)==41&&close(ref)==0&&wanted[40]=='\n');
    memcpy(wanted+41,"First native commit\n",20);
    char *log[]={"/app/git","--git-dir=" PREFIX "work/.git","log","-1","--format=%H%n%s",NULL};
    int pipes[2];CHECK(pipe(pipes)==0);posix_spawn_file_actions_t actions;CHECK(posix_spawn_file_actions_init(&actions)==0);
    CHECK(posix_spawn_file_actions_adddup2(&actions,pipes[1],STDOUT_FILENO)==0&&posix_spawn_file_actions_addclose(&actions,pipes[0])==0&&posix_spawn_file_actions_addclose(&actions,pipes[1])==0);
    pid_t lp;int ls;CHECK(posix_spawn(&lp,log[0],&actions,NULL,log,env)==0&&lp>0&&posix_spawn_file_actions_destroy(&actions)==0&&close(pipes[1])==0);
    char actual[128]={0};size_t received=0;ssize_t chunk;while((chunk=read(pipes[0],actual+received,sizeof actual-1-received))>0){received+=(size_t)chunk;CHECK(received<sizeof actual-1);}
    CHECK(chunk==0&&close(pipes[0])==0&&waitpid(lp,&ls,0)==lp&&WIFEXITED(ls)&&WEXITSTATUS(ls)==0&&received==61&&!memcmp(actual,wanted,61));
    printf("[GIT-NATIVE-LOG] exact %s",actual);
    CHECK(generate_pack(env)==0);
    CHECK(export_tree("work")==0&&export_tree("roundtrip.pack")==0&&export_tree("roundtrip.idx")==0);
    puts("[GIT-NATIVE-PACKOUT] PASS actual upstream pack-objects to native index-pack roundtrip");return 0;
}
