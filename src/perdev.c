/* SPDX-License-Identifier: GPL-2.0-only */
/* What the Saturn's peripherals report. See perdev.h. */

#include <strings.h>
#include "perdev.h"

static const char *const names[PERDEV_COUNT] = {
	[PERDEV_PAD]   = "pad",
	[PERDEV_MOUSE] = "mouse",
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
