/* SPDX-License-Identifier: GPL-2.0-only */
/* What the Saturn's peripherals report. See perdev.h. */

#include <strings.h>
#include "perdev.h"

static const char *const names[PERDEV_COUNT] = {
	[PERDEV_PAD]   = "pad",
	[PERDEV_MOUSE] = "mouse",
	[PERDEV_KEYBOARD] = "keyboard",
	[PERDEV_3DPAD] = "3dpad",
	[PERDEV_3DPAD_DIGITAL] = "3dpad-digital",
	[PERDEV_WHEEL] = "wheel",
};

int perdev_FromName(const char *name)
{
	for (int i = 0; i < PERDEV_COUNT; i++) {
		if (strcasecmp(name, names[i]) == 0)
			return i;
	}
	return -1;
}

const char *perdev_Name(PerDevice dev)
{
	return (unsigned)dev < PERDEV_COUNT ? names[dev] : "?";
}

void perdev_EncodeMouse(int dx, int dy, unsigned buttons, uint8_t out[PERDEV_MOUSE_BYTES])
{
	unsigned flags = 0;

	/* the Saturn's Y goes up, the host's goes down */
	dy = -dy;
	if (dx < 0)
		flags |= 0x1;
	if (dy < 0)
		flags |= 0x2;
	if (dx > 255 || dx < -256) {
		flags |= 0x4;
		dx = dx < 0 ? -256 : 255;
	}
	if (dy > 255 || dy < -256) {
		flags |= 0x8;
		dy = dy < 0 ? -256 : 255;
	}
	out[0] = (flags << 4) | (buttons & 0xF);
	out[1] = dx & 0xFF;
	out[2] = dy & 0xFF;
}

/* ---- keyboard ---- */

#include <string.h>

/* USB HID usage -> scan code, the table of Mednafen's keyboard.cpp */
static const uint8_t hid_letters[26] = {	/* usage 0x04 'a' .. 0x1D 'z' */
	0x1C, 0x32, 0x21, 0x23, 0x24, 0x2B, 0x34, 0x33, 0x43, 0x3B, 0x42, 0x4B, 0x3A,
	0x31, 0x44, 0x4D, 0x15, 0x2D, 0x1B, 0x2C, 0x3C, 0x2A, 0x1D, 0x22, 0x35, 0x1A,
};
static const uint8_t hid_digits[10] = {		/* usage 0x1E '1' .. 0x27 '0' */
	0x16, 0x1E, 0x26, 0x25, 0x2E, 0x36, 0x3D, 0x3E, 0x46, 0x45,
};
static const uint8_t hid_misc[] = {		/* usage 0x28 Enter .. 0x39 Caps Lock */
	0x5A, 0x76, 0x66, 0x0D, 0x29, 0x4E, 0x55, 0x54, 0x5B, 0x5D, 0x5D, 0x4C, 0x52, 0x0E,
	0x41, 0x49, 0x4A, 0x58,
};
static const uint8_t hid_fkeys[12] = {		/* usage 0x3A F1 .. 0x45 F12 */
	0x05, 0x06, 0x04, 0x0C, 0x03, 0x0B, 0x83, 0x0A, 0x01, 0x09, 0x78, 0x07,
};
static const uint8_t hid_nav[] = {		/* usage 0x46 Print Screen .. 0x52 Up */
	0x84, 0x7E, 0x82, 0x81, 0x87, 0x8B, 0x85, 0x88, 0x8C, 0x8D, 0x86, 0x8A, 0x89,
};
static const uint8_t hid_keypad[] = {		/* usage 0x53 Num Lock .. 0x63 Keypad . */
	0x77, 0x80, 0x7C, 0x7B, 0x79, 0x19,
	0x69, 0x72, 0x7A, 0x6B, 0x73, 0x74, 0x6C, 0x75, 0x7D, 0x70, 0x71,
};
static const uint8_t hid_mods[8] = {		/* usage 0xE0 Left Ctrl .. 0xE7; the GUI keys are not on it */
	0x14, 0x12, 0x11, 0, 0x18, 0x59, 0x17, 0,
};

