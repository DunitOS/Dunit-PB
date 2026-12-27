/* Ordinary CPU-only Cairo boxed object lifetimes through real GObject. */
#include <cairo-gobject.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { printf("[CAIRO-GOBJECT] FAIL line=%d\n", __LINE__); return 1; } } while (0)

static unsigned surface_destroyed;
static cairo_user_data_key_t surface_key;
static void count_surface_destroy(void *data) { ++*(unsigned *)data; }

int main(void)
{
    const GType boxed[] = {
        CAIRO_GOBJECT_TYPE_CONTEXT, CAIRO_GOBJECT_TYPE_DEVICE,
        CAIRO_GOBJECT_TYPE_MATRIX, CAIRO_GOBJECT_TYPE_PATTERN,
        CAIRO_GOBJECT_TYPE_SURFACE, CAIRO_GOBJECT_TYPE_RECTANGLE,
        CAIRO_GOBJECT_TYPE_SCALED_FONT, CAIRO_GOBJECT_TYPE_FONT_FACE,
        CAIRO_GOBJECT_TYPE_FONT_OPTIONS, CAIRO_GOBJECT_TYPE_RECTANGLE_INT,
        CAIRO_GOBJECT_TYPE_REGION, CAIRO_GOBJECT_TYPE_GLYPH
    };
    for (unsigned i = 0; i < sizeof(boxed)/sizeof(boxed[0]); ++i) {
        REQUIRE(boxed[i] && g_type_is_a(boxed[i], G_TYPE_BOXED));
        REQUIRE(g_type_name(boxed[i]) != NULL);
        for (unsigned j = 0; j < i; ++j) REQUIRE(boxed[i] != boxed[j]);
    }
    REQUIRE(!strcmp(g_type_name(CAIRO_GOBJECT_TYPE_SURFACE), "CairoSurface"));
    REQUIRE(!strcmp(g_type_name(CAIRO_GOBJECT_TYPE_MATRIX), "CairoMatrix"));
    puts("[CAIRO-GOBJECT] 12 distinct real boxed GTypes registered");

    cairo_matrix_t matrix;
    cairo_matrix_init(&matrix, 2, 0, 0, 3, 5, 7);
    GValue mv = G_VALUE_INIT, mv2 = G_VALUE_INIT;
    g_value_init(&mv, CAIRO_GOBJECT_TYPE_MATRIX);
    g_value_init(&mv2, CAIRO_GOBJECT_TYPE_MATRIX);
    g_value_set_boxed(&mv, &matrix);
    REQUIRE(g_value_get_boxed(&mv) != &matrix);
    g_value_copy(&mv, &mv2);
    REQUIRE(g_value_get_boxed(&mv) != g_value_get_boxed(&mv2));
    cairo_matrix_init_identity(&matrix);
    g_value_unset(&mv);
    cairo_matrix_t *copy = g_value_dup_boxed(&mv2);
    REQUIRE(copy && copy != g_value_get_boxed(&mv2));
    g_value_unset(&mv2);
    double x = 4, y = 6;
    cairo_matrix_transform_point(copy, &x, &y);
    REQUIRE(x == 13 && y == 25);
    g_boxed_free(CAIRO_GOBJECT_TYPE_MATRIX, copy);

    cairo_rectangle_int_t rect = {1, 2, 9, 6};
    GValue rv = G_VALUE_INIT;
    g_value_init(&rv, CAIRO_GOBJECT_TYPE_RECTANGLE_INT);
    g_value_set_boxed(&rv, &rect);
    rect.width = 0;
    cairo_rectangle_int_t *rc = g_value_get_boxed(&rv);
    REQUIRE(rc && rc != &rect && rc->x == 1 && rc->y == 2 && rc->width == 9 && rc->height == 6);
    g_value_unset(&rv);

    GType et = CAIRO_GOBJECT_TYPE_OPERATOR;
    REQUIRE(g_type_is_a(et, G_TYPE_ENUM));
    GEnumClass *enum_class = G_ENUM_CLASS(g_type_class_ref(et));
    GEnumValue *ev = g_enum_get_value(enum_class, CAIRO_OPERATOR_OVER);
    REQUIRE(ev && ev->value == CAIRO_OPERATOR_OVER);
    GValue v = G_VALUE_INIT;
    g_value_init(&v, et);
    g_value_set_enum(&v, CAIRO_OPERATOR_OVER);
    REQUIRE(g_value_get_enum(&v) == CAIRO_OPERATOR_OVER);
    g_value_unset(&v);
    g_type_class_unref(enum_class);
    puts("[CAIRO-GOBJECT] matrix and rectangle independent boxed copies; enum value exact");

    enum { W = 13, H = 9 };
    static uint32_t pixels[W * H];
    cairo_surface_t *surface = cairo_image_surface_create_for_data((unsigned char *)pixels, CAIRO_FORMAT_ARGB32, W, H, W * 4);
    REQUIRE(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS);
    REQUIRE(cairo_surface_set_user_data(surface, &surface_key, &surface_destroyed, count_surface_destroy) == CAIRO_STATUS_SUCCESS);
    GValue sv = G_VALUE_INIT, sv2 = G_VALUE_INIT;
    g_value_init(&sv, CAIRO_GOBJECT_TYPE_SURFACE);
    g_value_init(&sv2, CAIRO_GOBJECT_TYPE_SURFACE);
    REQUIRE(cairo_surface_get_reference_count(surface) == 1);
    g_value_set_boxed(&sv, surface);
    REQUIRE(cairo_surface_get_reference_count(surface) == 2);
    g_value_copy(&sv, &sv2);
    REQUIRE(cairo_surface_get_reference_count(surface) == 3);
    cairo_surface_destroy(surface);
    g_value_unset(&sv);
    REQUIRE(surface_destroyed == 0);
    surface = g_value_get_boxed(&sv2);
    REQUIRE(surface && cairo_surface_get_reference_count(surface) == 1);

    cairo_pattern_t *pattern = cairo_pattern_create_rgb(1, 0, 0);
    REQUIRE(cairo_pattern_status(pattern) == CAIRO_STATUS_SUCCESS);
    GValue pv = G_VALUE_INIT, pv2 = G_VALUE_INIT;
    g_value_init(&pv, CAIRO_GOBJECT_TYPE_PATTERN);
    g_value_init(&pv2, CAIRO_GOBJECT_TYPE_PATTERN);
    REQUIRE(cairo_pattern_get_reference_count(pattern) == 1);
    g_value_set_boxed(&pv, pattern);
    REQUIRE(cairo_pattern_get_reference_count(pattern) == 2);
    g_value_copy(&pv, &pv2);
    REQUIRE(cairo_pattern_get_reference_count(pattern) == 3);
    cairo_pattern_destroy(pattern);
    g_value_unset(&pv);
    pattern = g_value_get_boxed(&pv2);
    REQUIRE(pattern && cairo_pattern_get_reference_count(pattern) == 1);
    double red, green, blue, alpha;
    REQUIRE(cairo_pattern_get_rgba(pattern, &red, &green, &blue, &alpha) == CAIRO_STATUS_SUCCESS);
    REQUIRE(red == 1 && green == 0 && blue == 0 && alpha == 1);

    cairo_t *cr = cairo_create(surface);
    REQUIRE(cairo_status(cr) == CAIRO_STATUS_SUCCESS);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgb(cr, 0, 0, 1);
    cairo_paint(cr);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_NONE);
    cairo_set_source(cr, pattern);
    cairo_rectangle(cr, 2, 3, 7, 4);
    cairo_fill(cr);
    cairo_surface_flush(surface);
    REQUIRE(cairo_status(cr) == CAIRO_STATUS_SUCCESS);
    REQUIRE(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS);
    for (unsigned yy = 0; yy < H; ++yy) for (unsigned xx = 0; xx < W; ++xx) {
        uint32_t want = (xx >= 2 && xx < 9 && yy >= 3 && yy < 7) ? UINT32_C(0xffff0000) : UINT32_C(0xff0000ff);
        REQUIRE(pixels[yy * W + xx] == want);
    }
    cairo_destroy(cr);
    REQUIRE(cairo_pattern_get_reference_count(pattern) == 1);
    REQUIRE(cairo_surface_get_reference_count(surface) == 1);
    g_value_unset(&pv2);
    g_value_unset(&sv2);
    REQUIRE(surface_destroyed == 1);
    puts("[CAIRO-GOBJECT] surface and pattern ownership exact; surface destructor once; 117 exact CPU pixels");
    return 0;
}
