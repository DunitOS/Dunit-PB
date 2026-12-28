#ifndef DUNIT_GIT_PRIVATE_WORKSPACE_ADAPTER_H
#define DUNIT_GIT_PRIVATE_WORKSPACE_ADAPTER_H
/* Explicit boot-local, private native workspace. No ambient POSIX interposition,
 * no uid/gid synthesis; all permissions remain kernel-checked. */
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define DUNIT_WS_REGULAR 1u
#define DUNIT_WS_DIRECTORY 2u

struct dunit_ws_meta {
    uint64_t inode;   /* actual workspace inode, root 0 */
    uint64_t owner;   /* opaque native boot-local lineage, NOT uid_t/gid_t */
    uint64_t size;
    uint16_t mode;    /* actual supported ordinary permission bits */
    uint16_t kind;
};

/* Paths are explicit relative native paths; empty is root only for metadata
 * and access. No traversal normalization, no ambient fallback. */
int dunit_ws_admit(void);
int dunit_ws_meta_path(const char *path, struct dunit_ws_meta *out);
int dunit_ws_meta_fd(int fd, struct dunit_ws_meta *out);
/* Returns 1 if actual metadata owner matches current lineage, 0 mismatch,
 * -1 for native/validation failure. Git's safety check must accept ONLY 1. */
int dunit_ws_owned_by_self(const char *path);
int dunit_ws_access(const char *path, unsigned mask);
int dunit_ws_mkdir(const char *path, unsigned effective_mode);
int dunit_ws_chmod(const char *path, unsigned mode);
/* effective_mode is a previously applied real policy, not an implicit umask. */
int dunit_ws_open(const char *path, int flags, unsigned effective_mode);
int dunit_ws_replace(const char *from, const char *to);
/* Atomic no-replace publication; EEXIST on existing destination, no stat+rename. */
int dunit_ws_publish(const char *from, const char *to);
int dunit_ws_unlink(const char *path);
int dunit_ws_rmdir(const char *path);
int dunit_ws_fchmod(int fd, unsigned mode);
/* Native complete snapshot: real inode/kind/name, no synthetic inode or
 * truncation. Caller owns the array; nonnegative count or -1. */
struct dunit_ws_dirent {
    uint64_t inode;
    uint16_t kind, name_len;
    char name[65]; /* exact 1..64 bytes followed by a local terminator */
};
ssize_t dunit_ws_list(const char *path, struct dunit_ws_dirent *entries, size_t capacity);
ssize_t dunit_ws_read_at(const char *path, void *bytes, size_t count, uint64_t offset);
ssize_t dunit_ws_write_at(const char *path, const void *bytes, size_t count, uint64_t offset);
#endif
