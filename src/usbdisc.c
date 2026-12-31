/* SPDX-License-Identifier: GPL-2.0-only */
/* The Saturn's table of contents from a drive's. See usbdisc.h. */

#include <string.h>
#include "usbdisc.h"

static uint32_t ctl_adr(const UsbDiscTrack *t)
{
	return (uint32_t)(((t->control & 0xF) << 4) | 0x1) << 24;
}

int usbdisc_BuildToc(const UsbDiscTrack *tracks, int count, uint32_t leadout_lba, uint32_t toc[USBDISC_TOC_ENTRIES])
{
	const UsbDiscTrack *first = NULL, *last = NULL;

	memset(toc, 0xFF, USBDISC_TOC_ENTRIES * sizeof(toc[0]));
	for (int i = 0; i < count; i++) {
		const UsbDiscTrack *t = &tracks[i];

		if (t->number < 1 || t->number > 99)
			continue;
		toc[t->number - 1] = ctl_adr(t) | (t->lba + USBDISC_PREGAP);
		if (!first || t->number < first->number)
			first = t;
		if (!last || t->number > last->number)
			last = t;
	}
	if (!first)
		return -1;
	toc[99] = ctl_adr(first) | ((uint32_t)first->number << 16);
	toc[100] = ctl_adr(last) | ((uint32_t)last->number << 16);
	toc[101] = ctl_adr(last) | (leadout_lba + USBDISC_PREGAP);
	return 0;
}
