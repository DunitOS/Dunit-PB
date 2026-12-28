#include <QtCore/QThread>
#include <QtCore/QtPlugin>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
int notepad_main(int argc,char **argv);
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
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
        std::printf("[NOTEPAD-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
int main(int argc,char **argv) {
    const pthread_t initial=pthread_self();
    if (!check_stack("before"))return 1;
    const int result=notepad_main(argc,argv);
    if(result || !pthread_equal(initial,pthread_self()) || !check_stack("after"))return 2;
    std::puts("[NOTEPAD-STRICT] original application returned successfully on initial pthread");
    return 0;
}