#define COUNT(a) ((unsigned)(sizeof(a) / sizeof((a)[0])))

int perdev_HidToScan(unsigned u)
{
	if (u >= 0x04 && u < 0x04 + COUNT(hid_letters))
		return hid_letters[u - 0x04];
	if (u >= 0x1E && u < 0x1E + COUNT(hid_digits))
		return hid_digits[u - 0x1E];
	if (u >= 0x28 && u < 0x28 + COUNT(hid_misc))
		return hid_misc[u - 0x28];
	if (u >= 0x3A && u < 0x3A + COUNT(hid_fkeys))
		return hid_fkeys[u - 0x3A];
	if (u >= 0x46 && u < 0x46 + COUNT(hid_nav))
		return hid_nav[u - 0x46];
	if (u >= 0x53 && u < 0x53 + COUNT(hid_keypad))
		return hid_keypad[u - 0x53];
	if (u >= 0xE0 && u < 0xE0 + COUNT(hid_mods) && hid_mods[u - 0xE0])
		return hid_mods[u - 0xE0];
	return -1;
}

void perdev_KeyboardInit(PerKeyboard *kb)
{
	memset(kb, 0, sizeof(*kb));
	kb->rep_sc = -1;
}

static int kbd_push(PerKeyboard *kb, unsigned entry, int room)
{
	if (kb->cnt >= PERDEV_KBD_FIFO - room)
		return 0;
	kb->fifo[kb->wr] = entry;
	kb->wr = (kb->wr + 1) % PERDEV_KBD_FIFO;
	kb->cnt++;
	return 1;
}

void perdev_KeyboardUpdate(PerKeyboard *kb, const uint64_t keys[4], int elapsed_us)
{
	if (kb->rep_us > 0)
		kb->rep_us -= elapsed_us;

	for (int i = 0; i < 4; i++) {
		uint64_t diff = keys[i] ^ kb->processed[i];

		for (int bp = 0; bp < 64; bp++) {
			uint64_t mask = (uint64_t)1 << bp;
			int sc = (i << 6) + bp;

			if (!(diff & mask))
				continue;
			/* Pause is only ever a make with a break straight after, and needs room for both */
			if (kb->cnt >= PERDEV_KBD_FIFO - (sc == 0x82))
				return;
			if (keys[i] & mask) {
				kb->rep_sc = sc;
				kb->rep_us = 400000;
				kbd_push(kb, 0x800 | sc, 0);
			}
			if (!(keys[i] & mask) == (sc != 0x82)) {
				if (kb->rep_sc == sc)
					kb->rep_sc = -1;
				kbd_push(kb, 0x100 | sc, 0);
			}
			kb->processed[i] = (kb->processed[i] & ~mask) | (keys[i] & mask);
		}
	}
	if (kb->rep_sc >= 0) {
		while (kb->rep_us <= 0) {
			if (!kbd_push(kb, 0x800 | kb->rep_sc, 0))
				return;
			kb->rep_us += 33333;
		}
	}
}

