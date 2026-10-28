#include "game_mode.h"
#include "app_socd.h"
#include "display_app.h"
#include "menu_input_adapter.h"
#include "bluetooth/ch582f_ajazz.h"
#ifdef RGB_MATRIX_ENABLE
#    include "rgb_matrix.h"
#endif

/* Provided by the matrix_fast_scan.diff patch on drivers/led/sn32f2xx.c. Weak
 * so the overlay still links against an unpatched tree (then the call is a
 * no-op and only the debounce/LCD/RGB parts of game mode apply). */
__attribute__((weak)) void sn32f2xx_set_scan_rows(uint8_t rows);

static uint8_t flags = GAME_FLAG_DEFAULTS;
static bool    active, applying, dirty;
static app_socd_t socd;

/* What was in effect before entering, so leaving puts it back. */
static struct {
    uint8_t route, slot;
    bool    route_changed, layout_changed, nogui, rgb_changed;
    uint8_t rgb_mode;
} saved;

static uint8_t current_route(void) {
    return ch582_is_usb() ? 0u : ch582_is_24g() ? 2u : 1u;
}

static void mark_dirty(void) { dirty = true; }

static void set_scan_rows(uint8_t rows) {
    if (sn32f2xx_set_scan_rows) sn32f2xx_set_scan_rows(rows);
}

/* SOCD stops: anything still held but silenced is reported again so the
 * host sees exactly the keys that are physically down. */
static void socd_release_all(void) {
    app_socd_key_t keys[APP_SOCD_KEY_COUNT];
    static const uint16_t codes[APP_SOCD_KEY_COUNT] = {KC_NO, KC_A, KC_D, KC_W, KC_S};
    const uint8_t n = app_socd_disarm(&socd, keys);
    for (uint8_t i = 0; i < n; i++) register_code(codes[keys[i]]);
}

static void apply(bool on) {
    if (on == active || applying) return;
    applying = true;
    active   = on;
    if (on) {
        saved.route         = current_route();
        saved.slot          = ch582_get_target_slot();
        saved.route_changed = saved.route != 2u;
        if (saved.route_changed) ak820_select_route(2, 0);

        /* Studio keymap: layer 0 Windows base, layer 2 Mac base. RAM only; the
         * EEPROM default (the switch position) is restored on exit. */
        saved.layout_changed = false;
        if ((flags & GAME_FLAG_WIN_LAYOUT) && get_highest_layer(default_layer_state) >= 2) {
            default_layer_set((layer_state_t)1 << 0);
            saved.layout_changed = true;
        }
        saved.nogui           = keymap_config.no_gui;
        keymap_config.no_gui  = true;

        saved.rgb_changed = false;
#ifdef RGB_MATRIX_ENABLE
        if ((flags & GAME_FLAG_RGB_STATIC) && rgb_matrix_is_enabled() && rgb_matrix_get_mode() != RGB_MATRIX_SOLID_COLOR) {
            saved.rgb_mode    = rgb_matrix_get_mode();
            saved.rgb_changed = true;
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
        }
#endif
        set_scan_rows(GAME_MODE_SCAN_ROWS);
        app_socd_init(&socd);
    } else {
        socd_release_all();
        set_scan_rows(1);
#ifdef RGB_MATRIX_ENABLE
        if (saved.rgb_changed) rgb_matrix_mode_noeeprom(saved.rgb_mode);
#endif
        keymap_config.no_gui = saved.nogui;
        if (saved.layout_changed) default_layer_set(eeconfig_read_default_layer());
        if (saved.route_changed) ak820_select_route(saved.route, saved.slot ? saved.slot : 1u);
    }
    app_display_game_changed(on);
    applying = false;
}

void game_mode_init(uint8_t stored_flags, bool valid) {
    flags = valid ? stored_flags : GAME_FLAG_DEFAULTS;
    /* The slider callback ran before this (dip_switch_init precedes
     * keyboard_post_init_kb), so look at the route it chose. */
    const bool want = (flags & GAME_FLAG_ON) || ((flags & GAME_FLAG_AUTO_24G) && current_route() == 2u);
    if (want) apply(true);
}

bool game_mode_active(void) { return active; }
uint8_t game_mode_flags(void) { return (uint8_t)((flags & ~GAME_FLAG_ON) | (active ? GAME_FLAG_ON : 0u)); }

