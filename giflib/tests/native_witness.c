/* Native benign generated GIF89 indexed still image: 8-color palette, exact
 * indices, selected transparency metadata, memory/file and interlace paths. */
#define _POSIX_C_SOURCE 200809L
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gif_lib.h>
#define W 41
#define H 27
#define N (W*H)
#define CAP 8192u
static const GifColorType colors[8]={{11,27,83},{190,27,41},{7,213,50},{63,89,222},{255,240,153},{193,13,157},{39,170,182},{244,245,233}};
struct memory { unsigned char data[CAP]; size_t size,position; };
static void req(int ok,const char *step){if(!ok){fprintf(stderr,"[GIF-WITNESS] FAIL %s\n",step);exit(1);}}
static uint32_t hash_byte(uint32_t h,unsigned char v){return (h^v)*16777619u;}
static void fill(GifPixelType *pixels){for(int y=0;y<H;++y)for(int x=0;x<W;++x)pixels[y*W+x]=(GifPixelType)((x/3+y/2+x*y)%8);}
static int output(GifFileType *g,const GifByteType *data,int n){struct memory *m=g->UserData;if(!m||n<0||(size_t)n>CAP-m->size)return 0;memcpy(m->data+m->size,data,(size_t)n);m->size+=(size_t)n;return n;}
static int input(GifFileType *g,GifByteType *data,int n){struct memory *m=g->UserData;if(!m||n<0||m->position>m->size)return 0;size_t len=(size_t)n;if(len>m->size-m->position)len=m->size-m->position;memcpy(data,m->data+m->position,len);m->position+=len;return (int)len;}
static void encode(GifFileType *g,GifPixelType *pixels,int interlace){
 req(g!=NULL,"open encoder");ColorMapObject *map=GifMakeMapObject(8,colors);req(map!=NULL,"original palette object");
 EGifSetGifVersion(g,true);req(EGifPutScreenDesc(g,W,H,3,0,map)==GIF_OK,"screen descriptor");GifFreeMapObject(map);
 GraphicsControlBlock ctl={DISPOSE_DO_NOT,false,17,5};GifByteType ext[4];req(EGifGCBToExtension(&ctl,ext)==sizeof(ext),"graphic control encoding");req(EGifPutExtension(g,GRAPHICS_EXT_FUNC_CODE,sizeof(ext),ext)==GIF_OK,"write graphic control extension");
 req(EGifPutImageDesc(g,0,0,W,H,interlace!=0,NULL)==GIF_OK,"image descriptor");
 if(!interlace){for(int y=0;y<H;++y)req(EGifPutLine(g,pixels+y*W,W)==GIF_OK,"normal encoded rows");}
 else {static const int start[]={0,4,2,1},step[]={8,8,4,2};for(int pass=0;pass<4;++pass)for(int y=start[pass];y<H;y+=step[pass])req(EGifPutLine(g,pixels+y*W,W)==GIF_OK,"interlaced encoded rows");}
 int err=0;req(EGifCloseFile(g,&err)==GIF_OK,"close encoder");
}
static void decode(GifFileType *g,const GifPixelType *pixels,int interlace,uint32_t *index_digest,uint32_t *rgb_digest,unsigned *transparent){
 req(g!=NULL,"open decoder");req(DGifSlurp(g)==GIF_OK,"decode full generated image");
 req(g->SWidth==W&&g->SHeight==H&&g->SBackGroundColor==0&&g->ImageCount==1&&g->SColorMap&&g->SColorMap->ColorCount==8&&g->SColorMap->BitsPerPixel==3,"logical screen dimensions and palette");
 for(int i=0;i<8;++i){const GifColorType c=g->SColorMap->Colors[i];req(c.Red==colors[i].Red&&c.Green==colors[i].Green&&c.Blue==colors[i].Blue,"all global palette bytes exact");}
 const SavedImage *s=g->SavedImages;req(s->ImageDesc.Width==W&&s->ImageDesc.Height==H&&s->ImageDesc.Left==0&&s->ImageDesc.Top==0&&s->ImageDesc.Interlace==(interlace!=0)&&!s->ImageDesc.ColorMap&&s->RasterBits,"image descriptor and raster");
 GraphicsControlBlock ctl;req(DGifSavedExtensionToGCB(g,0,&ctl)==GIF_OK&&ctl.DelayTime==17&&ctl.DisposalMode==DISPOSE_DO_NOT&&!ctl.UserInputFlag&&ctl.TransparentColor==5,"exact transparency and graphics control metadata");
 *index_digest=*rgb_digest=2166136261u;*transparent=0;
 for(int i=0;i<N;++i){unsigned idx=s->RasterBits[i];req(idx==pixels[i]&&idx<8,"every decoded pixel index exact");*index_digest=hash_byte(*index_digest,(unsigned char)idx);const GifColorType c=g->SColorMap->Colors[idx];*rgb_digest=hash_byte(hash_byte(hash_byte(*rgb_digest,c.Red),c.Green),c.Blue);if(idx==5)++*transparent;}
 int err=0;req(DGifCloseFile(g,&err)==GIF_OK,"close decoder");
}
static void test(int interlace,const char *name){
 GifPixelType pixels[N],check[N];fill(pixels);memcpy(check,pixels,N);struct memory m={0};int err=0;encode(EGifOpen(&m,output,&err),pixels,interlace);
 req(m.size>13&&!memcmp(m.data,"GIF89a",6)&&m.data[m.size-1]==0x3b,"GIF89 signature/trailer");req(!memcmp(pixels,check,N),"input pixels unchanged");
 uint32_t idx,rgb,idx2,rgb2;unsigned transparent,transparent2;
 decode(DGifOpen(&m,input,&err),check,interlace,&idx,&rgb,&transparent);
 const char *path="/tmp/native-gif-witness.gif";encode(EGifOpenFileName(path,false,&err),pixels,interlace);
 decode(DGifOpenFileName(path,&err),check,interlace,&idx2,&rgb2,&transparent2);req(idx==idx2&&rgb==rgb2&&transparent==transparent2,"file decode equals memory decode");
 FILE *f=fopen(path,"rb");req(f!=NULL,"reopen guest encoded bytes");for(size_t i=0;i<m.size;++i)req(fgetc(f)==m.data[i],"encoded file stream equals memory bytes");req(fgetc(f)==EOF&&feof(f)&&!ferror(f),"exact encoded file size");req(fclose(f)==0&&remove(path)==0,"close and remove generated file");
 printf("[GIF-WITNESS] %s %dx%d exact %d indices 8-color palette FNV=%08x RGB=%08x transparent=%u GIF=%zu bytes; file/memory equal\n",name,W,H,N,idx,rgb,transparent,m.size);
}
int main(void){
 req(GIFLIB_MAJOR==6&&GIFLIB_MINOR==1&&GIFLIB_RELEASE==3,"pinned header version");printf("[GIF-WITNESS] giflib %d.%d.%d native static\n",GIFLIB_MAJOR,GIFLIB_MINOR,GIFLIB_RELEASE);
 test(0,"normal");test(1,"interlaced");puts("[GIF-WITNESS] native exact indexed palette roundtrip complete");return 0;
}
