/* SPDX-License-Identifier: GPL-2.0-only */
/* Finding the right Saturn BIOS. See bios.h. */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include "bios.h"

/* The dumps MAME knows (src/mame/sega/saturn.cpp), newest of a kind last in rank */
static const struct {
	uint32_t    crc;
	BiosGroup   group;
	const char *name;
	int         rank;
} known[] = {
	{ 0x224b752c, BIOS_JAPAN,    "Japan v1.01",         4 },
	{ 0xb3c63c25, BIOS_JAPAN,    "Japan v1.003",        3 },
	{ 0x2aba43c2, BIOS_JAPAN,    "Japan v1.00",         2 },
	{ 0x3408dbf4, BIOS_JAPAN,    "Hi-Saturn v1.02",     1 },
	{ 0x721e1b60, BIOS_JAPAN,    "Hi-Saturn v1.01",     1 },
	{ 0xe4d61811, BIOS_JAPAN,    "V-Saturn",            1 },
	{ 0x4afcf0fa, BIOS_OVERSEAS, "Overseas v1.01a",     4 },
	{ 0xf90f0089, BIOS_OVERSEAS, "Overseas v1.00a",     3 },
};

uint32_t bios_Crc32(const uint8_t *data, size_t len)
{
	static uint32_t table[256];
	uint32_t crc = 0xFFFFFFFFu;

	if (!table[1]) {
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
	}
	for (size_t i = 0; i < len; i++)
		crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
	return ~crc;
}

int bios_Lookup(uint32_t crc, BiosGroup *group, const char **name, int *rank)
{
	for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
		if (known[i].crc == crc) {
			*group = known[i].group;
			*name = known[i].name;
			*rank = known[i].rank;
			return 1;
		}
	}
	return 0;
}

BiosGroup bios_GroupForRegion(int regionid)
{
	switch (regionid) {
	case 1: case 2: case 6:				/* Japan, Asia NTSC, Korea */
		return BIOS_JAPAN;
	case 4: case 5: case 10: case 12: case 13:	/* the Americas, Asia PAL, Europe */
		return BIOS_OVERSEAS;
	}
	return BIOS_UNKNOWN;
}

/* How well a candidate suits a disc: a dump of the disc's region, then one
 * that is not recognised (a patched BIOS may be region free), then a dump of
 * the other region. With no disc they all fit the same. */
static int fit(const BiosCandidate *c, BiosGroup want)
{
	if (want == BIOS_UNKNOWN)
		return 3;
	if (c->group == BIOS_UNKNOWN)
		return 2;
	return c->group == want ? 3 : 1;
}

int bios_Pick(const BiosCandidate *c, int count, int regionid)
{
	BiosGroup want = bios_GroupForRegion(regionid);
	int best = -1;

	for (int i = 0; i < count; i++) {
		if (best >= 0) {
			int fi = fit(&c[i], want), fb = fit(&c[best], want);

			if (fi != fb) {
				if (fi < fb)
					continue;
			} else {
				/* the same fit: bios.bin is what the user named, then the newer, then by name */
				int ni = strcasecmp(c[i].file, "bios.bin") == 0, nb = strcasecmp(c[best].file, "bios.bin") == 0;

				if (ni != nb) {
					if (!ni)
						continue;
				} else if (c[i].rank != c[best].rank) {
					if (c[i].rank < c[best].rank)
						continue;
				} else if (strcmp(c[i].file, c[best].file) > 0) {
					continue;
				}
			}
		}
		best = i;
	}
	return best;
}

int bios_Scan(const char *dir, BiosCandidate *out, int max)
{
	DIR *d = opendir(dir);
	struct dirent *e;
	uint8_t *buf;
	int n = 0;

	if (d == NULL)
		return -1;
	if ((buf = malloc(BIOS_SIZE_BYTES)) == NULL) {
		closedir(d);
		return -1;
	}
	while (n < max && (e = readdir(d)) != NULL) {
		char path[512];
		struct stat st;
		FILE *fp;
		BiosCandidate *c = &out[n];

		if (e->d_name[0] == '.' || strlen(e->d_name) >= BIOS_NAME_MAX)
			continue;
		snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
		if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != BIOS_SIZE_BYTES)
			continue;
		if ((fp = fopen(path, "rb")) == NULL)
			continue;
		if (fread(buf, 1, BIOS_SIZE_BYTES, fp) != BIOS_SIZE_BYTES) {
			fclose(fp);
			continue;
		}
		fclose(fp);

		memset(c, 0, sizeof(*c));
		strcpy(c->file, e->d_name);
		c->crc = bios_Crc32(buf, BIOS_SIZE_BYTES);
		if (!bios_Lookup(c->crc, &c->group, &c->name, &c->rank))
			c->group = BIOS_UNKNOWN;
		n++;
	}
	free(buf);
	closedir(d);
	return n;
}

int bios_Find(const char *dir, int regionid, char *path, size_t size, BiosCandidate *picked)
{
	BiosCandidate c[BIOS_MAX_CANDIDATES];
	int n = bios_Scan(dir, c, BIOS_MAX_CANDIDATES);
	int i = n > 0 ? bios_Pick(c, n, regionid) : -1;

	if (i < 0)
		return -1;
	snprintf(path, size, "%s/%s", dir, c[i].file);
	if (picked)
		*picked = c[i];
	return 0;
}
