#ifndef GIT_DUNIT_PRIVATE_INIT_H
#define GIT_DUNIT_PRIVATE_INIT_H
int dunit_private_workspace_requested(const char *path);
int dunit_private_init(const char *path,int bare,int quiet,const char *initial_branch,
                       const char *template_dir,const char *real_git_dir,
                       const char *object_format,const char *ref_format,
                       const char *storage_format,int shared);
#endif
