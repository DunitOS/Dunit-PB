#include <epoxy/egl.h>
#include <stdio.h>
int main(void) {
    if (epoxy_has_egl() || epoxy_has_egl()) return 1;
    puts("EPOXY_NO_PROVIDER_PASS");
    return 0;
}
