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
	PERDEV_KEYBOARD,	/* Saturn keyboard, what The Typing of the Dead and Saturn BASIC take */
	PERDEV_COUNT
} PerDevice;

/* "pad", "mouse", "keyboard"; -1 for a name it does not know. Not case sensitive. */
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

/* Saturn keyboard: ID 0x34 and four bytes, as Mednafen's ss/input/keyboard.cpp
 * reports it (the Saturn's PS/2 adapter and the keyboard it came with).
 *  byte 0, 1: the arrow keys and Z X C, Esc, A S D E Q as pad buttons, held low
 *  byte 2:    high nibble the locks (1 Scroll, 2 Num, 4 Caps), low nibble 0x6
 *             with 0x8 added on a make and 0x1 on a break
 *  byte 3:    the scan code of that make or break
 * A key is a PS/2 scan code set 2 number, 0..0x7F, and the extended keys
 * (those with an E0 in front) at 0x80 + their slot in the table of
 * keyboard.cpp. Keys are a 256 bit mask, 4 words. */
#define PERDEV_ID_KEYBOARD	0x34
#define PERDEV_KEYBOARD_BYTES	4
#define PERDEV_KBD_FIFO		16

typedef struct {
	uint64_t processed[4];		/* the keys the Saturn has been told about */
	uint16_t fifo[PERDEV_KBD_FIFO];	/* 0x800 | code for a make, 0x100 | code for a break */
	int rd, wr, cnt;
	int rep_sc;			/* the key that repeats, or -1 */
	int rep_us;			/* time to its next repeat */
	uint16_t simbutt;		/* the pad buttons the keys make */
	uint8_t lock;
	int16_t mkbrk;			/* what was last reported */
} PerKeyboard;

void perdev_KeyboardInit(PerKeyboard *kb);

/* The Saturn scan code of a USB HID usage (the number a USB keyboard sends), or
 * -1 for a key the Saturn's keyboard does not have. */
int perdev_HidToScan(unsigned usage);

/* Notes which keys are down now. keys is the 4 words of held scan codes, and
 * elapsed_us how long it has been since the last call, for the repeat. */
void perdev_KeyboardUpdate(PerKeyboard *kb, const uint64_t keys[4], int elapsed_us);

/* The four bytes for one read of the keyboard. One make or break goes out per
 * read, in the order they happened. */
void perdev_EncodeKeyboard(PerKeyboard *kb, uint8_t out[PERDEV_KEYBOARD_BYTES]);

#endif
