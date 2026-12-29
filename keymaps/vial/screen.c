/* SPDX-License-Identifier: GPL-2.0-or-later */
#include QMK_KEYBOARD_H
#include "raw_hid.h"
#include "screen.h"

#define MESSAGE_BYTES 32
#define UNHANDLED 0xFF

static bool     host_active;
static bool     host_wants_on;
static bool     session_is_news; /* a session started and DISPLAY has not said so yet */
static uint32_t host_seen;

static bool     awake = true;
static uint32_t last_use;

static uint8_t  key_index;
static uint8_t  key_state;
static uint16_t key_code;
static uint8_t  press_count;

static void touch_session(void) {
    if (!host_active) {
        host_active     = true;
        host_wants_on   = false;
        session_is_news = true;
    }
    host_seen = timer_read32();
}

static void fill_key(uint8_t *data) {
    data[0] = SCREEN_CMD;
    data[1] = SCREEN_KEY;
    data[2] = key_index;
    data[3] = key_state;
    data[4] = key_code >> 8;
    data[5] = key_code & 0xFF;
    data[6] = press_count;
}

void raw_hid_receive_kb(uint8_t *data, uint8_t length) {
    if (length < MESSAGE_BYTES || data[0] != SCREEN_CMD) {
        data[0] = UNHANDLED;
        return;
    }
    switch (data[1]) {
        case SCREEN_HELLO:
            data[2] = 'A';
            data[3] = 'K';
            data[4] = SCREEN_PROTOCOL_VERSION;
            data[5] = OLED_DISPLAY_WIDTH;
            data[6] = OLED_DISPLAY_HEIGHT;
            data[7] = MATRIX_COLS;
            data[8] = NUM_ENCODERS;
            break;
        case SCREEN_CHUNK: {
            uint16_t start = (uint16_t)data[2] * SCREEN_CHUNK_BYTES;
            /* The driver's own bounds check is off by one, so the range is checked here. */
            for (uint8_t i = 0; i < SCREEN_CHUNK_BYTES && start + i < OLED_MATRIX_SIZE; i++) {
                oled_write_raw_byte(data[4 + i], start + i);
            }
            touch_session();
            data[3] = press_count;
            break;
        }
        case SCREEN_DISPLAY:
            touch_session();
            host_wants_on = data[2];
            oled_set_brightness(data[3]);
            data[4]         = session_is_news;
            data[5]         = press_count;
            session_is_news = false;
            break;
        case SCREEN_KEY:
            fill_key(data);
            break;
        default:
            data[0] = UNHANDLED;
            break;
    }
}

void screen_key_event(uint8_t row, uint8_t col, uint16_t keycode, bool pressed) {
    last_use = timer_read32();
    awake    = true;

    if (row < MATRIX_ROWS) {
        key_index = col;
        key_state = pressed;
    } else if ((row == KEYLOC_ENCODER_CW || row == KEYLOC_ENCODER_CCW) && pressed) {
        /* Push buttons of the dials are the last keys. A step has no useful release, so only the press is sent. */
        key_index = MATRIX_COLS - NUM_ENCODERS + col;
        key_state = 2;
    } else {
        return;
    }
    key_code = keycode;
    if (pressed) press_count++;

    /* Only during a session: Vial would mistake an unexpected message for an answer. */
    if (!host_active) return;
    uint8_t data[MESSAGE_BYTES] = {0};
    fill_key(data);
    raw_hid_send(data, sizeof(data));
}

void screen_task(void (*draw_logo)(void)) {
    if (host_active && timer_elapsed32(host_seen) > SCREEN_HOST_TIMEOUT) {
        /* The app closed or crashed. Go dark instead of leaving its last image burning in. */
        host_active = false;
        awake       = false;
    }
    if (host_active) {
        if (host_wants_on) {
            oled_on();
        } else {
            oled_off();
        }
        return;
    }
    if (awake && timer_elapsed32(last_use) > SCREEN_LOGO_TIMEOUT) awake = false;
    if (awake) {
        draw_logo();
        oled_on();
    } else {
        oled_off();
    }
}
