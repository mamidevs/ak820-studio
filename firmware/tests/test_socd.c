/* SOCD / Snap Tap resolver: last input priority, with the report the host
 * would see reconstructed from the returned operations. */
#include "app_socd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

/* Mirrors game_mode.c: apply ops, then the event itself when passed through. */
static bool host[APP_SOCD_KEY_COUNT];
static unsigned reports;
static void set_host(app_socd_key_t k, bool on) { if (host[k] != on) reports++; host[k] = on; }
static void event(app_socd_t *s, app_socd_key_t k, bool pressed) {
    const app_socd_result_t r = app_socd_event(s, k, pressed);
    for (uint8_t i = 0; i < r.count; i++) set_host(r.ops[i].key, r.ops[i].press);
    if (r.pass_through) set_host(k, pressed);
}
static bool only(app_socd_key_t k) {
    for (unsigned i = 1; i < APP_SOCD_KEY_COUNT; i++) if (host[i] != (i == (unsigned)k)) return false;
    return true;
}
static bool none(void) { return only(APP_SOCD_NONE); }

int main(void) {
    app_socd_t s;
    app_socd_init(&s);
    CHECK(app_socd_opposite(APP_SOCD_LEFT) == APP_SOCD_RIGHT && app_socd_opposite(APP_SOCD_DOWN) == APP_SOCD_UP);
    CHECK(app_socd_opposite(APP_SOCD_NONE) == APP_SOCD_NONE && app_socd_opposite((app_socd_key_t)9) == APP_SOCD_NONE);

    /* Counter-strafe: hold A, tap D -> D alone, then A comes back on release. */
    event(&s, APP_SOCD_LEFT, true);  CHECK(only(APP_SOCD_LEFT));
    event(&s, APP_SOCD_RIGHT, true); CHECK(only(APP_SOCD_RIGHT));
    event(&s, APP_SOCD_RIGHT, false); CHECK(only(APP_SOCD_LEFT));
    event(&s, APP_SOCD_LEFT, false); CHECK(none());

    /* Silenced key released first: nothing is sent for it, D stays. */
    event(&s, APP_SOCD_LEFT, true);
    event(&s, APP_SOCD_RIGHT, true); CHECK(only(APP_SOCD_RIGHT));
    reports = 0;
    event(&s, APP_SOCD_LEFT, false); CHECK(only(APP_SOCD_RIGHT) && reports == 0);
    event(&s, APP_SOCD_RIGHT, false); CHECK(none());

    /* Rapid alternation (QMK sends one press per physical press) never
     * reports both directions at once, whichever key is released when. */
    {
        /* Model: the newest still-held direction is reported; when it goes up,
         * the other held one returns; nothing when both are up. */
        bool down[APP_SOCD_KEY_COUNT] = {false};
        app_socd_key_t last = APP_SOCD_NONE;
#define EXPECTED() (last != APP_SOCD_NONE && down[last] ? only(last) : \
                    (last != APP_SOCD_NONE && down[app_socd_opposite(last)]) ? only(app_socd_opposite(last)) : none())
        for (unsigned i = 0; i < 60; i++) {
            const app_socd_key_t k = i % 2 ? APP_SOCD_LEFT : APP_SOCD_RIGHT, o = app_socd_opposite(k);
            if (!down[k]) { event(&s, k, true); down[k] = true; last = k; CHECK(only(k)); }
            CHECK(EXPECTED());
            if (i % 3 == 0 && down[o]) { event(&s, o, false); down[o] = false; CHECK(EXPECTED()); }
            if (i % 7 == 0 && down[k]) { event(&s, k, false); down[k] = false; CHECK(EXPECTED()); }
        }
        if (down[APP_SOCD_LEFT]) event(&s, APP_SOCD_LEFT, false);
        if (down[APP_SOCD_RIGHT]) event(&s, APP_SOCD_RIGHT, false);
        CHECK(none());
#undef EXPECTED
    }

    /* The vertical pair is independent of the horizontal one. */
    event(&s, APP_SOCD_UP, true); event(&s, APP_SOCD_LEFT, true);
    CHECK(host[APP_SOCD_UP] && host[APP_SOCD_LEFT]);
    event(&s, APP_SOCD_DOWN, true);
    CHECK(host[APP_SOCD_DOWN] && !host[APP_SOCD_UP] && host[APP_SOCD_LEFT]);
    event(&s, APP_SOCD_DOWN, false); event(&s, APP_SOCD_UP, false); event(&s, APP_SOCD_LEFT, false);
    CHECK(none());

    /* A release the tracker never saw pressed passes straight through. */
    { const app_socd_result_t r = app_socd_event(&s, APP_SOCD_LEFT, false); CHECK(r.pass_through && r.count == 0); }
    /* A repeated press of a held key is swallowed (QMK sends one press anyway). */
    event(&s, APP_SOCD_LEFT, true);
    { const app_socd_result_t r = app_socd_event(&s, APP_SOCD_LEFT, true); CHECK(!r.pass_through && r.count == 0); }
    event(&s, APP_SOCD_LEFT, false); CHECK(none());

    /* Disarm mid-hold: the silenced key is pressed again, nothing is lost. */
    event(&s, APP_SOCD_LEFT, true); event(&s, APP_SOCD_RIGHT, true); CHECK(only(APP_SOCD_RIGHT));
    {
        app_socd_key_t press[APP_SOCD_KEY_COUNT];
        const uint8_t n = app_socd_disarm(&s, press);
        CHECK(n == 1 && press[0] == APP_SOCD_LEFT);
        for (uint8_t i = 0; i < n; i++) set_host(press[i], true);
        CHECK(host[APP_SOCD_LEFT] && host[APP_SOCD_RIGHT]);
        CHECK(app_socd_disarm(&s, NULL) == 0);
    }
    /* After disarm every release passes through like plain keys. */
    event(&s, APP_SOCD_LEFT, false); event(&s, APP_SOCD_RIGHT, false); CHECK(none());

    /* Unknown keys and a NULL tracker are harmless. */
    { const app_socd_result_t r = app_socd_event(&s, APP_SOCD_NONE, true); CHECK(r.pass_through && r.count == 0); }
    { const app_socd_result_t r = app_socd_event(NULL, APP_SOCD_LEFT, true); CHECK(r.pass_through && r.count == 0); }
    app_socd_init(NULL);

    printf("PASS: socd %u checks. Last input priority verified; no key ever reported with its opposite.\n", checks);
    return 0;
}
