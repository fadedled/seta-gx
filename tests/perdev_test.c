/* SPDX-License-Identifier: GPL-2.0-only */
/* Host tests for src/perdev.c: make -C tests */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/perdev.h"

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
	printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define CHECK_EQ(a, b) do { long long _a = (a), _b = (b); checks++; if (_a != _b) { failures++; \
	printf("FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

/* The mouse as Mednafen's ss/input/mouse.cpp reports it on the bus: nibbles
 * 3 to 8 of its buffer, which the SMPC packs into the three bytes of INTBACK. */
static void mednafen_mouse(int accum_x, int accum_y_host, unsigned buttons, uint8_t out[3])
{
	int accum_xdelta = accum_x, accum_ydelta = -accum_y_host;	/* accum_ydelta -= data[2] */
	uint8_t flags = 0, buffer[9];

	if (accum_xdelta < 0)
		flags |= 0x1;
	if (accum_ydelta < 0)
		flags |= 0x2;
	if (accum_xdelta > 255 || accum_xdelta < -256) {
		flags |= 0x4;
		accum_xdelta = (accum_xdelta < 0) ? -256 : 255;
	}
	if (accum_ydelta > 255 || accum_ydelta < -256) {
		flags |= 0x8;
		accum_ydelta = (accum_ydelta < 0) ? -256 : 255;
	}
	buffer[3] = flags;
	buffer[4] = buttons & 0xF;
	buffer[5] = (accum_xdelta >> 4) & 0xF;
	buffer[6] = (accum_xdelta >> 0) & 0xF;
	buffer[7] = (accum_ydelta >> 4) & 0xF;
	buffer[8] = (accum_ydelta >> 0) & 0xF;
	out[0] = (buffer[3] << 4) | buffer[4];
	out[1] = (buffer[5] << 4) | buffer[6];
	out[2] = (buffer[7] << 4) | buffer[8];
}

static void test_mouse_against_mednafen(void)
{
	uint8_t a[3], b[3];
	static const int edge[] = { 0, 1, -1, 127, 128, -128, -129, 254, 255, 256, 257, -255, -256, -257, 1000, -1000 };

	for (unsigned i = 0; i < sizeof(edge) / sizeof(edge[0]); i++) {
		for (unsigned j = 0; j < sizeof(edge) / sizeof(edge[0]); j++) {
			for (unsigned btn = 0; btn < 16; btn++) {
				perdev_EncodeMouse(edge[i], edge[j], btn, a);
				mednafen_mouse(edge[i], edge[j], btn, b);
				CHECK(memcmp(a, b, 3) == 0);
			}
		}
	}
	srand(7);
	for (int n = 0; n < 20000; n++) {
		int dx = rand() % 1200 - 600, dy = rand() % 1200 - 600;
		unsigned btn = rand() & 15;

		perdev_EncodeMouse(dx, dy, btn, a);
		mednafen_mouse(dx, dy, btn, b);
		CHECK(memcmp(a, b, 3) == 0);
	}
}

static void test_mouse_known_values(void)
{
	uint8_t o[3];

	perdev_EncodeMouse(0, 0, 0, o);
	CHECK(o[0] == 0x00 && o[1] == 0 && o[2] == 0);

	/* right 5, up 3 (the host's Y is down: -3), the left button */
	perdev_EncodeMouse(5, -3, 1, o);
	CHECK(o[0] == 0x01 && o[1] == 5 && o[2] == 3);

	/* left 1, down 1: both negative */
	perdev_EncodeMouse(-1, 1, 0, o);
	CHECK(o[0] == 0x30 && o[1] == 0xFF && o[2] == 0xFF);

	/* a big move to the right overflows X, and the buttons stay */
	perdev_EncodeMouse(300, 0, 0xA, o);
	CHECK(o[0] == 0x4A && o[1] == 0xFF && o[2] == 0);

	/* far to the left and down: negative and overflow, clamped to -256 */
	perdev_EncodeMouse(-999, 999, 0x8, o);
	CHECK(o[0] == (0xF << 4 | 0x8) && o[1] == 0x00 && o[2] == 0x00);
}


static void press(PerKeyboard *kb, uint64_t keys[4], int sc, int down, int us)
{
	if (down)
		keys[sc >> 6] |= (uint64_t)1 << (sc & 63);
	else
		keys[sc >> 6] &= ~((uint64_t)1 << (sc & 63));
	perdev_KeyboardUpdate(kb, keys, us);
}

static void test_hid_table(void)
{
	/* PS/2 set 2 codes, and the extended ones where Mednafen's table puts them */
	static const struct { unsigned usage; int scan; } known[] = {
		{0x04, 0x1C}, {0x05, 0x32}, {0x06, 0x21}, {0x07, 0x23}, {0x08, 0x24}, {0x09, 0x2B},
		{0x0A, 0x34}, {0x0B, 0x33}, {0x0C, 0x43}, {0x0D, 0x3B}, {0x0E, 0x42}, {0x0F, 0x4B},
		{0x10, 0x3A}, {0x11, 0x31}, {0x12, 0x44}, {0x13, 0x4D}, {0x14, 0x15}, {0x15, 0x2D},
		{0x16, 0x1B}, {0x17, 0x2C}, {0x18, 0x3C}, {0x19, 0x2A}, {0x1A, 0x1D}, {0x1B, 0x22},
		{0x1C, 0x35}, {0x1D, 0x1A},
		{0x1E, 0x16}, {0x1F, 0x1E}, {0x20, 0x26}, {0x21, 0x25}, {0x22, 0x2E}, {0x23, 0x36},
		{0x24, 0x3D}, {0x25, 0x3E}, {0x26, 0x46}, {0x27, 0x45},
		{0x28, 0x5A}, {0x29, 0x76}, {0x2A, 0x66}, {0x2B, 0x0D}, {0x2C, 0x29}, {0x2D, 0x4E},
		{0x2E, 0x55}, {0x2F, 0x54}, {0x30, 0x5B}, {0x31, 0x5D}, {0x33, 0x4C}, {0x34, 0x52},
		{0x35, 0x0E}, {0x36, 0x41}, {0x37, 0x49}, {0x38, 0x4A}, {0x39, 0x58},
		{0x3A, 0x05}, {0x3B, 0x06}, {0x3C, 0x04}, {0x3D, 0x0C}, {0x3E, 0x03}, {0x3F, 0x0B},
		{0x40, 0x83}, {0x41, 0x0A}, {0x42, 0x01}, {0x43, 0x09}, {0x44, 0x78}, {0x45, 0x07},
		{0x46, 0x84}, {0x47, 0x7E}, {0x48, 0x82}, {0x49, 0x81}, {0x4A, 0x87}, {0x4B, 0x8B},
		{0x4C, 0x85}, {0x4D, 0x88}, {0x4E, 0x8C}, {0x4F, 0x8D}, {0x50, 0x86}, {0x51, 0x8A},
		{0x52, 0x89},
		{0x53, 0x77}, {0x54, 0x80}, {0x55, 0x7C}, {0x56, 0x7B}, {0x57, 0x79}, {0x58, 0x19},
		{0x59, 0x69}, {0x5A, 0x72}, {0x5B, 0x7A}, {0x5C, 0x6B}, {0x5D, 0x73}, {0x5E, 0x74},
		{0x5F, 0x6C}, {0x60, 0x75}, {0x61, 0x7D}, {0x62, 0x70}, {0x63, 0x71},
		{0xE0, 0x14}, {0xE1, 0x12}, {0xE2, 0x11}, {0xE4, 0x18}, {0xE5, 0x59}, {0xE6, 0x17},
	};
	int seen[256] = {0};

	for (unsigned i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
		CHECK_EQ(perdev_HidToScan(known[i].usage), known[i].scan);
		if (known[i].usage != 0x31)
			seen[known[i].scan]++;
	}
	/* the Saturn keyboard has no Windows keys, application key or media keys */
	CHECK_EQ(perdev_HidToScan(0xE3), -1);
	CHECK_EQ(perdev_HidToScan(0xE7), -1);
	CHECK_EQ(perdev_HidToScan(0x65), -1);
	CHECK_EQ(perdev_HidToScan(0x00), -1);
	CHECK_EQ(perdev_HidToScan(0x03), -1);
	CHECK_EQ(perdev_HidToScan(0xFF), -1);
	CHECK_EQ(perdev_HidToScan(0x1000), -1);
	/* the second # key is the backslash one */
	CHECK_EQ(perdev_HidToScan(0x32), 0x5D);
	/* no two keys share a scan code */
	for (int i = 0; i < 256; i++)
		CHECK(seen[i] <= 1);
}

static void test_keyboard(void)
{
	PerKeyboard kb;
	uint64_t keys[4] = {0, 0, 0, 0};
	uint8_t o[4];

	perdev_KeyboardInit(&kb);
	perdev_EncodeKeyboard(&kb, o);
	/* nothing down: every pad bit high, no locks, no make or break */
	CHECK(o[0] == 0xFF && o[1] == 0xF8 && o[2] == 0x06 && o[3] == 0x00);

	/* A: a make with its code, which is the pad's A button too, then just the code */
	press(&kb, keys, 0x1C, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[0] == 0xFF && o[1] == 0xB8 && o[2] == 0x0E && o[3] == 0x1C);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[0] == 0xFF && o[1] == 0xB8 && o[2] == 0x06 && o[3] == 0x1C);
	press(&kb, keys, 0x1C, 0, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[1] == 0xF8 && o[2] == 0x07 && o[3] == 0x1C);

	/* Up, then Down while Up is held: they take each other's place */
	press(&kb, keys, 0x89, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[0] == 0xFE && o[2] == 0x0E && o[3] == 0x89);
	press(&kb, keys, 0x8A, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[0] == 0xFD && o[3] == 0x8A);
	press(&kb, keys, 0x8A, 0, 16667);
	press(&kb, keys, 0x89, 0, 16667);
	perdev_EncodeKeyboard(&kb, o);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[0] == 0xFF && o[2] == 0x07 && o[3] == 0x89);

	/* Caps Lock toggles at each make, and a break does not */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	press(&kb, keys, 0x58, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x4E && o[3] == 0x58);
	press(&kb, keys, 0x58, 0, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x47 && o[3] == 0x58);
	press(&kb, keys, 0x58, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x0E);
	/* Num Lock and Scroll Lock have their own bits */
	press(&kb, keys, 0x77, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK((o[2] >> 4) == 0x2);
	press(&kb, keys, 0x7E, 1, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK((o[2] >> 4) == 0x3);

	/* two keys in the same update go out one by one, in scan code order */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	keys[0] |= (uint64_t)1 << 0x1C;
	keys[0] |= (uint64_t)1 << 0x1B;
	perdev_KeyboardUpdate(&kb, keys, 16667);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x0E && o[3] == 0x1B);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x0E && o[3] == 0x1C);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x06 && o[3] == 0x1C);

	/* a held key repeats after 400 ms, then every 33.3 ms */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	press(&kb, keys, 0x29, 1, 0);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x0E && o[3] == 0x29);
	perdev_KeyboardUpdate(&kb, keys, 399999);
	CHECK_EQ(kb.cnt, 0);
	perdev_KeyboardUpdate(&kb, keys, 1);
	CHECK_EQ(kb.cnt, 1);
	perdev_KeyboardUpdate(&kb, keys, 33333);
	CHECK_EQ(kb.cnt, 2);
	perdev_KeyboardUpdate(&kb, keys, 100000);	/* three more fit in 100 ms */
	CHECK_EQ(kb.cnt, 5);
	press(&kb, keys, 0x29, 0, 0);			/* letting go ends it, with a break */
	perdev_KeyboardUpdate(&kb, keys, 500000);
	CHECK_EQ(kb.cnt, 6);
	/* a newer key takes the repeat from the older one */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	press(&kb, keys, 0x1C, 1, 0);
	press(&kb, keys, 0x1B, 1, 0);
	perdev_KeyboardUpdate(&kb, keys, 400000);
	CHECK_EQ(kb.cnt, 3);
	CHECK_EQ(kb.fifo[(kb.wr + PERDEV_KBD_FIFO - 1) % PERDEV_KBD_FIFO], 0x800 | 0x1B);

	/* Pause has no up: a make and a break at once, and nothing when it is released */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	press(&kb, keys, 0x82, 1, 16667);
	CHECK_EQ(kb.cnt, 2);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x0E && o[3] == 0x82);
	perdev_EncodeKeyboard(&kb, o);
	CHECK(o[2] == 0x07 && o[3] == 0x82);
	press(&kb, keys, 0x82, 0, 16667);
	CHECK_EQ(kb.cnt, 0);

	/* more keys than the 16 places: the others wait, none are lost */
	perdev_KeyboardInit(&kb);
	memset(keys, 0, sizeof(keys));
	for (int sc = 0x20; sc < 0x40; sc++)
		keys[0] |= (uint64_t)1 << sc;
	perdev_KeyboardUpdate(&kb, keys, 16667);
	CHECK_EQ(kb.cnt, PERDEV_KBD_FIFO);
	int got = 0;
	for (int n = 0; n < 40; n++) {
		perdev_KeyboardUpdate(&kb, keys, 0);
		perdev_EncodeKeyboard(&kb, o);
		if (o[2] == 0x0E)
			got++;
	}
	CHECK_EQ(got, 32);
}

