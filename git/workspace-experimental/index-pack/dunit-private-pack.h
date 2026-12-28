#ifndef GIT_DUNIT_PRIVATE_PACK_H
#define GIT_DUNIT_PRIVATE_PACK_H
struct repository;struct pack_idx_entry;struct pack_idx_option;
int dunit_private_index_pack_requested(int argc,const char **argv);
int dunit_private_index_pack(int argc,const char **argv);
const char *dunit_private_write_idx_fd(struct repository *,const char *,int fd,
    struct pack_idx_entry **,int,const struct pack_idx_option *,const unsigned char *);
#endif
