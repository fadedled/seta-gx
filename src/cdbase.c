/*  Copyright 2004-2008, 2013 Theo Berkau
    Copyright 2005 Joost Peters
    Copyright 2005-2006 Guillaume Duhamel

    This file is part of Yabause.

    Yabause is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    Yabause is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Yabause; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/
/*
        Copyright 2019 devMiyax(smiyaxdev@gmail.com)

This file is part of YabaSanshiro.

        YabaSanshiro is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

YabaSanshiro is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

        You should have received a copy of the GNU General Public License
along with YabaSanshiro; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/

/*! \file cdbase.c
    \brief Dummy and ISO, BIN/CUE, CD Interfaces
*/
#define _GNU_SOURCE
#include <string.h>
#ifndef WIN32
#include <strings.h>
#include <dirent.h>
#endif
#include <stdlib.h>
#include <assert.h>
#include <ctype.h>
#include <wchar.h>
#include <ogc/lwp_watchdog.h>
#include <unistd.h>
#include "gui/osd.h"
#include "cdbase.h"
#include "usbcd.h"
#include "usbdisc.h"
#include "error.h"
#include "debug.h"
#include "profile.h"

static int LoadCHD(const char *chd_filename, FILE *iso_file);
static int ISOCDReadSectorFADFromCHD(u32 FAD, void *buffer);
static int LoadBinCueMultiFile(const char *cuefilename, FILE *iso_file);
static int LoadBinCue(const char *cuefilename, FILE *iso_file);
int checkCHD(const char *filename );

// Remove this for now, execution on windows fails because of it
// #include "streams/file_stream_transforms.h"
#ifndef HAVE_STRICMP
#ifdef HAVE_STRCASECMP
#define stricmp strcasecmp
#endif
#endif


//////////////////////////////////////////////////////////////////////////////

// Contains the Dummy and ISO CD Interfaces

static int DummyCDInit(const char *);
static void DummyCDDeInit(void);
static int DummyCDGetStatus(void);
static s32 DummyCDReadTOC(u32 *);
static int DummyCDReadSectorFAD(u32, void *);
static void DummyCDReadAheadFAD(u32);
static void DummyCDSetStatus(int status );

CDInterface DummyCD = {
CDCORE_DUMMY,
"Dummy CD Drive",
DummyCDInit,
DummyCDDeInit,
DummyCDGetStatus,
DummyCDReadTOC,
DummyCDReadSectorFAD,
DummyCDReadAheadFAD,
DummyCDSetStatus,
};

static int ISOCDInit(const char *);
static void ISOCDDeInit(void);
static int ISOCDGetStatus(void);
static s32 ISOCDReadTOC(u32 *);
static int ISOCDReadSectorFAD(u32, void *);
static void ISOCDReadAheadFAD(u32);
static void ISOCDSetStatus(int status);

CDInterface ISOCD = {
CDCORE_ISO,
"ISO-File Virtual Drive",
ISOCDInit,
ISOCDDeInit,
ISOCDGetStatus,
ISOCDReadTOC,
ISOCDReadSectorFAD,
ISOCDReadAheadFAD,
ISOCDSetStatus,
};

static int dmy_status = 2;
//////////////////////////////////////////////////////////////////////////////
// Dummy Interface
//////////////////////////////////////////////////////////////////////////////

