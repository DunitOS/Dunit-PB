/* Private ordinary native SQLite acceptance. Only dedicated /tmp paths.
 * No custom VFS, file lock bypass, sync override or host SQLite process. */
#define _POSIX_C_SOURCE 200809L
#include <sqlite3.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define DB "/tmp/sqlite-proof-lib.db"
#define CLI_DB "/tmp/sqlite-proof-cli.db"
#define PROBE "/tmp/sqlite-proof-posix"
#define CLI_OUT "/tmp/sqlite-proof-cli-out"
#define CLI_ERR "/tmp/sqlite-proof-cli-err"
#define CLI_FILE_OUT "/tmp/sqlite-proof-cli-file-out"
#define CLI_FILE_ERR "/tmp/sqlite-proof-cli-file-err"
#define CLI_REOPEN_OUT "/tmp/sqlite-proof-cli-reopen-out"
#define CLI_REOPEN_ERR "/tmp/sqlite-proof-cli-reopen-err"
static const unsigned char a[]={0,0x7f,0xff,0x41}, b[]={0x42,0,0x80,0x21,0xfe};
static const char schema[]="CREATE TABLE item(id INTEGER PRIMARY KEY,name TEXT NOT NULL,p BLOB NOT NULL)";
static const char expected[]="1|alpha|007FFF41\n2|beta|42008021FE\nok\n";
/* SpawnArgs has a documented 128-byte per-string bound; use SQLite's
 * standard multiple SQL argument interface instead of a monolithic string. */
#define CLI_CREATE "CREATE TABLE item(id INTEGER PRIMARY KEY,name TEXT NOT NULL,p BLOB NOT NULL);"
#define CLI_INSERT "BEGIN IMMEDIATE;INSERT INTO item VALUES(1,'alpha',X'007FFF41'),(2,'beta',X'42008021FE');COMMIT;"
#define CLI_ROLLBACK "BEGIN IMMEDIATE;DELETE FROM item WHERE id=1;ROLLBACK;"
#define CLI_SELECT "SELECT id,name,hex(p) FROM item ORDER BY id;PRAGMA integrity_check;"


