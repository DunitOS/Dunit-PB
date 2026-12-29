#include <stdatomic.h>
#include <stdint.h>
#include <pthread.h>
#include <stdio.h>
typedef struct {uint64_t count;uint64_t inverse;} pair;
static _Atomic(pair) val;
static void* worker(void*unused){(void)unused;for(unsigned i=0;i<10000;i++){pair old=atomic_load(&val),next;do {next.count=old.count+1;next.inverse=~next.count;}while(!atomic_compare_exchange_weak(&val,&old,next));}return 0;}
int main(void){pair initial={0,~(uint64_t)0};atomic_store(&val,initial);pthread_t a,b;void*x=0,*y=0;if(pthread_create(&a,0,worker,0)||pthread_create(&b,0,worker,0)||pthread_join(a,&x)||pthread_join(b,&y)||x||y)return 1;pair final=atomic_load(&val);if(final.count!=20000||final.inverse!=~final.count)return 2;printf("NATIVE_ATOMIC128_PASS count=%llu lockfree=%d\n",(unsigned long long)final.count,atomic_is_lock_free(&val));return 0;}
