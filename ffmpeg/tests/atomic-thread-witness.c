#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
static atomic_uint counter=0;
static void *worker(void *arg) { (void)arg; for(unsigned i=0;i<1000;i++) atomic_fetch_add_explicit(&counter,1,memory_order_relaxed); return 0; }
int main(void) { pthread_t a,b; if(pthread_create(&a,0,worker,0)||pthread_create(&b,0,worker,0))return 1; if(pthread_join(a,0)||pthread_join(b,0))return 2; unsigned n=atomic_load(&counter); if(n!=2000)return 3; puts("[FFMPEG-THREAD] native atomic 2000 PASS"); return 0; }
