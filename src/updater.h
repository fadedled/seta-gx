/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Looks for a newer release on GitHub and installs it in place, with
 * libwiiupdate. It is an option of the build: make WITH_UPDATER=1 (see the
 * README). Without it these do nothing.
 */
#ifndef UPDATER_H
#define UPDATER_H

/* Starts the check in the background, once the storage and config are ready.
 * argv[0] is where the app was started from, so the update goes there. */
void updater_Start(int argc, char **argv);

/* Called every frame of the game list: when the check has found a newer
 * release, asks whether to install it, and does. */
void updater_Poll(void);

#endif