static int DummyCDInit(UNUSED const char *cdrom_name)
{
	// Initialization function. cdrom_name can be whatever you want it to
	// be. Obviously with some ports(e.g. the dreamcast port) you probably
	// won't even use it.
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

static void DummyCDDeInit(void)
{
	// Cleanup function. Enough said.
}

//////////////////////////////////////////////////////////////////////////////

static int DummyCDGetStatus(void)
{
	// This function is called periodically to see what the status of the
	// drive is.
	//
	// Should return one of the following values:
	// 0 - CD Present, disc spinning
	// 1 - CD Present, disc not spinning
	// 2 - CD not present
	// 3 - Tray open
	//
	// If you really don't want to bother too much with this function, just
	// return status 0. Though it is kind of nice when the bios's cd
	// player, etc. recognizes when you've ejected the tray and popped in
	// another disc.

	return dmy_status;
}

static void DummyCDSetStatus(int status){
  dmy_status = status;
  if (dmy_status != 3) {
    dmy_status = 2;
  }
	return;
}

//////////////////////////////////////////////////////////////////////////////

static s32 DummyCDReadTOC(UNUSED u32 *TOC)
{
	// The format of TOC is as follows:
	// TOC[0] - TOC[98] are meant for tracks 1-99. Each entry has the
	// following format:
	// bits 0 - 23: track FAD address
	// bits 24 - 27: track addr
	// bits 28 - 31: track ctrl
	//
	// Any Unused tracks should be set to 0xFFFFFFFF
	//
	// TOC[99] - Point A0 information
	// Uses the following format:
	// bits 0 - 7: PFRAME(should always be 0)
	// bits 7 - 15: PSEC(Program area format: 0x00 - CDDA or CDROM,
	//                   0x10 - CDI, 0x20 - CDROM-XA)
	// bits 16 - 23: PMIN(first track's number)
	// bits 24 - 27: first track's addr
	// bits 28 - 31: first track's ctrl
	//
	// TOC[100] - Point A1 information
	// Uses the following format:
	// bits 0 - 7: PFRAME(should always be 0)
	// bits 7 - 15: PSEC(should always be 0)
	// bits 16 - 23: PMIN(last track's number)
	// bits 24 - 27: last track's addr
	// bits 28 - 31: last track's ctrl
	//
	// TOC[101] - Point A2 information
	// Uses the following format:
	// bits 0 - 23: leadout FAD address
	// bits 24 - 27: leadout's addr
	// bits 28 - 31: leadout's ctrl
	//
	// Special Note: To convert from LBA/LSN to FAD, add 150.

	return 0;
}

//////////////////////////////////////////////////////////////////////////////

static int DummyCDReadSectorFAD(UNUSED u32 FAD, void * buffer)
{
	// This function is supposed to read exactly 1 -RAW- 2352-byte sector
	// at the specified FAD address to buffer. Should return true if
	// successful, false if there was an error.
	//
	// Special Note: To convert from FAD to LBA/LSN, minus 150.
	//
	// The whole process needed to be changed since I need more control
	// over sector detection, etc. Not to mention it means less work for
	// the porter since they only have to implement raw sector reading as
	// opposed to implementing mode 1, mode 2 form1/form2, -and- raw
	// sector reading.

	memset(buffer, 0, 2352);

	return 1;
}

//////////////////////////////////////////////////////////////////////////////

static void DummyCDReadAheadFAD(UNUSED u32 FAD)
{
	// This function is called to tell the driver which sector (FAD
	// address) is expected to be read next. If the driver supports
	// read-ahead, it should start reading the given sector in the
	// background while the emulation continues, so that when the
	// sector is actually read with ReadSectorFAD() it'll be available
	// immediately. (Note that there's no guarantee this sector will
	// actually be requested--the emulated CD might be stopped before
	// the sector is read, for example.)
	//
	// This function should NOT block. If the driver can't perform
	// asynchronous reads (or you just don't want to bother handling
	// them), make this function a no-op and just read sectors
	// normally.
}

//////////////////////////////////////////////////////////////////////////////
// ISO Interface
//////////////////////////////////////////////////////////////////////////////

typedef struct
{
   u8 ctl_addr;
   u32 fad_start;
   u32 fad_end;
   u32 file_offset;
   u32 sector_size;
   FILE *fp;
   int file_size;
   int file_id;
   int interleaved_sub;
   char* filename;
   u32 frames;
   u32 extraframes;
   u32 pregap;
   u32 postgap;
   u32 physframeofs;
   u32 chdframeofs;
   u32 logframeofs;
} track_info_struct;

typedef struct
{
   u32 fad_start;
   u32 fad_end;
   track_info_struct *track;
   int track_num;
} session_info_struct;

typedef struct
{
   int session_num;
   session_info_struct *session;
} disc_info_struct;

#pragma pack(push, 1)

#pragma pack(pop)

static const s8 syncHdr[12] = { 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00 };
enum IMG_TYPE { IMG_NONE, IMG_ISO, IMG_BINCUE, IMG_CHD, IMG_NRG };
enum IMG_TYPE imgtype = IMG_ISO;
static u32 isoTOC[102];
static disc_info_struct disc;
static int iso_cd_status = 0;

#define MSF_TO_FAD(m,s,f) ((m * 4500) + (s * 75) + f)

//////////////////////////////////////////////////////////////////////////////
static int shallBeEscaped(char c) {
  return ((c=='\\'));
}

static int charToEscape(char *buffer) {
  int i;
  int ret = 0;
  for (i=0; i<strlen(buffer); i++) {
    if(shallBeEscaped(buffer[i])) ret++;
  }
  return ret;
}

#ifndef WIN32
static FILE* fopenInPath(char* filename, char* path){
  int nbFiles,i,k;
  char* tmp;
  int l = strlen(filename) + 2;
  struct dirent **fileListTemp;
  nbFiles = scandir(path, &fileListTemp, NULL, alphasort);
  for(i = 0; i < nbFiles; i++){
    if (strncasecmp(filename, fileListTemp[i]->d_name, l) == 0) {
      int p= (l + charToEscape(filename) + charToEscape(path)+strlen(path));
      char* filepath = malloc(p*sizeof(char));
      tmp = filepath;
      for (k=0; k<strlen(path); k++) {
        if (shallBeEscaped(path[k])) *tmp++='\\';
           *tmp++ = path[k];
      }
      *tmp++ = '/';
      for (k=0; k<strlen(fileListTemp[i]->d_name); k++) {
        if (shallBeEscaped(fileListTemp[i]->d_name[k])) *tmp++='\\';
           *tmp++ = fileListTemp[i]->d_name[k];
      }
      *tmp++ = '\0';
      return fopen(filepath,"rb");
    }
  }
  return NULL;

}
#else
static FILE* fopenInPath(char* filename, char* path){
  int l = strlen(filename)+2;
  int k;
  char* filepath = malloc((l + charToEscape(filename) + charToEscape(path)+strlen(path))*sizeof(char));
  char* tmp;
  tmp = filepath;
  for (k=0; k<strlen(path); k++) {
    if (shallBeEscaped(path[k])) *tmp++='\\';
    *tmp++ = path[k];
  }
  *tmp++ = '\\';
  for (k=0; k<strlen(filename); k++) {
    if (shallBeEscaped(filename[k])) *tmp++='\\';
    *tmp++ = filename[k];
  }
  *tmp++ = '\0';
  return fopen(filepath,"rb");
}
#endif

static FILE* OpenFile(char* buffer, const char* cue) {
   char *filename, *endofpath;
   char *path;
   int tmp;
   FILE *ret_file = NULL;

   // Now go and open up the image file, figure out its size, etc.
   if ((ret_file = fopen(buffer, "rb")) == NULL)
   {
      // Ok, exact path didn't work. Let's trim the path and try opening the
      // file from the same directory as the cue.

      // find the start of filename
      filename = buffer;
      for (tmp=0; tmp < strlen(buffer); tmp++)
      {
         if ((buffer[tmp] == '/') || (buffer[tmp] == '\\'))
           filename = &buffer[tmp+1];
      }

      // append directory of cue file with bin filename
      // find end of path
      endofpath = (char*)cue;
      for (tmp=0; tmp < strlen(cue); tmp++)
      {
         if ((cue[tmp] == '/') || (cue[tmp] == '\\'))
           endofpath = (char*)&cue[tmp];
      }

      if ((path = (char *)calloc((endofpath - cue +1)*sizeof(char), 1)) == NULL)
      {
         return NULL;
      }
      strncpy(path, cue, endofpath - cue);

      // Let's give it another try
      ret_file = fopenInPath(filename, path);
      free(path);
      if (ret_file == NULL)
      {
         YabSetError(YAB_ERR_FILENOTFOUND, buffer);
      }
   }
   return ret_file;
}


static int LoadBinCue(const char *cuefilename, FILE *iso_file)
{
  long size;
  char *temp_buffer, *temp_buffer2;
  unsigned int track_num;
  unsigned int indexnum, min, sec, frame;
  unsigned int pregap = 0;
  char *p, *p2;
  track_info_struct trk[100];
  int file_size;
  int i;
  FILE * bin_file;
  //int matched = 0;

  memset(trk, 0, sizeof(trk));
  disc.session_num = 1;
  disc.session = malloc(sizeof(session_info_struct) * disc.session_num);
  if (disc.session == NULL)
  {
    YabSetError(YAB_ERR_MEMORYALLOC, NULL);
    return -1;
  }

  fseek(iso_file, 0, SEEK_END);
  size = ftell(iso_file);

  if (size <= 0)
  {
    YabSetError(YAB_ERR_FILEREAD, cuefilename);
    return -1;
  }

  fseek(iso_file, 0, SEEK_SET);

  // Allocate buffer with enough space for reading cue
  if ((temp_buffer = (char *)calloc(size, 1)) == NULL)
    return -1;

  // Skip image filename
  if (fscanf(iso_file, "FILE \"%*[^\"]\" %*s\r\n") == EOF)
  {
    free(temp_buffer);
    return -1;
  }

  // Time to generate TOC
  for (;;)
  {
    // Retrieve a line in cue
    if (fscanf(iso_file, "%s", temp_buffer) == EOF)
      break;

    // Figure out what it is
    if (strncmp(temp_buffer, "TRACK", 5) == 0)
    {
      // Handle accordingly
      if (fscanf(iso_file, "%d %[^\r\n]\r\n", &track_num, temp_buffer) == EOF)
        break;

      if (strncmp(temp_buffer, "MODE1", 5) == 0 ||
        strncmp(temp_buffer, "MODE2", 5) == 0)
      {
        // Figure out the track sector size
        trk[track_num - 1].sector_size = atoi(temp_buffer + 6);
        trk[track_num - 1].ctl_addr = 0x41;
      }
      else if (strncmp(temp_buffer, "AUDIO", 5) == 0)
      {
        // Update toc entry
        trk[track_num - 1].sector_size = 2352;
        trk[track_num - 1].ctl_addr = 0x01;
      }
    }
    else if (strncmp(temp_buffer, "INDEX", 5) == 0)
    {
      // Handle accordingly

      if (fscanf(iso_file, "%d %d:%d:%d\r\n", &indexnum, &min, &sec, &frame) == EOF)
        break;

      if (indexnum == 1)
      {
        // Update toc entry
        trk[track_num - 1].fad_start = (MSF_TO_FAD(min, sec, frame) + pregap + 150);
        trk[track_num - 1].file_offset = MSF_TO_FAD(min, sec, frame) * trk[track_num - 1].sector_size;
      }
    }
    else if (strncmp(temp_buffer, "PREGAP", 6) == 0)
    {
      if (fscanf(iso_file, "%d:%d:%d\r\n", &min, &sec, &frame) == EOF)
        break;

      pregap += MSF_TO_FAD(min, sec, frame);
    }
    else if (strncmp(temp_buffer, "POSTGAP", 7) == 0)
    {
      if (fscanf(iso_file, "%d:%d:%d\r\n", &min, &sec, &frame) == EOF)
        break;
    }
    else if (strncmp(temp_buffer, "FILE", 4) == 0)
    {
      //YabSetError(YAB_ERR_OTHER, "Unsupported cue format");
      free(temp_buffer);
      fseek(iso_file, 0, SEEK_SET);
      return LoadBinCueMultiFile(cuefilename, iso_file);
    }
  }

  trk[track_num].file_offset = 0;
  trk[track_num].fad_start = 0xFFFFFFFF;

  // Go back, retrieve image filename
  fseek(iso_file, 0, SEEK_SET);
  fscanf(iso_file, "FILE \"%[^\"]\" %*s\r\n", temp_buffer);


  // check if File deskmode or not
  // Now go and open up the image file, figure out its size, etc.
  if ((bin_file = fopen(temp_buffer, "rb")) == NULL)
  {
    // Ok, exact path didn't work. Let's trim the path and try opening the
    // file from the same directory as the cue.

    // find the start of filename
    p = temp_buffer;

    for (;;)
    {
      if (strcspn(p, "/\\") == strlen(p))
        break;

      p += strcspn(p, "/\\") + 1;
    }

    // append directory of cue file with bin filename
    if ((temp_buffer2 = (char *)calloc(strlen(cuefilename) + strlen(p) + 1, 1)) == NULL)
    {
      free(temp_buffer);
      return -1;
    }

    // find end of path
    p2 = (char *)cuefilename;

    for (;;)
    {
      if (strcspn(p2, "/\\") == strlen(p2))
        break;
      p2 += strcspn(p2, "/\\") + 1;
    }

    // Make sure there was at least some kind of path, otherwise our
    // second check is pretty useless
    if (cuefilename == p2 && temp_buffer == p)
    {
      free(temp_buffer);
      free(temp_buffer2);
      return -1;
    }

    strncpy(temp_buffer2, cuefilename, p2 - cuefilename);
    strcat(temp_buffer2, p);

    // Let's give it another try
    bin_file = fopen(temp_buffer2, "rb");
    free(temp_buffer2);

    if (bin_file == NULL)
    {
      YabSetError(YAB_ERR_FILENOTFOUND, temp_buffer);
      free(temp_buffer);
      return -1;
    }
  }

  fseek(bin_file, 0, SEEK_END);
  file_size = ftell(bin_file);
  fseek(bin_file, 0, SEEK_SET);

  for (i = 0; i < track_num; i++)
  {
    trk[i].fad_end = trk[i + 1].fad_start - 1;
    trk[i].file_id = 0;
    trk[i].fp = bin_file;
    trk[i].file_size = file_size;
  }

  trk[track_num - 1].fad_end = trk[track_num - 1].fad_start + (file_size - trk[track_num - 1].file_offset) / trk[track_num - 1].sector_size;

  disc.session[0].fad_start = 150;
  disc.session[0].fad_end = trk[track_num - 1].fad_end;
  disc.session[0].track_num = track_num;
  disc.session[0].track = malloc(sizeof(track_info_struct) * disc.session[0].track_num);
  if (disc.session[0].track == NULL)
  {
    YabSetError(YAB_ERR_MEMORYALLOC, NULL);
    free(disc.session);
    disc.session = NULL;
    return -1;
  }

  memcpy(disc.session[0].track, trk, track_num * sizeof(track_info_struct));

  // buffer is no longer needed
  free(temp_buffer);

  fclose(iso_file);
  return 0;
}


static int LoadBinCueMultiFile(const char *cuefilename, FILE *iso_file)
{
   long size;
   char* temp_buffer;
   unsigned int track_num;
   unsigned int indexnum, min, sec, frame;
   unsigned int pregap=0;
   track_info_struct trk[100];
   //int i;
   //int matched = 0;
   FILE *trackfp = NULL;
   int trackfp_size = 0;
   int fad = 0;
   int current_file_id = 0;

   memset(trk, 0, sizeof(trk));
   disc.session_num = 1;
   disc.session = malloc(sizeof(session_info_struct) * disc.session_num);
   if (disc.session == NULL)
   {
      YabSetError(YAB_ERR_MEMORYALLOC, NULL);
      return -1;
   }

   fseek(iso_file, 0, SEEK_END);
   size = ftell(iso_file);

   if(size <= 0)
   {
      YabSetError(YAB_ERR_FILEREAD, cuefilename);
      return -1;
   }

   fseek(iso_file, 0, SEEK_SET);

   // Allocate buffer with enough space for reading cue
   if ((temp_buffer = (char *)calloc(size, 1)) == NULL)
      return -1;

   // Time to generate TOC
   for (;;)
   {
      // Retrieve a line in cue
      if (fscanf(iso_file, "%s", temp_buffer) == EOF)
         break;

      if (strncmp(temp_buffer, "FILE", 4) == 0)
      {
         fscanf(iso_file, " \"%[^\"]\"", temp_buffer);
         trackfp = OpenFile(temp_buffer, cuefilename);
         if (trackfp == NULL) {
           printf("Can not open file %s\n", temp_buffer);
           free(temp_buffer);
           return -1;
         }
         fseek(trackfp, 0, SEEK_END);
         trackfp_size = ftell(trackfp);
         fseek(trackfp, 0, SEEK_SET);
         current_file_id++;
         continue;
      }

      // Figure out what it is
      if (strncmp(temp_buffer, "TRACK", 5) == 0)
      {
         // Handle accordingly
         if (fscanf(iso_file, "%d %[^\r\n]\r\n", &track_num, temp_buffer) == EOF)
            break;

         trk[track_num-1].fp = trackfp;
         trk[track_num-1].file_size = trackfp_size;
         trk[track_num-1].file_id = current_file_id;

         if (track_num == 1) {
           fad += 150; // lead-in
         }

         if (track_num > 1) {
           fad += (trk[track_num-2].file_size-trk[track_num-2].file_offset)/trk[track_num-2].sector_size;
           trk[track_num-2].fad_end = trk[track_num-2].fad_start+(trk[track_num-2].file_size-trk[track_num-2].file_offset)/trk[track_num-2].sector_size;
         }

         if (strncmp(temp_buffer, "MODE1", 5) == 0 ||
            strncmp(temp_buffer, "MODE2", 5) == 0)
         {
            // Figure out the track sector size
            trk[track_num-1].sector_size = atoi(temp_buffer + 6);
            trk[track_num-1].ctl_addr = 0x41;
         }
         else if (strncmp(temp_buffer, "AUDIO", 5) == 0)
         {
            // Update toc entry
            trk[track_num-1].sector_size = 2352;
            trk[track_num-1].ctl_addr = 0x01;
         }
         trk[track_num - 1].fad_start = 0;
      }
      else if (strncmp(temp_buffer, "INDEX", 5) == 0)
      {
         // Handle accordingly

         if (fscanf(iso_file, "%d %d:%d:%d\r\n", &indexnum, &min, &sec, &frame) == EOF)
            break;

         // Data tracks (except first track) ignore pregap
         if (indexnum == 0 && trk[track_num - 1].ctl_addr == 0x41) {
           fad += MSF_TO_FAD(min, sec, frame) + pregap;
           trk[track_num - 1].fad_start = fad;
           trk[track_num - 1].file_offset = MSF_TO_FAD(min, sec, frame) * trk[track_num - 1].sector_size;
         }

         // Audio tracks jump to pregap
         if (indexnum == 1 && trk[track_num - 1].fad_start == 0 )
         {
            fad += MSF_TO_FAD(min, sec, frame) + pregap;
            trk[track_num - 1].fad_start = fad;
            trk[track_num - 1].file_offset = MSF_TO_FAD(min, sec, frame) * trk[track_num - 1].sector_size;
         }

      }
      else if (strncmp(temp_buffer, "PREGAP", 6) == 0)
      {
         if (fscanf(iso_file, "%d:%d:%d\r\n", &min, &sec, &frame) == EOF)
            break;

         pregap += MSF_TO_FAD(min, sec, frame);
      }
      else if (strncmp(temp_buffer, "POSTGAP", 7) == 0)
      {
         if (fscanf(iso_file, "%d:%d:%d\r\n", &min, &sec, &frame) == EOF)
            break;
      }
   }

   trk[track_num].file_offset = 0;
   trk[track_num].fad_start = 0xFFFFFFFF;

   trk[track_num-1].fad_end = trk[track_num-1].fad_start+(trk[track_num-1].file_size-trk[track_num-1].file_offset)/trk[track_num-1].sector_size;

   for (int i = 0; i < track_num - 1; i++) {
     trk[i].fad_end = trk[i + 1].fad_start - 1;
   }

   //for (int i =0; i<track_num; i++) printf("Track %d [%d - %d]\n", i+1, trk[i].fad_start, trk[i].fad_end);

   disc.session[0].fad_start = 150;
   disc.session[0].fad_end = trk[track_num-1].fad_end;
   disc.session[0].track_num = track_num;
   disc.session[0].track = malloc(sizeof(track_info_struct) * disc.session[0].track_num);
   if (disc.session[0].track == NULL)
   {
      YabSetError(YAB_ERR_MEMORYALLOC, NULL);
      free(disc.session);
      disc.session = NULL;
      return -1;
   }

   memcpy(disc.session[0].track, trk, track_num * sizeof(track_info_struct));

   fclose(iso_file);
   return 0;
}

//////////////////////////////////////////////////////////////////////////////

static int LoadISO(FILE *iso_file)
{
   track_info_struct *track;

   disc.session_num = 1;
   disc.session = malloc(sizeof(session_info_struct) * disc.session_num);
   if (disc.session == NULL)
   {
      YabSetError(YAB_ERR_MEMORYALLOC, NULL);
      return -1;
   }

   disc.session[0].fad_start = 150;
   disc.session[0].track_num = 1;
   disc.session[0].track = malloc(sizeof(track_info_struct) * disc.session[0].track_num);
   if (disc.session[0].track == NULL)
   {
      YabSetError(YAB_ERR_MEMORYALLOC, NULL);
      free(disc.session);
      disc.session = NULL;
      return -1;
   }

	memset(disc.session[0].track, 0, sizeof(track_info_struct) * disc.session[0].track_num);

   track = disc.session[0].track;
   track->ctl_addr = 0x41;
   track->fad_start = 150;
   track->file_offset = 0;
   track->fp = iso_file;
   fseek(iso_file, 0, SEEK_END);
   track->file_size = ftell(iso_file);
   track->file_id = 0;

   if (0 == (track->file_size % 2048))
      track->sector_size = 2048;
   else if (0 == (track->file_size % 2352))
      track->sector_size = 2352;
   else
   {
      YabSetError(YAB_ERR_OTHER, "Unsupported CD image!\n");
      return -1;
   }

   disc.session[0].fad_end = track->fad_end = disc.session[0].fad_start + (track->file_size / track->sector_size);

   return 0;
}

//////////////////////////////////////////////////////////////////////////////

void BuildTOC()
{
   int i;
   session_info_struct *session=&disc.session[0];

   for (i = 0; i < session->track_num; i++)
   {
      track_info_struct *track=&disc.session[0].track[i];
      isoTOC[i] = (track->ctl_addr << 24) | track->fad_start;
   }

   isoTOC[99] = (isoTOC[0] & 0xFF000000) | 0x010000;
   isoTOC[100] = (isoTOC[session->track_num - 1] & 0xFF000000) | (session->track_num << 16);
   isoTOC[101] = (isoTOC[session->track_num - 1] & 0xFF000000) | session->fad_end;
}

//////////////////////////////////////////////////////////////////////////////

static int ISOCDInit(const char * iso) {
   char header[6];
   char *ext;
   int ret;
   FILE *iso_file;
   //size_t num_read = 0;
   memset(isoTOC, 0xFF, 0xCC * 2);
   memset(&disc, 0, sizeof(disc));
   iso_cd_status = 0;

   if (!iso)
      return -1;

   if (!(iso_file = fopen(iso, "rb")))
   {
      YabSetError(YAB_ERR_FILENOTFOUND, (char *)iso);
      return -1;
   }

   fread((void *)header, 1, 6, iso_file);
   ext = strrchr(iso, '.');
   if (ext == NULL) {
     // read header
     if (checkCHD(iso) == 0) {
       imgtype = IMG_CHD;
       ret = LoadCHD(iso, iso_file);
     }
     else {
       // Assume it's an ISO file
       imgtype = IMG_ISO;
       ret = LoadISO(iso_file);
     }

   }
   else {

     // Figure out what kind of image format we're dealing with
     if (stricmp(ext, ".CUE") == 0)
     {
       // It's a Single BIN/CUE
       imgtype = IMG_BINCUE;
       ret = LoadBinCue(iso, iso_file);
     }
     else if (stricmp(ext, ".CHD") == 0)
     {
       // It's a CHD
       imgtype = IMG_CHD;
       ret = LoadCHD(iso, iso_file);
     }
     else
     {
       // read header
       if (checkCHD(iso) == 0) {
         imgtype = IMG_CHD;
         ret = LoadCHD(iso, iso_file);
       }
       else {
         // Assume it's an ISO file
         imgtype = IMG_ISO;
         ret = LoadISO(iso_file);
       }
     }
   }

   if (ret != 0)
   {
      imgtype = IMG_NONE;

      if (iso_file)
         fclose(iso_file);
      iso_file = NULL;
      return -1;
   }

   BuildTOC();
   return 0;
}

//////////////////////////////////////////////////////////////////////////////

static void ISOCDDeInit(void) {
   int i, j, k;
   if (disc.session)
   {
      for (i = 0; i < disc.session_num; i++)
      {
         if (disc.session[i].track)
         {
            for (j = 0; j < disc.session[i].track_num; j++)
            {
               if (disc.session[i].track[j].fp)
               {
                  fclose(disc.session[i].track[j].fp);

                  // Make sure we don't close the same file twice
                  for (k = j+1; k < disc.session[i].track_num; k++)
                  {
                     if (disc.session[i].track[j].file_id == disc.session[i].track[k].file_id)
                        disc.session[i].track[k].fp = NULL;
                  }
               }
            }
            free(disc.session[i].track);
         }
      }
      free(disc.session);
   }
}

//////////////////////////////////////////////////////////////////////////////

static int ISOCDGetStatus(void) {
	if (iso_cd_status == 0){
		return disc.session_num > 0 ? 0 : 2;
	}

	return iso_cd_status;
}

//#define CDCORE_NORMAL 0
//#define CDCORE_NODISC 2
//#define CDCORE_OPEN   3

static void ISOCDSetStatus(int status){
	iso_cd_status = status;
	return;
}

//////////////////////////////////////////////////////////////////////////////

static s32 ISOCDReadTOC(u32 * TOC) {
   memcpy(TOC, isoTOC, 0xCC * 2);

   return (0xCC * 2);
}

//////////////////////////////////////////////////////////////////////////////

track_info_struct *currentTrack = NULL;

static int ISOCDReadSectorFAD(u32 FAD, void *buffer) {
   int i,j;
   //size_t num_read = 0;
   int found = 0;
   int offset = 0;

   assert(disc.session);

   if (IMG_CHD == imgtype) {
     return ISOCDReadSectorFADFromCHD(FAD,buffer);
   }

   memset(buffer, 0, 2448);

   for (i = 0; i < disc.session_num; i++)
   {
      for (j = 0; j < disc.session[i].track_num; j++)
      {
         if (FAD >= disc.session[i].track[j].fad_start &&
             FAD <= disc.session[i].track[j].fad_end)
         {
            track_info_struct *track = &disc.session[i].track[j];
            if ((currentTrack != track) || (currentTrack == NULL)){
              currentTrack = track;
              found = 1;
            }
            break;
         }
         if (found == 1) break;
      }
   }

   if (currentTrack == NULL)
   {
      CDLOG("Warning: Sector not found in track list\n");
      return 0;
   }
   offset = currentTrack->file_offset + (FAD-currentTrack->fad_start) * currentTrack->sector_size;

   fseek(currentTrack->fp, offset, SEEK_SET);

   if (currentTrack->sector_size == 2448)
   {
      if (!currentTrack->interleaved_sub)
      {
         fread(buffer, 2448, 1, currentTrack->fp);
      }
      else
      {
         const u16 deint_offsets[] = {
            0, 66, 125, 191, 100, 50, 150, 175, 8, 33, 58, 83,
            108, 133, 158, 183, 16, 41, 25, 91, 116, 141, 166, 75,
            24, 90, 149, 215, 124, 74, 174, 199, 32, 57, 82, 107,
            132, 157, 182, 207, 40, 65, 49, 115, 140, 165, 190, 99,
            48, 114, 173, 239, 148, 98, 198, 223, 56, 81, 106, 131,
            156, 181, 206, 231, 64, 89, 73, 139, 164, 189, 214, 123,
            72, 138, 197, 263, 172, 122, 222, 247, 80, 105, 130, 155,
            180, 205, 230, 255, 88, 113, 97, 163, 188, 213, 238, 147
         };
         u8 subcode_buffer[96 * 3];

         fread(buffer, 2352, 1, currentTrack->fp);

         fread(subcode_buffer, 96, 1, currentTrack->fp);
         fseek(currentTrack->fp, 2352, SEEK_CUR);
         fread(subcode_buffer + 96, 96, 1, currentTrack->fp);
         fseek(currentTrack->fp, 2352, SEEK_CUR);
         fread(subcode_buffer + 192, 96, 1, currentTrack->fp);
         for (i = 0; i < 96; i++)
            ((u8 *)buffer)[2352+i] = subcode_buffer[deint_offsets[i]];
      }
   }
   else if (currentTrack->sector_size == 2352)
   {
      // Generate subcodes here
      fread(buffer, 2352, 1, currentTrack->fp);
   }
   else if (currentTrack->sector_size == 2048)
   {
      memcpy(buffer, syncHdr, 12);
      fread((char *)buffer + 0x10, 2048, 1, currentTrack->fp);
   }
	return 1;
}

//////////////////////////////////////////////////////////////////////////////

static void ISOCDReadAheadFAD(UNUSED u32 FAD)
{
	// No-op
}

//////////////////////////////////////////////////////////////////////////////

#include <libchdr/chd.h>

#define CD_MAX_SECTOR_DATA      (2352)
#define CD_MAX_SUBCODE_DATA     (96)
#define CD_FRAME_SIZE           (CD_MAX_SECTOR_DATA + CD_MAX_SUBCODE_DATA)
#ifndef CD_MAX_TRACKS
#define CD_MAX_TRACKS           (99)    /* AFAIK the theoretical limit */
#endif
#define CD_TRACK_PADDING 4

typedef struct ChdInfo_ {
  chd_file *chd;
  core_file * image_file;
  const chd_header * header;
  char * hunk_buffer;
  int current_hunk_id;
} ChdInfo;

ChdInfo * pChdInfo = NULL;

int checkCHD(const char *filename ) {

  chd_file *chd;
  chd_error error = chd_open(filename, CHD_OPEN_READ, NULL, &chd);
  if (error != CHDERR_NONE) {
    return -1;
  }
  chd_close(chd);
  return 0;

}

static int LoadCHD(const char *chd_filename, FILE *iso_file)
{
  int trak_number;
  char track_type[64];
  char track_subtype[64];
  int frame = 0;
  int pregap = 0;
  char pg_type[64];
  char pg_sub_type[64];
  int postgap = 0;

  int meta_outlen = 512 * 1024;
  u8 * buf = malloc(meta_outlen);
  u32 resultlen;
  u32 resulttag;
  u8 resultflags;

  if (pChdInfo != NULL) {
	  chd_close(pChdInfo->chd);
    free(pChdInfo);
  }

  pChdInfo = malloc(sizeof(ChdInfo));
  memset(pChdInfo, 0, sizeof(ChdInfo));

  track_info_struct trk[100];
  memset(trk, 0, sizeof(trk));

  int num_tracks = 0;

  chd_error error = chd_open(chd_filename, CHD_OPEN_READ, NULL, &pChdInfo->chd);
  if (error != CHDERR_NONE) {
	//if (error == CHDERR_UNSUPPORTED_FORMAT) { //Probably used LZMA inside chd
	//
	//}
    return -1;
  }

  pChdInfo->header = chd_get_header(pChdInfo->chd);

  trk[num_tracks].fad_start = frame + pregap + 150;

  while ( chd_get_metadata(pChdInfo->chd, 0, num_tracks, buf, meta_outlen, &resultlen, &resulttag, &resultflags) == CHDERR_NONE )  {

    LOG("track info %s", buf);
    switch (resulttag) {
    case CDROM_TRACK_METADATA_TAG:
      sscanf((const char*) buf, CDROM_TRACK_METADATA_FORMAT, &trak_number, track_type, track_subtype, &frame);
      pregap = 0;
      postgap = 0;
      sprintf(pg_type, "NONE");
      break;
    case CDROM_TRACK_METADATA2_TAG:
      sscanf((const char*) buf, CDROM_TRACK_METADATA2_FORMAT, &trak_number, track_type, track_subtype, &frame, &pregap, pg_type, pg_sub_type, &postgap);
      break;
    default:
      return -1;
    }

    trk[num_tracks].pregap = pregap;
    trk[num_tracks].postgap = postgap;

    trk[num_tracks].frames = frame;
    int padded = (frame + CD_TRACK_PADDING - 1) / CD_TRACK_PADDING;
    trk[num_tracks].extraframes = padded * CD_TRACK_PADDING - frame;


    if (!strcmp(track_type, "MODE1"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2048;
    }
    else if (!strcmp(track_type, "MODE1/2048"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2048;
    }
    else if (!strcmp(track_type, "MODE1_RAW"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2352;
    }
    else if (!strcmp(track_type, "MODE1/2352"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2352;
    }
    else if (!strcmp(track_type, "MODE2"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2336;
    }
    else if (!strcmp(track_type, "MODE2/2336"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2336;
    }
    else if (!strcmp(track_type, "MODE2_FORM1"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2048;
    }
    else if (!strcmp(track_type, "MODE2/2048"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2048;
    }
    else if (!strcmp(track_type, "MODE2_FORM2"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2324;
    }
    else if (!strcmp(track_type, "MODE2/2324"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2324;
    }
    else if (!strcmp(track_type, "MODE2_FORM_MIX"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2336;
    }
    else if (!strcmp(track_type, "MODE2/2336"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2336;
    }
    else if (!strcmp(track_type, "MODE2_RAW"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2352;
    }
    else if (!strcmp(track_type, "MODE2/2352"))
    {
      trk[num_tracks].ctl_addr = 0x41;
      trk[num_tracks].sector_size = 2352;
    }
    else if (!strcmp(track_type, "AUDIO"))
    {
      trk[num_tracks].ctl_addr = 0x01;
      trk[num_tracks].sector_size = 2352;
      //trk[num_tracks].pregap = 0;
    }

    //trk[num_tracks].fad_start = trk[num_tracks].fad_start + pregap;
    //trk[num_tracks].fad_end = trk[num_tracks].fad_start + (frame - 1) + postgap;
    //frame = trk[num_tracks].fad_end+1;
    num_tracks++;
    //trk[num_tracks].fad_start = frame;
  }
  free(buf);

  trk[num_tracks].file_offset = 0;
  trk[num_tracks].fad_start = 0xFFFFFFFF;

  u32 chdofs = 0;
  u32 physofs = 0;
  u32 logofs = 150;
  int i;
  for (i = 0; i < num_tracks; i++)
  {
    trk[i].fad_start = logofs + trk[i].pregap;

    trk[i].physframeofs = physofs;
    trk[i].chdframeofs = chdofs;
    trk[i].logframeofs = logofs;

    //logofs += trk[i].pregap;
    //logofs += trk[i].postgap;
    logofs += trk[i].frames;
    trk[i].fad_end = logofs;

    physofs += trk[i].frames;

    chdofs += trk[i].frames;
    chdofs += trk[i].extraframes;
  }
  trk[i].logframeofs = logofs;
  trk[i].physframeofs = physofs;
  trk[i].chdframeofs = chdofs;

  //trk[num_tracks - 1].fad_end = (pChdInfo->header->logicalbytes - trk[num_tracks - 1].file_offset) / trk[num_tracks - 1].sector_size;

  disc.session_num = 1;
  disc.session = malloc(sizeof(session_info_struct) * disc.session_num);
  if (disc.session == NULL)
  {
    YabSetError(YAB_ERR_MEMORYALLOC, NULL);
    return -1;
  }
  disc.session[0].fad_start = 150;
  disc.session[0].fad_end = trk[num_tracks - 1].fad_end;
  disc.session[0].track_num = num_tracks;
  disc.session[0].track = malloc(sizeof(track_info_struct) * disc.session[0].track_num);
  if (disc.session[0].track == NULL)
  {
    YabSetError(YAB_ERR_MEMORYALLOC, NULL);
    free(disc.session);
    disc.session = NULL;
    return -1;
  }

  memcpy(disc.session[0].track, trk, num_tracks * sizeof(track_info_struct));

  pChdInfo->hunk_buffer = malloc(pChdInfo->header->hunkbytes);
  chd_read(pChdInfo->chd, 0, pChdInfo->hunk_buffer);
  pChdInfo->current_hunk_id = 0;

  return 0;
}


static int ISOCDReadSectorFADFromCHD(u32 FAD, void *buffer) {
  int i, j;
  //size_t num_read = 0;
  track_info_struct *track = NULL;
  u32 chdlba;
  u32 physlba;
  u32 loglba = FAD;

  chdlba = loglba;
  for (i = 0; i < disc.session_num; i++)
  {
    for (j = 0; j < disc.session[i].track_num-1; j++)
    {
      //if (j == 1) {
      //  int a = 0;
      //}
      if (loglba < disc.session[i].track[j+1].logframeofs) {
        //if ((loglba > disc.session[i].track[j].pregap)) {
       //   loglba -= disc.session[i].track[j].pregap;
       // }
        physlba = disc.session[i].track[j].physframeofs + (loglba - disc.session[i].track[j].logframeofs);
        //if (disc.session[i].track[j].ctl_addr == 0x01) {
        //  physlba += disc.session[i].track[j].pregap;
        //}
        chdlba = physlba - disc.session[i].track[j].physframeofs + disc.session[i].track[j].chdframeofs;
        track = &disc.session[i].track[j];
        break;
      }
    }
  }

  if (track == NULL)
  {
    CDLOG("Warning: Sector not found in track list");
    return 0;
  }

  int hunkid = (chdlba*CD_FRAME_SIZE) / pChdInfo->header->hunkbytes ;
  int hunk_offset =  (chdlba*CD_FRAME_SIZE) % pChdInfo->header->hunkbytes;
  if (pChdInfo->current_hunk_id != hunkid) {
    prof_Start(PROF_CDB);
	chd_read(pChdInfo->chd, hunkid, pChdInfo->hunk_buffer);
	prof_StopAndAdd(PROF_CDB);
	pChdInfo->current_hunk_id = hunkid;
  }

  if (track->ctl_addr == 0x01) {
    for (int i = 0; i < track->sector_size; i += 2) {
      ((char*)buffer)[i] = pChdInfo->hunk_buffer[hunk_offset + i + 1];
      ((char*)buffer)[i+1] = pChdInfo->hunk_buffer[hunk_offset + i];
    }
  }
  else {

    if (track->sector_size == 2048)
    {
      memcpy(buffer, syncHdr, 12);
      memcpy((char *)buffer + 0x10, pChdInfo->hunk_buffer + hunk_offset, track->sector_size);
    }
    else {
      memcpy(buffer, pChdInfo->hunk_buffer + hunk_offset, track->sector_size);
    }
  }

  return 1;
}



//////////////////////////////////////////////////////////////////////////////
// A disc in a USB optical drive, read as it is, sector by sector

static int USBCDInit(const char *);
static void USBCDDeInit(void);
static int USBCDGetStatus(void);
static s32 USBCDReadTOC(u32 *);
static int USBCDReadSectorFAD(u32, void *);
static void USBCDReadAheadFAD(u32);
static void USBCDSetStatus(int status);

CDInterface USBCD = {
CDCORE_USB,
"USB Disc Drive",
USBCDInit,
USBCDDeInit,
USBCDGetStatus,
USBCDReadTOC,
USBCDReadSectorFAD,
USBCDReadAheadFAD,
USBCDSetStatus,
};

#define USBCD_READAHEAD		USBCD_MAX_READ_SECTORS

static u32 usbcd_toc[USBDISC_TOC_ENTRIES];
static int usbcd_status = CDCORE_NODISC;
static u8 usbcd_cache[USBCD_READAHEAD * CD_FRAME_BYTES] ATTRIBUTE_ALIGN(32);
static s32 usbcd_cache_lba = -1;	// the first sector in the cache
static u32 usbcd_cache_count;
static u32 usbcd_leadout;		// the first sector after the disc

int USBCDDrivePresent(void)
{
   if (usbcd_is_open()) {
      return 1;
   }
   usbcd_init();
   return usbcd_probe() == 1;
}

// A disc takes a few seconds to spin up and be readable
static int USBCDWaitReady(void)
{
   for (int i = 0; i < 40; i++) {
      if (usbcd_test_unit_ready() == USBCD_OK) {
         return 1;
      }
      usleep(250000);
   }
   return 0;
}

static int USBCDInit(UNUSED const char *path)
{
   cd_toc_t toc;
   UsbDiscTrack tracks[CD_MAX_TRACKS];

   memset(usbcd_toc, 0xFF, sizeof(usbcd_toc));
   usbcd_status = CDCORE_NODISC;
   usbcd_cache_lba = -1;
   usbcd_cache_count = 0;
   usbcd_leadout = 0;

   if (!USBCDDrivePresent()) {
      return -1;
   }
   // With no disc in it, it is a drive with an empty tray
   if (!USBCDWaitReady() || usbcd_read_toc(&toc) != USBCD_OK || toc.count == 0) {
      return 0;
   }
   for (int i = 0; i < toc.count; i++) {
      tracks[i].number = toc.tracks[i].number;
      tracks[i].control = toc.tracks[i].control;
      tracks[i].lba = toc.tracks[i].lba;
   }
   if (usbdisc_BuildToc(tracks, toc.count, toc.leadout, usbcd_toc) != 0) {
      return 0;
   }
   usbcd_leadout = toc.leadout;
   usbcd_status = CDCORE_NORMAL;
   return 0;
}

static void USBCDDeInit(void)
{
   usbcd_close();
   usbcd_cache_lba = -1;
}

static int USBCDGetStatus(void)
{
   return usbcd_status;
}

static void USBCDSetStatus(int status)
{
   usbcd_status = status;
}

static s32 USBCDReadTOC(u32 *TOC)
{
   memcpy(TOC, usbcd_toc, 0xCC * 2);
   return 0xCC * 2;
}

// The Saturn reads in order, so the drive is asked for a run of sectors at a time
static int USBCDReadSectorFAD(u32 FAD, void *buffer)
{
   s32 lba = (s32)FAD - USBDISC_PREGAP;

   memset(buffer, 0, 2448);
   if (lba < 0) {
      return 1;   // the 2 seconds before the first sector are silence
   }
   if (usbcd_status != CDCORE_NORMAL || (u32)lba >= usbcd_leadout) {
      return 0;
   }
   if (usbcd_cache_lba < 0 || lba < usbcd_cache_lba || (u32)lba >= (u32)usbcd_cache_lba + usbcd_cache_count) {
      u32 count = usbcd_leadout - lba;

      if (count > USBCD_READAHEAD) {
         count = USBCD_READAHEAD;
      }
      usbcd_cache_lba = -1;
      if (usbcd_read_raw(lba, count, usbcd_cache) != USBCD_OK) {
         // A run with a bad sector in it: try the one that is wanted alone
         count = 1;
         if (usbcd_read_raw(lba, 1, usbcd_cache) != USBCD_OK) {
            return 0;
         }
      }
      usbcd_cache_lba = lba;
      usbcd_cache_count = count;
   }
   memcpy(buffer, usbcd_cache + (lba - usbcd_cache_lba) * CD_FRAME_BYTES, CD_FRAME_BYTES);
   return 1;
}

static void USBCDReadAheadFAD(UNUSED u32 FAD)
{
}