static void test_3dpad(void)
{
	PerReport r;

	/* analog mode, nothing touched: all the buttons up, the stick and triggers at rest */
	perdev_Encode3DPad(&r, 0, 0, 0, 0, 0, 1);
	CHECK(r.id == 0x16 && r.len == 6);
	CHECK(r.data[0] == 0xFF && r.data[1] == 0xFF && r.data[2] == 0x80 && r.data[3] == 0x80 &&
	      r.data[4] == 0x00 && r.data[5] == 0x00);

	/* the stick to its ends: left 0, right 255, up 1 (the Saturn's Y grows downwards), down 255 */
	perdev_Encode3DPad(&r, 0, -128, 127, 0, 0, 1);
	CHECK(r.data[2] == 0 && r.data[3] == 1);
	perdev_Encode3DPad(&r, 0, 127, -128, 0, 0, 1);
	CHECK(r.data[2] == 255 && r.data[3] == 255);

	/* buttons: B is bit 0 of the first byte, L bit 3 and R bit 7 of the second, held low */
	perdev_Encode3DPad(&r, 0x0001 | 0x0800, 0, 0, 0, 0, 1);
	CHECK(r.data[0] == 0xFE && r.data[1] == 0xF7);
	perdev_Encode3DPad(&r, 0x8000 | 0x0080, 0, 0, 0, 0, 1);
	CHECK(r.data[0] == 0x7F && r.data[1] == 0x7F);

	/* the triggers: their values, and past 0x8E the button too */
	perdev_Encode3DPad(&r, 0, 0, 0, 0x8D, 0x20, 1);
	CHECK(r.data[1] == 0xFF && r.data[4] == 0x8D && r.data[5] == 0x20);
	perdev_Encode3DPad(&r, 0, 0, 0, 0x8E, 0x8E, 1);
	CHECK(r.data[1] == 0x77 && r.data[4] == 0x8E && r.data[5] == 0x8E);
	perdev_Encode3DPad(&r, 0, 0, 0, 999, -5, 1);		/* out of range does not wrap */
	CHECK(r.data[4] == 255 && r.data[5] == 0);

	/* digital mode: a plain control pad, with no analog bytes */
	perdev_Encode3DPad(&r, 0x0001, 100, 100, 255, 255, 0);
	CHECK(r.id == 0x02 && r.len == 2 && r.data[0] == 0xFE && r.data[1] == 0xFF);
}

