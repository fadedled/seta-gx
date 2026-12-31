/* SPDX-License-Identifier: GPL-2.0-only */
/* Host tests for src/usbdisc.c: make -C tests */

#include <stdio.h>
#include <string.h>
#include "../src/usbdisc.h"

static int failures, checks;

#define CHECK_EQ(a, b) do { unsigned long long _a = (a), _b = (b); checks++; if (_a != _b) { failures++; \
	printf("FAIL %s:%d: %s == 0x%llx, expected 0x%llx\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

static void test_mixed_mode(void)
{
	/* a data track and two audio tracks, as most Saturn games are laid out */
	const UsbDiscTrack t[] = {
		{1, 0x4, 0}, {2, 0x0, 15000}, {3, 0x0, 20000},
	};
	uint32_t toc[USBDISC_TOC_ENTRIES];

	CHECK_EQ(usbdisc_BuildToc(t, 3, 30000, toc), 0);
	CHECK_EQ(toc[0], 0x41000000u | 150);
	CHECK_EQ(toc[1], 0x01000000u | 15150);
	CHECK_EQ(toc[2], 0x01000000u | 20150);
	CHECK_EQ(toc[3], 0xFFFFFFFFu);
	CHECK_EQ(toc[98], 0xFFFFFFFFu);
	CHECK_EQ(toc[99], 0x41010000u);			/* first track 1, a data track */
	CHECK_EQ(toc[100], 0x01030000u);		/* last track 3, audio */
	CHECK_EQ(toc[101], 0x01000000u | 30150);	/* lead-out */
}

static void test_data_only(void)
{
	const UsbDiscTrack t[] = { {1, 0x4, 0} };
	uint32_t toc[USBDISC_TOC_ENTRIES];

	CHECK_EQ(usbdisc_BuildToc(t, 1, 300000, toc), 0);
	CHECK_EQ(toc[0], 0x41000000u | 150);
	CHECK_EQ(toc[99], 0x41010000u);
	CHECK_EQ(toc[100], 0x41010000u);
	CHECK_EQ(toc[101], 0x41000000u | 300150);
}

static void test_odd_input(void)
{
	uint32_t toc[USBDISC_TOC_ENTRIES];
	const UsbDiscTrack bad[] = { {0, 0x4, 0}, {100, 0x4, 5} };
	/* tracks out of order, and a disc whose first track is not 1 */
	const UsbDiscTrack late[] = { {5, 0x0, 9000}, {4, 0x4, 100} };

	CHECK_EQ(usbdisc_BuildToc(NULL, 0, 1000, toc) == -1, 1);
	CHECK_EQ(toc[0], 0xFFFFFFFFu);
	CHECK_EQ(toc[101], 0xFFFFFFFFu);
	CHECK_EQ(usbdisc_BuildToc(bad, 2, 1000, toc) == -1, 1);
	CHECK_EQ(usbdisc_BuildToc(late, 2, 12000, toc), 0);
	CHECK_EQ(toc[3], 0x41000000u | 250);
	CHECK_EQ(toc[4], 0x01000000u | 9150);
	CHECK_EQ(toc[99], 0x41040000u);
	CHECK_EQ(toc[100], 0x01050000u);
	CHECK_EQ(toc[101], 0x01000000u | 12150);
}

int main(void)
{
	test_mixed_mode();
	test_data_only();
	test_odd_input();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