void perdev_EncodeKeyboard(PerKeyboard *kb, uint8_t out[PERDEV_KEYBOARD_BYTES])
{
	unsigned simbutt = kb->simbutt;
	unsigned lock = kb->lock;
	int mkbrk = kb->mkbrk;

	/* what was reported is gone from the next one, apart from the scan code */
	mkbrk = (uint8_t)mkbrk;
	if (kb->cnt) {
		unsigned e = kb->fifo[kb->rd];
		unsigned p = (e & 0x800) != 0;

		kb->rd = (kb->rd + 1) % PERDEV_KBD_FIFO;
		kb->cnt--;
		mkbrk = e;
		switch (e & 0xFF) {
		case 0x89: simbutt = (simbutt & ~(1u <<  0) & ~(p << 1)) | (p << 0); break;	/* Up */
		case 0x8A: simbutt = (simbutt & ~(1u <<  1) & ~(p << 0)) | (p << 1); break;	/* Down */
		case 0x86: simbutt = (simbutt & ~(1u <<  2) & ~(p << 3)) | (p << 2); break;	/* Left */
		case 0x8D: simbutt = (simbutt & ~(1u <<  3) & ~(p << 2)) | (p << 3); break;	/* Right */
		case 0x22: simbutt = (simbutt & ~(1u <<  4)) | (p <<  4); break;		/* X */
		case 0x21: simbutt = (simbutt & ~(1u <<  5)) | (p <<  5); break;		/* C */
		case 0x1A: simbutt = (simbutt & ~(1u <<  6)) | (p <<  6); break;		/* Z */
		case 0x76: simbutt = (simbutt & ~(1u <<  7)) | (p <<  7); break;		/* Esc */
		case 0x23: simbutt = (simbutt & ~(1u <<  8)) | (p <<  8); break;		/* D */
		case 0x1B: simbutt = (simbutt & ~(1u <<  9)) | (p <<  9); break;		/* S */
		case 0x1C: simbutt = (simbutt & ~(1u << 10)) | (p << 10); break;		/* A */
		case 0x24: simbutt = (simbutt & ~(1u << 11)) | (p << 11); break;		/* E */
		case 0x15: simbutt = (simbutt & ~(1u << 15)) | (p << 15); break;		/* Q */
		case 0x7E: lock ^= p ? 0x1 : 0; break;						/* Scroll Lock */
		case 0x77: lock ^= p ? 0x2 : 0; break;						/* Num Lock */
		case 0x58: lock ^= p ? 0x4 : 0; break;						/* Caps Lock */
		}
	}
	out[0] = ~simbutt & 0xFF;
	out[1] = (((~simbutt >> 8) & 0xF) << 4) | ((~simbutt >> 12) & 0x8);
	out[2] = (lock << 4) | (((mkbrk >> 8) & 0xF) | 0x6);
	out[3] = mkbrk & 0xFF;

	kb->simbutt = simbutt;
	kb->lock = lock;
	kb->mkbrk = mkbrk;
}

/* ---- 3D Control Pad and Arcade Racer ---- */

#define BTN_L	0x0800
#define BTN_R	0x8000
#define BTN_LEFT	0x0040
#define BTN_RIGHT	0x0080

static int clamp255(int v)
{
	return v < 0 ? 0 : v > 255 ? 255 : v;
}

void perdev_Encode3DPad(PerReport *rep, unsigned btn, int x, int y, int l, int r, int analog)
{
	if (!analog) {
		rep->id = PERDEV_ID_PAD;
		rep->len = 2;
		rep->data[0] = ~btn & 0xFF;
		rep->data[1] = ~(btn >> 8) & 0xFF;
		return;
	}
	l = clamp255(l);
	r = clamp255(r);
	if (l >= 0x8E)
		btn |= BTN_L;
	if (r >= 0x8E)
		btn |= BTN_R;
	rep->id = PERDEV_ID_3DPAD;
	rep->len = 6;
	rep->data[0] = ~btn & 0xFF;
	rep->data[1] = ~(btn >> 8) & 0xFF;
	rep->data[2] = clamp255(x + 128);
	rep->data[3] = clamp255(128 - y);
	rep->data[4] = l;
	rep->data[5] = r;
}

void perdev_EncodeWheel(PerReport *rep, PerWheel *state, unsigned btn, int x)
{
	int wheel = 1 + clamp255(x + 128) * 253 / 255;

	if (wheel <= 0x67)
		state->left = 1;
	else if (wheel >= 0x6F)
		state->left = 0;
	if (wheel >= 0x97)
		state->right = 1;
	else if (wheel <= 0x8F)
		state->right = 0;
	btn &= ~(BTN_LEFT | BTN_RIGHT);
	if (state->left)
		btn |= BTN_LEFT;
	if (state->right)
		btn |= BTN_RIGHT;
	rep->id = PERDEV_ID_WHEEL;
	rep->len = 3;
	rep->data[0] = ~btn & 0xFF;
	rep->data[1] = ~(btn >> 8) & 0xFF;
	rep->data[2] = wheel;
}
