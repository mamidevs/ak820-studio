#include "app_socd.h"
#include <string.h>

void app_socd_init(app_socd_t *socd) {
    if (socd) memset(socd, 0, sizeof(*socd));
}

app_socd_key_t app_socd_opposite(app_socd_key_t key) {
    switch (key) {
        case APP_SOCD_LEFT: return APP_SOCD_RIGHT;
        case APP_SOCD_RIGHT: return APP_SOCD_LEFT;
        case APP_SOCD_UP: return APP_SOCD_DOWN;
        case APP_SOCD_DOWN: return APP_SOCD_UP;
        default: return APP_SOCD_NONE;
    }
}

static void push(app_socd_result_t *r, app_socd_key_t key, bool press) {
    if (r->count < 2u) {
        r->ops[r->count].key = key;
        r->ops[r->count].press = press;
        r->count++;
    }
}

app_socd_result_t app_socd_event(app_socd_t *socd, app_socd_key_t key, bool pressed) {
    app_socd_result_t r = {{{APP_SOCD_NONE, false}, {APP_SOCD_NONE, false}}, 0, true};
    const app_socd_key_t other = app_socd_opposite(key);
    if (!socd || other == APP_SOCD_NONE || key >= APP_SOCD_KEY_COUNT) return r;
    if (pressed) {
        /* Newest direction wins: silence the opposite key first, then the
         * caller sends this press as usual. A repeat press changes nothing. */
        if (socd->down[key]) { r.pass_through = false; return r; }
        socd->down[key] = true;
        if (socd->reported[other]) {
            socd->reported[other] = false;
            push(&r, other, false);
        }
        socd->reported[key] = true;
        return r;
    }
    if (!socd->down[key]) return r; /* pressed before tracking began: release normally */
    socd->down[key] = false;
    if (socd->reported[key]) {
        /* Release this key; if the opposite one is still held, it comes back. */
        socd->reported[key] = false;
        if (socd->down[other] && !socd->reported[other]) {
            push(&r, key, false);
            socd->reported[other] = true;
            push(&r, other, true);
            r.pass_through = false; /* ops already carry this key's release */
        }
        return r;
    }
    /* Released while silenced: nothing is reported for it, nothing to send. */
    r.pass_through = false;
    return r;
}

uint8_t app_socd_disarm(app_socd_t *socd, app_socd_key_t press[APP_SOCD_KEY_COUNT]) {
    uint8_t n = 0;
    if (!socd) return 0;
    for (uint8_t k = 1; k < APP_SOCD_KEY_COUNT; k++) {
        if (socd->down[k] && !socd->reported[k]) {
            if (press) press[n] = (app_socd_key_t)k;
            n++;
        }
    }
    memset(socd, 0, sizeof(*socd));
    return n;
}
