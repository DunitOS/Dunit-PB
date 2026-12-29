#include <span>
#include <cstdio>
int main() { int data[]={41,42}; std::span<int> s(data); std::printf("DUNIT_DRIVER_LINK_PLAN_PASS=%d\n",s[1]); return 0; }
