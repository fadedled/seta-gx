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


#include <ogcsys.h>
#include <ogc/pad.h>
#include <wiiuse/wpad.h>
#include <ogc/n64.h>
#include <wiidrc/wiidrc.h>
#include "joypad.h"


u32 wiiu_inited;
Joypad joypads[JOYPAD_MAX];

/* Modified from libogc2's pad.c */
u32 _ScanJoybusPads(void)
{
	PADStatus padstatus[PAD_CHANMAX];
	N64Status n64status;

	u32 pad_status = 0;
	u32 padBit;
	u32 resetBits = 0;

	PAD_Read(padstatus);
	for (s32 i = 0; i < PAD_CHANMAX; ++i) {
		padBit = PAD_CHAN_BIT(i);

		switch(padstatus[i].err) {
		case PAD_ERR_NONE:
			joypads[i].type = PAD_TYPE_GCPAD;
			joypads[i].btn = padstatus[i].button;
			joypads[i].btn |= ((u32) (((padstatus[i].substickY > 32) | (padstatus[i].substickY < -32)) << GC_BIT_Z2));
			joypads[i].x = padstatus[i].stickX;
			joypads[i].y = padstatus[i].stickY;
			joypads[i].tl = padstatus[i].triggerL;
			joypads[i].tr = padstatus[i].triggerR;
			pad_status |= 1 << i;
			break;

		case PAD_ERR_NO_CONTROLLER:
			switch(SI_Probe(i)) {
			case SI_N64_CONTROLLER:
				N64_GetResponse(i, &n64status);

				switch(n64status.err) {
				case N64_ERR_READY:
					joypads[i].type = PAD_TYPE_GCPAD;
					joypads[i].btn = n64status.button;
					joypads[i].x = n64status.stickX;
					joypads[i].y = n64status.stickY;
					pad_status |= 1 << i;
					break;

				case N64_ERR_NO_CONTROLLER:
					N64_EnablePolling(padBit);
					goto no_controller;
					break;

				default:
					goto not_ready;
					break;
				}
				break;

			case SI_GC_CONTROLLER:
			case SI_GC_WAVEBIRD:
				resetBits |= padBit;
no_controller:
			default:
				resetBits |= padBit;
				break;
			}
			break;

not_ready:
		default:
			pad_status |= 1 << i;
			break;
		}
	}
	if(resetBits) {
		PAD_Reset(resetBits);
	}
	return pad_status;
}


void joypad_Init(void)
{
	PAD_Init();
	WPAD_Init();
	WiiDRC_Init();
	wiiu_inited = WiiDRC_Inited();
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
}


u32 joypad_Poll(void)
{
	//Fill with joybus controllers
	u32 per_num = 0;
	u32 per_status = _ScanJoybusPads();

	if (wiiu_inited && WiiDRC_Connected()) {
		WiiDRC_ScanPads();
		const struct WiiDRCData *drcdat = WiiDRC_Data();
		//Search for first free port
		while ((per_status >> per_num) & 1) {
			per_num++;
		}
		joypads[per_num].type = PAD_TYPE_WIIUPAD;
		joypads[per_num].btn = drcdat->button;
		joypads[per_num].x = drcdat->xAxisL;
		joypads[per_num].y = drcdat->yAxisL;
		per_status |= 1 << per_num;
		++per_num;
	}

	//Fill rest of entries with wiimotes
	for (u32 i = 0; i < PAD_CHANMAX; ++i) {
		//Search for first free port
		while ((per_status >> per_num) & 1) {
			per_num++;
		}

		WPADData *wpad = WPAD_Data(i);
		u32 exp_type;
		u32 err = WPAD_Probe(i, &exp_type);
		WPAD_ReadPending(i, NULL);
		if (err == WPAD_ERR_NONE) {
			if (exp_type == WPAD_EXP_CLASSIC) { //Classic controller used
				joypads[i].type = PAD_TYPE_CLASSIC;
				joypads[i].btn = (wpad->btns_h & 0xFFFF) | (wpad->exp.classic.btns << 16);
				joypads[i].x = wpad->exp.classic.ljs.pos.x - wpad->exp.classic.ljs.center.x;
				joypads[i].y = wpad->exp.classic.ljs.pos.y - wpad->exp.classic.ljs.center.y;
				joypads[i].tl = (u8) (wpad->exp.classic.l_shoulder * 255.0f);
				joypads[i].tr = (u8) (wpad->exp.classic.r_shoulder * 255.0f);
				per_status |= 1 << per_num;
				++per_num;
			} else {	//Default to wiimote
				joypads[i].type = PAD_TYPE_WIIMOTE;
				joypads[i].btn = wpad->btns_h & 0xFFFF;
				joypads[i].x = 0;
				joypads[i].y = 0;
				per_status |= 1 << per_num;
				++per_num;
			}
		}
	}

	//Fill the rest of the pads
	for (u32 i = 0; i < JOYPAD_MAX; ++i) {
		if (!((per_status >> i) & 1)){
			joypads[i].type = PAD_TYPE_NONE;
			joypads[i].btn = 0;
			joypads[i].x = 0;
			joypads[i].y = 0;
		}
	}

	return per_status;
}
