/* Native bounded ordinary archive acceptance. No extraction, disk archive,
 * untrusted paths, metadata application, external filters, or host tool. */
#include <archive.h>
#include <archive_entry.h>
#include <zlib.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOB_SIZE 131073u
#define CAPACITY (384u*1024u)
#define BLOCK 512u
#define MTIME 1700000000
#define FILES 3u
static const unsigned char message[]="hello archive\nDunit\n";
static const char *names[FILES]={"empty.txt","hello.txt","chunk.bin"};
static const size_t lengths[FILES]={0,sizeof(message)-1,BLOB_SIZE};
static const unsigned modes[FILES]={0644,0640,0600};
static unsigned char *blob;

static void fail(const char *what) {
    fprintf(stderr,"[ARCHIVE-WITNESS] FAIL %s\n",what);exit(1);
}
static void require(int ok,const char *what) {if(!ok)fail(what);}
static void ok(struct archive *a,int rc,const char *what) {
    if(rc!=ARCHIVE_OK){
        const char *err=archive_error_string(a);
        fprintf(stderr,"[ARCHIVE-WITNESS] FAIL %s rc=%d errno=%d detail=%s\n",what,rc,archive_errno(a),err?err:"(none)");
        exit(1);
    }
}
static const unsigned char *contents(unsigned entry) {
    return entry==0?(const unsigned char *)"":entry==1?message:blob;
}
static uint32_t fnv(const unsigned char *bytes,size_t n) {
    uint32_t h=2166136261u;
    for(size_t i=0;i<n;i++)h=(h^bytes[i])*16777619u;
    return h;
}
static void fill_blob(void) {
    uint32_t s=0x9e3779b9u;
    for(size_t i=0;i<BLOB_SIZE;i++){
        s^=s<<13;s^=s>>17;s^=s<<5;
        blob[i]=(unsigned char)((i%173u<83u)?(i*13u+i/173u):(s>>24));
    }
}
static size_t write_archive(unsigned char *out,int gzip) {
    struct archive *a=archive_write_new();
    require(a!=NULL,"write archive allocation");
    ok(a,archive_write_set_format_ustar(a),"upstream ustar writer");
    if(gzip){
        ok(a,archive_write_add_filter_gzip(a),"qualified in-process gzip writer");
        ok(a,archive_write_set_filter_option(a,"gzip","compression-level","6"),"gzip level");
        /* Legitimate deterministic gzip header: do not record a timestamp. */
        ok(a,archive_write_set_filter_option(a,"gzip","timestamp",NULL),"gzip timestamp option");
    }else ok(a,archive_write_add_filter_none(a),"plain writer");
    ok(a,archive_write_set_bytes_per_block(a,BLOCK),"tar block size");
    ok(a,archive_write_set_bytes_in_last_block(a,1),"no outer block padding");
    size_t used=0;
    ok(a,archive_write_open_memory(a,out,CAPACITY,&used),"open bounded memory writer");
    for(unsigned i=0;i<FILES;i++){
        struct archive_entry *e=archive_entry_new();
        require(e!=NULL,"entry allocation");
        archive_entry_set_pathname(e,names[i]);
        archive_entry_set_filetype(e,AE_IFREG);
        archive_entry_set_perm(e,modes[i]);
        archive_entry_set_size(e,(la_int64_t)lengths[i]);
        archive_entry_set_uid(e,1000+i);
        archive_entry_set_gid(e,100+i);
        archive_entry_set_mtime(e,MTIME+i,0);
        ok(a,archive_write_header(a,e),"write regular-file header");
        const unsigned char *data=contents(i);
        for(size_t offset=0;offset<lengths[i];){
            size_t left=lengths[i]-offset;
            size_t n=left>997u?997u:left;
            la_ssize_t got=archive_write_data(a,data+offset,n);
            require(got>0&&(size_t)got<=n,"bounded chunk write");
            offset+=(size_t)got;
        }
        ok(a,archive_write_finish_entry(a),"finish exact entry");
        archive_entry_free(e);
    }
    ok(a,archive_write_close(a),"close memory writer");
    ok(a,archive_write_free(a),"free memory writer");
    require(used>0&&used<=CAPACITY,"bounded archive size");
    return used;
}
static unsigned long octal_field(const unsigned char *p,size_t n) {
    unsigned long number=0;int seen=0,end=0;
    for(size_t i=0;i<n;i++){
        unsigned char c=p[i];
        if(c>='0'&&c<='7'&&!end){number=number*8u+(c-'0');seen=1;}
        else if(c==0||c==' '){if(seen)end=1;}
        else fail("independent ustar invalid octal field");
    }
    require(seen,"independent ustar empty numeric field");
    return number;
}
static void require_zero(const unsigned char *p,size_t length,const char *what) {
    for(size_t i=0;i<length;i++)if(p[i]!=0)fail(what);
}
/* Independent finite ustar record oracle, only for these three known benign
 * authored regular entries. It never interprets or extracts arbitrary files. */
