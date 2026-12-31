/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * What the Saturn's peripherals report through the SMPC, as the bytes INTBACK
 * hands out for them, with no libogc in here so it is tested on the host
 * (tests/perdev_test.c). The formats are the ones Mednafen's ss/input has.
 */
#ifndef PERDEV_H
#define PERDEV_H

#include <stdint.h>

/* What can be in a port */
typedef enum {
	PERDEV_PAD = 0,		/* the digital control pad, what every port had so far */
	PERDEV_MOUSE,		/* Shuttle Mouse */
	PERDEV_COUNT
} PerDevice;

/* "pad", "mouse"; -1 for a name it does not know. Not case sensitive. */
int perdev_FromName(const char *name);
const char *perdev_Name(PerDevice dev);

/* Shuttle Mouse: ID 0xE3 and three bytes.
 *  byte 0: bit 7 Y overflow, 6 X overflow, 5 Y negative, 4 X negative,
 *          3 Start, 2 Middle, 1 Right, 0 Left
 *  byte 1: X movement, byte 2: Y movement (the low 8 bits of two's complement)
 * dx and dy are how far the host mouse moved since the last report, right and
 * down being positive. The Saturn counts up as positive, and 9 bits is all it
 * has: a bigger move is clamped to -256..255 with the overflow bit set.
 * buttons: bit 0 Left, 1 Right, 2 Middle, 3 Start. */
#define PERDEV_ID_MOUSE		0xE3
#define PERDEV_MOUSE_BYTES	3
void perdev_EncodeMouse(int dx, int dy, unsigned buttons, uint8_t out[PERDEV_MOUSE_BYTES]);

#endif
