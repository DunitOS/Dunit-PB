#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include "dunit-workspace-adapter.h"
#include <dunit/abi_query.h>
#include <dunit/workspace.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Test builds substitute a typed mock for marshaling only. Never invoke Dunit
 * syscall numbers directly on a non-Dunit host. */
#ifdef DUNIT_WS_TEST_MOCK
extern long dunit_ws_mock(long, unsigned long, unsigned long, unsigned long,
                         unsigned long, unsigned long, unsigned long);
#define WS_SYSCALL dunit_ws_mock
#else
#define WS_SYSCALL syscall
#endif
#define U(v) ((unsigned long)(uintptr_t)(v))
#define MAX_PATH 255u
#define MAX_LEAF 64u
#define MAX_IO (64u * 1024u)

static int reject(int error) { errno = error; return -1; }
static int checked_relative(const char *path, int root_ok, size_t *len)
{
    if (!path || !len) return reject(EINVAL);
    *len = strnlen(path, MAX_PATH + 1);
    if (*len > MAX_PATH) return reject(ENAMETOOLONG);
    if (*len == 0) return root_ok ? 0 : reject(EINVAL);
    if (path[0] == '/' || path[*len-1] == '/') return reject(EINVAL);
    size_t i = 0;
    while (i < *len) {
        size_t start = i;
        while (i < *len && path[i] != '/') ++i;
        size_t n = i-start;
        if (n == 0 || (n == 1 && path[start] == '.') ||
            (n == 2 && path[start] == '.' && path[start+1] == '.')) return reject(EINVAL);
        if (n > MAX_LEAF) return reject(ENAMETOOLONG);
        if (i < *len) ++i;
    }
    return 0;
}
static long ws(unsigned op, const char *path, int root_ok, unsigned long a,
               unsigned long b, unsigned long c)
{
    size_t len;
    if (checked_relative(path, root_ok, &len) < 0) return -1;
    return WS_SYSCALL(SYS_WORKSPACE_OP, U(op), U(path), U(len), a,b,c);
}
static int status(long rc) { if (rc < 0) return -1; return rc == 0 ? 0 : reject(EIO); }
static uint64_t from_le(const unsigned char *p, unsigned n)
{
    uint64_t value = 0;
    for (unsigned i=0;i<n;++i) value |= (uint64_t)p[i] << (8*i);
    return value;
}
static int parse_meta(const unsigned char raw[32], struct dunit_ws_meta *out, int root, int fd)
{
    struct dunit_ws_meta tmp = {
        .inode = from_le(raw,8), .owner = from_le(raw+8,8), .size = from_le(raw+16,8),
        .mode = (uint16_t)from_le(raw+24,2), .kind = (uint16_t)from_le(raw+26,2),
    };
    if (!tmp.owner || (tmp.mode & ~0777u) || ((tmp.mode >> 3) & 7) != (tmp.mode & 7) ||
        (tmp.kind != DUNIT_WS_REGULAR && tmp.kind != DUNIT_WS_DIRECTORY) ||
        (tmp.kind == DUNIT_WS_REGULAR && (tmp.mode & 0111u)) || from_le(raw+28,4) ||
        (root ? (tmp.inode != 0 || tmp.kind != DUNIT_WS_DIRECTORY || tmp.mode != 0700u) : tmp.inode == 0) ||
        (fd && tmp.kind != DUNIT_WS_REGULAR)) return reject(EIO);
    *out = tmp;
    return 0;
}
int dunit_ws_admit(void)
{
    return status(WS_SYSCALL(SYS_WORKSPACE_OP,U(DUNIT_WORKSPACE_ADMIT),0UL,0UL,0UL,0UL,0UL));
}
int dunit_ws_meta_path(const char *path, struct dunit_ws_meta *out)
{
    unsigned char raw[32] = {0};
    if (!out) return reject(EINVAL);
    if (status(ws(DUNIT_WORKSPACE_METADATA,path,1,U(raw),U(sizeof raw),1UL)) < 0) return -1;
    return parse_meta(raw,out,path[0] == '\0',0);
}
int dunit_ws_meta_fd(int fd, struct dunit_ws_meta *out)
{
    unsigned char raw[32] = {0};
    if (!out) return reject(EINVAL);
    if (fd < 0) return reject(EBADF);
    if (status(WS_SYSCALL(SYS_WORKSPACE_OP,U(DUNIT_WORKSPACE_METADATA_FD),U(fd),0UL,U(raw),U(sizeof raw),1UL)) < 0) return -1;
    return parse_meta(raw,out,0,1);
}
int dunit_ws_owned_by_self(const char *path)
{
    long principal = WS_SYSCALL(SYS_ABI_QUERY,U(DUNIT_ABI_QUERY_PROCESS_LINEAGE),
                                U(DUNIT_PROCESS_LINEAGE_VERSION_V1),0UL,0UL,0UL,0UL);
    struct dunit_ws_meta meta;
    if (principal < 0) return -1;
    if (principal == 0) return reject(EIO);
    if (dunit_ws_meta_path(path,&meta) < 0) return -1;
    return meta.owner == (uint64_t)principal;
}
int dunit_ws_access(const char *path, unsigned mask)
{
    if (mask & ~7u) return reject(EINVAL);
    return status(ws(DUNIT_WORKSPACE_ACCESS,path,1,U(mask),0UL,0UL));
}
int dunit_ws_mkdir(const char *path, unsigned mode)
{
    if (mode & ~0777u) return reject(EINVAL);
    return status(ws(DUNIT_WORKSPACE_CREATE_DIRECTORY,path,0,U(mode),0UL,0UL));
}
int dunit_ws_chmod(const char *path, unsigned mode)
{
    if (mode & ~0777u) return reject(EINVAL);
    return status(ws(DUNIT_WORKSPACE_CHANGE_MODE,path,0,U(mode),0UL,0UL));
}
int dunit_ws_open(const char *path, int flags, unsigned mode)
{
    unsigned native_flags;
    const int supported = O_ACCMODE | O_CREAT | O_TRUNC | O_APPEND | O_EXCL | O_CLOEXEC | O_NOFOLLOW;
    if (flags & ~supported) return reject(EOPNOTSUPP);
    switch (flags & O_ACCMODE) {
        case O_RDONLY: native_flags=1; break;
        case O_WRONLY: native_flags=2; break;
        case O_RDWR: native_flags=3; break;
        default: return reject(EINVAL);
    }
    if (flags & O_CREAT) {
        if (mode & ~0777u) return reject(EINVAL);
        native_flags |= 4;
    } else if (mode) return reject(EINVAL);
    if (flags & O_TRUNC) native_flags |= 8;
    if (flags & O_APPEND) native_flags |= 16;
    if (flags & O_EXCL) native_flags |= 32;
    if (flags & O_CLOEXEC) native_flags |= 128;
    /* Workspace only admits regular files/directories; symlink/device storage
     * is unsupported, so kernel lookup already enforces O_NOFOLLOW semantics. */
    long rc = ws(DUNIT_WORKSPACE_OPEN,path,0,U(native_flags),U(mode),0UL);
    if (rc < 0) return -1;
    if (rc > INT_MAX) return reject(EOVERFLOW); /* native FD table is bounded */
    return (int)rc;
}
static int move_file(unsigned op,const char *from,const char *to)
{
    size_t n;
    if (checked_relative(to,0,&n) < 0) return -1;
    return status(ws(op,from,0,U(to),U(n),0UL));
}
int dunit_ws_replace(const char *from, const char *to)
{
    return move_file(DUNIT_WORKSPACE_REPLACE_FILE,from,to);
}
int dunit_ws_publish(const char *from, const char *to)
{
#ifdef DUNIT_WORKSPACE_PUBLISH_FILE
    return move_file(DUNIT_WORKSPACE_PUBLISH_FILE,from,to);
#else
    (void)from; (void)to;
    return reject(EOPNOTSUPP);
#endif
}
int dunit_ws_unlink(const char *path)
{
    return status(ws(DUNIT_WORKSPACE_UNLINK_FILE,path,0,0UL,0UL,0UL));
}
int dunit_ws_rmdir(const char *path)
{
#ifdef DUNIT_WORKSPACE_REMOVE_DIRECTORY
    return status(ws(DUNIT_WORKSPACE_REMOVE_DIRECTORY,path,0,0UL,0UL,0UL));
#else
    (void)path; return reject(EOPNOTSUPP);
#endif
}
int dunit_ws_fchmod(int fd, unsigned mode)
{
#ifdef DUNIT_WORKSPACE_CHANGE_MODE_FD
    if (fd < 0) return reject(EBADF);
    if (mode & ~0777u) return reject(EINVAL);
    return status(WS_SYSCALL(SYS_WORKSPACE_OP,U(DUNIT_WORKSPACE_CHANGE_MODE_FD),U(fd),0UL,U(mode),0UL,0UL));
#else
    (void)fd; (void)mode; return reject(EOPNOTSUPP);
#endif
}
#ifdef DUNIT_WORKSPACE_LIST_DIRECTORY
static int valid_directory_entry(const unsigned char *p)
{
    uint64_t inode=from_le(p,8), kind=from_le(p+8,2), n=from_le(p+10,2);
    if (!inode || (kind!=DUNIT_WS_REGULAR && kind!=DUNIT_WS_DIRECTORY) ||
        n==0 || n>64 || from_le(p+12,4) || (n==1 && p[16]=='.') ||
        (n==2 && !memcmp(p+16,"..",2))) return 0;
    for (size_t i=0;i<64;i++) {
        if (i<n ? (p[16+i]==0 || p[16+i]=='/') : p[16+i]!=0) return 0;
    }
    return 1;
}
#endif
ssize_t dunit_ws_list(const char *path, struct dunit_ws_dirent *entries, size_t capacity)
{
#ifdef DUNIT_WORKSPACE_LIST_DIRECTORY
    if (!entries || capacity==0 || capacity>128) return reject(EINVAL);
    unsigned char *raw=calloc(capacity,80);
    if (!raw) return -1;
    long rc=ws(DUNIT_WORKSPACE_LIST_DIRECTORY,path,1,U(raw),U(capacity),1UL);
    if (rc<0) { int err=errno; free(raw); errno=err; return -1; }
    /* Validate entire snapshot before exposing any records to the caller. */
    if ((uint64_t)rc>capacity) { free(raw); return reject(EIO); }
    for (long i=0;i<rc;++i) {
        if (!valid_directory_entry(raw+80*i)) { free(raw); return reject(EIO); }
    }
    for (long i=0;i<rc;++i) {
        const unsigned char *p=raw+80*i;
        struct dunit_ws_dirent *e=&entries[i];
        memset(e,0,sizeof *e);
        e->inode=from_le(p,8); e->kind=(uint16_t)from_le(p+8,2);
        e->name_len=(uint16_t)from_le(p+10,2);
        memcpy(e->name,p+16,e->name_len);
    }
    free(raw);
    return (ssize_t)rc;
#else
    (void)path; (void)entries; (void)capacity; return reject(EOPNOTSUPP);
#endif
}
static ssize_t transfer(unsigned op,const char *path,const void *bytes,size_t count,uint64_t offset)
{
    if ((!bytes && count) || count > MAX_IO || offset > LONG_MAX) return reject(EINVAL);
    long rc=ws(op,path,0,U(bytes),U(count),U(offset));
    if (rc < 0) return -1;
    if ((uint64_t)rc > count) return reject(EIO);
    return (ssize_t)rc;
}
ssize_t dunit_ws_read_at(const char *p,void *b,size_t n,uint64_t off)
{ return transfer(DUNIT_WORKSPACE_READ_AT,p,b,n,off); }
ssize_t dunit_ws_write_at(const char *p,const void *b,size_t n,uint64_t off)
{ return transfer(DUNIT_WORKSPACE_WRITE_AT,p,b,n,off); }
