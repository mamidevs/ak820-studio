// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

/* Key rows are read on their own counter inside the LED PWM period instead of
 * following the LED row (one key row per three periods, a full pass every 18
 * periods ~ 8 ms). Needs firmware/patches/matrix_fast_scan.diff on
 * drivers/led/sn32f2xx.c; without the patch the define is ignored. */
#define SN32F2XX_MATRIX_FAST_SCAN

/* Rows read per PWM period while game mode is on: 2 -> full pass in 3 periods
 * (~1.4 ms). 1 outside game mode (~2.8 ms, still 3x the stock pass). */
#define GAME_MODE_SCAN_ROWS 2
