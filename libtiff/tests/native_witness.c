/* Native benign generated TIFF still images; uncompressed and Deflate,
 * RGB/RGBA 8-bit, genuine guest file write, reopened read, scanline and strip. */
#define _POSIX_C_SOURCE 200809L
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <tiffio.h>
#include <zlib.h>
#define W 37u
#define H 23u
#define RPS 5u
#define PATH "/tmp/native-tiff-witness.tif"
#define SOFTWARE "Dunit native TIFF witness"
#define DESCRIPTION "Original generated RGB/RGBA test image"
static unsigned diagnostics=0;
static void req(int ok,const char *step){if(!ok){fprintf(stderr,"[TIFF-WITNESS] FAIL %s\n",step);exit(1);}}
static void diagnostic(const char *module,const char *fmt,va_list args){++diagnostics;fprintf(stderr,"[TIFF-WITNESS] DIAG %s: ",module?module:"");vfprintf(stderr,fmt,args);fputc('\n',stderr);}
static uint32_t fill(unsigned char *p,unsigned channels){uint32_t h=2166136261u;for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){unsigned char *v=p+(y*W+x)*channels;v[0]=(unsigned char)(13*x+7*y+19);v[1]=(unsigned char)(19*x+11*y+37);v[2]=(unsigned char)(3*x+29*y+71);if(channels==4)v[3]=(unsigned char)((x+y)%5==0?0:103+23*x+17*y);for(unsigned c=0;c<channels;++c)h=(h^v[c])*16777619u;}return h;}
static void write_image(const unsigned char *p,unsigned channels,uint16_t compression){
 TIFF *t=TIFFOpen(PATH,"w");req(t!=NULL,"open guest TIFF for writing");
 req(TIFFSetField(t,TIFFTAG_IMAGEWIDTH,W)&&TIFFSetField(t,TIFFTAG_IMAGELENGTH,H)&&
 TIFFSetField(t,TIFFTAG_BITSPERSAMPLE,8)&&TIFFSetField(t,TIFFTAG_SAMPLESPERPIXEL,channels)&&
 TIFFSetField(t,TIFFTAG_SAMPLEFORMAT,SAMPLEFORMAT_UINT)&&TIFFSetField(t,TIFFTAG_PHOTOMETRIC,PHOTOMETRIC_RGB)&&
 TIFFSetField(t,TIFFTAG_PLANARCONFIG,PLANARCONFIG_CONTIG)&&TIFFSetField(t,TIFFTAG_ORIENTATION,ORIENTATION_TOPLEFT)&&
 TIFFSetField(t,TIFFTAG_COMPRESSION,compression)&&TIFFSetField(t,TIFFTAG_ROWSPERSTRIP,RPS)&&
 TIFFSetField(t,TIFFTAG_RESOLUTIONUNIT,RESUNIT_INCH)&&TIFFSetField(t,TIFFTAG_XRESOLUTION,144.0)&&TIFFSetField(t,TIFFTAG_YRESOLUTION,96.0)&&
 TIFFSetField(t,TIFFTAG_SOFTWARE,SOFTWARE)&&TIFFSetField(t,TIFFTAG_IMAGEDESCRIPTION,DESCRIPTION),"write exact metadata");
 if(channels==4){uint16_t extra=EXTRASAMPLE_UNASSALPHA;req(TIFFSetField(t,TIFFTAG_EXTRASAMPLES,1,&extra),"set unassociated alpha");}
 if(compression==COMPRESSION_ADOBE_DEFLATE){req(TIFFSetField(t,TIFFTAG_PREDICTOR,PREDICTOR_HORIZONTAL)&&TIFFSetField(t,TIFFTAG_ZIPQUALITY,6),"Deflate horizontal predictor and level");}
 unsigned char row[W*4];size_t stride=W*channels;
 for(unsigned y=0;y<H;++y){memcpy(row,p+y*stride,stride);req(TIFFWriteScanline(t,row,y,0)==1,"write scanline");}
 req(TIFFFlush(t),"flush TIFF");TIFFClose(t);req(!diagnostics,"no write warnings or errors");
}
static void metadata(TIFF *t,unsigned channels,uint16_t compression){
 uint32_t width=0,height=0,rps=0;uint16_t depth=0,samples=0,sampleformat=0,photo=0,planar=0,orientation=0,codec=0,unit=0;float xres=0,yres=0;char *software=NULL,*desc=NULL;
 req(TIFFGetField(t,TIFFTAG_IMAGEWIDTH,&width)&&TIFFGetField(t,TIFFTAG_IMAGELENGTH,&height)&&
 TIFFGetField(t,TIFFTAG_BITSPERSAMPLE,&depth)&&TIFFGetField(t,TIFFTAG_SAMPLESPERPIXEL,&samples)&&
 TIFFGetField(t,TIFFTAG_SAMPLEFORMAT,&sampleformat)&&TIFFGetField(t,TIFFTAG_PHOTOMETRIC,&photo)&&
 TIFFGetField(t,TIFFTAG_PLANARCONFIG,&planar)&&TIFFGetField(t,TIFFTAG_ORIENTATION,&orientation)&&
 TIFFGetField(t,TIFFTAG_COMPRESSION,&codec)&&TIFFGetField(t,TIFFTAG_ROWSPERSTRIP,&rps)&&
 TIFFGetField(t,TIFFTAG_RESOLUTIONUNIT,&unit)&&TIFFGetField(t,TIFFTAG_XRESOLUTION,&xres)&&TIFFGetField(t,TIFFTAG_YRESOLUTION,&yres)&&
 TIFFGetField(t,TIFFTAG_SOFTWARE,&software)&&TIFFGetField(t,TIFFTAG_IMAGEDESCRIPTION,&desc),"reopen metadata fields");
 req(width==W&&height==H&&depth==8&&samples==channels&&sampleformat==SAMPLEFORMAT_UINT&&photo==PHOTOMETRIC_RGB&&planar==PLANARCONFIG_CONTIG&&orientation==ORIENTATION_TOPLEFT&&codec==compression&&rps==RPS&&unit==RESUNIT_INCH&&xres==144.0f&&yres==96.0f&&software&&!strcmp(software,SOFTWARE)&&desc&&!strcmp(desc,DESCRIPTION),"exact metadata values");
 if(channels==4){uint16_t extras=0,*types=NULL;req(TIFFGetField(t,TIFFTAG_EXTRASAMPLES,&extras,&types)&&extras==1&&types&&types[0]==EXTRASAMPLE_UNASSALPHA,"exact unassociated alpha tag");}
 if(compression==COMPRESSION_ADOBE_DEFLATE){uint16_t predictor=0;req(TIFFGetField(t,TIFFTAG_PREDICTOR,&predictor)&&predictor==PREDICTOR_HORIZONTAL,"exact predictor metadata");}
 req(TIFFScanlineSize(t)==(tmsize_t)(W*channels)&&TIFFNumberOfStrips(t)==(H+RPS-1)/RPS&&!TIFFIsTiled(t),"exact scanline and strip geometry");
}
static void read_image(const unsigned char *p,unsigned channels,uint16_t compression){
 TIFF *t=TIFFOpen(PATH,"rm");req(t!=NULL,"reopen guest TIFF non-mapped file");metadata(t,channels,compression);
 unsigned char row[W*4];size_t stride=W*channels;
 for(unsigned y=0;y<H;++y){req(TIFFReadScanline(t,row,y,0)==1&&!memcmp(row,p+y*stride,stride),"every decoded scanline byte exact");}
 req(TIFFLastDirectory(t),"single image directory");TIFFClose(t);
 t=TIFFOpen(PATH,"rm");req(t!=NULL,"reopen TIFF strip path");metadata(t,channels,compression);
 unsigned char strip[W*4*RPS];unsigned k=0;
 for(unsigned y=0;y<H;y+=RPS,++k){size_t bytes=(H-y<RPS?H-y:RPS)*stride;req(TIFFReadEncodedStrip(t,k,strip,(tmsize_t)bytes)==(tmsize_t)bytes&&!memcmp(strip,p+y*stride,bytes),"every decoded strip byte exact");}
 TIFFClose(t);req(!diagnostics,"no read warnings or errors");
}
static long test(unsigned channels,uint16_t compression){size_t count=W*H*channels;unsigned char *p=malloc(count);req(p!=NULL,"pixel allocation");uint32_t digest=fill(p,channels);write_image(p,channels,compression);read_image(p,channels,compression);FILE *f=fopen(PATH,"rb");req(f!=NULL&&!fseek(f,0,SEEK_END),"stat generated TIFF bytes");long size=ftell(f);req(size>0&&!fclose(f)&&!remove(PATH),"close and remove generated TIFF");printf("[TIFF-WITNESS] %s %s 37x23 exact %zu pixel bytes FNV=%08x TIFF=%ld bytes; tags & scanlines/strips equal\n",channels==3?"RGB":"RGBA",compression==COMPRESSION_NONE?"none":"deflate",count,digest,size);free(p);return size;}
int main(void){
 TIFFSetWarningHandler(diagnostic);TIFFSetErrorHandler(diagnostic);req(strstr(TIFFGetVersion(),"Version 4.7.2")!=NULL&&!strcmp(zlibVersion(),"1.4"),"linked versions");req(TIFFIsCODECConfigured(COMPRESSION_NONE)&&TIFFIsCODECConfigured(COMPRESSION_ADOBE_DEFLATE),"actual native codec availability");
 puts("[TIFF-WITNESS] libtiff 4.7.2 + zlib 1.4 native");
 for(unsigned channels=3;channels<=4;++channels){long plain=test(channels,COMPRESSION_NONE),zip=test(channels,COMPRESSION_ADOBE_DEFLATE);req(zip<plain,"Deflate smaller on this generated pattern");}
 puts("[TIFF-WITNESS] native exact TIFF uncompressed/Deflate RGB/RGBA file roundtrip complete");return 0;
}
