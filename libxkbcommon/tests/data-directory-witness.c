#include <assert.h>
#include <stdio.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-keysyms.h>
int main(void) {
 struct xkb_context *ctx=xkb_context_new(XKB_CONTEXT_NO_ENVIRONMENT_NAMES|XKB_CONTEXT_NO_DEFAULT_INCLUDES);
 assert(ctx);
 xkb_context_set_log_level(ctx,XKB_LOG_LEVEL_INFO);
 if (!xkb_context_include_path_append(ctx,"/system/share/xkeyboard-config")) {
   puts("XKB_NATIVE_DATA_DIRECTORY_UNAVAILABLE"); xkb_context_unref(ctx); return 1;
 }
 struct xkb_rule_names rules={.rules="evdev",.model="pc105",.layout="us",.variant="",.options=""};
 struct xkb_keymap *map=xkb_keymap_new_from_names(ctx,&rules,XKB_KEYMAP_COMPILE_NO_FLAGS);
 if(!map) {puts("XKB_NATIVE_RULES_COMPILE_FAILED");xkb_context_unref(ctx);return 2;}
 struct xkb_state *state=xkb_state_new(map); assert(state);
 assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_a);
 xkb_state_update_key(state,50,XKB_KEY_DOWN);
 assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_A);
 xkb_state_update_key(state,50,XKB_KEY_UP);
 assert(xkb_state_key_get_one_sym(state,38)==XKB_KEY_a);
 xkb_state_unref(state);xkb_keymap_unref(map);xkb_context_unref(ctx);
 puts("XKB_NATIVE_EVDEV_US_PASS"); return 0;
}
