/* SPDX-License-Identifier: GPL-2.0-only */
/* Host tests for src/bios.c: make -C tests */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/bios.h"

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
	printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define CHECK_EQ(a, b) do { long long _a = (a), _b = (b); checks++; if (_a != _b) { failures++; \
	printf("FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

/* Sets the last 4 bytes so the CRC32 of buf is target: a BIOS-sized file the
 * tests can have recognised without carrying a copyrighted dump. */
static void forge_crc(uint8_t *buf, size_t len, uint32_t target)
{
	uint32_t t[256], s = 0xFFFFFFFFu, want = ~target, idx[4];

	for (uint32_t i = 0; i < 256; i++) {
		uint32_t c = i;
		for (int k = 0; k < 8; k++)
			c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
		t[i] = c;
	}
	for (size_t i = 0; i < len - 4; i++)
		s = t[(s ^ buf[i]) & 0xFF] ^ (s >> 8);
	for (int i = 3; i >= 0; i--) {
		uint32_t j = 0;
		while ((t[j] >> 24) != (want >> 24))
			j++;
		idx[i] = j;
		want = (want ^ t[j]) << 8;
	}
	for (int i = 0; i < 4; i++) {
		buf[len - 4 + i] = (idx[i] ^ s) & 0xFF;
		s = t[idx[i]] ^ (s >> 8);
	}
}

static void write_file(const char *dir, const char *name, uint32_t crc, unsigned seed, size_t size)
{
	char path[512];
	uint8_t *buf = malloc(size);
	FILE *fp;

	for (size_t i = 0; i < size; i++) {
		seed = seed * 1664525u + 1013904223u;
		buf[i] = seed >> 24;
	}
	if (crc && size >= 8)
		forge_crc(buf, size, crc);
	snprintf(path, sizeof(path), "%s/%s", dir, name);
	fp = fopen(path, "wb");
	fwrite(buf, 1, size, fp);
	fclose(fp);
	free(buf);
}

static void test_crc(void)
{
	uint8_t buf[BIOS_SIZE_BYTES];

	CHECK_EQ(bios_Crc32((const uint8_t *)"123456789", 9), 0xCBF43926u);
	CHECK_EQ(bios_Crc32((const uint8_t *)"", 0), 0);
	for (size_t i = 0; i < sizeof(buf); i++)
		buf[i] = i * 7;
	forge_crc(buf, sizeof(buf), 0xF90F0089u);
	CHECK_EQ(bios_Crc32(buf, sizeof(buf)), 0xF90F0089u);
}

static void test_lookup(void)
{
	BiosGroup g;
	const char *name;
	int rank;

	CHECK(bios_Lookup(0x224b752c, &g, &name, &rank) && g == BIOS_JAPAN && strcmp(name, "Japan v1.01") == 0);
	CHECK(bios_Lookup(0x4afcf0fa, &g, &name, &rank) && g == BIOS_OVERSEAS && strcmp(name, "Overseas v1.01a") == 0);
	CHECK(bios_Lookup(0xf90f0089, &g, &name, &rank) && g == BIOS_OVERSEAS);
	CHECK(!bios_Lookup(0x12345678, &g, &name, &rank));
}

static void test_regions(void)
{
	CHECK(bios_GroupForRegion(1) == BIOS_JAPAN);		/* J */
	CHECK(bios_GroupForRegion(2) == BIOS_JAPAN);		/* T */
	CHECK(bios_GroupForRegion(6) == BIOS_JAPAN);		/* K */
	CHECK(bios_GroupForRegion(4) == BIOS_OVERSEAS);		/* U */
	CHECK(bios_GroupForRegion(5) == BIOS_OVERSEAS);		/* B */
	CHECK(bios_GroupForRegion(10) == BIOS_OVERSEAS);	/* A */
	CHECK(bios_GroupForRegion(12) == BIOS_OVERSEAS);	/* E */
	CHECK(bios_GroupForRegion(13) == BIOS_OVERSEAS);	/* L */
	CHECK(bios_GroupForRegion(0) == BIOS_UNKNOWN);
	CHECK(bios_GroupForRegion(3) == BIOS_UNKNOWN);
}

static BiosCandidate cand(const char *file, uint32_t crc)
{
	BiosCandidate c;

	memset(&c, 0, sizeof(c));
	strcpy(c.file, file);
	c.crc = crc;
	if (!bios_Lookup(crc, &c.group, &c.name, &c.rank))
		c.group = BIOS_UNKNOWN;
	return c;
}

static void test_pick(void)
{
	BiosCandidate jp = cand("jp.bin", 0x224b752c), jp3 = cand("jp3.bin", 0xb3c63c25);
	BiosCandidate us = cand("us.bin", 0xf90f0089), eu = cand("eu.bin", 0x4afcf0fa);
	BiosCandidate odd = cand("bios.bin", 0x11111111), odd2 = cand("patched.bin", 0x22222222);
	BiosCandidate set[4];

	CHECK_EQ(bios_Pick(NULL, 0, 4), -1);

	/* the BIOS of the disc's region */
	set[0] = jp; set[1] = us;
	CHECK_EQ(bios_Pick(set, 2, 1), 0);
	CHECK_EQ(bios_Pick(set, 2, 4), 1);
	CHECK_EQ(bios_Pick(set, 2, 12), 1);
	set[0] = us; set[1] = jp;
	CHECK_EQ(bios_Pick(set, 2, 1), 1);
	CHECK_EQ(bios_Pick(set, 2, 4), 0);

	/* only the other region's: still better than nothing */
	set[0] = jp;
	CHECK_EQ(bios_Pick(set, 1, 4), 0);

	/* a BIOS that is not recognised beats one for the other region, and loses to the right one */
	set[0] = odd; set[1] = jp;
	CHECK_EQ(bios_Pick(set, 2, 4), 0);
	CHECK_EQ(bios_Pick(set, 2, 1), 1);

	/* the newer of two for the region */
	set[0] = jp3; set[1] = jp;
	CHECK_EQ(bios_Pick(set, 2, 1), 1);
	set[0] = us; set[1] = eu;
	CHECK_EQ(bios_Pick(set, 2, 12), 1);

	/* no disc: bios.bin when there is one, else the newest */
	set[0] = us; set[1] = jp; set[2] = odd;
	CHECK_EQ(bios_Pick(set, 3, 0), 2);
	set[0] = eu; set[1] = jp; set[2] = jp3;
	CHECK_EQ(bios_Pick(set, 3, 0), 0);	/* a tie between 1.01a and 1.01: the same rank, by name */

	/* two the same: bios.bin is the one the user named, then the name */
	set[0] = odd2; set[1] = odd;
	CHECK_EQ(bios_Pick(set, 2, 4), 1);
	set[0] = cand("b.bin", 0x33333333); set[1] = cand("a.bin", 0x44444444);
	CHECK_EQ(bios_Pick(set, 2, 4), 1);
}

static void test_find(void)
{
	char dir[] = "/tmp/bios_test_XXXXXX";
	char path[512], cmd[600];
	BiosCandidate picked;

	CHECK(mkdtemp(dir) != NULL);
	CHECK_EQ(bios_Find(dir, 4, path, sizeof(path), NULL), -1);			/* nothing in it */
	CHECK_EQ(bios_Find("/nonexistent/dir", 4, path, sizeof(path), NULL), -1);

	write_file(dir, "readme.txt", 0, 1, 1000);
	write_file(dir, "short.bin", 0, 2, BIOS_SIZE_BYTES - 1);
	CHECK_EQ(bios_Find(dir, 4, path, sizeof(path), NULL), -1);			/* not 512 KiB */

	/* a lone bios.bin of any kind works as it always did */
	write_file(dir, "bios.bin", 0, 3, BIOS_SIZE_BYTES);
	CHECK_EQ(bios_Find(dir, 4, path, sizeof(path), &picked), 0);
	CHECK(strstr(path, "/bios.bin") != NULL);
	CHECK(picked.name == NULL && picked.group == BIOS_UNKNOWN);

	/* then the dumps it can recognise, in any file names */
	write_file(dir, "saturn-jp.rom", 0x224b752c, 4, BIOS_SIZE_BYTES);
	write_file(dir, "mpr-17933.bin", 0x4afcf0fa, 5, BIOS_SIZE_BYTES);
	CHECK_EQ(bios_Find(dir, 1, path, sizeof(path), &picked), 0);
	CHECK(strstr(path, "/saturn-jp.rom") != NULL);
	CHECK(picked.group == BIOS_JAPAN && strcmp(picked.name, "Japan v1.01") == 0);
	CHECK_EQ(bios_Find(dir, 12, path, sizeof(path), &picked), 0);
	CHECK(strstr(path, "/mpr-17933.bin") != NULL);
	CHECK(picked.group == BIOS_OVERSEAS);
	CHECK_EQ(bios_Find(dir, 0, path, sizeof(path), NULL), 0);
	CHECK(strstr(path, "/bios.bin") != NULL);							/* no disc: the one the user named */

	snprintf(cmd, sizeof(cmd), "rm -rf %s", dir);
	if (system(cmd)) {}
}

int main(void)
{
	test_crc();
	test_lookup();
	test_regions();
	test_pick();
	test_find();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