static void test_wheel(void)
{
	PerReport r;
	PerWheel w = {0, 0};

	perdev_EncodeWheel(&r, &w, 0, 0);
	CHECK(r.id == 0x13 && r.len == 3);
	CHECK(r.data[0] == 0xFF && r.data[1] == 0xFF && r.data[2] == 127);
	perdev_EncodeWheel(&r, &w, 0, -128);
	CHECK(r.data[2] == 1 && r.data[0] == 0xBF);		/* full left presses Left */
	perdev_EncodeWheel(&r, &w, 0, 127);
	CHECK(r.data[2] == 254 && r.data[0] == 0x7F);		/* full right presses Right, and let go of Left */

	/* a button of the wheel comes through, and a pad's own Left and Right do not */
	memset(&w, 0, sizeof(w));
	perdev_EncodeWheel(&r, &w, 0x0004 | 0x00C0, 0);
	CHECK(r.data[0] == 0xFB);

	/* between 0x68 and 0x6E, and 0x90 and 0x96, the steering keeps what it had */
	memset(&w, 0, sizeof(w));
	int pressed_left_at = 0, released_left_at = 0;
	for (int x = 0; x >= -128; x--) {
		perdev_EncodeWheel(&r, &w, 0, x);
		if (!(r.data[0] & 0x40)) {
			pressed_left_at = r.data[2];
			break;
		}
	}
	CHECK(pressed_left_at <= 0x67 && pressed_left_at >= 0x66);
	for (int x = -128; x <= 0; x++) {
		perdev_EncodeWheel(&r, &w, 0, x);
		if (r.data[0] & 0x40) {
			released_left_at = r.data[2];
			break;
		}
	}
	CHECK(released_left_at == 0x6F);
	int held = 1;
	for (int x = -128; x <= 0; x++) {
		perdev_EncodeWheel(&r, &w, 0, x);
		if (r.data[2] >= 0x68 && r.data[2] <= 0x6E && (r.data[0] & 0x40))
			held = 0;
	}
	CHECK(held);
}

