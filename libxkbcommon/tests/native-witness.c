#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon-keysyms.h>
/* Standalone ordinary two-key layout; no system keymap or implicit environment. */
static const char layout[] =
  "xkb_keymap {"
  "xkb_keycodes { minimum = 8; maximum = 255; <AC01> = 38; <LFSH> = 50; };"
  "xkb_types { type \"ONE_LEVEL\" { modifiers = None; map[None] = Level1; level_name[Level1] = \"Any\"; };"
  "type \"TWO_LEVEL\" { modifiers = Shift; map[None] = Level1; map[Shift] = Level2; }; };"
  "xkb_compatibility { interpret Shift_L+AnyOfOrNone(all) { action = SetMods(modifiers=Shift); }; };"
  "xkb_symbols { key <AC01> { type=\"TWO_LEVEL\", [a, A] }; key <LFSH> { type=\"ONE_LEVEL\", [Shift_L] }; modifier_map Shift { <LFSH> }; };"
  "};";
int main(void) {
  char text[64];
  assert(xkb_keysym_from_name("Return", XKB_KEYSYM_NO_FLAGS)==XKB_KEY_Return);
  assert(xkb_keysym_from_name("cyrillic_a", XKB_KEYSYM_CASE_INSENSITIVE)==XKB_KEY_Cyrillic_a);
  assert(xkb_keysym_get_name(XKB_KEY_Escape,text,sizeof text)==6 && strcmp(text,"Escape")==0);
  assert(xkb_keysym_to_utf32(XKB_KEY_Cyrillic_a)==0x430);
  assert(xkb_utf32_to_keysym(0x20ac)==XKB_KEY_EuroSign);
  puts("XKB_NATIVE_KEYSYMS_PASS");
  struct xkb_context *ctx=xkb_context_new(XKB_CONTEXT_NO_DEFAULT_INCLUDES | XKB_CONTEXT_NO_ENVIRONMENT_NAMES);
  assert(ctx);
  struct xkb_keymap *map=xkb_keymap_new_from_string(ctx,layout,XKB_KEYMAP_FORMAT_TEXT_V1,XKB_KEYMAP_COMPILE_NO_FLAGS);
  assert(map);
  struct xkb_state *state=xkb_state_new(map);
  assert(state);
  assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_a);
  xkb_state_update_key(state,50,XKB_KEY_DOWN);
  assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_A);
  assert(xkb_state_key_get_utf8(state,38,text,sizeof text)==1 && strcmp(text,"A")==0);
  xkb_state_update_key(state,50,XKB_KEY_UP);
  assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_a);
  puts("XKB_NATIVE_KEYMAP_STATE_PASS");
  char *serialized=xkb_keymap_get_as_string(map,XKB_KEYMAP_FORMAT_TEXT_V1);
  assert(serialized);
  struct xkb_keymap *roundtrip=xkb_keymap_new_from_string(ctx,serialized,XKB_KEYMAP_FORMAT_TEXT_V1,XKB_KEYMAP_COMPILE_NO_FLAGS);
  assert(roundtrip);
  free(serialized); xkb_keymap_unref(roundtrip);
  static const char compose[]="<dead_acute> <e> : \"\xc3\xa9\" U00E9\n";
  struct xkb_compose_table *table=xkb_compose_table_new_from_buffer(ctx,compose,sizeof compose-1,"C",XKB_COMPOSE_FORMAT_TEXT_V1,XKB_COMPOSE_COMPILE_NO_FLAGS);
  assert(table);
  struct xkb_compose_state *composition=xkb_compose_state_new(table,XKB_COMPOSE_STATE_NO_FLAGS);
  assert(composition);
  assert(xkb_compose_state_feed(composition,XKB_KEY_dead_acute)==XKB_COMPOSE_FEED_ACCEPTED);
  assert(xkb_compose_state_get_status(composition)==XKB_COMPOSE_COMPOSING);
  assert(xkb_compose_state_feed(composition,XKB_KEY_e)==XKB_COMPOSE_FEED_ACCEPTED);
  assert(xkb_compose_state_get_status(composition)==XKB_COMPOSE_COMPOSED);
  assert(xkb_compose_state_get_utf8(composition,text,sizeof text)==2 && strcmp(text,"\xc3\xa9")==0);
  xkb_compose_state_unref(composition); xkb_compose_table_unref(table);
  xkb_state_unref(state); xkb_keymap_unref(map); xkb_context_unref(ctx);
  puts("XKB_NATIVE_SERIALIZE_COMPOSE_PASS");
  return 0;
}