void game_mode_set(bool on) {
    apply(on);
    if (((flags & GAME_FLAG_ON) != 0u) != active) {
        flags = (uint8_t)(active ? (flags | GAME_FLAG_ON) : (flags & ~GAME_FLAG_ON));
        mark_dirty();
    }
}

void game_mode_toggle(void) { game_mode_set(!active); }

void game_mode_set_flags(uint8_t next) {
    next = (uint8_t)((next & ~GAME_FLAG_ON) | (flags & GAME_FLAG_ON));
    if (next == flags) return;
    const uint8_t changed = (uint8_t)(next ^ flags);
    flags = next;
    mark_dirty();
    if (!active) return;
    /* Options that take effect immediately while the mode is on. */
    if ((changed & GAME_FLAG_SOCD) && !(flags & GAME_FLAG_SOCD)) socd_release_all();
    if (changed & GAME_FLAG_WIN_LAYOUT) {
        if ((flags & GAME_FLAG_WIN_LAYOUT) && get_highest_layer(default_layer_state) >= 2) {
            default_layer_set((layer_state_t)1 << 0);
            saved.layout_changed = true;
        } else if (!(flags & GAME_FLAG_WIN_LAYOUT) && saved.layout_changed) {
            default_layer_set(eeconfig_read_default_layer());
            saved.layout_changed = false;
        }
    }
#ifdef RGB_MATRIX_ENABLE
    if (changed & GAME_FLAG_RGB_STATIC) {
        if ((flags & GAME_FLAG_RGB_STATIC) && rgb_matrix_is_enabled() && rgb_matrix_get_mode() != RGB_MATRIX_SOLID_COLOR) {
            saved.rgb_mode    = rgb_matrix_get_mode();
            saved.rgb_changed = true;
            rgb_matrix_mode_noeeprom(RGB_MATRIX_SOLID_COLOR);
        } else if (!(flags & GAME_FLAG_RGB_STATIC) && saved.rgb_changed) {
            rgb_matrix_mode_noeeprom(saved.rgb_mode);
            saved.rgb_changed = false;
        }
    }
#endif
}

bool game_mode_take_dirty(uint8_t *flags_out) {
    if (!dirty) return false;
    dirty = false;
    if (flags_out) *flags_out = flags;
    return true;
}

void game_mode_on_route(uint8_t route) {
    if (applying || !(flags & GAME_FLAG_AUTO_24G)) return;
    if (route == 2u && !active) game_mode_set(true);
    else if (route != 2u && active) {
        /* The user chose another route on purpose: leave without undoing it. */
        saved.route_changed = false;
        game_mode_set(false);
    }
}

void game_mode_on_layout_switch(void) {
    if (!active || !(flags & GAME_FLAG_WIN_LAYOUT)) return;
    if (get_highest_layer(default_layer_state) >= 2) {
        default_layer_set((layer_state_t)1 << 0);
        saved.layout_changed = true;
    }
}

static app_socd_key_t socd_key(uint16_t keycode) {
    switch (keycode) {
        case KC_A: return APP_SOCD_LEFT;
        case KC_D: return APP_SOCD_RIGHT;
        case KC_W: return APP_SOCD_UP;
        case KC_S: return APP_SOCD_DOWN;
        default: return APP_SOCD_NONE;
    }
}

static uint16_t socd_code(app_socd_key_t key) {
    static const uint16_t codes[APP_SOCD_KEY_COUNT] = {KC_NO, KC_A, KC_D, KC_W, KC_S};
    return key < APP_SOCD_KEY_COUNT ? codes[key] : KC_NO;
}

bool game_mode_process(uint16_t keycode, keyrecord_t *record) {
    if (keycode == GAME_TOG) {
        if (record->event.pressed) game_mode_toggle();
        return false;
    }
    if (!active || !(flags & GAME_FLAG_SOCD)) return true;
    const app_socd_key_t key = socd_key(keycode);
    if (key == APP_SOCD_NONE) return true;
    const app_socd_result_t r = app_socd_event(&socd, key, record->event.pressed);
    for (uint8_t i = 0; i < r.count; i++) {
        if (r.ops[i].press) register_code(socd_code(r.ops[i].key));
        else unregister_code(socd_code(r.ops[i].key));
    }
    return r.pass_through;
}
