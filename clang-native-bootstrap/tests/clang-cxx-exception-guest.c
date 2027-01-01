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

/* The C wrapper alone is cross-bootstrapped. Both C++ translation units,
 * archive, static executable and exception runtime are exercised natively. */
static int job(const char *dir, char *const argv[], int expected) {
    char tmp[128];
    int n = snprintf(tmp, sizeof tmp, "TMPDIR=%s", dir);
    if (n < 0 || (size_t)n >= sizeof tmp) return 0;
    char *const env[] = {"PATH=/app:/system/bin", tmp, NULL};
    int status;
    pid_t pid, got;
    int err = posix_spawn(&pid, argv[0], NULL, NULL, argv, env);
    if (err) { fprintf(stderr, "spawn %s: %s\n", argv[0], strerror(err)); return 0; }
    do { got = waitpid(pid, &status, 0); } while (got < 0 && errno == EINTR);
    if (got != pid || !WIFEXITED(status) || WEXITSTATUS(status) != expected) {
        fprintf(stderr, "child %s expected exit %d (wait=%ld status=%d)\n", argv[0], expected, (long)got, got == pid ? status : -1);
        return 0;
    }
    return 1;
}
static int write_source(const char *path, const char *content) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return 0;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); return 0; }
    int ok = fputs(content, f) != EOF;
    return fclose(f) == 0 && ok;
}
static int elf_check(const char *path, unsigned type) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    Elf64_Ehdr h;
    int ok = fread(&h, 1, sizeof h, f) == sizeof h && !memcmp(h.e_ident, "\177ELF\002\001\001", 7)
        && h.e_ehsize == sizeof h && h.e_type == type && h.e_machine == EM_X86_64 && h.e_version == EV_CURRENT;
    if (ok && type == ET_REL) ok = !h.e_entry && h.e_shentsize == sizeof(Elf64_Shdr) && h.e_shnum > 0;
    if (ok && type == ET_EXEC) {
        ok = h.e_entry && h.e_phentsize == sizeof(Elf64_Phdr) && h.e_phnum && h.e_phnum <= 256
            && h.e_phoff <= 0x7fffffff && fseek(f, (long)h.e_phoff, SEEK_SET) == 0;
        int rx = 0, rw = 0, stack = 0, unwind = 0;
        for (unsigned i = 0; ok && i < h.e_phnum; ++i) {
            Elf64_Phdr ph;
            if (fread(&ph, 1, sizeof ph, f) != sizeof ph || ph.p_type == PT_DYNAMIC || ph.p_type == PT_INTERP ||
                (ph.p_type == PT_LOAD && (ph.p_flags & (PF_X | PF_W)) == (PF_X | PF_W))) { ok = 0; break; }
            if (ph.p_type == PT_LOAD && (ph.p_flags & PF_X)) rx = 1;
            if (ph.p_type == PT_LOAD && (ph.p_flags & PF_W)) rw = 1;
            if (ph.p_type == PT_GNU_STACK && !(ph.p_flags & PF_X)) stack = 1;
            if (ph.p_type == PT_GNU_EH_FRAME && ph.p_filesz > 0) unwind = 1;
        }
        ok = ok && rx && rw && stack && unwind;
    }
    return fclose(f) == 0 && ok;
}
static int compile(const char *dir, char *src, char *obj) {
    char *argv[] = {"/app/clang", "--driver-mode=g++", "--no-default-config", "--target=x86_64-unknown-dunit", "--sysroot=/clang-sdk", "-resource-dir=/clang-res", "-O0", "-std=c++20", "-fexceptions", "-c", src, "-o", obj, NULL};
    return job(dir, argv, 0) && elf_check(obj, ET_REL);
}
static int archive_check(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char magic[8];
    int ok = fread(magic, 1, 8, f) == 8 && !memcmp(magic, "!<arch>\n", 8);
    return fclose(f) == 0 && ok;
}
static int remove_file(const char *p) { return unlink(p) == 0 || errno == ENOENT; }

static const char library_source[] =
    "#include <stdexcept>\n"
    "struct Guard { int& n; ~Guard(){++n;} };\n"
    "extern \"C\" void checked_throw(int& n) { Guard g{n}; throw std::runtime_error(\"Dunit unwind\"); }\n";
static const char main_source[] =
    "#include <stdexcept>\n#include <cstring>\n#include <cstdio>\n"
    "extern \"C\" void checked_throw(int&);\n"
    "struct Guard { int& n; ~Guard(){++n;} };\n"
    "int main(){ int n=0; try { Guard g{n}; try { checked_throw(n); return 1; } "
    "catch(const std::runtime_error& e){ if(n!=1 || std::strcmp(e.what(),\"Dunit unwind\")) return 2; throw; } } "
    "catch(const std::runtime_error& e){ if(n!=2 || std::strcmp(e.what(),\"Dunit unwind\")) return 3; "
    "std::puts(\"DUNIT_NATIVE_CPP_EXCEPTION_PASS destructors=2 rethrow=ok\"); return 43; } "
    "catch(...){ return 4; } return 5; }\n";
int main(void) {
    char dir[64], libsrc[96], main_src[96], libobj[96], main_obj[96], archive[96], output[96];
    int n = snprintf(dir, sizeof dir, "/tmp/clang-exception-%ld", (long)getpid());
    if (n < 0 || (size_t)n >= sizeof dir || mkdir(dir, 0700)) return 1;
    snprintf(libsrc, sizeof libsrc, "%s/library.cpp", dir); snprintf(main_src, sizeof main_src, "%s/main.cpp", dir);
    snprintf(libobj, sizeof libobj, "%s/library.o", dir); snprintf(main_obj, sizeof main_obj, "%s/main.o", dir);
    snprintf(archive, sizeof archive, "%s/libthrow.a", dir); snprintf(output, sizeof output, "%s/output", dir);
    int ok = write_source(libsrc, library_source) && write_source(main_src, main_source)
        && compile(dir, libsrc, libobj) && compile(dir, main_src, main_obj);
    if (ok) {
        puts("DUNIT_CPP_EXCEPTION_TWO_OBJECTS_PASS");
        char *ar[] = {"/app/llvm-ar", "rcsD", archive, libobj, NULL};
        ok = job(dir, ar, 0) && archive_check(archive);
    }
    if (ok) {
        puts("DUNIT_CPP_EXCEPTION_NATIVE_ARCHIVE_PASS");
        char *link[] = {"/app/clang", "--driver-mode=g++", "--no-default-config", "--target=x86_64-unknown-dunit", "--sysroot=/clang-sdk", "-resource-dir=/clang-res", main_obj, archive, "-o", output, NULL};
        ok = job(dir, link, 0) && elf_check(output, ET_EXEC);
    }
    if (ok) {
        puts("DUNIT_CPP_EXCEPTION_STATIC_EH_FRAME_PASS");
        char *run[] = {output, NULL};
        ok = job(dir, run, 43);
    }
    int clean = remove_file(libsrc);
    clean = remove_file(main_src) && clean; clean = remove_file(libobj) && clean; clean = remove_file(main_obj) && clean;
    clean = remove_file(archive) && clean; clean = remove_file(output) && clean;
    if (!clean || rmdir(dir) || !ok) return 1;
    puts("DUNIT_CPP_EXCEPTION_GUEST_PASS exit=43 scratch=removed");
    return 0;
}
