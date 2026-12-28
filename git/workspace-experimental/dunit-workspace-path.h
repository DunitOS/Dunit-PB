#ifndef DUNIT_GIT_PRIVATE_PATH_H
#define DUNIT_GIT_PRIVATE_PATH_H
#include "dunit-workspace-adapter.h"
#define DUNIT_WS_PREFIX "/.dunit-private-workspace"
#define DUNIT_WS_NATIVE_PATH_MAX 255u
#define DUNIT_WS_SCOPED_PATH_MAX (sizeof(DUNIT_WS_PREFIX)+DUNIT_WS_NATIVE_PATH_MAX+1u)
/* A caller-owned explicit namespace context for narrow Git integration. No
 * global cwd or ambient POSIX fallback. Native kernel policy is authoritative. */
struct dunit_ws_scope { char cwd[DUNIT_WS_NATIVE_PATH_MAX+1]; uint64_t cwd_inode, owner; int active; };
int dunit_ws_scope_start(struct dunit_ws_scope *scope);
/* Map virtual absolute or scope-relative syntax to validated native path.
 * allow_missing_final permits only a single absent terminal component; it
 * never suppresses access, type, traversal or kernel errors. */
int dunit_ws_scope_resolve(const struct dunit_ws_scope *scope, const char *path,
                           int allow_missing_final, char out[DUNIT_WS_NATIVE_PATH_MAX+1]);
int dunit_ws_scope_chdir(struct dunit_ws_scope *scope,const char *path);
int dunit_ws_scope_getcwd(const struct dunit_ws_scope *scope,char *out,size_t cap);
int dunit_ws_scope_realpath(const struct dunit_ws_scope *scope,const char *path,
                            int allow_missing_final,char *out,size_t cap);
int dunit_ws_scope_meta(const struct dunit_ws_scope *scope,const char *path,struct dunit_ws_meta *out);
int dunit_ws_scope_owner(const struct dunit_ws_scope *scope,const char *path);
/* Typed private-path operations. Creation mode is explicitly effective. No
 * call falls back to POSIX/VFS; full struct stat is deliberately absent. */
int dunit_ws_scope_access(const struct dunit_ws_scope *,const char *,unsigned);
int dunit_ws_scope_open(const struct dunit_ws_scope *,const char *,int,unsigned);
int dunit_ws_scope_mkdir(const struct dunit_ws_scope *,const char *,unsigned);
int dunit_ws_scope_chmod(const struct dunit_ws_scope *,const char *,unsigned);
int dunit_ws_scope_replace(const struct dunit_ws_scope *,const char *,const char *);
int dunit_ws_scope_publish(const struct dunit_ws_scope *,const char *,const char *);
int dunit_ws_scope_unlink(const struct dunit_ws_scope *,const char *);
int dunit_ws_scope_rmdir(const struct dunit_ws_scope *,const char *);
ssize_t dunit_ws_scope_list(const struct dunit_ws_scope *,const char *,struct dunit_ws_dirent *,size_t);
#endif
