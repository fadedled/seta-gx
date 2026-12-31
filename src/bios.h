/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Finding the right Saturn BIOS. Any 512 KiB file in the BIOS folder is a
 * candidate. A file is recognised by its CRC32 (the dumps MAME lists), the one
 * for the region of the disc is used, and a file that is not recognised, such
 * as a patched BIOS, is used when none of the recognised ones fits. A folder
 * with only a bios.bin works as it always did.
 *
 * No libogc in here, so it is tested on the host (tests/bios_test.c).
 */
#ifndef BIOS_H
#define BIOS_H

#include <stddef.h>
#include <stdint.h>

#define BIOS_SIZE_BYTES		0x80000
#define BIOS_MAX_CANDIDATES	16
#define BIOS_NAME_MAX		64

typedef enum {
	BIOS_UNKNOWN = 0,	/* not a dump that is known */
	BIOS_JAPAN,
	BIOS_OVERSEAS		/* North America and Europe */
} BiosGroup;

typedef struct {
	char      file[BIOS_NAME_MAX];	/* file name in the folder */
	uint32_t  crc;
	BiosGroup group;
	const char *name;				/* "Japan v1.01", or NULL when not recognised */
	int       rank;					/* higher is newer; 0 when not recognised */
} BiosCandidate;

uint32_t bios_Crc32(const uint8_t *data, size_t len);

/* What the CRC32 of a dump says it is. Returns 0 when it is not a known one. */
int bios_Lookup(uint32_t crc, BiosGroup *group, const char **name, int *rank);

/* Which BIOS a disc wants. regionid is the SMPC area code the disc gives
 * (1 J, 2 T, 4 U, 5 B, 6 K, 10 A, 12 E, 13 L), or 0 when there is no disc. */
BiosGroup bios_GroupForRegion(int regionid);

/* The index of the candidate to use, or -1 when there are none. */
int bios_Pick(const BiosCandidate *c, int count, int regionid);

/* Looks at every 512 KiB file in dir. Returns how many it found (at most
 * BIOS_MAX_CANDIDATES), or -1 when dir cannot be read. */
int bios_Scan(const char *dir, BiosCandidate *out, int max);

/* bios_Scan and bios_Pick: the path of the BIOS to use goes to path. 0 when
 * there is one, -1 when there is none. *picked, when not NULL, is its entry. */
int bios_Find(const char *dir, int regionid, char *path, size_t size, BiosCandidate *picked);

#endif
