/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

#include <stdint.h>
#include <stdbool.h>

/*
 * Lets a PC app draw on the OLED over raw HID, next to VIA and Vial.
 *
 * Every message is 32 bytes and starts with SCREEN_CMD and a sub-command. The pad answers each one with the same
 * buffer (via.c sends it), with the fields below filled in. Unknown sub-commands come back with byte 0 set to 0xFF,
 * which is also what firmware without this file answers.
 *
 *   HELLO    ->                                <- 2:'A' 3:'K' 4:version 5:width 6:height 7:keys 8:encoders
 *   CHUNK    -> 2:chunk index 4..31:28 bytes   <- 3:key press counter
 *   DISPLAY  -> 2:on 3:brightness              <- 4:1 if a session started since the last DISPLAY 5:key press counter
 *   KEY      ->                                <- same fields as the event below, for the last key
 *   KEY event (sent by the pad during a session)  2:key index 3:state 4..5:QMK keycode, high byte first 6:press counter
 *
 * State is 0 for a release, 1 for a press and 2 for one step of a dial. A dial has the same index as its push button.
 *
 * The image is in SSD1306 page order: byte = page * 128 + column, bit 0 is the top pixel of the page.
 * A session starts with the first CHUNK or DISPLAY and ends after SCREEN_HOST_TIMEOUT without a message.
 * A new session means the image must be sent in full, because the logo may have replaced it.
 */
#define SCREEN_CMD 0xA0
#define SCREEN_PROTOCOL_VERSION 1
#define SCREEN_CHUNK_BYTES 28

#define SCREEN_HOST_TIMEOUT 15000UL
#define SCREEN_LOGO_TIMEOUT 60000UL

enum screen_command {
    SCREEN_HELLO   = 0x00,
    SCREEN_CHUNK   = 0x01,
    SCREEN_DISPLAY = 0x02,
    SCREEN_KEY     = 0x03,
};

/* Call from oled_task_user. draw_logo runs only while no app is in control and the pad was used recently. */
void screen_task(void (*draw_logo)(void));

/* Call from process_record_user for every key and encoder event. */
void screen_key_event(uint8_t row, uint8_t col, uint16_t keycode, bool pressed);
