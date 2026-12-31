/* SPDX-License-Identifier: GPL-2.0-only */
/* Host tests for src/cuesheet.c: make -C tests */

#include <stdio.h>
#include <string.h>
#include "../src/cuesheet.h"

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
	printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define CHECK_EQ(a, b) do { unsigned long long _a = (a), _b = (b); checks++; if (_a != _b) { failures++; \
	printf("FAIL %s:%d: %s == %llu, expected %llu\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

#define SECTORS(n, size) ((uint64_t)(n) * (size))

static int load(const char *text, const uint64_t *sizes, CueSheet *cue, CueTrackLayout *lay, uint32_t *leadout)
{
	if (cue_Parse(text, strlen(text), cue))
		return -1;
	return cue_Layout(cue, sizes, lay, leadout);
}

/* Redump's layout for Shanghai - Triple-Threat (USA): a data track and an audio
 * track in their own files, the audio one starting with its 2 second pregap. */
static void test_redump_two_files(void)
{
	static const char cue_text[] =
		"CATALOG 0000000000000\r\n"
		"FILE \"Shanghai - Triple-Threat (USA) (Track 1).bin\" BINARY\r\n"
		"  TRACK 01 MODE1/2352\r\n"
		"    INDEX 01 00:00:00\r\n"
		"FILE \"Shanghai - Triple-Threat (USA) (Track 2).bin\" BINARY\r\n"
		"  TRACK 02 AUDIO\r\n"
		"    INDEX 00 00:00:00\r\n"
		"    INDEX 01 00:02:00\r\n";
	uint64_t sizes[] = { 7455840, 1060752 };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(cue.track_num, 2);
	CHECK_EQ(cue.file_num, 2);
	CHECK(!cue.track[0].audio && cue.track[1].audio);
	CHECK_EQ(cue.track[0].sector_size, 2352);
	/* 3170 data sectors from FAD 150, then 451 audio sectors of which 150 are pregap */
	CHECK_EQ(l[0].fad_start, 150);
	CHECK_EQ(l[0].read_start, 150);
	CHECK_EQ(l[0].fad_end, 3319);
	CHECK_EQ(l[1].first_fad, 3320);
	CHECK_EQ(l[1].read_start, 3320);
	CHECK_EQ(l[1].fad_start, 3470);
	CHECK_EQ(l[1].file_offset, 0);
	CHECK_EQ(l[1].fad_end, 3771);
	CHECK_EQ(leadout, 3771);
}

/* Three audio tracks after the data one, each with the pregap in its file. */
static void test_redump_three_files(void)
{
	static const char cue_text[] =
		"FILE \"g (Track 1).bin\" BINARY\n TRACK 01 MODE1/2352\n  INDEX 01 00:00:00\n"
		"FILE \"g (Track 2).bin\" BINARY\n TRACK 02 AUDIO\n  INDEX 00 00:00:00\n  INDEX 01 00:02:00\n"
		"FILE \"g (Track 3).bin\" BINARY\n TRACK 03 AUDIO\n  INDEX 00 00:00:00\n  INDEX 01 00:02:00\n";
	uint64_t sizes[] = { SECTORS(1000, 2352), SECTORS(600, 2352), SECTORS(450, 2352) };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(l[0].fad_start, 150);
	CHECK_EQ(l[0].fad_end, 1149);
	CHECK_EQ(l[1].first_fad, 1150);
	CHECK_EQ(l[1].fad_start, 1300);
	CHECK_EQ(l[1].fad_end, 1749);
	CHECK_EQ(l[2].first_fad, 1750);
	CHECK_EQ(l[2].fad_start, 1900);
	CHECK_EQ(l[2].fad_end, 2200);
	CHECK_EQ(leadout, 2200);
}

/* One BIN for the whole disc, with INDEX 00 pregaps inside it. */
static void test_single_file(void)
{
	static const char cue_text[] =
		"FILE \"disc.bin\" BINARY\n"
		"  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"
		"  TRACK 02 AUDIO\n    INDEX 00 00:20:00\n    INDEX 01 00:22:00\n"
		"  TRACK 03 AUDIO\n    INDEX 00 00:30:00\n    INDEX 01 00:32:00\n";
	uint64_t sizes[] = { SECTORS(3000, 2352) };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(l[0].fad_start, 150);
	CHECK_EQ(l[0].fad_end, 150 + 1500 - 1);
	/* the pregap sectors are read from the file, as part of the track they lead to */
	CHECK_EQ(l[1].first_fad, 150 + 1500);
	CHECK_EQ(l[1].read_start, 150 + 1500);
	CHECK_EQ(l[1].file_offset, 1500 * 2352);
	CHECK_EQ(l[1].fad_start, 150 + 1650);
	CHECK_EQ(l[1].fad_end, 150 + 2250 - 1);
	CHECK_EQ(l[2].first_fad, 150 + 2250);
	CHECK_EQ(l[2].fad_start, 150 + 2400);
	CHECK_EQ(l[2].fad_end, 150 + 3000);
	CHECK_EQ(leadout, 150 + 3000);
}

/* PREGAP is not in the file. Each one pushes the tracks after it by its own length only. */
static void test_pregap_is_not_counted_twice(void)
{
	static const char cue_text[] =
		"FILE \"a.bin\" BINARY\n TRACK 01 MODE1/2352\n  INDEX 01 00:00:00\n"
		"FILE \"b.bin\" BINARY\n TRACK 02 AUDIO\n  PREGAP 00:02:00\n  INDEX 01 00:00:00\n"
		"FILE \"c.bin\" BINARY\n TRACK 03 AUDIO\n  PREGAP 00:02:00\n  INDEX 01 00:00:00\n";
	uint64_t sizes[] = { SECTORS(1000, 2352), SECTORS(300, 2352), SECTORS(200, 2352) };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(l[0].fad_end, 1149);
	CHECK_EQ(l[1].first_fad, 1150);
	CHECK_EQ(l[1].read_start, 1300);		/* the first 150 are silence */
	CHECK_EQ(l[1].fad_start, 1300);
	CHECK_EQ(l[1].file_offset, 0);
	CHECK_EQ(l[1].fad_end, 1599);
	CHECK_EQ(l[2].first_fad, 1600);
	CHECK_EQ(l[2].fad_start, 1750);
	CHECK_EQ(leadout, 1750 + 200);
}

/* A PREGAP in the middle of one file shifts only what comes after it. */
static void test_pregap_inside_a_file(void)
{
	static const char cue_text[] =
		"FILE \"d.bin\" BINARY\n"
		" TRACK 01 MODE1/2352\n  INDEX 01 00:00:00\n"
		" TRACK 02 AUDIO\n  PREGAP 00:02:00\n  INDEX 01 00:10:00\n"
		" TRACK 03 AUDIO\n  INDEX 01 00:20:00\n";
	uint64_t sizes[] = { SECTORS(1800, 2352) };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(l[0].fad_end, 150 + 750 - 1);
	CHECK_EQ(l[1].first_fad, 150 + 750);
	CHECK_EQ(l[1].read_start, 150 + 750 + 150);
	CHECK_EQ(l[1].fad_start, 150 + 750 + 150);
	CHECK_EQ(l[1].file_offset, 750 * 2352);
	CHECK_EQ(l[2].fad_start, 150 + 150 + 1500);
	CHECK_EQ(leadout, 150 + 150 + 1800);
}

/* A data track after the audio one keeps its INDEX 01 as its TOC position. */
static void test_data_track_after_audio(void)
{
	static const char cue_text[] =
		"FILE \"t1.bin\" BINARY\n TRACK 01 AUDIO\n  INDEX 01 00:00:00\n"
		"FILE \"t2.bin\" BINARY\n TRACK 02 MODE2/2352\n  INDEX 00 00:00:00\n  INDEX 01 00:02:00\n";
	uint64_t sizes[] = { SECTORS(500, 2352), SECTORS(1000, 2352) };
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;

	CHECK(load(cue_text, sizes, &cue, l, &leadout) == 0);
	CHECK(cue.track[0].audio && !cue.track[1].audio);
	CHECK_EQ(l[1].first_fad, 650);
	CHECK_EQ(l[1].fad_start, 800);
	CHECK_EQ(l[0].fad_end, 649);
	CHECK_EQ(leadout, 650 + 1000);
}

static void test_syntax(void)
{
	CueSheet cue;
	CueTrackLayout l[CUE_MAX_TRACKS];
	uint32_t leadout;
	uint64_t sizes[] = { SECTORS(100, 2048) };

	/* lower case, tabs, no quotes, comments, no final newline, a byte order mark */
	CHECK(load("\xEF\xBB\xBFrem GENRE Game\nREM DATE 1996\nfile my game.iso binary\n\ttrack 01 mode1/2048\n\t\tindex 01 00:00:00",
		sizes, &cue, l, &leadout) == 0);
	CHECK_EQ(cue.track[0].sector_size, 2048);
	CHECK(strcmp(cue.file[0], "my game.iso") == 0);
	CHECK_EQ(leadout, 250);

	/* the TITLE of a track can say whatever it likes */
	CHECK(load("FILE \"x.bin\" BINARY\nTRACK 01 MODE1/2048\nTITLE \"INDEX 01 FILE TRACK\"\nINDEX 01 00:00:00\n",
		sizes, &cue, l, &leadout) == 0);

	/* things that are not supported or not valid */
	CHECK(load("FILE \"x.wav\" WAVE\nTRACK 01 AUDIO\nINDEX 01 00:00:00\n", sizes, &cue, l, &leadout) != 0);
	CHECK(load("TRACK 01 AUDIO\nINDEX 01 00:00:00\n", sizes, &cue, l, &leadout) != 0);
	CHECK(load("FILE \"x.bin\" BINARY\nTRACK 01 AUDIO\n", sizes, &cue, l, &leadout) != 0);
	CHECK(load("FILE \"x.bin\" BINARY\nTRACK 01 CDG\nINDEX 01 00:00:00\n", sizes, &cue, l, &leadout) != 0);
	CHECK(load("FILE \"x.bin\" BINARY\nTRACK 01 AUDIO\nINDEX 01 00:99:00\n", sizes, &cue, l, &leadout) != 0);
	CHECK(load("FILE \"x.bin\" BINARY\nTRACK 01 AUDIO\nINDEX 01 99:00:00\n", sizes, &cue, l, &leadout) != 0);	/* past the file */
	CHECK(load("", sizes, &cue, l, &leadout) != 0);
}

int main(void)
{
	test_redump_two_files();
	test_redump_three_files();
	test_single_file();
	test_pregap_is_not_counted_twice();
	test_pregap_inside_a_file();
	test_data_track_after_audio();
	test_syntax();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
