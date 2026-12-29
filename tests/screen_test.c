/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Runs keymaps/vial/screen.c on a PC with a fake OLED, clock and USB. Build and run: see README. */
#include <stdio.h>
#include <string.h>
#include "fake_qmk.h"
#include "../keymaps/vial/screen.h"

uint8_t  fake_oled[OLED_MATRIX_SIZE + 1];
bool     fake_on = true;
uint8_t  fake_brightness;
uint32_t fake_now;
uint8_t  fake_sent[32];
int      fake_sent_count;

void     oled_write_raw_byte(const char data, uint16_t index) { fake_oled[index] = (uint8_t)data; }
bool     oled_on(void) { return fake_on = true; }
bool     oled_off(void) { fake_on = false; return true; }
uint8_t  oled_set_brightness(uint8_t level) { return fake_brightness = level; }
uint32_t timer_read32(void) { return fake_now; }
uint32_t timer_elapsed32(uint32_t since) { return fake_now - since; }
void     raw_hid_send(uint8_t *data, uint8_t length) { memcpy(fake_sent, data, length); fake_sent_count++; }

void raw_hid_receive_kb(uint8_t *data, uint8_t length);

static int  failures, logo_draws;
static void logo(void) { logo_draws++; }
#define CHECK(condition) do { if (!(condition)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

static uint8_t msg[32];
static void    ask(uint8_t sub, uint8_t a, uint8_t b) {
    memset(msg, 0, sizeof(msg));
    msg[0] = SCREEN_CMD; msg[1] = sub; msg[2] = a; msg[3] = b;
    raw_hid_receive_kb(msg, sizeof(msg));
}

int main(void) {
    /* Standalone: logo, then dark, then a key wakes it. No events are sent without a session. */
    screen_task(logo);
    CHECK(fake_on && logo_draws == 1);
    fake_now += SCREEN_LOGO_TIMEOUT + 1;
    screen_task(logo);
    CHECK(!fake_on && logo_draws == 1);
    screen_key_event(0, 1, 0x69, true);
    screen_task(logo);
    CHECK(fake_on && logo_draws == 2 && fake_sent_count == 0);

    /* Hello describes the pad and does not take over the screen. */
    ask(SCREEN_HELLO, 0, 0);
    CHECK(msg[2] == 'A' && msg[3] == 'K' && msg[4] == 1 && msg[5] == 128 && msg[6] == 32 && msg[7] == 11 && msg[8] == 2);
    screen_task(logo);
    CHECK(logo_draws == 3);

    /* Unknown commands are refused. */
    ask(0x7F, 0, 0);
    CHECK(msg[0] == 0xFF);
    memset(msg, 0x55, sizeof(msg));
    raw_hid_receive_kb(msg, sizeof(msg));
    CHECK(msg[0] == 0xFF);

    /* A full frame lands byte for byte, and nothing is written past the end by the last or a bogus chunk. */
    fake_oled[OLED_MATRIX_SIZE] = 0xEE;
    for (int c = 0; c < 19; c++) {
        memset(msg, 0, sizeof(msg));
        msg[0] = SCREEN_CMD; msg[1] = SCREEN_CHUNK; msg[2] = c;
        for (int i = 0; i < 28; i++) msg[4 + i] = (uint8_t)((c * 28 + i) * 7);
        raw_hid_receive_kb(msg, sizeof(msg));
    }
    int wrong = 0;
    for (int i = 0; i < OLED_MATRIX_SIZE; i++) wrong += fake_oled[i] != (uint8_t)(i * 7);
    CHECK(wrong == 0 && fake_oled[OLED_MATRIX_SIZE] == 0xEE);
    ask(SCREEN_CHUNK, 255, 0);
    CHECK(fake_oled[OLED_MATRIX_SIZE] == 0xEE);

    /* The app decides on and off, and the logo stays away during a session. */
    screen_task(logo);
    CHECK(!fake_on && logo_draws == 3);
    ask(SCREEN_DISPLAY, 1, 90);
    CHECK(msg[4] == 1 && fake_brightness == 90);
    ask(SCREEN_DISPLAY, 1, 90);
    CHECK(msg[4] == 0);
    screen_task(logo);
    CHECK(fake_on && logo_draws == 3);

    /* Key events carry index, state, keycode and counter. */
    screen_key_event(0, 4, 0x1234, true);
    CHECK(fake_sent_count == 1 && fake_sent[0] == SCREEN_CMD && fake_sent[1] == SCREEN_KEY && fake_sent[2] == 4 && fake_sent[3] == 1);
    CHECK(fake_sent[4] == 0x12 && fake_sent[5] == 0x34 && fake_sent[6] == 2);
    screen_key_event(0, 4, 0x1234, false);
    CHECK(fake_sent_count == 2 && fake_sent[3] == 0 && fake_sent[6] == 2);
    ask(SCREEN_DISPLAY, 1, 90);
    CHECK(msg[5] == 2);
    ask(SCREEN_KEY, 0, 0);
    CHECK(msg[2] == 4 && msg[4] == 0x12 && msg[5] == 0x34 && msg[6] == 2);

    /* A dial step is one message with the index of the dial's button. Other rows (combos) are not reported. */
    screen_key_event(KEYLOC_ENCODER_CW, 1, 0xA9, true);
    screen_key_event(KEYLOC_ENCODER_CW, 1, 0xA9, false);
    CHECK(fake_sent_count == 3 && fake_sent[2] == 10 && fake_sent[3] == 2 && fake_sent[5] == 0xA9 && fake_sent[6] == 3);
    screen_key_event(KEYLOC_ENCODER_CCW, 0, 0xFA, true);
    CHECK(fake_sent_count == 4 && fake_sent[2] == 9 && fake_sent[3] == 2 && fake_sent[5] == 0xFA && fake_sent[6] == 4);
    screen_key_event(254, 0, 0x04, true);
    CHECK(fake_sent_count == 4);

    /* Failsafe: a silent app means a dark screen, a key shows the logo, and the app is told to resend everything. */
    fake_now += SCREEN_HOST_TIMEOUT + 1;
    screen_task(logo);
    CHECK(!fake_on && logo_draws == 3);
    screen_key_event(0, 0, 0x68, true);
    screen_task(logo);
    CHECK(fake_on && logo_draws == 4 && fake_sent_count == 4);
    ask(SCREEN_CHUNK, 3, 0); /* a changed part of the image can be the first message after the gap */
    ask(SCREEN_DISPLAY, 1, 90);
    CHECK(msg[4] == 1);
    ask(SCREEN_DISPLAY, 1, 90);
    CHECK(msg[4] == 0);

    printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
