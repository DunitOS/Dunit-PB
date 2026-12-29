#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/TargetParser/Triple.h"
#include <cstdio>
int main() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diag;
  const char *ir = "target triple = \"x86_64-unknown-dunit\"\n"
    "define i32 @answer(i32 %x) {\nentry:\n %a = add i32 %x, 17\n ret i32 %a\n}\n";
  auto m=llvm::parseAssemblyString(ir,diag,ctx);
  if(!m || llvm::verifyModule(*m,&llvm::errs())) return 1;
  llvm::Triple target(m->getTargetTriple());
  if(target.getArch()!=llvm::Triple::x86_64 || target.str()!="x86_64-unknown-dunit") return 2;
  auto *f=m->getFunction("answer");
  if(!f || f->arg_size()!=1 || f->size()!=1 || f->getEntryBlock().size()!=2) return 3;
  auto *op=llvm::dyn_cast<llvm::BinaryOperator>(&f->getEntryBlock().front());
  if(!op || op->getOpcode()!=llvm::Instruction::Add) return 4;
  auto *v=llvm::dyn_cast<llvm::ConstantInt>(op->getOperand(1));
  if(!v || v->getSExtValue()!=17) return 5;
  std::string out; llvm::raw_string_ostream s(out); m->print(s,nullptr);
  if(out.find("add i32 %x, 17")==std::string::npos) return 6;
  llvm::SMDiagnostic badDiag;
  auto bad=llvm::parseAssemblyString("define i32 @bad() { ret i32 }",badDiag,ctx);
  if(bad || badDiag.getMessage().empty()) return 7;
  std::puts("LLVM_IR_NATIVE_PASS parse=1 verify=1 target=x86_64-unknown-dunit add=17 print=1 invalid=refused");
  return 0;
}
