/* SPDX-License-Identifier: GPL-2.0-only */
/* CUE sheet parsing and disc layout. See cuesheet.h. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cuesheet.h"

static int fail(CueSheet *cue, int line, const char *msg)
{
	snprintf(cue->error, sizeof(cue->error), "line %d: %s", line, msg);
	return -1;
}

static const char *skip_ws(const char *p, const char *end)
{
	while (p < end && (*p == ' ' || *p == '\t'))
		p++;
	return p;
}

/* True when the line at p starts with the keyword kw (any case) followed by a
 * space, a tab or the end of the line. */
static int keyword(const char *p, const char *end, const char *kw)
{
	size_t n = strlen(kw);
	if ((size_t)(end - p) < n)
		return 0;
	for (size_t i = 0; i < n; i++) {
		if (toupper((unsigned char)p[i]) != kw[i])
			return 0;
	}
	return (size_t)(end - p) == n || p[n] == ' ' || p[n] == '\t';
}

/* Reads mm:ss:ff into sectors. */
static int parse_msf(const char *p, const char *end, uint32_t *out)
{
	unsigned m, s, f;
	char buf[24];
	size_t n = end - p;

	if (n == 0 || n >= sizeof(buf))
		return -1;
	memcpy(buf, p, n);
	buf[n] = 0;
	if (sscanf(buf, "%u:%u:%u", &m, &s, &f) != 3 || s >= 60 || f >= 75)
		return -1;
	*out = (m * 60 + s) * 75 + f;
	return 0;
}

static int word_eq(const char *p, size_t n, const char *s)
{
	if (strlen(s) != n)
		return 0;
	for (size_t i = 0; i < n; i++) {
		if (toupper((unsigned char)p[i]) != s[i])
			return 0;
	}
	return 1;
}

/* FILE "name" BINARY, or FILE name BINARY when the name has no quotes. */
static int parse_file(CueSheet *cue, const char *p, const char *end, int line)
{
	char name[CUE_NAME_MAX];
	const char *type, *type_end;
	size_t n;

	while (end > p && (end[-1] == ' ' || end[-1] == '\t'))
		end--;
	if (p < end && *p == '"') {
		const char *q = ++p;
		while (q < end && *q != '"')
			q++;
		if (q == end)
			return fail(cue, line, "FILE name has no closing quote");
		n = q - p;
		type = skip_ws(q + 1, end);
	} else {
		const char *q = end;
		while (q > p && q[-1] != ' ' && q[-1] != '\t')
			q--;
		type = q;
		while (q > p && (q[-1] == ' ' || q[-1] == '\t'))
			q--;
		n = q - p;
	}
	type_end = end;
	if (n == 0 || n >= sizeof(name))
		return fail(cue, line, "FILE name is empty or too long");
	memcpy(name, p, n);
	name[n] = 0;

	/* Only raw images are read. BINARY is what Redump writes. */
	if (!word_eq(type, type_end - type, "BINARY"))
		return fail(cue, line, "only FILE ... BINARY is supported");
	if (cue->file_num >= CUE_MAX_FILES)
		return fail(cue, line, "too many FILE lines");
	strcpy(cue->file[cue->file_num++], name);
	return 0;
}

static int parse_track(CueSheet *cue, const char *p, const char *end, int line)
{
	CueTrack *t;
	char *e;
	unsigned long num = strtoul(p, &e, 10);
	size_t n;

	if (e == p || num == 0 || num > CUE_MAX_TRACKS)
		return fail(cue, line, "bad TRACK number");
	if (cue->file_num == 0)
		return fail(cue, line, "TRACK before any FILE");
	if (cue->track_num >= CUE_MAX_TRACKS)
		return fail(cue, line, "too many tracks");
	p = skip_ws(e, end);
	while (end > p && (end[-1] == ' ' || end[-1] == '\t'))
		end--;
	n = end - p;

	t = &cue->track[cue->track_num];
	memset(t, 0, sizeof(*t));
	t->number = num;
	t->file_id = cue->file_num - 1;
	strcpy(t->file, cue->file[t->file_id]);

	if (word_eq(p, n, "AUDIO")) {
		t->audio = 1;
		t->sector_size = 2352;
	} else if (n > 6 && (keyword(p, p + 5, "MODE1") || keyword(p, p + 5, "MODE2")) && p[5] == '/') {
		t->sector_size = strtoul(p + 6, &e, 10);
		if (e != end || (t->sector_size != 2048 && t->sector_size != 2336 && t->sector_size != 2352))
			return fail(cue, line, "unsupported sector size");
	} else if (word_eq(p, n, "MODE1_RAW") || word_eq(p, n, "MODE2_RAW")) {
		t->sector_size = 2352;
	} else {
		return fail(cue, line, "unsupported TRACK type");
	}
	t->index1 = 0xFFFFFFFFu;
	cue->track_num++;
	return 0;
}

