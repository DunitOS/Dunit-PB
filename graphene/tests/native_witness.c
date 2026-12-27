#include <graphene.h>
#include <math.h>
#include <stdio.h>
static int near(float a,float b){return fabsf(a-b)<0.0001f;}
int main(void)
{
    graphene_vec3_t a,b; graphene_vec3_init(&a,1,2,3); graphene_vec3_init(&b,4,5,6);
    if(!near(graphene_vec3_dot(&a,&b),32)) return 1;
    graphene_vec3_t cross;
    graphene_vec3_cross(&a,&b,&cross);
    if(!near(graphene_vec3_get_x(&cross),-3)||!near(graphene_vec3_get_y(&cross),6)||!near(graphene_vec3_get_z(&cross),-3)) return 2;
    graphene_rect_t r,s,i;
    graphene_rect_init(&r,0,0,9,7); graphene_rect_init(&s,4,3,8,6);
    if(!graphene_rect_intersection(&r,&s,&i) ||
       !near(graphene_rect_get_x(&i),4) || !near(graphene_rect_get_y(&i),3) ||
       !near(graphene_rect_get_width(&i),5) || !near(graphene_rect_get_height(&i),4)) return 3;
    graphene_point3d_t delta,point,out,back;
    graphene_point3d_init(&delta,5,-2,7);graphene_point3d_init(&point,1,2,3);
    graphene_matrix_t matrix,inv;
    graphene_matrix_init_translate(&matrix,&delta);
    graphene_matrix_transform_point3d(&matrix,&point,&out);
    if(!near(out.x,6)||!near(out.y,0)||!near(out.z,10)) return 4;
    if(!graphene_matrix_inverse(&matrix,&inv)) return 5;
    graphene_matrix_transform_point3d(&inv,&out,&back);
    if(!near(back.x,1)||!near(back.y,2)||!near(back.z,3)) return 6;
    puts("[GRAPHENE] vector dot/cross, rectangle intersection, matrix translation/inverse OK");
    return 0;
}
