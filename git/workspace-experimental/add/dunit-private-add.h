#ifndef GIT_DUNIT_PRIVATE_ADD_H
#define GIT_DUNIT_PRIVATE_ADD_H
struct cache_entry;
int dunit_private_add_requested(int argc,const char **argv);
int dunit_private_add(int argc,const char **argv);
/* Native caller owns the lock and publishes it only after this returns. */
int dunit_private_write_index_v2(int fd,struct cache_entry *const *entries,size_t nr);
#endif
