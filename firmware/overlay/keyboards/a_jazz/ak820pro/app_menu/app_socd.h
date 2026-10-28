#ifndef AK820_APP_SOCD_H
#define AK820_APP_SOCD_H
/* Portable SOCD ("Snap Tap") resolver: last input priority for the two
 * opposing movement pairs. No firmware calls; the caller maps keycodes in and
 * emits the returned extra key operations. Mechanical switches only give
 * contact on/off, so this is the closest software substitute for a magnetic
 * switch's rapid trigger: the newest direction wins the instant it is pressed.
 */
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    APP_SOCD_NONE = 0,
    APP_SOCD_LEFT,  /* A */
    APP_SOCD_RIGHT, /* D */
    APP_SOCD_UP,    /* W */
    APP_SOCD_DOWN,  /* S */
    APP_SOCD_KEY_COUNT
} app_socd_key_t;

typedef struct {
    bool down[APP_SOCD_KEY_COUNT];     /* physically held */
    bool reported[APP_SOCD_KEY_COUNT]; /* currently sent to the host */
} app_socd_t;

typedef struct {
    app_socd_key_t key;
    bool press; /* false = release */
} app_socd_op_t;

typedef struct {
    /* Extra operations to send, in order, BEFORE the caller's own handling of
     * the event. On a press they only ever release the opposite key. */
    app_socd_op_t ops[2];
    uint8_t count;
    /* false: the caller must NOT send the event itself (it was already covered
     * by ops, so the opposite key's re-press lands after this key's release). */
    bool pass_through;
} app_socd_result_t;

void app_socd_init(app_socd_t *socd);
app_socd_key_t app_socd_opposite(app_socd_key_t key);
app_socd_result_t app_socd_event(app_socd_t *socd, app_socd_key_t key, bool pressed);
/* Feature turned off mid-hold: every key that is physically held but silenced
 * must be reported again. The caller presses each key this returns; the
 * tracker then forgets everything (later releases pass straight through). */
uint8_t app_socd_disarm(app_socd_t *socd, app_socd_key_t press[APP_SOCD_KEY_COUNT]);

#endif
