#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
/* Real native compile/link probe of the four upstream optional hooks. */
int main(void) {
  void (*volatile a)(FT_Face,FT_Matrix*,FT_Vector*)=FT_Get_Transform;
  FT_Error (*volatile b)(FT_Face,FT_UInt,FT_Fixed*)=FT_Get_Var_Blend_Coordinates;
  FT_Error (*volatile c)(FT_Face,FT_UInt,FT_Fixed*)=FT_Set_Var_Blend_Coordinates;
  FT_Error (*volatile d)(FT_Library,FT_MM_Var*)=FT_Done_MM_Var;
  return !a || !b || !c || !d;
}