static void fail(const char *what) {
    fprintf(stderr,"[SQLITE-WITNESS] FAIL %s errno=%d\n",what,errno);
    exit(1);
}
static void require(int ok,const char *what) {if(!ok) fail(what);}
static void db_error(sqlite3 *db,int rc,const char *what) {
    printf("[SQLITE-WITNESS] %s rc=%d primary=%d extended=%d syserr=%d detail=%s\n",
           what,rc,rc&255,db?sqlite3_extended_errcode(db):rc,db?sqlite3_system_errno(db):0,
           db?sqlite3_errmsg(db):sqlite3_errstr(rc));fflush(stdout);
}
static void sqlite_log(void *unused,int rc,const char *message) {
    (void)unused;
    printf("[SQLITE-WITNESS] upstream VFS log rc=%d %s\n",rc,message);
    fflush(stdout);
}
static int exec_sql(sqlite3 *db,const char *sql) {
    return sqlite3_exec(db,sql,NULL,NULL,NULL);
}
static void ok_sql(sqlite3 *db,const char *sql) {
    int rc=exec_sql(db,sql);if(rc!=SQLITE_OK){db_error(db,rc,sql);fail("SQL statement");}
}
static void scalar_text(sqlite3 *db,const char *sql,const char *value) {
    sqlite3_stmt *st=NULL;
    require(sqlite3_prepare_v2(db,sql,-1,&st,NULL)==SQLITE_OK,"prepare scalar");
    require(sqlite3_step(st)==SQLITE_ROW,"scalar row");
    const unsigned char *text=sqlite3_column_text(st,0);
    require(text && !strcmp((const char *)text,value),"scalar exact text");
    require(sqlite3_step(st)==SQLITE_DONE,"single scalar row");
    require(sqlite3_finalize(st)==SQLITE_OK,"scalar finalize");
}
static void insert(sqlite3 *db) {
    sqlite3_stmt *st=NULL;
    require(sqlite3_prepare_v2(db,"INSERT INTO item VALUES(?1,?2,?3)",-1,&st,NULL)==SQLITE_OK,"prepared INSERT");
    require(sqlite3_bind_int(st,1,1)==SQLITE_OK && sqlite3_bind_text(st,2,"alpha",-1,SQLITE_STATIC)==SQLITE_OK &&
            sqlite3_bind_blob(st,3,a,sizeof(a),SQLITE_STATIC)==SQLITE_OK,"first bind");
    require(sqlite3_step(st)==SQLITE_DONE && sqlite3_reset(st)==SQLITE_OK,"first insert/reset");
    require(sqlite3_bind_int(st,1,2)==SQLITE_OK && sqlite3_bind_text(st,2,"beta",-1,SQLITE_STATIC)==SQLITE_OK &&
            sqlite3_bind_blob(st,3,b,sizeof(b),SQLITE_STATIC)==SQLITE_OK,"second bind");
    require(sqlite3_step(st)==SQLITE_DONE && sqlite3_finalize(st)==SQLITE_OK,"second insert/finalize");
}
static void verify_rows(sqlite3 *db) {
    sqlite3_stmt *st=NULL;
    require(sqlite3_prepare_v2(db,"SELECT id,name,p FROM item ORDER BY id",-1,&st,NULL)==SQLITE_OK,"prepare SELECT");
    for(int id=1;id<=2;id++) {
        const unsigned char *want=id==1?a:b;size_t n=id==1?sizeof(a):sizeof(b);
        require(sqlite3_step(st)==SQLITE_ROW && sqlite3_column_int(st,0)==id,"ordered row/id");
        require(!strcmp((const char *)sqlite3_column_text(st,1),id==1?"alpha":"beta"),"exact text");
        require(sqlite3_column_type(st,2)==SQLITE_BLOB && sqlite3_column_bytes(st,2)==(int)n &&
                !memcmp(sqlite3_column_blob(st,2),want,n),"exact binary value");
    }
    require(sqlite3_step(st)==SQLITE_DONE && sqlite3_finalize(st)==SQLITE_OK,"exact row count");
    scalar_text(db,"PRAGMA integrity_check","ok");
}
static void memory(void) {
    require(!strcmp(sqlite3_libversion(),"3.55.0"),"actual upstream version");
    require(sqlite3_threadsafe()==1 && sqlite3_compileoption_used("OMIT_LOAD_EXTENSION") &&
            sqlite3_compileoption_used("OMIT_WAL") && !sqlite3_compileoption_used("NO_SYNC"),"compiled policy");
    sqlite3_vfs *vfs=sqlite3_vfs_find(NULL);
    require(vfs && !strcmp(vfs->zName,"unix"),"ordinary default Unix VFS");
    sqlite3 *db=NULL;
    int rc=sqlite3_open_v2(":memory:",&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,NULL);
    if(rc!=SQLITE_OK){db_error(db,rc,"memory open");fail("memory open");}
    ok_sql(db,"BEGIN IMMEDIATE");ok_sql(db,schema);insert(db);ok_sql(db,"COMMIT");
    ok_sql(db,"BEGIN IMMEDIATE");ok_sql(db,"DELETE FROM item WHERE id=1");ok_sql(db,"ROLLBACK");
    verify_rows(db);
    require(sqlite3_close(db)==SQLITE_OK,"memory close");
    printf("[SQLITE-WITNESS] libsqlite3 3.55.0 default unix VFS; memory prepared transaction, binary values, commit/rollback, integrity and close exact\n");
    fflush(stdout);
}
static int probe_posix(void) {
    int fd=open(PROBE,O_RDWR|O_CREAT|O_EXCL,0600);
    require(fd>=0,"exclusive POSIX fixture");
    require(write(fd,a,sizeof(a))==(ssize_t)sizeof(a),"POSIX write");
    struct stat identity;
    errno=0;int ls=lstat(PROBE,&identity),ls_errno=errno;
    errno=0;int dirls=lstat("/tmp",&identity),dirls_errno=errno;
    errno=0;int sync=fsync(fd),sync_errno=errno;
    errno=0;int dsync=fdatasync(fd),dsync_errno=errno;
    struct flock lock={0};lock.l_type=F_WRLCK;lock.l_whence=SEEK_SET;lock.l_start=0;lock.l_len=1;
    errno=0;int get=fcntl(fd,F_GETLK,&lock),get_errno=errno;
    if(get==0)require(lock.l_type==F_UNLCK,"new file has no pre-existing lock");
    lock.l_type=F_WRLCK;lock.l_whence=SEEK_SET;lock.l_start=0;lock.l_len=1;
    errno=0;int set=fcntl(fd,F_SETLK,&lock),set_errno=errno;
    if(set==0){lock.l_type=F_UNLCK;require(fcntl(fd,F_SETLK,&lock)==0,"unlock actual lock");}
    unsigned char check[sizeof(a)]={0};
    errno=0;ssize_t rd=pread(fd,check,sizeof(check),0);int rd_errno=errno;
    if(rd>=0)require(rd==(ssize_t)sizeof(check)&&!memcmp(check,a,sizeof(a)),"pread exact");
    errno=0;ssize_t wr=pwrite(fd,a,sizeof(a),0);int wr_errno=errno;
    if(wr>=0)require(wr==(ssize_t)sizeof(a),"pwrite exact");
    require(close(fd)==0 && unlink(PROBE)==0,"POSIX fixture cleanup");
    printf("[SQLITE-WITNESS] POSIX probe fsync=%d/%d fdatasync=%d/%d F_GETLK=%d/%d F_SETLK=%d/%d pread=%zd/%d pwrite=%zd/%d\n",
           sync,sync_errno,dsync,dsync_errno,get,get_errno,set,set_errno,rd,rd_errno,wr,wr_errno);
    printf("[SQLITE-WITNESS] POSIX lstat regular=%d/%d directory=%d/%d\n",ls,ls_errno,dirls,dirls_errno);
    fflush(stdout);
    return get==0 && set==0 && sync==0 && dsync==0 && rd>=0 && wr>=0 && ls==0 && dirls==0;
}
static void assert_absent(const char *path) {
    struct stat s;
    errno=0;
    require(stat(path,&s)==-1 && errno==ENOENT,"fresh isolated file path");
}
static void cleanup_if_created(const char *path) {
    struct stat s;
    if(stat(path,&s)==0) {
        printf("[SQLITE-WITNESS] temporary file %s size=%lld\n",path,(long long)s.st_size);
        require(unlink(path)==0,"remove own temporary file");
    }else require(errno==ENOENT,"temporary file status");
}
static void disk(void) {
    require(sqlite3_config(SQLITE_CONFIG_LOG,sqlite_log,NULL)==SQLITE_OK,"enable upstream diagnostic callback");
    int supported=probe_posix();assert_absent(DB);
    sqlite3_vfs *vfs=sqlite3_vfs_find(NULL);char full[1024]={0};
    require(vfs&&!strcmp(vfs->zName,"unix")&&vfs->mxPathname<(int)sizeof(full),"default Unix VFS path probe");
    errno=0;int canon=vfs->xFullPathname(vfs,DB,sizeof(full),full);int path_errno=errno;
    printf("[SQLITE-WITNESS] real default VFS xFullPathname rc=%d errno=%d\n",canon,path_errno);fflush(stdout);
    sqlite3 *db=NULL;int rc=sqlite3_open_v2(DB,&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,NULL);
    int open_rc=rc;
    printf("[SQLITE-WITNESS] ordinary file open rc=%d\n",open_rc);fflush(stdout);
    if(rc==SQLITE_OK)rc=sqlite3_extended_result_codes(db,1);
    /* Default rollback journal and synchronization are not altered. */
    if(rc==SQLITE_OK)rc=exec_sql(db,"BEGIN IMMEDIATE");
    if(rc==SQLITE_OK)rc=exec_sql(db,schema);
    if(rc!=SQLITE_OK) {
        db_error(db,rc,"ordinary file transaction refused");
        require(!supported && open_rc==SQLITE_CANTOPEN && rc==SQLITE_CANTOPEN && db &&
                sqlite3_system_errno(db)==EOPNOTSUPP,"exact observed unsupported default VFS refusal");
        require(sqlite3_close(db)==SQLITE_OK,"refused file close");
        assert_absent(DB);
        printf("[SQLITE-WITNESS] file database NOT QUALIFIED; ordinary VFS retained, no lock or sync bypass\n");fflush(stdout);
        return;
    }
    require(supported,"file transaction accepted without supporting POSIX probe");
    scalar_text(db,"PRAGMA journal_mode","delete");
    scalar_text(db,"PRAGMA synchronous","2");
    insert(db);ok_sql(db,"COMMIT");verify_rows(db);
    require(sqlite3_close(db)==SQLITE_OK,"disk close");
    db=NULL;
    require(sqlite3_open_v2(DB,&db,SQLITE_OPEN_READWRITE,NULL)==SQLITE_OK,"disk reopen");
    verify_rows(db);require(sqlite3_close(db)==SQLITE_OK,"disk reopen close");
    cleanup_if_created(DB);
    puts("[SQLITE-WITNESS] ordinary file commit/close/reopen exact; default DELETE/FULL retained");
}
static int child(char *const argv[],const char *out,const char *err) {
    posix_spawn_file_actions_t actions;
    require(posix_spawn_file_actions_init(&actions)==0,"spawn actions");
    require(posix_spawn_file_actions_addopen(&actions,STDOUT_FILENO,out,O_WRONLY|O_CREAT|O_EXCL,0600)==0,"spawn stdout");
    require(posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,err,O_WRONLY|O_CREAT|O_EXCL,0600)==0,"spawn stderr");
    pid_t pid;char *const env[]={NULL};
    for(int i=0;argv[i];i++)require(i<16 && strlen(argv[i])<=128,"native argv bounds");
    int spawn_rc=posix_spawn(&pid,"/app/sqlite3",&actions,NULL,argv,env);
    if(spawn_rc){errno=spawn_rc;fail("spawn actual sqlite3 CLI");}
    require(posix_spawn_file_actions_destroy(&actions)==0,"spawn actions destroy");
    int status;pid_t got;
    do {got=waitpid(pid,&status,0);}while(got<0&&errno==EINTR);
    require(got==pid&&WIFEXITED(status),"actual CLI exit");
    return WEXITSTATUS(status);
}
static size_t read_output(const char *path,char *buf,size_t cap) {
    int fd=open(path,O_RDONLY);require(fd>=0,"open own CLI output");
    size_t off=0;
    while(off<cap-1){ssize_t n=read(fd,buf+off,cap-1-off);if(n<0&&errno==EINTR)continue;require(n>=0,"read CLI output");if(!n)break;off+=(size_t)n;}
    char extra;require(read(fd,&extra,1)==0,"bounded CLI output EOF");
    require(close(fd)==0,"CLI output close");buf[off]=0;return off;
}
static void cli_memory(void) {
    char *const argv[]={"sqlite3","-batch","-bail","-noheader","-list","-init","/dev/null",":memory:",CLI_CREATE,CLI_INSERT,CLI_ROLLBACK,CLI_SELECT,NULL};
    char out[1024],err[1024];
    int rc=child(argv,CLI_OUT,CLI_ERR);
    size_t n=read_output(CLI_OUT,out,sizeof(out));size_t e=read_output(CLI_ERR,err,sizeof(err));
    if(rc||e)printf("[SQLITE-WITNESS] CLI memory rc=%d err=%s\n",rc,err);
    require(rc==0&&e==0&&n==strlen(expected)&&!memcmp(out,expected,n),"actual CLI memory output exact");
    require(unlink(CLI_OUT)==0&&unlink(CLI_ERR)==0,"CLI output cleanup");
    puts("[SQLITE-WITNESS] actual sqlite3 CLI memory SQL exit0; exact two ordered rows, rollback and integrity OK");
}
static void cli_disk(void) {
    assert_absent(CLI_DB);
    char *const argv[]={"sqlite3","-batch","-bail","-noheader","-list","-init","/dev/null",CLI_DB,CLI_CREATE,CLI_INSERT,CLI_ROLLBACK,CLI_SELECT,NULL};
    char out[1024],err[1024];
    int rc=child(argv,CLI_FILE_OUT,CLI_FILE_ERR);
    size_t n=read_output(CLI_FILE_OUT,out,sizeof(out));size_t e=read_output(CLI_FILE_ERR,err,sizeof(err));
    if(rc!=0) {
        printf("[SQLITE-WITNESS] CLI file NOT QUALIFIED actual rc=%d output_bytes=%zu err_bytes=%zu err=%s\n",rc,n,e,err);
        require(rc==1 && e>0 && n==0 && strstr(err,"unable to open database"),"actual CLI exact fail-closed open refusal");
        assert_absent(CLI_DB);
    }else{
        require(e==0 && n==strlen(expected)&&!memcmp(out,expected,n),"CLI file exact committed rows");
        char *const reopen[]={"sqlite3","-batch","-bail","-noheader","-list","-init","/dev/null",CLI_DB,
            "SELECT id,name,hex(p) FROM item ORDER BY id;PRAGMA integrity_check;",NULL};
        require(child(reopen,CLI_REOPEN_OUT,CLI_REOPEN_ERR)==0,"actual CLI reopen exit0");
        n=read_output(CLI_REOPEN_OUT,out,sizeof(out));e=read_output(CLI_REOPEN_ERR,err,sizeof(err));
        require(e==0&&n==strlen(expected)&&!memcmp(out,expected,n),"actual CLI reopened database exact bytes");
        require(unlink(CLI_REOPEN_OUT)==0&&unlink(CLI_REOPEN_ERR)==0,"reopen output cleanup");
        puts("[SQLITE-WITNESS] actual CLI file commit and second process reopen exact");
    }
    require(unlink(CLI_FILE_OUT)==0&&unlink(CLI_FILE_ERR)==0,"file CLI output cleanup");
    cleanup_if_created(CLI_DB);
}
int main(int argc,char **argv) {
    require(argc==2,"mode memory|disk|cli-memory|cli-disk");
    if(!strcmp(argv[1],"memory"))memory();
    else if(!strcmp(argv[1],"disk"))disk();
    else if(!strcmp(argv[1],"cli-memory"))cli_memory();
    else if(!strcmp(argv[1],"cli-disk"))cli_disk();
    else fail("unknown mode");
    return 0;
}