int cue_Parse(const char *text, size_t len, CueSheet *cue)
{
	const char *p = text, *text_end = text + len;
	int line = 0;

	memset(cue, 0, sizeof(*cue));

	/* a byte order mark */
	if (len >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
		p += 3;

	while (p < text_end) {
		const char *end = p;
		const char *next;
		CueTrack *t = cue->track_num ? &cue->track[cue->track_num - 1] : NULL;

		while (end < text_end && *end != '\n' && *end != '\r')
			end++;
		next = end;
		if (next < text_end && *next == '\r' && next + 1 < text_end && next[1] == '\n')
			next++;
		if (next < text_end)
			next++;
		line++;

		p = skip_ws(p, end);
		if (p == end) {
			p = next;
			continue;
		}

		if (keyword(p, end, "FILE")) {
			if (parse_file(cue, skip_ws(p + 4, end), end, line))
				return -1;
		} else if (keyword(p, end, "TRACK")) {
			if (parse_track(cue, skip_ws(p + 5, end), end, line))
				return -1;
		} else if (keyword(p, end, "INDEX")) {
			char *e;
			unsigned long idx;
			uint32_t pos;
			const char *q = skip_ws(p + 5, end);

			if (!t)
				return fail(cue, line, "INDEX before any TRACK");
			idx = strtoul(q, &e, 10);
			if (e == q)
				return fail(cue, line, "bad INDEX number");
			q = skip_ws(e, end);
			while (end > q && (end[-1] == ' ' || end[-1] == '\t'))
				end--;
			if (parse_msf(q, end, &pos))
				return fail(cue, line, "bad INDEX time");
			if (idx == 0) {
				t->has_index0 = 1;
				t->index0 = pos;
			} else if (idx == 1) {
				t->index1 = pos;
			}
			/* INDEX 02 and up are only subdivisions of a track */
		} else if (keyword(p, end, "PREGAP")) {
			const char *q = skip_ws(p + 6, end);

			if (!t)
				return fail(cue, line, "PREGAP before any TRACK");
			while (end > q && (end[-1] == ' ' || end[-1] == '\t'))
				end--;
			if (parse_msf(q, end, &t->pregap))
				return fail(cue, line, "bad PREGAP time");
		}
		/* CATALOG, REM, TITLE, PERFORMER, SONGWRITER, FLAGS, ISRC, CDTEXTFILE
		 * and POSTGAP say nothing about where the sectors are */
		p = next;
	}

	if (cue->track_num == 0)
		return fail(cue, line, "no tracks");
	for (int i = 0; i < cue->track_num; i++) {
		const CueTrack *t = &cue->track[i];

		if (t->index1 == 0xFFFFFFFFu) {
			snprintf(cue->error, sizeof(cue->error), "track %u has no INDEX 01", (unsigned)t->number);
			return -1;
		}
		if (t->has_index0 && t->index0 > t->index1) {
			snprintf(cue->error, sizeof(cue->error), "track %u has INDEX 00 after INDEX 01", (unsigned)t->number);
			return -1;
		}
	}
	return 0;
}

int cue_Layout(CueSheet *cue, const uint64_t *file_size, CueTrackLayout *out, uint32_t *leadout)
{
	uint32_t pos = 150;		/* the first sector of the disc, after the lead-in */
	int a = 0;

	while (a < cue->track_num) {
		int b = a, f = cue->track[a].file_id;
		uint32_t size = cue->track[a].sector_size;
		uint32_t file_sectors, file_pos = 0, shift = 0, end;

		while (b + 1 < cue->track_num && cue->track[b + 1].file_id == f)
			b++;
		file_sectors = (uint32_t)(file_size[f] / size);

		for (int t = a; t <= b; t++) {
			const CueTrack *ct = &cue->track[t];
			CueTrackLayout *o = &out[t];
			uint32_t first;		/* first sector of the file the track has */

			if (ct->index1 > file_sectors || (ct->has_index0 && ct->index0 > file_sectors)) {
				snprintf(cue->error, sizeof(cue->error), "track %u starts past the end of %s",
					(unsigned)ct->number, cue->file[f]);
				return -1;
			}
			if (t == a) {
				/* the file starts with this track, whatever its INDEX 01 says, and a
				 * PREGAP comes before the file */
				o->first_fad = pos;
				pos += ct->pregap;
				file_pos = pos;
				first = 0;
			} else {
				first = ct->has_index0 ? ct->index0 : ct->index1;
				o->first_fad = file_pos + shift + first;
				shift += ct->pregap;
			}
			o->read_start = file_pos + shift + first;
			o->fad_start = file_pos + shift + ct->index1;
			o->file_offset = first * ct->sector_size;
		}

		end = file_pos + shift + file_sectors;
		for (int t = a; t < b; t++)
			out[t].fad_end = out[t + 1].first_fad - 1;
		out[b].fad_end = end - 1;
		if (b + 1 < cue->track_num) {
			/* the next file follows at once */
			pos = end;
		} else {
			/* one past the end, which is where the lead-out starts */
			out[b].fad_end = end;
			*leadout = end;
		}
		a = b + 1;
	}
	return 0;
}
