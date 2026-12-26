/* Native normal glyph load/raster witness using original generated TrueType only. */
#define _POSIX_C_SOURCE 200809L
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GZIP_H
#include FT_SYSTEM_H
#include <zlib.h>
#define FONT "/testdata/dunit-grid.ttf"
#define FONT_BYTES 1280u
#define MAX_PIXELS (24*24)
static void require(int ok,const char *step){ if(!ok){fprintf(stderr,"[FT-WITNESS] FAIL %s\n",step);exit(1);} }
static uint32_t fnv(const unsigned char *p,size_t n){uint32_t h=2166136261u;for(size_t i=0;i<n;++i)h=(h^p[i])*16777619u;return h;}
static void *mem_alloc(FT_Memory mem,long size){(void)mem;return size>0?malloc((size_t)size):NULL;}
static void mem_free(FT_Memory mem,void *block){(void)mem;free(block);}
static void *mem_realloc(FT_Memory mem,long old_size,long new_size,void *block){(void)mem;(void)old_size;return new_size>=0?realloc(block,(size_t)new_size):NULL;}
static void face_setup(FT_Face f){
 require(FT_IS_SCALABLE(f) && f->units_per_EM==1024 && f->num_glyphs==4 && f->num_faces==1,"generated scalable face metadata");
 require(!FT_Select_Charmap(f,FT_ENCODING_UNICODE),"select Unicode charmap");
 require(FT_Get_Char_Index(f,'O')!=0 && FT_Get_Char_Index(f,'A')!=0 && FT_Get_Char_Index(f,' ' )!=0 && FT_Get_Char_Index(f,'Z')==0,"ordinary glyph mapping");
}
static void render(FT_Face f,int ppem,char letter,unsigned char *out){
 int width=ppem*3/4,rows=width;
 require(!FT_Set_Pixel_Sizes(f,0,(FT_UInt)ppem),"set glyph pixel size");
 require(!FT_Load_Char(f,(FT_ULong)letter,FT_LOAD_NO_HINTING|FT_LOAD_NO_AUTOHINT|FT_LOAD_NO_BITMAP),"load glyph outline");
 require(f->glyph->format==FT_GLYPH_FORMAT_OUTLINE,"true vector outline");
 require(f->glyph->advance.x==ppem*64,"unhinted glyph advance");
 require(!FT_Render_Glyph(f->glyph,FT_RENDER_MODE_NORMAL),"grayscale raster");
 FT_Bitmap *b=&f->glyph->bitmap;
 require(b->pixel_mode==FT_PIXEL_MODE_GRAY && b->num_grays==256 && b->buffer,"grayscale coverage");
 require(b->width==(unsigned)width && b->rows==(unsigned)rows && abs(b->pitch)>=width,"raster exact dimensions and stride");
 require(f->glyph->bitmap_left==ppem/8 && f->glyph->bitmap_top==7*ppem/8,"raster exact origin");
 for(int y=0;y<rows;++y){const unsigned char *row=b->pitch>=0?b->buffer+y*b->pitch:b->buffer+(rows-1-y)*(-b->pitch);memcpy(out+y*width,row,(size_t)width);}
}
static void test_glyph(FT_Face file,FT_Face memory,int ppem,char letter){
 unsigned char a[MAX_PIXELS],b[MAX_PIXELS];int w=ppem*3/4,n=w*w;
 render(file,ppem,letter,a);render(memory,ppem,letter,b);
 require(!memcmp(a,b,(size_t)n),"file and expanded memory raster exact pixels");
 unsigned total=0,partial=0,opaque=0;
 for(int y=0;y<w;++y)for(int x=0;x<w;++x){unsigned v=a[y*w+x];total+=v;partial+=(v>0 && v<255);opaque+=(v==255);if(letter=='O'){int inhole=x>=ppem/4 && x<ppem/2 && y>=ppem/4 && y<ppem/2;require(v==(inhole?0:255),"analytic orthogonal O pixel coverage");}}
 if(letter=='A'){
   /* Outer triangle area 0.28125*ppem^2 minus inner triangle
    * 0.03125*ppem^2 gives 0.25*ppem^2. Allow 1% grayscale rounding. */
   unsigned area=(unsigned)(ppem*ppem/4*255);
   require(partial>0 && opaque>0 && total>=area-area/100 && total<=area+area/100,"analytic diagonal coverage area tolerance");
 }else require(partial==0,"orthogonal edge fully opaque or zero");
 printf("[FT-WITNESS] %c %dppem %dx%d origin=%d,%d advance=%d FNV=%08x coverage=%u partial=%u opaque=%u; file/memory equal\n",letter,ppem,w,w,ppem/8,7*ppem/8,ppem,fnv(a,(size_t)n),total,partial,opaque);
}
int main(void){
 unsigned char raw[FONT_BYTES];FILE *f=fopen(FONT,"rb");require(f!=NULL,"open actual generated guest font");require(fread(raw,1,sizeof(raw),f)==sizeof(raw) && fgetc(f)==EOF && feof(f) && !ferror(f),"read exact generated font bytes");require(fclose(f)==0,"close font bytes");
 uLongf compressed_size=compressBound((uLong)sizeof(raw));unsigned char *compressed=malloc((size_t)compressed_size),*restored=malloc(sizeof(raw));require(compressed && restored,"allocate normal zlib font roundtrip buffers");
 require(compress2(compressed,&compressed_size,raw,sizeof(raw),Z_BEST_SPEED)==Z_OK,"qualified external zlib encode");
 struct FT_MemoryRec_ mem={NULL,mem_alloc,mem_free,mem_realloc};FT_ULong restored_size=sizeof(raw);
 require(!FT_Gzip_Uncompress(&mem,restored,&restored_size,compressed,compressed_size) && restored_size==sizeof(raw) && !memcmp(raw,restored,sizeof(raw)),"actual FreeType gzip uncompress exact generated font");free(compressed);
 FT_Library lib=NULL;require(!FT_Init_FreeType(&lib),"initialize native FreeType");FT_Int major,minor,patch;FT_Library_Version(lib,&major,&minor,&patch);require(major==2 && minor==15 && patch==0 && !strcmp(zlibVersion(),"1.4"),"linked source versions");
 printf("[FT-WITNESS] FreeType %d.%d.%d zlib %s original %u font bytes FNV=%08x; compressed %lu bytes exact restore\n",major,minor,patch,zlibVersion(),FONT_BYTES,fnv(raw,sizeof(raw)),(unsigned long)compressed_size);
 FT_Face file=NULL,memory=NULL;require(!FT_New_Face(lib,FONT,0,&file),"open guest TrueType face");require(!FT_New_Memory_Face(lib,restored,restored_size,0,&memory),"open expanded memory TrueType face");face_setup(file);face_setup(memory);
 for(int ppem=16;ppem<=32;ppem*=2){test_glyph(file,memory,ppem,'O');test_glyph(file,memory,ppem,'A');require(!FT_Load_Char(file,' ',FT_LOAD_NO_HINTING|FT_LOAD_NO_BITMAP) && file->glyph->advance.x==ppem*32,"space advance");}
 require(!FT_Done_Face(memory) && !FT_Done_Face(file),"close native faces");free(restored);require(!FT_Done_FreeType(lib),"release FreeType");puts("[FT-WITNESS] native exact glyph raster receipt complete");return 0;
}
