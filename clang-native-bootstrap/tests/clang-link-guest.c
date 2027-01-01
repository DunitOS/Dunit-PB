#define _POSIX_C_SOURCE 200809L
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <spawn.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int job(const char *dir, char *const av[], int *code) {
    char tmp[128]; int n=snprintf(tmp,sizeof tmp,"TMPDIR=%s",dir);
    if(n<0||(size_t)n>=sizeof tmp)return -1;
    char *const env[]={"PATH=/app:/system/bin",tmp,NULL};pid_t pid,got;int status;
    int err=posix_spawn(&pid,av[0],NULL,NULL,av,env);
    if(err){fprintf(stderr,"spawn %s: %s\n",av[0],strerror(err));return -1;}
    do{got=waitpid(pid,&status,0);}while(got<0&&errno==EINTR);
    if(got!=pid||!WIFEXITED(status))return -1;
    *code=WEXITSTATUS(status);return 0;
}
static int write_source(const char *path,const char *content){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return -1;
    FILE*f=fdopen(fd,"w");if(!f){close(fd);return -1;}
    int ok=fputs(content,f)!=EOF;return fclose(f)==0&&ok?0:-1;
}
static int elf_check(const char*path,unsigned type){
    FILE*f=fopen(path,"rb");if(!f)return 0;Elf64_Ehdr h;
    int ok=fread(&h,1,sizeof h,f)==sizeof h&&memcmp(h.e_ident,"\177ELF\002\001\001",7)==0&&h.e_ehsize==sizeof h&&h.e_type==type&&h.e_machine==EM_X86_64&&h.e_version==EV_CURRENT;
    if(ok&&type==ET_REL)ok=h.e_entry==0&&h.e_shentsize==sizeof(Elf64_Shdr)&&h.e_shnum>0;
    if(ok&&type==ET_EXEC){
      ok=h.e_entry!=0&&h.e_phentsize==sizeof(Elf64_Phdr)&&h.e_phnum>0&&h.e_phnum<=256&&h.e_phoff<=0x7fffffff&&fseek(f,(long)h.e_phoff,SEEK_SET)==0;
      int rx=0,rw=0,stack=0;
      for(unsigned i=0;ok&&i<h.e_phnum;++i){Elf64_Phdr p;if(fread(&p,1,sizeof p,f)!=sizeof p){ok=0;break;}if(p.p_type==PT_DYNAMIC||p.p_type==PT_INTERP||(p.p_type==PT_LOAD&&(p.p_flags&(PF_X|PF_W))==(PF_X|PF_W))){ok=0;break;}if(p.p_type==PT_LOAD&&(p.p_flags&PF_X))rx=1;if(p.p_type==PT_LOAD&&(p.p_flags&PF_W))rw=1;if(p.p_type==PT_GNU_STACK&&!(p.p_flags&PF_X))stack=1;}
      ok=ok&&rx&&rw&&stack;
    }
    return fclose(f)==0&&ok;
}
static int clang_compile(const char*dir,char*src,char*obj,int *code){
    char*av[]={"/app/clang","--no-default-config","--target=x86_64-unknown-dunit","-nostdinc","-ffreestanding","-fno-stack-protector","-O0","-c",src,"-o",obj,NULL};
    return job(dir,av,code);
}
static int clang_obj(const char*dir,char*src,char*obj){
    int code;
    if(clang_compile(dir,src,obj,&code))return 0;
    if(code||!elf_check(obj,ET_REL)){fprintf(stderr,"native clang object exit=%d or invalid ELF\n",code);return 0;}
    return 1;
}
static int write_lld_args(const char*path,const char*obj,const char*exe){
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return -1;FILE*f=fdopen(fd,"w");if(!f){close(fd);return -1;}
    int ok=fprintf(f,"-m elf_x86_64 -static --no-dynamic-linker --mmap-output-file --no-undefined --gc-sections --eh-frame-hdr -z separate-loadable-segments -z noexecstack -z relro -z now --sysroot=/clang-sdk -L/clang-sdk/lib -o \"%s\" /clang-sdk/lib/crt1.o /clang-sdk/lib/crti.o \"%s\" --start-group /clang-sdk/lib/libclang_rt.builtins-x86_64.a /clang-sdk/lib/libc.a --end-group /clang-sdk/lib/crtn.o\n",exe,obj)>=0;
    return fclose(f)==0&&ok?0:-1;
}
static int run_expected(const char*dir,char*exe,int expected){int code;char*av[]={exe,NULL};return elf_check(exe,ET_EXEC)&&!job(dir,av,&code)&&code==expected;}
static const char CSource[]="#if !defined(__clang__) || !defined(__DUNIT__) || !defined(__x86_64__)\n#error wrong compiler, driver, or target\n#endif\nstatic volatile unsigned char data[]={38u,3u};\nint main(void){return data[0]+data[1];}\n";
static const char Cpp20[]="#include <span>\n#if __cplusplus < 202002L\n#error wrong language mode\n#endif\nconsteval int twice(int n){return n*2;}\nstatic_assert(twice(21)==42);\nint main(){int a[]={19,42};std::span<int> s(a);return s[1];}\n";
static const char Cpp23[]="#include <expected>\n#if __cplusplus < 202100L\n#error wrong language mode\n#endif\nconstexpr int n(){if consteval{return 5;}else{return 73;}}\nstatic_assert(n()==5);\nint main(){std::expected<int,int> x(n());return x.value();}\n";
static int invoke_driver(const char*dir,char*src,char*exe,char*std){int code;char*av[]={"/app/clang","--driver-mode=g++","--no-default-config","--target=x86_64-unknown-dunit","--sysroot=/clang-sdk","-resource-dir=/clang-res","-fno-stack-protector","-O0",std,src,"-o",exe,NULL};return !job(dir,av,&code)&&code==0;}
static int remove_file(const char*path){return unlink(path)==0||errno==ENOENT;}
static const char CSource2[]="#if !defined(__clang__) || !defined(__DUNIT__) || !defined(__x86_64__)\n#error wrong compiler, driver, or target\n#endif\nstatic volatile unsigned char data[]={70u,3u};\nint main(void){return data[0]+data[1];}\n";
static const char CInvalid[]="int main( ;\n";
static int object_trials(const char*dir,char*src,char*obj){
    int code; struct stat st;
    if(write_source(src,CSource)||!clang_obj(dir,src,obj))return 0;
    puts("DUNIT_CLANG_NATIVE_FIRST_OBJECT_PASS");
    if(!remove_file(src)||!remove_file(obj))return 0;
    if(write_source(src,CSource2)||!clang_obj(dir,src,obj))return 0;
    puts("DUNIT_CLANG_NATIVE_SECOND_OBJECT_PASS");
    if(!remove_file(src)||!remove_file(obj))return 0;
    if(write_source(src,CInvalid)||clang_compile(dir,src,obj,&code)||code!=1||stat(obj,&st)==0||errno!=ENOENT)return 0;
    return 1;
}
static int c_driver(const char*dir,char*src,char*exe){
    int code;
    char*av[]={"/app/clang","--no-default-config","--target=x86_64-unknown-dunit","--sysroot=/clang-sdk","-nostdinc","-ffreestanding","-fno-stack-protector","-O0",src,"-o",exe,NULL};
    if(write_source(src,CSource)||job(dir,av,&code))return 0;
    if(code){fprintf(stderr,"native C driver exit=%d\n",code);return 0;}
    return run_expected(dir,exe,41);
}
static int header_trial(const char*dir,char*src,char*obj,char*exe,char*rsp,char*at){
    char a[96],b[96];snprintf(a,sizeof a,"%s/a.h",dir);snprintf(b,sizeof b,"%s/b.h",dir);
    int ok=!write_source(a,"#pragma once\nenum { a=19 };\n")&&!write_source(b,"#pragma once\nenum { b=22 };\n")&&!write_source(src,"#include \"a.h\"\n#include \"./a.h\"\n#include \"b.h\"\nint main(void){return a+b;}\n");
    if(ok){int code;char*av[]={"/app/ld.lld",at,NULL};ok=clang_obj(dir,src,obj)&&!write_lld_args(rsp,obj,exe)&&!job(dir,av,&code)&&!code&&run_expected(dir,exe,41);}
    int cleaned=remove_file(a);cleaned=remove_file(b)&&cleaned;return ok&&cleaned;
}
int main(int argc,char**argv){
    if(argc!=2||(strcmp(argv[1],"object")&&strcmp(argv[1],"lld")&&strcmp(argv[1],"driver")&&strcmp(argv[1],"c-driver")&&strcmp(argv[1],"headers"))){fputs("usage: clang-link-guest object|lld|c-driver|headers|driver\n",stderr);return 2;}
    int lld=strcmp(argv[1],"lld")==0;int object=strcmp(argv[1],"object")==0;int cdriver=strcmp(argv[1],"c-driver")==0;int headers=strcmp(argv[1],"headers")==0;char dir[48];int n=snprintf(dir,sizeof dir,"/tmp/clang-link-%ld",(long)getpid());if(n<=0||(size_t)n>=sizeof dir||mkdir(dir,0700))return 1;
    char src[96],obj[96],exe[96],rsp[96],at[100];snprintf(src,sizeof src,"%s/input.%s",dir,(lld||object||cdriver||headers)?"c":"cpp");snprintf(obj,sizeof obj,"%s/input object.o",dir);snprintf(exe,sizeof exe,"%s/output binary",dir);snprintf(rsp,sizeof rsp,"%s/link.rsp",dir);snprintf(at,sizeof at,"@%s",rsp);
    int ok=0;
    if(object){ok=object_trials(dir,src,obj);}
    else if(cdriver){ok=c_driver(dir,src,exe);}
    else if(headers){ok=header_trial(dir,src,obj,exe,rsp,at);}
    else if(lld){char*av[]={"/app/ld.lld",at,NULL};int code;ok=!write_source(src,CSource)&&clang_obj(dir,src,obj)&&!write_lld_args(rsp,obj,exe)&&!job(dir,av,&code)&&!code&&run_expected(dir,exe,41);}
    else{ok=!write_source(src,Cpp20)&&invoke_driver(dir,src,exe,"-std=c++20")&&run_expected(dir,exe,42);if(!remove_file(src)||!remove_file(exe))ok=0;if(ok)ok=!write_source(src,Cpp23)&&invoke_driver(dir,src,exe,"-std=c++23")&&run_expected(dir,exe,73);}
    int cleanup=remove_file(rsp);cleanup=remove_file(exe)&&cleanup;cleanup=remove_file(obj)&&cleanup;cleanup=remove_file(src)&&cleanup;if(!cleanup||rmdir(dir)||!ok)return 1;
    puts(cdriver?"DUNIT_NATIVE_CLANG_C_DRIVER_PASS exit=41":headers?"DUNIT_NATIVE_CLANG_DISTINCT_HEADERS_PASS exit=41":object?"DUNIT_NATIVE_CLANG_OBJECT_PASS valid=2 invalid=refused":lld?"DUNIT_NATIVE_LLD_PASS exit=41 response=explicit":"DUNIT_NATIVE_CLANG_CPP_PASS cxx20=42 cxx23=73");return 0;
}
