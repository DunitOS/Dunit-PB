#define USE_THE_REPOSITORY_VARIABLE
#include "git-compat-util.h"
#include "repository.h"
#include "object-file.h"
#include "read-cache-ll.h"
#include "hex.h"
#include "refs.h"
#include "strbuf.h"
#include "compat/zlib-compat.h"
#include "dunit-private-init.h"
#include "dunit-private-add.h"
#include "dunit-workspace-path.h"
#define MAX_FILES 16u
#define MAX_BLOB (32u*1024u)
#define REGMODE 0100644u
struct input {char name[65];struct cache_entry *ce;unsigned char *bytes;size_t len;};
static const char private_config[]="[core]\n\trepositoryformatversion = 0\n\tfilemode = false\n\tbare = false\n\tlogallrefupdates = true\n\tsymlinks = false\n";
int dunit_private_add_requested(int argc,const char **argv){
    for(int i=1;i<argc;i++)if(dunit_private_workspace_requested(argv[i]))return 1;
    return 0;
}
static void reject_overrides(void){
    static const char *const env[]={"GIT_DIR","GIT_WORK_TREE","GIT_COMMON_DIR","GIT_NAMESPACE","GIT_PREFIX","GIT_OBJECT_DIRECTORY","GIT_ALTERNATE_OBJECT_DIRECTORIES","GIT_INDEX_FILE","GIT_CONFIG","GIT_CONFIG_SYSTEM","GIT_CONFIG_PARAMETERS","GIT_CONFIG_COUNT","GIT_ATTR_SOURCE","GIT_LITERAL_PATHSPECS","GIT_GLOB_PATHSPECS","GIT_NOGLOB_PATHSPECS","GIT_ICASE_PATHSPECS","GIT_TEST_DEFAULT_HASH_ALGO",NULL};
    for(size_t i=0;env[i];i++)if(getenv(env[i]))die("private workspace add does not support %s",env[i]);
    const char *global=getenv("GIT_CONFIG_GLOBAL"),*nosystem=getenv("GIT_CONFIG_NOSYSTEM");
    if(!global||strcmp(global,"/dev/null")||!nosystem||strcmp(nosystem,"1"))die("private workspace add requires explicit GIT_CONFIG_GLOBAL=/dev/null and GIT_CONFIG_NOSYSTEM=1 in this profile");
}
static int missing(struct dunit_ws_scope *s,const char *p){
    struct dunit_ws_meta m;
    if(dunit_ws_scope_meta(s,p,&m)==0)return 0;
    if(errno==ENOENT)return 1;
    die_errno("cannot inspect private path '%s'",p);
}
static unsigned char *read_bytes(struct dunit_ws_scope *s,const char *p,size_t max,size_t *len){
    int fd=dunit_ws_scope_open(s,p,O_RDONLY|O_CLOEXEC,0);
    struct dunit_ws_meta m,after;
    if(fd<0)die_errno("cannot open private file '%s'",p);
    if(dunit_ws_meta_fd(fd,&m)<0)die_errno("cannot inspect private file '%s'",p);
    if(m.kind!=DUNIT_WS_REGULAR||m.owner!=s->owner||m.size>max)die("unsupported private file kind, owner or size '%s'",p);
    *len=(size_t)m.size;unsigned char *out=xmalloc(*len+1);size_t off=0;
    while(off<*len){ssize_t n=read(fd,out+off,*len-off);if(n<0&&errno==EINTR)continue;if(n<=0)die("short private read '%s'",p);off+=(size_t)n;}
    unsigned char extra;ssize_t tail;do{tail=read(fd,&extra,1);}while(tail<0&&errno==EINTR);
    if(tail!=0||dunit_ws_meta_fd(fd,&after)<0||after.inode!=m.inode||after.owner!=m.owner||after.size!=m.size||after.mode!=m.mode)die("private file changed during read '%s'",p);
    if(close(fd)<0)die_errno("cannot close private file '%s'",p);out[*len]=0;return out;
}
static void validate_repository(struct dunit_ws_scope *s){
    size_t n;unsigned char *cfg=read_bytes(s,".git/config",4096,&n);
    if(n!=sizeof(private_config)-1||memcmp(cfg,private_config,n))die("private add requires the exact native init configuration; filters and alternate config are unsupported");free(cfg);
    unsigned char *head=read_bytes(s,".git/HEAD",1024,&n);
    if(n<17||head[n-1]!='\n'||memcmp(head,"ref: refs/heads/",16)||memchr(head,0,n))die("private add requires an ordinary symbolic HEAD");
    head[n-1]=0;if(check_refname_format((char*)head+5,0)<0)die("invalid private HEAD");free(head);
    if(!missing(s,".git/index")||!missing(s,".git/index.lock"))die("private add currently supports a new index only");
    if(!missing(s,".gitignore")||!missing(s,".gitattributes")||!missing(s,".git/info/exclude")||!missing(s,".git/info/attributes"))die("private add profile does not support ignore or attributes rules");
}
static int input_cmp(const void *a,const void *b){return strcmp(((const struct input*)a)->name,((const struct input*)b)->name);}
static void full_write(int fd,const void *buf,size_t len,const char *name){
    const unsigned char *p=buf;size_t off=0;
    while(off<len){ssize_t n=write(fd,p+off,len-off);if(n<0&&errno==EINTR)continue;if(n<=0)die_errno("cannot write private file '%s'",name);off+=(size_t)n;}
}
static void verify_existing_object(struct dunit_ws_scope *s,const char *p,const unsigned char *expected,size_t expected_len){
    size_t n;unsigned char *compressed=read_bytes(s,p,MAX_BLOB+4096,&n);unsigned char *actual=xmalloc(expected_len+1);
    uLongf actual_len=expected_len+1;uLong compressed_len=n;
    int rc=uncompress2(actual,&actual_len,compressed,&compressed_len);
    if(rc!=Z_OK||actual_len!=expected_len||compressed_len!=n||memcmp(actual,expected,expected_len))die("private object collision or malformed existing loose object '%s'",p);
    free(actual);free(compressed);
}
static void publish_blob(struct dunit_ws_scope *s,const struct input *in){
    char oid[GIT_MAX_HEXSZ+1],dir[32],path[96],lock[104],hdr[MAX_HEADER_LEN];
    oid_to_hex_r(oid,&in->ce->oid);
    xsnprintf(dir,sizeof dir,".git/objects/%.2s",oid);
    xsnprintf(path,sizeof path,"%s/%s",dir,oid+2);
    xsnprintf(lock,sizeof lock,"%s.lock",path);
    if(dunit_ws_scope_mkdir(s,dir,0700)<0){struct dunit_ws_meta m;if(errno!=EEXIST||dunit_ws_scope_meta(s,dir,&m)<0||m.kind!=DUNIT_WS_DIRECTORY||m.owner!=s->owner)die_errno("cannot create private object directory '%s'",dir);}
    int hlen=format_object_header(hdr,sizeof hdr,OBJ_BLOB,in->len);size_t raw_len=(size_t)hlen+in->len;
    unsigned char *raw=xmalloc(raw_len);memcpy(raw,hdr,(size_t)hlen);memcpy(raw+hlen,in->bytes,in->len);
    if(!missing(s,path)){verify_existing_object(s,path,raw,raw_len);free(raw);return;}
    uLongf compressed_len=compressBound(raw_len);unsigned char *compressed=xmalloc(compressed_len);
    if(compress2(compressed,&compressed_len,raw,raw_len,Z_BEST_SPEED)!=Z_OK)die("cannot compress private blob");
    int fd=dunit_ws_scope_open(s,lock,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
    if(fd<0)die_errno("cannot acquire private object lock '%s'",lock);
    full_write(fd,compressed,compressed_len,lock);
    if(close(fd)<0)die_errno("cannot close private object lock '%s'",lock);
    if(dunit_ws_scope_publish(s,lock,path)<0){
        if(errno!=EEXIST)die_errno("cannot publish private object '%s'",path);
        verify_existing_object(s,path,raw,raw_len);
        if(dunit_ws_scope_unlink(s,lock)<0)die_errno("cannot clean private object lock '%s'",lock);
    }
    free(compressed);free(raw);
}
int dunit_private_add(int argc,const char **argv){
    if(argc<3||strcmp(argv[1],"--")||argc-2>(int)MAX_FILES)die("private add supports only: git add -- <1..16 explicit top-level private file paths>");
    reject_overrides();
    struct dunit_ws_scope scope; if(dunit_ws_scope_start(&scope)<0)die_errno("cannot admit private workspace");
    struct input in[MAX_FILES]={0};size_t nr=(size_t)argc-2;char repo[DUNIT_WS_NATIVE_PATH_MAX+1]={0};
    for(size_t i=0;i<nr;i++){
        char r[DUNIT_WS_NATIVE_PATH_MAX+1],*leaf;
        if(!dunit_private_workspace_requested(argv[i+2])||dunit_ws_scope_resolve(&scope,argv[i+2],0,r)<0)die_errno("invalid explicit private add path '%s'",argv[i+2]);
        leaf=strrchr(r,'/');if(!leaf||!*++leaf)die("private add requires a file directly inside a new worktree");
        size_t parent_len=(size_t)(leaf-r)-1;
        /* This stage supports a single top-level worktree component. No nested
         * pathspecs, git metadata paths or option interpretation. */
        if(memchr(r,'/',parent_len)||!parent_len||!strcmp(leaf,".git")||!strcmp(leaf,".gitignore")||!strcmp(leaf,".gitattributes"))die("unsupported private add path '%s'",argv[i+2]);
        if(i==0){memcpy(repo,r,parent_len);repo[parent_len]=0;}else if(strlen(repo)!=parent_len||memcmp(repo,r,parent_len))die("private add requires files in one worktree");
        memcpy(in[i].name,leaf,strlen(leaf)+1);
    }
    qsort(in,nr,sizeof in[0],input_cmp);for(size_t i=1;i<nr;i++)if(!strcmp(in[i-1].name,in[i].name))die("duplicate private add path '%s'",in[i].name);
    if(dunit_ws_scope_chdir(&scope,repo)<0||dunit_ws_scope_owner(&scope,".")!=1)die_errno("cannot enter owned private worktree");
    validate_repository(&scope);
    if(!the_repository->initialized)initialize_repository(the_repository);
    repo_set_hash_algo(the_repository,GIT_HASH_SHA1);
    struct cache_entry *entries[MAX_FILES];
    for(size_t i=0;i<nr;i++){
        struct object_id oid;
        in[i].bytes=read_bytes(&scope,in[i].name,MAX_BLOB,&in[i].len);
        hash_object_file(&hash_algos[GIT_HASH_SHA1],in[i].bytes,in[i].len,OBJ_BLOB,&oid);
        in[i].ce=make_transient_cache_entry(REGMODE,&oid,in[i].name,0,NULL);
        if(!in[i].ce)die("invalid Git index entry '%s'",in[i].name);
        entries[i]=in[i].ce;
    }
    /* Exclusive new-index transaction; never replace an existing index. */
    int fd=dunit_ws_scope_open(&scope,".git/index.lock",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
    if(fd<0)die_errno("cannot acquire private index lock");
    for(size_t i=0;i<nr;i++)publish_blob(&scope,&in[i]);
    if(dunit_private_write_index_v2(fd,entries,nr)<0)die("cannot serialize private index");
    if(dunit_ws_scope_publish(&scope,".git/index.lock",".git/index")<0)die_errno("cannot publish private index");
    for(size_t i=0;i<nr;i++){discard_cache_entry(in[i].ce);free(in[i].bytes);}
    return 0;
}
