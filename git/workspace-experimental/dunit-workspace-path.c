#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include "dunit-workspace-path.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
static int fail(int e){errno=e;return -1;}
static int directory(const char *p){
    struct dunit_ws_meta m;
    if(dunit_ws_meta_path(p,&m)<0)return -1;
    if(m.kind!=DUNIT_WS_DIRECTORY)return fail(ENOTDIR);
    return dunit_ws_access(p,X_OK);
}
static int current(const struct dunit_ws_scope *s){
    struct dunit_ws_meta m;
    if(directory(s->cwd)<0 || dunit_ws_meta_path(s->cwd,&m)<0)return -1;
    if(m.inode!=s->cwd_inode||m.owner!=s->owner)return fail(ENOENT);
    return 0;
}
int dunit_ws_scope_start(struct dunit_ws_scope *s){
    if(!s)return fail(EINVAL);
    memset(s,0,sizeof *s);
    if(dunit_ws_admit()<0&&errno!=EEXIST)return -1;
    struct dunit_ws_meta m;
    if(directory("")<0||dunit_ws_meta_path("",&m)<0)return -1;
    int owned=dunit_ws_owned_by_self("");
    if(owned<0)return -1;
    if(!owned)return fail(EACCES);
    s->cwd_inode=m.inode;s->owner=m.owner;s->active=1;return 0;
}
int dunit_ws_scope_resolve(const struct dunit_ws_scope *s,const char *path,int missing,char out[DUNIT_WS_NATIVE_PATH_MAX+1]){
    char result[DUNIT_WS_NATIVE_PATH_MAX+1]; size_t used;
    if(!s||!s->active||!path||!*path||!out||(missing!=0&&missing!=1))return fail(EINVAL);
    if(strnlen(path,4097)>4096)return fail(ENAMETOOLONG);
    if(path[0]=='/'){
        size_t prefix=sizeof(DUNIT_WS_PREFIX)-1;
        if(strncmp(path,DUNIT_WS_PREFIX,prefix)||(path[prefix]&&path[prefix]!='/'))return fail(EXDEV);
        path+=prefix; result[0]='\0'; used=0;
    }else{
        if(current(s)<0)return -1;
        used=strnlen(s->cwd,sizeof s->cwd); if(used>=sizeof s->cwd)return fail(EINVAL);
        memcpy(result,s->cwd,used+1);
    }
    if(directory(result)<0)return -1;
    while(*path){
        if(*path=='/'){++path;continue;}
        const char *part=path; while(*path&&*path!='/')++path;
        size_t n=(size_t)(path-part);
        if(n>64)return fail(ENAMETOOLONG);
        if(directory(result)<0)return -1;
        if(n==1&&part[0]=='.')continue;
        if(n==2&&part[0]=='.'&&part[1]=='.'){
            if(!used)return fail(EACCES);
            while(used&&result[used-1]!='/')--used;
            if(used)--used;
            result[used]='\0';continue;
        }
        if(used+n+(used?1u:0u)>DUNIT_WS_NATIVE_PATH_MAX)return fail(ENAMETOOLONG);
        if(used)result[used++]='/';
        memcpy(result+used,part,n); used+=n;result[used]='\0';
        struct dunit_ws_meta m;
        if(dunit_ws_meta_path(result,&m)<0){if(errno!=ENOENT||!missing||*path)return -1;}
        else if(*path&&m.kind!=DUNIT_WS_DIRECTORY)return fail(ENOTDIR);
    }
    if(path[-1]=='/'&&directory(result)<0)return -1;
    memcpy(out,result,used+1);return 0;
}
int dunit_ws_scope_chdir(struct dunit_ws_scope *s,const char *p){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    struct dunit_ws_meta m;
    if(dunit_ws_scope_resolve(s,p,0,r)<0||directory(r)<0||dunit_ws_meta_path(r,&m)<0)return -1;
    if(m.owner!=s->owner)return fail(EACCES);
    memcpy(s->cwd,r,strlen(r)+1);s->cwd_inode=m.inode;return 0;
}
static int printable(const char *r,char *out,size_t cap){
    size_t n=strlen(r),prefix=sizeof(DUNIT_WS_PREFIX)-1,total=prefix+(n?1+n:0);
    if(!out)return fail(EINVAL);
    if(cap<=total)return fail(ERANGE);
    memcpy(out,DUNIT_WS_PREFIX,prefix);if(n){out[prefix]='/';memcpy(out+prefix+1,r,n);}out[total]='\0';return 0;
}
int dunit_ws_scope_getcwd(const struct dunit_ws_scope *s,char *out,size_t cap){
    if(!s||!s->active)return fail(EINVAL);
    if(current(s)<0)return -1;
    return printable(s->cwd,out,cap);
}
int dunit_ws_scope_realpath(const struct dunit_ws_scope *s,const char *p,int missing,char *out,size_t cap){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,missing,r)<0)return -1;
    return printable(r,out,cap);
}
int dunit_ws_scope_meta(const struct dunit_ws_scope *s,const char *p,struct dunit_ws_meta *out){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_meta_path(r,out);
}
int dunit_ws_scope_owner(const struct dunit_ws_scope *s,const char *p){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_owned_by_self(r);
}

int dunit_ws_scope_access(const struct dunit_ws_scope *s,const char *p,unsigned mask){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_access(r,mask);
}
int dunit_ws_scope_open(const struct dunit_ws_scope *s,const char *p,int flags,unsigned mode){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,!!(flags&O_CREAT),r)<0)return -1;
    return dunit_ws_open(r,flags,mode);
}
int dunit_ws_scope_mkdir(const struct dunit_ws_scope *s,const char *p,unsigned mode){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,1,r)<0)return -1;
    return dunit_ws_mkdir(r,mode);
}
int dunit_ws_scope_chmod(const struct dunit_ws_scope *s,const char *p,unsigned mode){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_chmod(r,mode);
}
static int move(const struct dunit_ws_scope *s,const char *src,const char *dst,int publish){
    char a[DUNIT_WS_NATIVE_PATH_MAX+1],b[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,src,0,a)<0||dunit_ws_scope_resolve(s,dst,1,b)<0)return -1;
    return publish?dunit_ws_publish(a,b):dunit_ws_replace(a,b);
}
int dunit_ws_scope_replace(const struct dunit_ws_scope *s,const char *src,const char *dst){return move(s,src,dst,0);}
int dunit_ws_scope_publish(const struct dunit_ws_scope *s,const char *src,const char *dst){return move(s,src,dst,1);}
int dunit_ws_scope_unlink(const struct dunit_ws_scope *s,const char *p){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_unlink(r);
}
int dunit_ws_scope_rmdir(const struct dunit_ws_scope *s,const char *p){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_rmdir(r);
}
ssize_t dunit_ws_scope_list(const struct dunit_ws_scope *s,const char *p,struct dunit_ws_dirent *entries,size_t cap){
    char r[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_resolve(s,p,0,r)<0)return -1;
    return dunit_ws_list(r,entries,cap);
}
