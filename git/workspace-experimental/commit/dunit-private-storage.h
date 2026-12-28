#ifndef GIT_DUNIT_PRIVATE_STORAGE_H
#define GIT_DUNIT_PRIVATE_STORAGE_H
#include "object.h"
#include "dunit-workspace-path.h"
int dunit_private_missing(struct dunit_ws_scope *,const char *);
unsigned char *dunit_private_read_bytes(struct dunit_ws_scope *,const char *,size_t,size_t *);
void dunit_private_publish_object(struct dunit_ws_scope *,enum object_type,const void *,size_t,struct object_id *);
unsigned char *dunit_private_read_object(struct dunit_ws_scope *,const struct object_id *,enum object_type,size_t *);
void dunit_private_validate_repo_config(struct dunit_ws_scope *);
#endif
