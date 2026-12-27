#include <graphene-gobject.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"graphene witness failed at %d\n", __LINE__); return 1; } } while (0)
static int near(float a,float b){return fabsf(a-b)<0.0001f;}
int main(void)
{
    GType types[] = {GRAPHENE_TYPE_POINT, GRAPHENE_TYPE_POINT3D, GRAPHENE_TYPE_SIZE,
        GRAPHENE_TYPE_RECT, GRAPHENE_TYPE_VEC2, GRAPHENE_TYPE_VEC3, GRAPHENE_TYPE_VEC4,
        GRAPHENE_TYPE_QUAD, GRAPHENE_TYPE_QUATERNION, GRAPHENE_TYPE_MATRIX,
        GRAPHENE_TYPE_PLANE, GRAPHENE_TYPE_FRUSTUM, GRAPHENE_TYPE_SPHERE,
        GRAPHENE_TYPE_BOX, GRAPHENE_TYPE_TRIANGLE, GRAPHENE_TYPE_EULER, GRAPHENE_TYPE_RAY};
    const char *names[] = {"GraphenePoint","GraphenePoint3D","GrapheneSize",
        "GrapheneRect","GrapheneVec2","GrapheneVec3","GrapheneVec4",
        "GrapheneQuad","GrapheneQuaternion","GrapheneMatrix",
        "GraphenePlane","GrapheneFrustum","GrapheneSphere","GrapheneBox",
        "GrapheneTriangle","GrapheneEuler","GrapheneRay"};
    for (size_t i=0;i<sizeof(types)/sizeof(types[0]);i++) {
        CHECK(G_TYPE_IS_BOXED(types[i]));
        CHECK(strcmp(g_type_name(types[i]),names[i])==0);
        CHECK(g_type_from_name(names[i])==types[i]);
        for (size_t j=0;j<i;j++) CHECK(types[i]!=types[j]);
    }
    puts("[GRAPHENE-GOBJECT] 17 distinct real boxed GTypes registered");
    graphene_point_t p;
    graphene_point_init(&p,3.0f,9.0f);
    GValue v=G_VALUE_INIT,c=G_VALUE_INIT;
    g_value_init(&v,GRAPHENE_TYPE_POINT);
    g_value_set_boxed(&v,&p);
    p.x=100;
    const graphene_point_t *pv=g_value_get_boxed(&v);
    CHECK(pv && pv!=&p && near(pv->x,3) && near(pv->y,9));
    g_value_init(&c,GRAPHENE_TYPE_POINT);
    g_value_copy(&v,&c);
    const graphene_point_t *cp=g_value_get_boxed(&c);
    CHECK(cp && cp!=pv);
    g_value_unset(&v);
    CHECK(near(cp->x,3)&&near(cp->y,9));
    graphene_point_t *dup=g_value_dup_boxed(&c);
    CHECK(dup && dup!=cp && near(dup->x,3)&&near(dup->y,9));
    g_value_unset(&c);
    CHECK(near(dup->x,3)&&near(dup->y,9));
    g_boxed_free(GRAPHENE_TYPE_POINT,dup);

    graphene_rect_t r,s,i;
    graphene_rect_init(&r,0,0,9,7); graphene_rect_init(&s,4,3,8,6);
    CHECK(graphene_rect_intersection(&r,&s,&i));
    graphene_rect_t *rect=g_boxed_copy(GRAPHENE_TYPE_RECT,&i);
    CHECK(rect && rect!=&i);
    graphene_rect_init(&i,0,0,1,1);
    CHECK(near(graphene_rect_get_x(rect),4)&&near(graphene_rect_get_y(rect),3)&&
          near(graphene_rect_get_width(rect),5)&&near(graphene_rect_get_height(rect),4));
    GParamSpec *spec=g_param_spec_boxed("bounds","Bounds","Known rectangle",GRAPHENE_TYPE_RECT,G_PARAM_READWRITE);
    CHECK(spec && G_PARAM_SPEC_VALUE_TYPE(spec)==GRAPHENE_TYPE_RECT);
    g_param_spec_unref(g_param_spec_ref_sink(spec));
    g_boxed_free(GRAPHENE_TYPE_RECT,rect);

    graphene_point3d_t delta,point,out,back;
    graphene_point3d_init(&delta,5,-2,7); graphene_point3d_init(&point,1,2,3);
    graphene_matrix_t matrix,inv;
    graphene_matrix_init_translate(&matrix,&delta);
    g_value_init(&v,GRAPHENE_TYPE_MATRIX);
    g_value_set_boxed(&v,&matrix);
    graphene_matrix_init_identity(&matrix);
    const graphene_matrix_t *pm=g_value_get_boxed(&v);
    CHECK(pm && pm!=&matrix);
    graphene_matrix_transform_point3d(pm,&point,&out);
    CHECK(near(out.x,6)&&near(out.y,0)&&near(out.z,10));
    CHECK(graphene_matrix_inverse(pm,&inv));
    graphene_matrix_transform_point3d(&inv,&out,&back);
    CHECK(near(back.x,1)&&near(back.y,2)&&near(back.z,3));
    g_value_unset(&v);
    puts("[GRAPHENE-GOBJECT] point rect matrix boxed copy/free and value lifetime exact");
    puts("[GRAPHENE-GOBJECT] native scalar rectangle and matrix inverse exact");
    return 0;
}
