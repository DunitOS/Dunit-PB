#ifndef GIT_DUNIT_PRIVATE_FETCH_H
#define GIT_DUNIT_PRIVATE_FETCH_H
struct repository;
int dunit_private_fetch_worker(int argc,const char **argv);
int dunit_private_fetch_requested(void);
#endif