static void test_names(void)
{
	CHECK_EQ(perdev_FromName("pad"), PERDEV_PAD);
	CHECK_EQ(perdev_FromName("MOUSE"), PERDEV_MOUSE);
	CHECK_EQ(perdev_FromName("Mouse"), PERDEV_MOUSE);
	CHECK_EQ(perdev_FromName("joystick"), -1);
	CHECK_EQ(perdev_FromName(""), -1);
	CHECK_EQ(perdev_FromName("Keyboard"), PERDEV_KEYBOARD);
	CHECK(strcmp(perdev_Name(PERDEV_MOUSE), "mouse") == 0);
	CHECK(strcmp(perdev_Name(PERDEV_KEYBOARD), "keyboard") == 0);
	CHECK_EQ(perdev_FromName("3dpad"), PERDEV_3DPAD);
	CHECK_EQ(perdev_FromName("3DPAD-digital"), PERDEV_3DPAD_DIGITAL);
	CHECK_EQ(perdev_FromName("wheel"), PERDEV_WHEEL);
	CHECK(strcmp(perdev_Name((PerDevice)99), "?") == 0);
}

int main(void)
{
	test_mouse_against_mednafen();
	test_mouse_known_values();
	test_hid_table();
	test_keyboard();
	test_3dpad();
	test_wheel();
	test_names();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
