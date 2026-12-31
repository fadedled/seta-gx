/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * CUE sheet parsing and disc layout, with no emulator or libogc dependencies
 * so it can be unit tested on the host (see tests/cuesheet_test.c).
 *
 * A sheet is parsed into a list of tracks (cue_Parse), then laid out on the
 * disc once the size of every file it names is known (cue_Layout). Layout
 * follows the way Redump, cdrdao and Mednafen read a sheet:
 *
 *  - Each FILE starts where the previous one ended. Redump writes one BIN per
 *    track, and an audio track's 2 second pregap is the start of its own file
 *    (INDEX 00 00:00:00, INDEX 01 00:02:00).
 *  - A track's TOC position is its INDEX 01.
 *  - The sectors before INDEX 01 belong to that track and are read from the
 *    file, not to the end of the track before it.
 *  - PREGAP is silence that is not in any file: it shifts everything after it
 *    by its length and reads as zeros.
 */
#ifndef CUESHEET_H
#define CUESHEET_H

#include <stddef.h>
#include <stdint.h>

#define CUE_MAX_TRACKS		99
#define CUE_MAX_FILES		99
#define CUE_NAME_MAX		256
#define CUE_ERR_MAX			96

typedef struct {
	char     file[CUE_NAME_MAX];	/* name of the FILE it is in, as written */
	int      file_id;				/* 0 based, in the order of the FILE lines */
	uint32_t number;				/* the TRACK number in the sheet */
	uint32_t sector_size;			/* bytes per sector in the file: 2048, 2336 or 2352 */
	int      audio;
	int      has_index0;
	uint32_t index0;				/* sectors from the start of the file */
	uint32_t index1;
	uint32_t pregap;				/* PREGAP: sectors that are not in the file */
} CueTrack;

typedef struct {
	CueTrack track[CUE_MAX_TRACKS];
	int      track_num;
	int      file_num;
	char     file[CUE_MAX_FILES][CUE_NAME_MAX];
	char     error[CUE_ERR_MAX];	/* what went wrong, when cue_Parse fails */
} CueSheet;

typedef struct {
	uint32_t first_fad;		/* first sector of the track, a PREGAP included */
	uint32_t read_start;	/* first sector that comes from the file */
	uint32_t fad_start;		/* INDEX 01: where the TOC says the track starts */
	uint32_t fad_end;		/* last sector; one past the end for the last track of the disc */
	uint32_t file_offset;	/* where read_start is in the file, in bytes */
} CueTrackLayout;

/* Parses the text of a sheet, which has to end with a 0 at text[len]. 0 on success,
 * -1 on failure with cue->error set. */
int cue_Parse(const char *text, size_t len, CueSheet *cue);

/* file_size[i] is the size in bytes of cue->file[i]. Fills out[0 .. track_num - 1]
 * and *leadout (the first sector after the last track). 0 on success, -1 on
 * failure with cue->error set. */
int cue_Layout(CueSheet *cue, const uint64_t *file_size, CueTrackLayout *out, uint32_t *leadout);

#endif
