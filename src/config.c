/********************************************************************************
 * Copyright (C) 2026 Evoca
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation; version 2.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program; if not, see <http://www.gnu.org/licenses/>.
 *******************************************************************************/

#include <stdio.h>
#include <unistd.h>
#include "config.h"
#include "peripheral.h"


#define CONF_MAX_DEVICES			2

#define CONF_VIDEO_MODE_NATIVE		1
#define CONF_USE_CART				2
#define CONF_SKIP_BIOS				4
#define CONF_USE_MULTITAP			8


static const char* __conf_device_names[CONF_MAX_DEVICES] = {
	"sd",
	"usb",
};

static const char* __conf_default_paths[CONF_MAXDIR] = {
	[CONF_BIOS]   = "apps/SetaGX",
	[CONF_CARTS]  = "apps/SetaGX",
	[CONF_GAMES]  = "vgames/Saturn",
	[CONF_SAVES]  = "saves/Saturn",
	[CONF_COVERS] = "covers/Saturn"
};

CoreConfig conf;			/* Global Core Configuration */


const char* config_Load(void)
{
	u32 loaded_path = 0;
	char tmpstr[64];
	// Check and load config file settings for all devices
	for (u32 i = 0; i < CONF_MAX_DEVICES; ++i) {
		FILE *fp;
		sprintf(tmpstr, "%s:/apps/SetaGX/setagx.cfg", __conf_device_names[i]);
		fp = fopen(tmpstr, "r");
		if (fp) {
			while(fgets(tmpstr, 64, fp) != NULL) {
				switch(tmpstr[0]) { //Check option
					case 'b': sscanf(tmpstr, "bios = %s\n",  conf.dir[CONF_BIOS]); loaded_path |= (1 << CONF_BIOS); break;
					case 'c':
						if (tmpstr[1] == 'a') {
							sscanf(tmpstr, "carts = %s\n", conf.dir[CONF_CARTS]); loaded_path |= (1 << CONF_CARTS);
						} else if (tmpstr[1] == 'o') {
							sscanf(tmpstr, "covers = %s\n", conf.dir[CONF_COVERS]); loaded_path |= (1 << CONF_COVERS);
						} break;
					case 'g': sscanf(tmpstr, "games = %s\n", conf.dir[CONF_GAMES]); loaded_path |= (1 << CONF_GAMES); break;
					case 's': sscanf(tmpstr, "saves = %s\n", conf.dir[CONF_SAVES]); loaded_path |= (1 << CONF_SAVES); break;
					default: break;
				}
			}
			fclose(fp);
			break; //stop searching
		}
	}

	//Check if all directories exist for needed paths
	for (int j = 0; j < CONF_DIR_NEEDED; ++j) {
		if ((loaded_path >> j) & 1) { // if path is loaded from config
			if (access(conf.dir[j], F_OK)) {
				return conf.dir[j];
			}
		} else { //check defaults for both devices
			//sd card
			sprintf(conf.dir[j], "%s:/%s", __conf_device_names[0], __conf_default_paths[j]);
			if (access(conf.dir[j], F_OK)) {
				//try with usb now
				sprintf(conf.dir[j], "%s:/%s", __conf_device_names[1], __conf_default_paths[j]);
				if (access(conf.dir[j], F_OK)) {
					return __conf_default_paths[j]; // Show generic path
				}
			}
		}
	}

	//Setup defaults for device for optional paths
	for (u32 j = CONF_DIR_NEEDED; j < CONF_MAXDIR; ++j) {
		if (!((loaded_path >> j) & 1)) { //path was not loaded from config
			//sd card
			sprintf(conf.dir[j], "%s:/%s", __conf_device_names[0], __conf_default_paths[j]);
			if (access(conf.dir[j], F_OK)) {
				//set to usb in case it's there
				sprintf(conf.dir[j], "%s:/%s", __conf_device_names[1], __conf_default_paths[j]);
			}
		}
	}

	return NULL;
}


void config_OptionsLoad(void)
{
	char tmpstr[64];
	for (u32 i = 0; i < CONF_MAX_DEVICES; ++i) {
		FILE *fp;
		sprintf(tmpstr, "%s:/apps/SetaGX/opts.cfg", __conf_device_names[i]);
		fp = fopen(tmpstr, "rb");
		if (fp) {
			fread(&conf.opts, sizeof(CoreOptions), 1, fp);
			fclose(fp);
			conf.opts_device = i;
			return; //stop searching
		}
	}
}

void config_OptionsSave(void)
{
	char tmpstr[64];
	FILE *fp;
	sprintf(tmpstr, "%s:/apps/SetaGX/opts.cfg", __conf_device_names[conf.opts_device]);
	fp = fopen(tmpstr, "wb");
	if (fp) {
		fwrite(&conf.opts, sizeof(CoreOptions), 1, fp);
		fclose(fp);
		return; //stop searching
	}
}

void config_SetOption(u32 opt, u32 value)
{
	u32 mask = 0x3 << (opt*2);
	conf.opts.vals = (conf.opts.vals & ~mask) | ((value & 0x3) << (opt*2));
}

void config_SetPerTypeMapping(u32 dol_type, u32 ss_type, u32 mapping)
{
	//conf.opts.mapping[ss_type][dol_type] = mapping;
}
