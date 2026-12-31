/* SPDX-License-Identifier: GPL-2.0-only */
/* Host tests for src/rtc.c: make -C tests */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../src/rtc.h"

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
	printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define CHECK_EQ(a, b) do { long long _a = (a), _b = (b); checks++; if (_a != _b) { failures++; \
	printf("FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static uint8_t bcd8(int v)
{
	return ((v / 10) << 4) | (v % 10);
}

/* Every day from 1980 to 2100, at an odd time of day, against the host's own calendar. */
static void test_every_day_against_libc(void)
{
	int days = 0;

	for (time_t t = 315532800 + 12345; t < 4102444800LL; t += 86400) {
		struct tm tm;
		uint8_t b[7], again[7];
		int64_t e;
		int year;

		gmtime_r(&t, &tm);
		year = tm.tm_year + 1900;
		rtc_ToBcd(t, b);
		CHECK_EQ(b[0], bcd8(year / 100));
		CHECK_EQ(b[1], bcd8(year % 100));
		CHECK_EQ(b[2] >> 4, tm.tm_wday);
		CHECK_EQ(b[2] & 15, tm.tm_mon + 1);
		CHECK_EQ(b[3], bcd8(tm.tm_mday));
		CHECK_EQ(b[4], bcd8(tm.tm_hour));
		CHECK_EQ(b[5], bcd8(tm.tm_min));
		CHECK_EQ(b[6], bcd8(tm.tm_sec));
		CHECK_EQ(rtc_FromBcd(b, &e), 0);
		CHECK_EQ(e, t);
		rtc_ToBcd(e, again);
		CHECK(memcmp(b, again, 7) == 0);
		days++;
	}
	CHECK(days > 40000);
}

static void test_known_values(void)
{
	static const uint8_t set[7] = { 0x19, 0x97, 0x3C, 0x31, 0x23, 0x59, 0x58 };	/* 1997-12-31 23:59:58, a Wednesday */
	uint8_t b[7];
	int64_t e;

	rtc_ToBcd(0, b);							/* 1970-01-01 00:00:00, a Thursday */
	CHECK(b[0] == 0x19 && b[1] == 0x70 && b[2] == 0x41 && b[3] == 0x01 && b[4] == 0 && b[5] == 0 && b[6] == 0);
	rtc_ToBcd(946684800, b);					/* 2000-01-01, a Saturday */
	CHECK(b[0] == 0x20 && b[1] == 0x00 && b[2] == 0x61 && b[3] == 0x01);
	rtc_ToBcd(825597296, b);					/* 1996-02-29 12:34:56, a Thursday */
	CHECK(b[0] == 0x19 && b[1] == 0x96 && b[2] == 0x42 && b[3] == 0x29 && b[4] == 0x12 && b[5] == 0x34 && b[6] == 0x56);
	rtc_ToBcd(-1, b);							/* 1969-12-31 23:59:59, a Wednesday */
	CHECK(b[0] == 0x19 && b[1] == 0x69 && b[2] == 0x3C && b[3] == 0x31 && b[4] == 0x23 && b[5] == 0x59 && b[6] == 0x59);

	/* a clock set the way SETTIME sets it, read from the other side */
	CHECK_EQ(rtc_FromBcd(set, &e), 0);
	CHECK_EQ(e, 883612798);
	rtc_ToBcd(e + 2, b);						/* two seconds later: the new year, a Thursday */
	CHECK(b[0] == 0x19 && b[1] == 0x98 && b[2] == 0x41 && b[3] == 0x01 && b[4] == 0 && b[5] == 0 && b[6] == 0);
}

static void test_refuses_what_is_not_a_date(void)
{
	static const uint8_t good[7] = { 0x20, 0x24, 0x22, 0x29, 0x12, 0x30, 0x00 };	/* 2024-02-29 12:30:00 */
	uint8_t b[7];
	int64_t e;

	CHECK_EQ(rtc_FromBcd(good, &e), 0);
	memcpy(b, good, 7); b[0] = 0x2A; CHECK_EQ(rtc_FromBcd(b, &e), -1);	/* a nibble over 9 */
	memcpy(b, good, 7); b[1] = 0xA4; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	memcpy(b, good, 7); b[2] = 0x20; CHECK_EQ(rtc_FromBcd(b, &e), -1);	/* month 0 */
	memcpy(b, good, 7); b[2] = 0x2D; CHECK_EQ(rtc_FromBcd(b, &e), -1);	/* month 13 */
	memcpy(b, good, 7); b[1] = 0x23; CHECK_EQ(rtc_FromBcd(b, &e), -1);	/* 2023 has no 29th of February */
	memcpy(b, good, 7); b[0] = 0x19; b[1] = 0x00; CHECK_EQ(rtc_FromBcd(b, &e), -1);	/* nor does 1900 */
	memcpy(b, good, 7); b[1] = 0x00; CHECK_EQ(rtc_FromBcd(b, &e), 0);	/* but 2000 does */
	memcpy(b, good, 7); b[3] = 0x00; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	memcpy(b, good, 7); b[3] = 0x32; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	memcpy(b, good, 7); b[4] = 0x24; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	memcpy(b, good, 7); b[5] = 0x60; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	memcpy(b, good, 7); b[6] = 0x60; CHECK_EQ(rtc_FromBcd(b, &e), -1);
	/* the day of the week is not checked: it follows from the date */
	memcpy(b, good, 7); b[2] = 0x72; CHECK_EQ(rtc_FromBcd(b, &e), 0);
}

static void test_state(void)
{
	RtcState s, r;
	uint8_t buf[RTC_STATE_SIZE];

	memset(&s, 0, sizeof(s));
	s.has_smem = 1;
	s.has_offset = 1;
	s.smem[0] = 0x12; s.smem[1] = 0x34; s.smem[2] = 0x56; s.smem[3] = 0x78;
	s.offset = -1234567890123LL;
	rtc_StateSave(&s, buf);
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE), 0);
	CHECK(r.has_smem && r.has_offset);
	CHECK(memcmp(r.smem, s.smem, 4) == 0);
	CHECK_EQ(r.offset, s.offset);

	s.has_smem = 0;
	s.offset = 86400LL * 365;
	rtc_StateSave(&s, buf);
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE), 0);
	CHECK(!r.has_smem && r.has_offset);
	CHECK_EQ(r.offset, 86400LL * 365);

	/* what is not ours */
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE - 1), -1);
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE + 1), -1);
	buf[0] = 'X';
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE), -1);
	buf[0] = 'S'; buf[4] = 2;
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE), -1);
	buf[4] = 1; buf[5] = 4;
	CHECK_EQ(rtc_StateLoad(&r, buf, RTC_STATE_SIZE), -1);
}

int main(void)
{
	test_every_day_against_libc();
	test_known_values();
	test_refuses_what_is_not_a_date();
	test_state();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
