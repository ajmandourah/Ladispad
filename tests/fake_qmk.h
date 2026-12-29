/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Just enough of QMK to compile screen.c on a PC. */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define OLED_DISPLAY_WIDTH 128
#define OLED_DISPLAY_HEIGHT 32
#define OLED_MATRIX_SIZE 512
#define MATRIX_ROWS 1
#define MATRIX_COLS 11
#define NUM_ENCODERS 2

void     oled_write_raw_byte(const char data, uint16_t index);
bool     oled_on(void);
bool     oled_off(void);
uint8_t  oled_set_brightness(uint8_t level);
uint32_t timer_read32(void);
uint32_t timer_elapsed32(uint32_t since);
void     raw_hid_send(uint8_t *data, uint8_t length);
#define KEYLOC_ENCODER_CW 253
#define KEYLOC_ENCODER_CCW 252
