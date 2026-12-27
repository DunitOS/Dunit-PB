#include <stdint.h>
#include <stdio.h>
#include <pixman.h>

enum { W = 13, H = 9 };
static uint32_t dst[W*H], src[W*H];

int main(void)
{
    for (unsigned i=0; i<W*H; ++i) {
        dst[i]=0xff0000ffu;
        src[i]=0x80800000u;
    }
    pixman_image_t *d=pixman_image_create_bits(PIXMAN_a8r8g8b8,W,H,dst,4*W);
    pixman_image_t *s=pixman_image_create_bits(PIXMAN_a8r8g8b8,W,H,src,4*W);
    if (!d || !s) return 1;
    pixman_region32_t clip;
    pixman_region32_init_rect(&clip,2,1,7,5);
    if (!pixman_image_set_clip_region32(d,&clip)) return 2;
    pixman_image_composite32(PIXMAN_OP_OVER,s,NULL,d,0,0,0,0,0,0,W,H);
    for (unsigned y=0;y<H;++y) for (unsigned x=0;x<W;++x) {
        uint32_t expected=(x>=2 && x<9 && y>=1 && y<6)?0xff80007fu:0xff0000ffu;
        if (dst[y*W+x]!=expected) {
            printf("[PIXMAN] mismatch over %u %u %08x %08x\n",x,y,dst[y*W+x],expected);
            return 3;
        }
    }
    pixman_image_set_clip_region32(d,NULL);
    pixman_region32_fini(&clip);
    pixman_image_composite32(PIXMAN_OP_SRC,s,NULL,d,0,0,0,0,1,2,4,3);
    for (unsigned y=0;y<H;++y) for (unsigned x=0;x<W;++x) {
        uint32_t expected=(x>=1 && x<5 && y>=2 && y<5)?0x80800000u:
            ((x>=2 && x<9 && y>=1 && y<6)?0xff80007fu:0xff0000ffu);
        if (dst[y*W+x]!=expected) return 4;
    }
    pixman_region32_t a,b,u;
    pixman_region32_init_rect(&a,0,0,7,5);
    pixman_region32_init_rect(&b,4,3,7,5);
    pixman_region32_init(&u);
    if (!pixman_region32_intersect(&u,&a,&b)) return 5;
    const pixman_box32_t *ext=pixman_region32_extents(&u);
    if (ext->x1!=4 || ext->y1!=3 || ext->x2!=7 || ext->y2!=5) return 6;
    pixman_region32_fini(&u); pixman_region32_fini(&b); pixman_region32_fini(&a);
    pixman_image_unref(s); pixman_image_unref(d);
    printf("[PIXMAN] 234 exact pixels: clipped OVER, SRC, region intersection OK\n");
    return 0;
}
