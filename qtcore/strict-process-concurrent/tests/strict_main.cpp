#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <pthread.h>
#include <cstdio>
#include <cstdint>

// One normal application-owned request in the executable, not the Qt library.
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
extern int qtcore_original_main(int,char **);
static bool check_stack(const char *phase)
{
    const auto version=getauxval(DUNIT_AT_STACK_VERSION);
    const auto base=getauxval(DUNIT_AT_STACK_BASE);
    const auto size=getauxval(DUNIT_AT_STACK_SIZE);
    const auto guard=getauxval(DUNIT_AT_STACK_GUARD);
    volatile unsigned char local = 0;
    const uintptr_t at = reinterpret_cast<uintptr_t>(&local);
    if (version!=DUNIT_MAIN_STACK_VERSION || !base || size!=DUNIT_MAIN_STACK_MAX || guard!=DUNIT_MAIN_STACK_PAGE || base%4096 || size%4096 || base+size<base || at<base || at>=base+size)
        return false;
    pthread_attr_t attr; void *address=nullptr; size_t length=0, guard_size=0;
    if (pthread_getattr_np(pthread_self(), &attr)!=0)
        return false;
    bool ok=(!pthread_attr_getstack(&attr,&address,&length) && !pthread_attr_getguardsize(&attr,&guard_size) && reinterpret_cast<uintptr_t>(address)==base && length==size && guard_size==guard);
    if (pthread_attr_destroy(&attr)!=0) return false;
    if (ok) {
        std::printf("[QTCORE-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
int main(int argc,char **argv)
{
    if (!check_stack("before")) { std::puts("[QTCORE-STRICT] FAIL before"); return 40; }
    const int result=qtcore_original_main(argc,argv);
    if (result!=0) return result;
    if (!check_stack("after")) { std::puts("[QTCORE-STRICT] FAIL after"); return 41; }
    return 0;
}
