/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * The table of contents the Saturn's CD block wants, from the one a drive
 * gives. No libogc in here, so it is tested on the host (tests/usbdisc_test.c).
 */
#ifndef USBDISC_H
#define USBDISC_H

#include <stdint.h>

#define USBDISC_TOC_ENTRIES	102
#define USBDISC_PREGAP		150		/* the Saturn counts from 2 seconds before the first sector */

typedef struct {
	uint8_t number;		/* 1..99 */
	uint8_t control;	/* bit 2 set for a data track */
	uint32_t lba;		/* its first sector */
} UsbDiscTrack;

/* Fills toc the way the CD block reports it:
 *  [0..98]  track n: control and ADR 1 in the top byte, its first FAD below
 *  [99]     first track's control, and its number in bits 16..23 (0xA0)
 *  [100]    last track's control, and its number in bits 16..23 (0xA1)
 *  [101]    last track's control, and the lead-out FAD (0xA2)
 * with 0xFFFFFFFF for a track that is not there. A FAD is a sector number plus
 * 150. Returns 0, or -1 when there are no tracks. */
int usbdisc_BuildToc(const UsbDiscTrack *tracks, int count, uint32_t leadout_lba, uint32_t toc[USBDISC_TOC_ENTRIES]);

#endif
