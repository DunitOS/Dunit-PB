/* Native, ordinary static calls to functions defined in this translation unit. */
#include <ffi.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if !defined(FFI_DUNIT_CALL_ONLY) || FFI_CLOSURES || defined(FFI_GO_CLOSURES) || defined(FFI_TRAMPOLINE_SIZE)
#error Expected the explicit qualified call-only headers
#endif
#define CHECK(expr) do { if (!(expr)) { printf("[FFI-CALL] FAIL line=%d\n", __LINE__); return 1; } } while (0)

static __attribute__((noinline)) int integer(int a, int b, int c) { return (a + b) * c; }
static __attribute__((noinline)) double real(double a, int b, double c) { return a * b + c; }
static __attribute__((noinline)) int many(int a,int b,int c,int d,int e,int f,int g,int h) { return a+b+c+d+e+f+g+h; }
struct Mixed { int64_t i; double x; };
static __attribute__((noinline)) struct Mixed mixed(struct Mixed v, int64_t add, double mult) { return (struct Mixed){v.i+add,v.x*mult}; }
struct Wide { int64_t a,b,c; };
static __attribute__((noinline)) struct Wide wide(struct Wide v, int64_t x) { return (struct Wide){v.a+x,v.b-x,v.c+2*x}; }
static __attribute__((noinline)) void store(int *out, int v) { *out = v; }

int main(void) {
    ffi_cif cif;
    CHECK(ffi_get_default_abi() == FFI_UNIX64);
    CHECK(strcmp(ffi_get_version(), "3.8.3") == 0);
    CHECK(ffi_get_version_number() == 30803);

    int a=-7,b=12,c=5;
    ffi_type *iv[] = {&ffi_type_sint,&ffi_type_sint,&ffi_type_sint};
    void *ia[] = {&a,&b,&c};
    ffi_sarg ir=0;
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,3,&ffi_type_sint,iv)==FFI_OK);
    for (unsigned i=0;i<64;i++) {
        a=(int)i-20;
        ffi_call(&cif,FFI_FN(integer),&ir,ia);
        CHECK(ir == integer(a,b,c));
    }
    double x=1.5,z=0.25,dr=0;
    b=7;
    ffi_type *dt[]={&ffi_type_double,&ffi_type_sint,&ffi_type_double};
    void *da[]={&x,&b,&z};
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,3,&ffi_type_double,dt)==FFI_OK);
    ffi_call(&cif,FFI_FN(real),&dr,da);
    CHECK(dr==10.75 && dr==real(x,b,z));
    int inputs[]={1,2,3,4,5,6,7,8};
    ffi_type *mt[8]; void *ma[8];
    for (unsigned i=0;i<8;i++) {mt[i]=&ffi_type_sint;ma[i]=&inputs[i];}
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,8,&ffi_type_sint,mt)==FFI_OK);
    ffi_call(&cif,FFI_FN(many),&ir,ma);
    CHECK(ir==36);
    puts("[FFI-CALL] integers64 mixed-double stack-args OK");

    ffi_type *mfields[]={&ffi_type_sint64,&ffi_type_double,NULL};
    ffi_type mtype={0,0,FFI_TYPE_STRUCT,mfields};
    size_t offsets[3];
    CHECK(ffi_get_struct_offsets(FFI_DEFAULT_ABI,&mtype,offsets)==FFI_OK);
    CHECK(offsets[0]==offsetof(struct Mixed,i) && offsets[1]==offsetof(struct Mixed,x));
    CHECK(mtype.size==sizeof(struct Mixed) && mtype.alignment==_Alignof(struct Mixed));
    struct Mixed m={-41,2.5}, mr={0};
    int64_t add=11; double mult=2.0;
    ffi_type *mst[]={&mtype,&ffi_type_sint64,&ffi_type_double};
    void *msa[]={&m,&add,&mult};
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,3,&mtype,mst)==FFI_OK);
    ffi_call(&cif,FFI_FN(mixed),&mr,msa);
    CHECK(mr.i==-30 && mr.x==5.0 && m.i==-41 && m.x==2.5);
    ffi_type *wfields[]={&ffi_type_sint64,&ffi_type_sint64,&ffi_type_sint64,NULL};
    ffi_type wtype={0,0,FFI_TYPE_STRUCT,wfields};
    CHECK(ffi_get_struct_offsets(FFI_DEFAULT_ABI,&wtype,offsets)==FFI_OK);
    CHECK(offsets[0]==offsetof(struct Wide,a) && offsets[1]==offsetof(struct Wide,b) && offsets[2]==offsetof(struct Wide,c));
    CHECK(wtype.size==sizeof(struct Wide) && wtype.alignment==_Alignof(struct Wide));
    struct Wide w={10,20,30},wr={0};
    ffi_type *wt[]={&wtype,&ffi_type_sint64};
    void *wa[]={&w,&add};
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,2,&wtype,wt)==FFI_OK);
    ffi_call(&cif,FFI_FN(wide),&wr,wa);
    CHECK(wr.a==21 && wr.b==9 && wr.c==52 && w.a==10 && w.b==20 && w.c==30 && wa[0]==&w && wa[1]==&add);
    puts("[FFI-CALL] mixed-struct wide-struct offsets value-copy OK");

    int value=0, input=17; int *out=&value;
    ffi_type *pt[]={&ffi_type_pointer,&ffi_type_sint};
    void *pa[]={&out,&input};
    CHECK(ffi_prep_cif(&cif,FFI_DEFAULT_ABI,2,&ffi_type_void,pt)==FFI_OK);
    ffi_call(&cif,FFI_FN(store),NULL,pa);
    CHECK(value==17);
    CHECK(ffi_prep_cif(&cif,FFI_WIN64,3,&ffi_type_sint,iv)==FFI_BAD_ABI);
    CHECK(ffi_get_struct_offsets(FFI_GNUW64,&wtype,offsets)==FFI_BAD_ABI);
    puts("[FFI-CALL] pointer void unsupported ABI refused OK");
    puts("[FFI-CALL] PASS");
    return 0;
}
