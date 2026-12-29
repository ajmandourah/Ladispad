/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once

/* screen.c turns the OLED on and off itself; the driver's timer would restart on every redraw. */
#define OLED_TIMEOUT 0
/* Full brightness wears the OLED faster and is not needed on a desk. */
#define OLED_BRIGHTNESS 100
