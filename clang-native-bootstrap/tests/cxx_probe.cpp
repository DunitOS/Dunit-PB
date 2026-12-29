#include <bit>
#include <expected>
#include <cstdio>
constexpr int answer() { if consteval { return 19; } else { return 0; } }
static_assert(answer() == 19);
int main(){ std::expected<int,int> x(17); auto b=std::byteswap((unsigned short)0x1234); std::printf("CXX23 expected=%d byteswap=%04x\n", *x,b); return *x == 17 && b == 0x3412 ? 0 : 1; }
