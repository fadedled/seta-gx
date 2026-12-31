/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * The Saturn's clock and the settings its battery keeps (SMPC), as plain
 * conversions with no emulator or libogc in them so they can be tested on the
 * host (tests/rtc_test.c).
 *
 * The SMPC's clock is seven BCD bytes: the year as two bytes (19 96), then the
 * day of the week in the high nibble and the month in the low one, the day, the
 * hour, the minute and the second. SETTIME takes them from IREG0-6 and INTBACK
 * gives them back in OREG1-7.
 */
#ifndef RTC_H
#define RTC_H

#include <stddef.h>
#include <stdint.h>

#define RTC_STATE_SIZE		20

typedef struct {
	uint8_t smem[4];		/* what SETSMEM stored: language and the like */
	int     has_smem;		/* SETSMEM has been run on this console */
	int     has_offset;		/* SETTIME has been run on this console */
	int64_t offset;			/* seconds from the Wii's clock to the Saturn's */
} RtcState;

/* SETTIME's seven bytes as seconds since 1970. -1 when a byte is not a date
 * that exists (a nibble over 9, a 30th of February, a 24th hour). */
int rtc_FromBcd(const uint8_t bcd[7], int64_t *epoch);

/* Seconds since 1970 as the seven bytes INTBACK returns. */
void rtc_ToBcd(int64_t epoch, uint8_t bcd[7]);

/* What is kept between runs: 20 bytes. */
void rtc_StateSave(const RtcState *s, uint8_t out[RTC_STATE_SIZE]);
/* -1 when it is not what rtc_StateSave wrote. */
int  rtc_StateLoad(RtcState *s, const uint8_t *in, size_t len);

#endif
