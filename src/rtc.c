/* SPDX-License-Identifier: GPL-2.0-only */
/* The Saturn's clock and battery settings. See rtc.h. */

#include <string.h>
#include "rtc.h"

/* Days from 1970-01-01 to a date of the proleptic Gregorian calendar
 * (Howard Hinnant's days_from_civil), and back. */
static int64_t days_from_civil(int64_t y, unsigned m, unsigned d)
{
	int64_t era;
	unsigned yoe, doy, doe;

	y -= m <= 2;
	era = (y >= 0 ? y : y - 399) / 400;
	yoe = (unsigned)(y - era * 400);
	doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
	doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * 146097 + (int64_t)doe - 719468;
}

static void civil_from_days(int64_t z, int *y, int *m, int *d)
{
	int64_t era;
	unsigned doe, yoe, doy, mp;

	z += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = (unsigned)(z - era * 146097);
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp = (5 * doy + 2) / 153;
	*d = doy - (153 * mp + 2) / 5 + 1;
	*m = mp < 10 ? mp + 3 : mp - 9;
	*y = (int)(yoe + era * 400) + (*m <= 2);
}

static int days_in_month(int y, int m)
{
	static const uint8_t dim[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	if (m == 2 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)))
		return 29;
	return dim[m - 1];
}

/* One BCD byte, or -1 */
static int bcd(uint8_t b)
{
	if ((b & 0x0F) > 9 || (b >> 4) > 9)
		return -1;
	return (b >> 4) * 10 + (b & 0x0F);
}

static uint8_t to_bcd(unsigned v)
{
	return ((v / 10) << 4) | (v % 10);
}

int rtc_FromBcd(const uint8_t b[7], int64_t *epoch)
{
	int hi = bcd(b[0]), lo = bcd(b[1]);
	int mon = b[2] & 0x0F;
	int day = bcd(b[3]), hour = bcd(b[4]), min = bcd(b[5]), sec = bcd(b[6]);
	int year;

	if (hi < 0 || lo < 0 || day < 0 || hour < 0 || min < 0 || sec < 0)
		return -1;
	year = hi * 100 + lo;
	/* the high nibble of b[2] is the day of the week, which follows from the date */
	if (mon < 1 || mon > 12 || day < 1 || day > days_in_month(year, mon) ||
			hour > 23 || min > 59 || sec > 59)
		return -1;
	*epoch = days_from_civil(year, mon, day) * 86400 + hour * 3600 + min * 60 + sec;
	return 0;
}

void rtc_ToBcd(int64_t epoch, uint8_t b[7])
{
	int64_t days = epoch >= 0 ? epoch / 86400 : -((-epoch + 86399) / 86400);
	int64_t rem = epoch - days * 86400;
	int y, m, d;
	int wday = (int)(((days % 7) + 11) % 7);	/* 1970-01-01 was a Thursday; 0 is Sunday */

	civil_from_days(days, &y, &m, &d);
	if (y < 0)
		y = 0;
	if (y > 9999)
		y = 9999;
	b[0] = to_bcd(y / 100);
	b[1] = to_bcd(y % 100);
	b[2] = (wday << 4) | m;
	b[3] = to_bcd(d);
	b[4] = to_bcd(rem / 3600);
	b[5] = to_bcd((rem / 60) % 60);
	b[6] = to_bcd(rem % 60);
}

void rtc_StateSave(const RtcState *s, uint8_t out[RTC_STATE_SIZE])
{
	uint64_t off = (uint64_t)s->offset;

	memcpy(out, "SMPC", 4);
	out[4] = 1;
	out[5] = (s->has_smem ? 1 : 0) | (s->has_offset ? 2 : 0);
	memcpy(out + 6, s->smem, 4);
	out[10] = out[11] = 0;
	for (int i = 0; i < 8; i++)
		out[12 + i] = off >> (56 - 8 * i);
}

int rtc_StateLoad(RtcState *s, const uint8_t *in, size_t len)
{
	uint64_t off = 0;

	if (len != RTC_STATE_SIZE || memcmp(in, "SMPC", 4) != 0 || in[4] != 1 || (in[5] & ~3))
		return -1;
	memset(s, 0, sizeof(*s));
	s->has_smem = in[5] & 1;
	s->has_offset = (in[5] >> 1) & 1;
	memcpy(s->smem, in + 6, 4);
	for (int i = 0; i < 8; i++)
		off = (off << 8) | in[12 + i];
	s->offset = (int64_t)off;
	return 0;
}
