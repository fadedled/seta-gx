/* SPDX-License-Identifier: GPL-2.0-only */
/* Looks for and installs a newer release. See updater.h. */

#include "updater.h"

#ifdef SETAGX_UPDATER

#include <stdlib.h>
#include <wiiupdate.h>
#include "config.h"
#include "gui/gui.h"

#define UPDATE_OWNER	"fadedled"
#define UPDATE_REPO	"seta-gx"

static int updater_started;
static int updater_asked;

// What an update may replace: the program and its icon. Settings, BIOS and
// anything else in the folder stay as they are.
static const char *const updater_files[] = { "boot.dol", "meta.xml", "icon.png", NULL };

void updater_Start(int argc, char **argv)
{
	if (conf.update_off) {
		return;
	}
	WIIUPDATE_SetAppPath(argc > 0 ? argv[0] : NULL);
	WIIUPDATE_SetUpdateFiles(updater_files);
	updater_started = WIIUPDATE_Start(UPDATE_OWNER, UPDATE_REPO, VERSION) == 0;
}

void updater_Poll(void)
{
	static String ask_btns[2] = {GUI_STRING("Update"), GUI_STRING("Later")};
	static String ok_btn[1] = {GUI_STRING("OK")};

	if (!updater_started || updater_asked || !WIIUPDATE_TakeNotice()) {
		return;
	}
	updater_asked = 1;
	if (!WIIUPDATE_CanInstall()) {
		gui_MsgBox(ok_btn, 1, "%s Get it from %s", WIIUPDATE_Message(), WIIUPDATE_Url());
		return;
	}
	if (gui_MsgBox(ask_btns, 2, "%s Update now?", WIIUPDATE_Message()) != 0) {
		return;
	}
	if (WIIUPDATE_Install() != 0) {
		gui_MsgBox(ok_btn, 1, "Could not start the update.");
		return;
	}
	while (WIIUPDATE_InstallState() == WIIUPDATE_INSTALL_DOWNLOADING ||
			WIIUPDATE_InstallState() == WIIUPDATE_INSTALL_EXTRACTING) {
		gui_ProgressBox(WIIUPDATE_InstallState() == WIIUPDATE_INSTALL_DOWNLOADING ? "Downloading..." : "Installing...",
				WIIUPDATE_Progress());
	}
	if (WIIUPDATE_InstallState() == WIIUPDATE_INSTALL_DONE) {
		gui_MsgBox(ok_btn, 1, "Updated. Start Seta GX again to use it.");
		exit(0);
	}
	gui_MsgBox(ok_btn, 1, "The update failed: %s. The installed version is untouched.", WIIUPDATE_InstallError());
}

#else

void updater_Start(int argc, char **argv)
{
	(void) argc;
	(void) argv;
}

void updater_Poll(void)
{
}

#endif
