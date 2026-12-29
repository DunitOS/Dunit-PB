#include "llvm/Demangle/Demangle.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
static void mark(const char *s) { (void)write(1,s,std::strlen(s)); }
int main() {
  mark("LLVM_PROBE_BEGIN\n");
  const char* names[] = {"_Z3fooi", "_ZN3Foo3barEv"};
  const char* expected[] = {"foo(int)", "Foo::bar()"};
  for (int i=0;i<2;++i) {
    mark("LLVM_PROBE_DEMANGLE_BEGIN\n");
    char* s = llvm::itaniumDemangle(names[i]);
    mark("LLVM_PROBE_DEMANGLE_RETURN\n");
    if (!s || std::strcmp(s,expected[i])) { std::free(s); return 1; }
    std::free(s);
  }
  if (llvm::itaniumDemangle("bad") != nullptr) return 2;
  mark("LLVM_PROBE_DEMANGLE_DONE\n");
  struct timespec begin{}, end{};
  if (clock_gettime(CLOCK_MONOTONIC, &begin) != 0) return 3;
  mark("LLVM_PROBE_CLOCK_DONE\n");
  int fd=open("/app/clang-support-probe",O_RDONLY);
  if (fd < 0) return 4;
  mark("LLVM_PROBE_OPEN_DONE\n");
  unsigned char header[4]{};
  const auto n=read(fd,header,sizeof header);
  if (close(fd)!=0 || n!=4 || std::memcmp(header,"\x7f""ELF",4)) return 5;
  if (clock_gettime(CLOCK_MONOTONIC,&end) != 0) return 6;
  if (end.tv_sec<begin.tv_sec || (end.tv_sec==begin.tv_sec && end.tv_nsec<begin.tv_nsec)) return 7;
  std::puts("LLVM_SUPPORT_PROBE_PASS demangle=3 open/read=4 clock=monotonic");
  return 0;
}
