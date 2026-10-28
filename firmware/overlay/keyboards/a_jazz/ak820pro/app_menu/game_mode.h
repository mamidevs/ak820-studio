#pragma once
/* Game mode (QMK side). One switch that trades the desk features for input
 * latency: route to the 2.4 GHz dongle, Windows layer + Win lock, static
 * lighting, no LCD streaming, denser key-matrix scanning and optional SOCD.
 * Settings persist in the keyboard EEPROM block (see ak820pro.c). */
#include <stdbool.h>
#include <stdint.h>
#include "quantum.h"

/* Persisted flag bits. Bit 0 is the mode itself so it survives a power cycle. */
#define GAME_FLAG_ON         0x01u
#define GAME_FLAG_AUTO_24G   0x02u /* slider / route on 2.4 GHz enters, leaving exits */
#define GAME_FLAG_SOCD       0x04u /* Snap Tap: last input wins on A/D and W/S */
#define GAME_FLAG_WIN_LAYOUT 0x08u /* force the Windows base layer while on */
#define GAME_FLAG_RGB_STATIC 0x10u /* solid colour instead of an animated effect */
#define GAME_FLAG_DEFAULTS   (GAME_FLAG_AUTO_24G | GAME_FLAG_WIN_LAYOUT | GAME_FLAG_RGB_STATIC)
#define GAME_FLAG_MAGIC      0xA5u /* marks a written flag byte in the EEPROM block */

#ifndef GAME_MODE_SCAN_ROWS
#    define GAME_MODE_SCAN_ROWS 2 /* key rows read per LED PWM period while on */
#endif

/* Restore from EEPROM. `valid` false means a fresh block: defaults apply. */
void game_mode_init(uint8_t stored_flags, bool valid);
bool game_mode_active(void);
uint8_t game_mode_flags(void);
void game_mode_set(bool on);
void game_mode_toggle(void);
/* Replaces the option bits; the ON bit is ignored here (use game_mode_set). */
void game_mode_set_flags(uint8_t flags);
/* True once per change that must be written to EEPROM; returns the byte. */
bool game_mode_take_dirty(uint8_t *flags_out);
/* Route changed (slider or on-screen): 0 USB, 1 Bluetooth, 2 dongle. */
void game_mode_on_route(uint8_t route);
/* The Mac/Windows switch moved: re-assert the Windows layer while on. */
void game_mode_on_layout_switch(void);
/* process_record_kb hook. false = fully handled, stop processing. */
bool game_mode_process(uint16_t keycode, keyrecord_t *record);
