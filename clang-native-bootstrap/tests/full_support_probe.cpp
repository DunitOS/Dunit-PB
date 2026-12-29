#include "llvm/ADT/StringRef.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/Support/Allocator.h"
#include "llvm/Support/ExponentialBackoff.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Mustache.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/SHA256.h"
#include "llvm/Support/StringSaver.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Demangle/Demangle.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main() {
  auto b=llvm::MemoryBuffer::getFile("/app/llvm-support-full");
  if (!b || (*b)->getBuffer().take_front(4) != llvm::StringRef("\x7f""ELF",4)) return 1;
  llvm::SHA256 sha; sha.update(llvm::StringRef("abc")); auto h=sha.final();
  const unsigned char known[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
  if(std::memcmp(h.data(),known,32)) return 2;
  auto j=llvm::json::parse("{\"name\":\"Dunit\",\"value\":1.23456789}");
  if (!j) { llvm::consumeError(j.takeError()); return 3; }
  llvm::BumpPtrAllocator alloc; llvm::StringSaver saver(alloc);
  llvm::mustache::MustacheContext ctx(alloc,saver);
  llvm::mustache::Template t("{{name}}/{{value}}",ctx);
  std::string out; llvm::raw_string_ostream os(out); t.render(*j,os);
  if(out!="Dunit/1.23457") return 4;
  if(llvm::sys::path::filename("/app/llvm-support-full")!="llvm-support-full") return 5;
  char *dem=llvm::itaniumDemangle("_Z3fooi");
  if(!dem || std::strcmp(dem,"foo(int)")) { std::free(dem);return 6; } std::free(dem);
  llvm::ExponentialBackoff expired(std::chrono::milliseconds(0));
  if(expired.waitForNextAttempt()) return 7;
  std::puts("LLVM_FULL_SUPPORT_PASS file=ELF sha256=abc mustache=Dunit/1.23457 path=1 demangle=1 backoff=expired");
  return 0;
}
