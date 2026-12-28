#define USE_THE_REPOSITORY_VARIABLE
#include "git-compat-util.h"
#include "repository.h"
#include "object-file.h"
#include "read-cache-ll.h"
#include "hex.h"
#include "refs.h"
#include "commit.h"
#include "ident.h"
#include "mem-pool.h"
#include "strbuf.h"
#include "utf8.h"
#include "dunit-private-init.h"
#include "dunit-private-commit.h"
#include "dunit-private-storage.h"
#define INDEX_MAX 4096u
int dunit_private_commit_requested(void){return dunit_private_workspace_requested(getenv("GIT_DIR"));}
static void reject_overrides(void){
    const char *const env[]={"GIT_WORK_TREE","GIT_COMMON_DIR","GIT_NAMESPACE","GIT_PREFIX","GIT_OBJECT_DIRECTORY","GIT_ALTERNATE_OBJECT_DIRECTORIES","GIT_INDEX_FILE","GIT_CONFIG","GIT_CONFIG_SYSTEM","GIT_CONFIG_PARAMETERS","GIT_CONFIG_COUNT","GIT_GRAFT_FILE","GIT_SHALLOW_FILE","GIT_REPLACE_REF_BASE","GIT_QUARANTINE_PATH","GIT_TEST_DEFAULT_HASH_ALGO",NULL};
    for(size_t i=0;env[i];i++)if(getenv(env[i]))die("private commit/log does not support %s",env[i]);
    const char *global=getenv("GIT_CONFIG_GLOBAL"),*nosystem=getenv("GIT_CONFIG_NOSYSTEM");
    if(!global||strcmp(global,"/dev/null")||!nosystem||strcmp(nosystem,"1"))die("private commit/log requires explicit GIT_CONFIG_GLOBAL=/dev/null and GIT_CONFIG_NOSYSTEM=1");
}
static void open_repo(struct dunit_ws_scope *s){
    reject_overrides();const char *gitdir=getenv("GIT_DIR");char native[DUNIT_WS_NATIVE_PATH_MAX+1];
    if(dunit_ws_scope_start(s)<0||dunit_ws_scope_resolve(s,gitdir,0,native)<0)die_errno("cannot open explicit private repository");
    char *slash=strchr(native,'/');
    if(!slash||strcmp(slash,"/.git")||slash==native)die("private commit/log requires a top-level native worktree .git path");
    *slash=0;if(dunit_ws_scope_chdir(s,native)<0||dunit_ws_scope_owner(s,".")!=1)die_errno("cannot enter owned private worktree");
    dunit_private_validate_repo_config(s);
    if(!the_repository->initialized)initialize_repository(the_repository);
    repo_set_hash_algo(the_repository,GIT_HASH_SHA1);
}
static char *head_branch(struct dunit_ws_scope *s){
    size_t n;unsigned char *head=dunit_private_read_bytes(s,".git/HEAD",1024,&n);
    if(n<17||head[n-1]!='\n'||memcmp(head,"ref: refs/heads/",16)||memchr(head,0,n))die("private repository requires symbolic HEAD");
    head[n-1]=0;const char *ref=(char*)head+5,*branch=(char*)head+16;
    if(check_refname_format(ref,0)<0||!*branch||strchr(branch,'/')||strlen(branch)>48)die("private profile requires a top-level branch name");
    char *out=xstrdup(branch);free(head);return out;
}
static void check_identity(const char *n,const char *e,const char *d){
    if(!n||!*n||!e||!*e||!d||d[0]!='@'||strlen(n)>128||strlen(e)>128||!is_utf8(n)||!is_utf8(e)||isspace((unsigned char)n[0])||isspace((unsigned char)n[strlen(n)-1]))die("explicit valid author/committer name, email and @timestamp +/-HHMM required");
    for(const unsigned char *p=(const unsigned char*)n;*p;p++)if(*p<32||*p==127||*p=='<'||*p=='>')die("invalid private identity name");
    const char *at=strchr(e,'@');if(!at||at==e||!at[1]||strchr(at+1,'@'))die("invalid private identity email");
    for(const unsigned char *p=(const unsigned char*)e;*p;p++)if(*p<=32||*p==127||*p=='<'||*p=='>')die("invalid private identity email");
    const char *p=d+1;while(isdigit((unsigned char)*p))p++;
    if(p==d+1||p-d>20||*p!=' '||strlen(p)!=6||(p[1]!='+'&&p[1]!='-'))die("private commit date must be explicit @timestamp +/-HHMM");
    for(int i=2;i<6;i++)if(!isdigit((unsigned char)p[i]))die("invalid private timezone");
    if((p[2]-'0')*10+p[3]-'0'>23||(p[4]-'0')*10+p[5]-'0'>59)die("invalid private timezone");
}
static char *explicit_ident(int author){
    const char *name=getenv(author?"GIT_AUTHOR_NAME":"GIT_COMMITTER_NAME"),*email=getenv(author?"GIT_AUTHOR_EMAIL":"GIT_COMMITTER_EMAIL"),*date=getenv(author?"GIT_AUTHOR_DATE":"GIT_COMMITTER_DATE");
    check_identity(name,email,date);
    return xstrdup(fmt_ident(name,email,author?WANT_AUTHOR_IDENT:WANT_COMMITTER_IDENT,date,IDENT_STRICT));
}
static void full_write(int fd,const void *data,size_t len){
    const unsigned char *p=data;size_t off=0;while(off<len){ssize_t n=write(fd,p+off,len-off);if(n<0&&errno==EINTR)continue;if(n<=0)die_errno("private ref write failed");off+=(size_t)n;}
}
static void publish_text(struct dunit_ws_scope *s,const char *path,const char *text){
    char lock[256];xsnprintf(lock,sizeof lock,"%s.lock",path);
    int fd=dunit_ws_scope_open(s,lock,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)die_errno("private text lock '%s'",lock);full_write(fd,text,strlen(text));if(close(fd)<0)die_errno("private text lock close");
    if(dunit_ws_scope_publish(s,lock,path)<0)die_errno("private text publish '%s'",path);
}
static void make_dir(struct dunit_ws_scope *s,const char *p){if(dunit_ws_scope_mkdir(s,p,0700)<0)die_errno("private reflog directory '%s'",p);}
int dunit_private_commit(int argc,const char **argv){
    if(argc!=3||strcmp(argv[1],"-m")||!argv[2][0]||strlen(argv[2])>512||!is_utf8(argv[2]))die("private root commit supports only -m <single-line UTF-8 message>");
    const char *message=argv[2];size_t msglen=strlen(message);
    if(isspace((unsigned char)message[0])||isspace((unsigned char)message[msglen-1]))die("private commit message must not have leading or trailing whitespace");
    for(const unsigned char *p=(const unsigned char*)message;*p;p++)if(*p<32||*p==127)die("private commit message must be one printable line");
    char *author=explicit_ident(1),*committer=explicit_ident(0);
    struct dunit_ws_scope scope;open_repo(&scope);char *branch=head_branch(&scope),ref[192],lock[200],logpath[200];
    xsnprintf(ref,sizeof ref,".git/refs/heads/%s",branch);xsnprintf(lock,sizeof lock,"%s.lock",ref);xsnprintf(logpath,sizeof logpath,".git/logs/refs/heads/%s",branch);
    if(!dunit_private_missing(&scope,ref)||!dunit_private_missing(&scope,lock)||!dunit_private_missing(&scope,".git/logs")||!dunit_private_missing(&scope,".git/index.lock"))die("private commit currently supports only an unborn branch with a completed initial index");
    size_t n;unsigned char *idx=dunit_private_read_bytes(&scope,".git/index",INDEX_MAX,&n);
    struct mem_pool pool;mem_pool_init(&pool,4096);struct cache_entry *entries[16];int nr=dunit_private_read_index_v2(idx,n,entries,&pool);free(idx);
    if(nr<=0)die("invalid private initial index");
    for(int i=0;i<nr;i++){size_t len;unsigned char *blob=dunit_private_read_object(&scope,&entries[i]->oid,OBJ_BLOB,&len);free(blob);}
    /* Hold the unborn ref's exclusive lock across actual object publication. */
    int fd=dunit_ws_scope_open(&scope,lock,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(fd<0)die_errno("cannot acquire private root ref lock");
    struct strbuf tree=STRBUF_INIT,body=STRBUF_INIT,msg=STRBUF_INIT,reflog=STRBUF_INIT;struct object_id tree_oid,commit_oid;
    dunit_private_build_tree(&tree,entries,(size_t)nr);dunit_private_publish_object(&scope,OBJ_TREE,tree.buf,tree.len,&tree_oid);
    strbuf_addf(&msg,"%s\n",message);dunit_private_build_root_commit(&body,msg.buf,msg.len,&tree_oid,author,committer);
    dunit_private_publish_object(&scope,OBJ_COMMIT,body.buf,body.len,&commit_oid);
    char hex[GIT_MAX_HEXSZ+1];oid_to_hex_r(hex,&commit_oid);
    strbuf_addf(&reflog,"%s %s %s\tcommit (initial): %s\n",oid_to_hex(null_oid(&hash_algos[GIT_HASH_SHA1])),hex,committer,message);
    make_dir(&scope,".git/logs");make_dir(&scope,".git/logs/refs");make_dir(&scope,".git/logs/refs/heads");
    publish_text(&scope,".git/logs/HEAD",reflog.buf);publish_text(&scope,logpath,reflog.buf);
    strbuf_reset(&body);strbuf_addf(&body,"%s\n",hex);full_write(fd,body.buf,body.len);if(close(fd)<0)die_errno("private root ref close");
    if(dunit_ws_scope_publish(&scope,lock,ref)<0)die_errno("private root ref publication");
    printf("[%s (root-commit) %.7s] %s\n",branch,hex,message);
    strbuf_release(&tree);strbuf_release(&body);strbuf_release(&msg);strbuf_release(&reflog);mem_pool_discard(&pool,0);free(author);free(committer);free(branch);return 0;
}
int dunit_private_log(int argc,const char **argv){
    if(argc!=3||strcmp(argv[1],"-1")||strcmp(argv[2],"--format=%H%n%s"))die("private log supports only -1 --format=%%H%%n%%s");
    struct dunit_ws_scope scope;open_repo(&scope);char *branch=head_branch(&scope),ref[192];xsnprintf(ref,sizeof ref,".git/refs/heads/%s",branch);free(branch);
    size_t n;unsigned char *hex=dunit_private_read_bytes(&scope,ref,41,&n);struct object_id oid,tree;
    if(n!=41||hex[40]!='\n'||get_oid_hex((char*)hex,&oid)<0)die("invalid private branch object ID");free(hex);
    unsigned char *body=dunit_private_read_object(&scope,&oid,OBJ_COMMIT,&n);
    if(n<47||memchr(body,0,n)||memcmp(body,"tree ",5)||body[45]!='\n'||get_oid_hex((char*)body+5,&tree)<0)die("invalid private root commit tree");
    const char *p=(char*)body+46,*eol=strchr(p,'\n');struct ident_split ident;
    if(!eol||strncmp(p,"author ",7)||split_ident_line(&ident,p+7,(size_t)(eol-p)-7)<0)die("invalid private root commit author");
    p=eol+1;eol=strchr(p,'\n');if(!eol||strncmp(p,"committer ",10)||split_ident_line(&ident,p+10,(size_t)(eol-p)-10)<0||eol[1]!='\n')die("invalid private root commit committer");
    size_t tree_len;unsigned char *tree_data=dunit_private_read_object(&scope,&tree,OBJ_TREE,&tree_len);free(tree_data);
    const char *subject;int subject_len=find_commit_subject((char*)body,&subject);if(subject_len<=0)die("invalid private commit subject");
    printf("%s\n%.*s\n",oid_to_hex(&oid),subject_len,subject);free(body);return 0;
}