static void raw_tar_oracle(const unsigned char *tar,size_t used) {
    size_t offset=0;
    for(unsigned i=0;i<FILES;i++){
        require(offset+BLOCK<=used,"independent tar header bound");
        const unsigned char *h=tar+offset;
        size_t namelen=strlen(names[i]);
        require(namelen<100&&!memcmp(h,names[i],namelen)&&h[namelen]==0,"independent tar pathname");
        require(!memcmp(h+257,"ustar\0",6)&&!memcmp(h+263,"00",2),"independent ustar magic/version");
        require(h[156]=='0'||h[156]==0,"independent type regular");
        require(octal_field(h+100,8)==modes[i]&&octal_field(h+108,8)==1000+i&&
                octal_field(h+116,8)==100+i&&octal_field(h+124,12)==lengths[i]&&
                octal_field(h+136,12)==MTIME+i,"independent metadata bytes");
        unsigned long sum=0;
        for(size_t j=0;j<BLOCK;j++)sum+=(j>=148&&j<156)?' ':h[j];
        require(sum==octal_field(h+148,8),"independent tar header checksum");
        offset+=BLOCK;
        size_t padding=(BLOCK-lengths[i]%BLOCK)%BLOCK;
        require(lengths[i]+padding<=used-offset,"independent data bound");
        require(!memcmp(tar+offset,contents(i),lengths[i]),"independent exact tar payload");
        require_zero(tar+offset+lengths[i],padding,"independent tar data zero padding");
        offset+=lengths[i]+padding;
    }
    require(used-offset==2u*BLOCK,"exact two ustar end blocks");
    require_zero(tar+offset,2u*BLOCK,"zero end blocks");
}
/* Independent qualified zlib decoder, not libarchive's own read path. */
static void gzip_oracle(const unsigned char *packed,size_t packed_size,const unsigned char *tar,size_t tar_size) {
    unsigned char *plain=malloc(CAPACITY);
    require(plain!=NULL,"independent gzip buffer");
    require(packed_size>=18&&packed[0]==0x1f&&packed[1]==0x8b&&packed[2]==8,"gzip stream header");
    require_zero(packed+4,4,"gzip deterministic no timestamp");
    z_stream z;memset(&z,0,sizeof(z));
    z.next_in=(Bytef *)packed;z.avail_in=(uInt)packed_size;
    z.next_out=plain;z.avail_out=CAPACITY;
    require(inflateInit2(&z,15+16)==Z_OK,"independent native zlib init");
    require(inflate(&z,Z_FINISH)==Z_STREAM_END,"independent gzip checksummed stream end");
    require(z.total_in==packed_size&&z.total_out==tar_size&&z.avail_in==0,"gzip exactly one stream and raw tar size");
    require(!memcmp(plain,tar,tar_size),"independent gzip exact raw ustar bytes");
    require(inflateEnd(&z)==Z_OK,"independent native zlib cleanup");
    free(plain);
}
static void read_archive(const unsigned char *data,size_t used,int gzip) {
    struct archive *a=archive_read_new();
    require(a!=NULL,"read archive allocation");
    ok(a,archive_read_support_filter_none(a),"enable ordinary uncompressed read");
    if(gzip)ok(a,archive_read_support_filter_gzip(a),"enable qualified in-process gzip read");
    ok(a,archive_read_support_format_tar(a),"enable known tar format");
    ok(a,archive_read_open_memory(a,data,used),"bounded memory reader");
    struct archive_entry *e=NULL;
    unsigned char scratch[733];
    for(unsigned i=0;i<FILES;i++){
        ok(a,archive_read_next_header(a,&e),"next known regular entry");
        require(e!=NULL&&!strcmp(archive_entry_pathname(e),names[i]),"exact read pathname");
        require(archive_entry_filetype(e)==AE_IFREG&&archive_entry_perm(e)==modes[i]&&
                archive_entry_size(e)==(la_int64_t)lengths[i]&&
                archive_entry_uid(e)==1000+i&&archive_entry_gid(e)==100+i&&
                archive_entry_mtime(e)==MTIME+i,"exact read metadata, not applied to disk");
        const unsigned char *want=contents(i);
        size_t offset=0;
        for(;;){
            la_ssize_t n=archive_read_data(a,scratch,sizeof(scratch));
            require(n>=0&&(size_t)n<=sizeof(scratch),"bounded read chunk");
            if(n==0)break;
            require((size_t)n<=lengths[i]-offset&&!memcmp(scratch,want+offset,(size_t)n),"exact libarchive read data");
            offset+=(size_t)n;
        }
        require(offset==lengths[i],"exact libarchive file length");
    }
    require(archive_read_next_header(a,&e)==ARCHIVE_EOF,"exact three entries and archive EOF");
    require(archive_filter_code(a,0)==(gzip?ARCHIVE_FILTER_GZIP:ARCHIVE_FILTER_NONE),"actual read filter");
    require((archive_format(a)&ARCHIVE_FORMAT_BASE_MASK)==ARCHIVE_FORMAT_TAR,"actual tar format");
    ok(a,archive_read_close(a),"close read memory");
    ok(a,archive_read_free(a),"free read memory");
}
int main(void) {
    require(archive_version_number()==3008012,"expected upstream native version");
    const char *zv=archive_zlib_version();
    require(zv&&!strcmp(zv,zlibVersion())&&!strcmp(zv,"1.4"),"exact qualified native zlib version");
    require(archive_bzlib_version()==NULL&&archive_liblzma_version()==NULL&&
            archive_liblz4_version()==NULL&&archive_libzstd_version()==NULL,"only intended external compression dependency");
    printf("[ARCHIVE-WITNESS] libarchive 3.8.12 with native zlib=%s; other external codecs absent\n",zv);
    fflush(stdout);
    blob=malloc(BLOB_SIZE);
    unsigned char *tar=malloc(CAPACITY),*packed=malloc(CAPACITY);
    require(blob&&tar&&packed,"bounded memory fixture allocations");
    fill_blob();
    size_t tar_n=write_archive(tar,0);
    raw_tar_oracle(tar,tar_n);read_archive(tar,tar_n,0);
    printf("[ARCHIVE-WITNESS] memory ustar exact %u regular entries, bytes=%zu archive=%zu blob-fnv=%08x tar-fnv=%08x; independent headers/checksums/padding and EOF OK\n",
           FILES,lengths[1]+lengths[2],tar_n,fnv(blob,BLOB_SIZE),fnv(tar,tar_n));
    fflush(stdout);
    size_t gzip_n=write_archive(packed,1);
    require(gzip_n<tar_n,"normal gzip compression");
    gzip_oracle(packed,gzip_n,tar,tar_n);read_archive(packed,gzip_n,1);
    printf("[ARCHIVE-WITNESS] memory gzip+ustar exact %u entries, packed=%zu gzip-fnv=%08x; independent native zlib exact raw tar and EOF OK\n",
           FILES,gzip_n,fnv(packed,gzip_n));
    free(packed);free(tar);free(blob);
    puts("[ARCHIVE-WITNESS] complete: no archive extracted or filesystem metadata applied");
    return 0;
}
