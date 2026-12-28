#ifndef GIT_DUNIT_PRIVATE_COMMIT_H
#define GIT_DUNIT_PRIVATE_COMMIT_H
struct cache_entry;struct mem_pool;struct strbuf;struct object_id;
int dunit_private_commit_requested(void);
int dunit_private_commit(int argc,const char **argv);
int dunit_private_log(int argc,const char **argv);
int dunit_private_read_index_v2(const unsigned char *,size_t,struct cache_entry **,struct mem_pool *);
void dunit_private_build_tree(struct strbuf *,struct cache_entry *const *,size_t);
void dunit_private_build_root_commit(struct strbuf *,const char *,size_t,const struct object_id *,const char *,const char *);
#endif
