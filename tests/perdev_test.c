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

static void test_names(void)
{
	CHECK_EQ(perdev_FromName("pad"), PERDEV_PAD);
	CHECK_EQ(perdev_FromName("MOUSE"), PERDEV_MOUSE);
	CHECK_EQ(perdev_FromName("Mouse"), PERDEV_MOUSE);
	CHECK_EQ(perdev_FromName("joystick"), -1);
	CHECK_EQ(perdev_FromName(""), -1);
	CHECK(strcmp(perdev_Name(PERDEV_MOUSE), "mouse") == 0);
	CHECK(strcmp(perdev_Name((PerDevice)99), "?") == 0);
}

int main(void)
{
	test_mouse_against_mednafen();
	test_mouse_known_values();
	test_names();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
