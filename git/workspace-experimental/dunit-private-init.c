/* Native, explicitly scoped storage backend for a NEW private repository.
 * Git's ordinary option parsing and refname checks are retained. The rest of
 * Git's repository path machinery is not redirected implicitly. */
#define USE_THE_REPOSITORY_VARIABLE
#include "git-compat-util.h"
#include "refs.h"
#include "strbuf.h"
#include "dunit-private-init.h"
#include "dunit-workspace-path.h"

int dunit_private_workspace_requested(const char *path)
{
    const size_t n = sizeof(DUNIT_WS_PREFIX)-1;
    return path && !strncmp(path,DUNIT_WS_PREFIX,n) && (!path[n]||path[n]=='/');
}
static void reject_overrides(void)
{
    static const char *const env[] = {
        "GIT_DIR", "GIT_COMMON_DIR", "GIT_WORK_TREE", "GIT_NAMESPACE", "GIT_PREFIX",
        "GIT_OBJECT_DIRECTORY", "GIT_INDEX_FILE", "GIT_GRAFT_FILE", "GIT_SHALLOW_FILE",
        "GIT_TEMPLATE_DIR", "GIT_CONFIG_SYSTEM", "GIT_CONFIG", "GIT_CONFIG_PARAMETERS", "GIT_CONFIG_COUNT",
        "GIT_DEFAULT_HASH", "GIT_DEFAULT_REF_FORMAT", "GIT_REF_STORAGE_FORMAT",
        "GIT_REFERENCE_BACKEND", "GIT_OBJECT_STORAGE_FORMAT", "GIT_DEFAULT_REF_STORAGE_FORMAT",
        "GIT_DEFAULT_OBJECT_STORAGE_FORMAT", "GIT_ALTERNATE_OBJECT_DIRECTORIES",
        "GIT_IMPLICIT_WORK_TREE", "GIT_QUARANTINE_PATH", NULL
    };
    for(size_t i=0;env[i];i++) if(getenv(env[i])) die("private workspace init does not support %s",env[i]);
    const char *global = getenv("GIT_CONFIG_GLOBAL");
    if(global && strcmp(global,"/dev/null"))die("private workspace init does not support GIT_CONFIG_GLOBAL overrides");
}
static void make_directory(const struct dunit_ws_scope *s,const char *p)
{
    if(dunit_ws_scope_mkdir(s,p,0700)<0) die_errno("cannot create private workspace directory '%s'",p);
}
static void write_new_file(const struct dunit_ws_scope *s,const char *name,const char *contents)
{
    struct strbuf lock=STRBUF_INIT;
    strbuf_addf(&lock,"%s.lock",name);
    int fd=dunit_ws_scope_open(s,lock.buf,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)die_errno("cannot acquire private workspace lock '%s'",lock.buf);
    size_t n=strlen(contents),done=0;
    while(done<n){
        ssize_t w=write(fd,contents+done,n-done);
        if(w<0&&errno==EINTR)continue;
        if(w<=0){if(!w)errno=EIO;die_errno("cannot write private workspace lock '%s'",lock.buf);}
        done+=(size_t)w;
    }
    if(close(fd)<0)die_errno("cannot close private workspace lock '%s'",lock.buf);
    if(dunit_ws_scope_publish(s,lock.buf,name)<0)die_errno("cannot publish private workspace file '%s'",name);
    strbuf_release(&lock);
}
int dunit_private_init(const char *path,int bare,int quiet,const char *branch,
                       const char *templates,const char *real_git_dir,
                       const char *object_format,const char *ref_format,
                       const char *storage_format,int shared)
{
    struct dunit_ws_scope scope;
    struct dunit_ws_meta existing;
    char normalized[DUNIT_WS_NATIVE_PATH_MAX+1],display[DUNIT_WS_SCOPED_PATH_MAX];
    struct strbuf ref=STRBUF_INIT,head=STRBUF_INIT,config=STRBUF_INIT;
    static const char *const directories[]={"objects","objects/info","objects/pack","refs","refs/heads","refs/tags",NULL};
    if(!templates||*templates||!branch||!*branch||real_git_dir||shared!=-1||
       (object_format&&strcmp(object_format,"sha1"))||
       (ref_format&&strcmp(ref_format,"files"))||
       (storage_format&&strcmp(storage_format,"files")))
        die("private workspace init requires --template= and an explicit --initial-branch; only new private SHA-1/files repositories are supported");
    reject_overrides();
    strbuf_addf(&ref,"refs/heads/%s",branch);
    /* Exactly the upstream create_reference_database branch validation. */
    if(check_refname_format(ref.buf,0)<0)die("invalid initial branch name: '%s'",branch);
    strbuf_addf(&head,"ref: %s\n",ref.buf);
    /* Native workspace regular files have no execute bits or symlinks. No
     * synthetic POSIX st_mode or symlink probe; these are explicit ABI facts. */
    bare=(bare==1);
    strbuf_addf(&config,"[core]\n\trepositoryformatversion = 0\n\tfilemode = false\n\tbare = %s\n",bare?"true":"false");
    if(!bare)strbuf_addstr(&config,"\tlogallrefupdates = true\n");
    strbuf_addstr(&config,"\tsymlinks = false\n");
    if(dunit_ws_scope_start(&scope)<0)die_errno("cannot admit private workspace");
    if(dunit_ws_scope_resolve(&scope,path,1,normalized)<0)die_errno("invalid private workspace target '%s'",path);
    if(!*normalized)die("private workspace root cannot be an init target");
    if(dunit_ws_scope_meta(&scope,path,&existing)<0){
        if(errno!=ENOENT)die_errno("cannot inspect private workspace target '%s'",path);
        make_directory(&scope,path);
    }else{
        if(bare)die("private bare init requires a new target directory");
        if(existing.kind!=DUNIT_WS_DIRECTORY||dunit_ws_scope_owner(&scope,path)!=1)
            die("private workspace target is not an owned directory");
    }
    if(dunit_ws_scope_chdir(&scope,path)<0)die_errno("cannot enter private workspace target '%s'",path);
    if(!bare){
        /* No reinit: mkdir must be exclusive, never overwrite .git. */
        make_directory(&scope,".git");
        if(dunit_ws_scope_chdir(&scope,".git")<0)die_errno("cannot enter private .git directory");
    }
    for(size_t i=0;directories[i];i++)make_directory(&scope,directories[i]);
    write_new_file(&scope,"config",config.buf);
    /* HEAD last: an incomplete failed bootstrap is not a discoverable repo. */
    write_new_file(&scope,"HEAD",head.buf);
    if(dunit_ws_scope_getcwd(&scope,display,sizeof display)<0)die_errno("cannot resolve initialized repository path");
    if(!quiet)printf("Initialized empty Git repository in %s/\n",display);
    strbuf_release(&ref);strbuf_release(&head);strbuf_release(&config);
    return 0;
}
