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

#include "debug.h"
#include "peripheral.h"
#include "config.h"
#include "gui/joypad.h"

#include <ogc/pad.h>
#include <wiiuse/wpad.h>
#include <ogc/n64.h>
#include <wiidrc/wiidrc.h>

u32 exit_code;
PerData per_data;


static u32 per_N64ToSat(u8 *data, const Joypad *pad)
{
	u32 data_size = 0;
	u32 btns = pad->btn;
	exit_code |= (btns & (N64_BUTTON_L | N64_BUTTON_Z)) == (N64_BUTTON_L | N64_BUTTON_Z);

	//Check controllers
	if (CONF_GET_OPT(CONF_OPT_CONTROLLER_TYPE) == 0) { // Standard
		btns |=  N64_AXIS_TO_DIGITAL(pad->x, pad->y);
		data[0] = PER_ID_DIGITAL;
		data[2] = 0x03;
		data_size = 3;
	} else { //analogue
		data[0] = PER_ID_ANALOGUE;
		data[2] = 0x00;
		data[3] = ((u8) pad->x) + 128;
		data[4] = ((u8) -pad->y) + 128;
		data[5] = (((btns >> N64_BIT_R) & 1) << 7) - 1;
		data[6] = (((btns >> N64_BIT_L) & 1) << 7) - 1;
		data_size = 7;
	}

	data[1] =
		(((btns >> N64_BIT_CD) & 1)    << PAD_D0_B) |
		(((btns >> N64_BIT_A) & 1)     << PAD_D0_A) |
		(((btns >> N64_BIT_CR) & 1)    << PAD_D0_C) |
		(((btns >> N64_BIT_STR) & 1)   << PAD_D0_STR)  |
		(((btns >> N64_BIT_UP) & 1)    << PAD_D0_UP)   |
		(((btns >> N64_BIT_DOWN) & 1)  << PAD_D0_DOWN) |
		(((btns >> N64_BIT_LEFT) & 1)  << PAD_D0_LEFT) |
		(((btns >> N64_BIT_RIGHT) & 1) << PAD_D0_RIGHT);
	data[1] = ~data[1];
	data[2] |=
		(((btns >> N64_BIT_L) & 1)  << PAD_D1_L) |
		(((btns >> N64_BIT_B) & 1)  << PAD_D1_X) |
		(((btns >> N64_BIT_CL) & 1) << PAD_D1_Y) |
		(((btns >> N64_BIT_CU) & 1) << PAD_D1_Z) |
		(((btns >> N64_BIT_R) & 1)  << PAD_D1_R);
	data[2] = ~data[2];
	return data_size;
}


static u32 per_GCToSat(u8 *data, const Joypad *pad)
{
	u32 data_size = 0;
	u32 btns = pad->btn;
	exit_code |= (btns & (PAD_BUTTON_START | PAD_TRIGGER_Z)) == (PAD_BUTTON_START | PAD_TRIGGER_Z);
	//Check controllers
	if (CONF_GET_OPT(CONF_OPT_CONTROLLER_TYPE) == 0) { // Standard
		btns |=  GC_AXIS_TO_DIGITAL(pad->x, pad->y);
		data[0] = PER_ID_DIGITAL;
		data[2] = 0x03;
		data_size = 3;
	} else { //analogue
		data[0] = PER_ID_ANALOGUE;
		data[2] = 0x00;
		data[3] = ((u8) pad->x) + 128;
		data[4] = ((u8) -pad->y) + 128;
		data[5] = pad->tr;
		data[6] = pad->tl;
		data_size = 7;
	}

	data[1] =
		(((btns >> GC_BIT_A) & 1)     << PAD_D0_B) |
		(((btns >> GC_BIT_B) & 1)     << PAD_D0_A) |
		(((btns >> GC_BIT_X) & 1)     << PAD_D0_C) |
		(((btns >> GC_BIT_STR) & 1)   << PAD_D0_STR)  |
		(((btns >> GC_BIT_UP) & 1)    << PAD_D0_UP)   |
		(((btns >> GC_BIT_DOWN) & 1)  << PAD_D0_DOWN) |
		(((btns >> GC_BIT_LEFT) & 1)  << PAD_D0_LEFT) |
		(((btns >> GC_BIT_RIGHT) & 1) << PAD_D0_RIGHT);
	data[1] = ~data[1];
	data[2] |=
		(((btns >> GC_BIT_L) & 1)  << PAD_D1_L) |
		(((btns >> GC_BIT_Z2) & 1) << PAD_D1_X) |
		(((btns >> GC_BIT_Y) & 1)  << PAD_D1_Y) |
		(((btns >> GC_BIT_Z) & 1)  << PAD_D1_Z) |
		(((btns >> GC_BIT_R) & 1)  << PAD_D1_R);
	data[2] = ~data[2];
	return data_size;
}

static u32 per_WiiToSat(u8 *data, const Joypad *pad)
{
	u32 data_size = 0;
	u32 btns = pad->btn;
	exit_code |= (btns & WPAD_CLASSIC_BUTTON_HOME) | (btns & WPAD_BUTTON_HOME);

	//Check controllers
	//if (CONF_GET_OPT(CONF_OPT_WIIMOTE_GUN) == 0) { // Standard
	if(1) {
		data[0] = PER_ID_DIGITAL;
		data[1] =
			(((btns >> WII_BIT_A) & 1)     << PAD_D0_B) |
			(((btns >> WII_BIT_1) & 1)     << PAD_D0_A) |
			(((btns >> WII_BIT_2) & 1)     << PAD_D0_C) |
			(((btns >> WII_BIT_PLUS) & 1)  << PAD_D0_STR)  |
			(((btns >> WII_BIT_RIGHT) & 1) << PAD_D0_UP)   |
			(((btns >> WII_BIT_LEFT) & 1)  << PAD_D0_DOWN) |
			(((btns >> WII_BIT_UP) & 1)    << PAD_D0_LEFT) |
			(((btns >> WII_BIT_DOWN) & 1)  << PAD_D0_RIGHT);
		data[1] = ~data[1];
		data[2] = 0x03;
		data[2] |=
			(((btns >> WII_BIT_MINUS) & 1)  << PAD_D1_X) |
			(((btns >> WII_BIT_B) & 1)      << PAD_D1_Y);
		data[2] = ~data[2];
		data_size = 3;
	} else { // Using Virtua Gun
		data[0] = PER_ID_NONE;
		data_size = 1;
		/*
		perpad[i].id = PER_ID_VIRTUAGUN;
		if(wpad->ir.smooth_valid){
			c->gunX = (int)(wpad->ir.sx);
			c->gunY = (int)((wpad->ir.sy) * (1023.0f/768.0f));
		}
		else {
			c->gunX = gunX;
			c->gunY = gunY;
		}

		perpad[i].data[1] = 0x00;
		perpad[i].data[2] = ((u8) ((s8) pad->xAxisL)) + 128;
		perpad[i].data[3] = ((u8) ((s8) pad->yAxisL)) + 128;
		perpad[i].data[4] = (((btns >> WIIU_BIT_R) & 1) << 7) - 1;
		perpad[i].data[5] = (((btns >> WIIU_BIT_L) & 1) << 7) - 1;
		*/
	}
	return data_size;
}

static u32 per_ClassicToSat(u8 *data, const Joypad *pad)
{
	u32 data_size = 0;
	u32 btns = pad->btn;
	exit_code |= (btns & WPAD_CLASSIC_BUTTON_HOME) | (btns & WPAD_BUTTON_HOME);
	//Check controllers
	if (CONF_GET_OPT(CONF_OPT_CONTROLLER_TYPE) == 0) { // Standard
		btns |=  CLASSIC_AXIS_TO_DIGITAL(pad->x, pad->y);
		data[0] = PER_ID_DIGITAL;
		data[2] = 0x03;
		data_size = 3;
	} else { //analogue
		data[0] = PER_ID_ANALOGUE;
		data[2] = 0x00;
		data[3] = ((u8) pad->x) + 128;
		data[4] = ((u8) -pad->y) + 128;
		data[5] = pad->tr;
		data[6] = pad->tl;
		data_size = 7;
	}

	data[1] =
		(((btns >> WCL_BIT_Y) & 1)     << PAD_D0_B)    |
		(((btns >> WCL_BIT_B) & 1)     << PAD_D0_A)    |
		(((btns >> WCL_BIT_A) & 1)     << PAD_D0_C)    |
		(((btns >> WCL_BIT_PLUS) & 1)  << PAD_D0_STR)  |
		(((btns >> WCL_BIT_UP) & 1)    << PAD_D0_UP)   |
		(((btns >> WCL_BIT_DOWN) & 1)  << PAD_D0_DOWN) |
		(((btns >> WCL_BIT_LEFT) & 1)  << PAD_D0_LEFT) |
		(((btns >> WCL_BIT_RIGHT) & 1) << PAD_D0_RIGHT);
	data[1] = ~data[1];
	data[2] |=
		(((btns >> WCL_BIT_L) & 1)  << PAD_D1_L) |
		(((btns >> WCL_BIT_X) & 1)  << PAD_D1_X) |
		(((btns >> WCL_BIT_ZL) & 1) << PAD_D1_Y) |
		(((btns >> WCL_BIT_ZR) & 1) << PAD_D1_Z) |
		(((btns >> WCL_BIT_R) & 1)  << PAD_D1_R);
	data[2] = ~data[2];
	return data_size;
}

static u32 per_WiiUToSat(u8 *data, const Joypad *pad)
{
	u32 data_size = 0;
	u32 btns = pad->btn;
	exit_code |= (btns & WIIDRC_BUTTON_HOME);
	//Check controllers
	if (CONF_GET_OPT(CONF_OPT_CONTROLLER_TYPE) == 0) { // Standard
		btns |=  WIIU_AXIS_TO_DIGITAL(pad->x, pad->y);
		data[0] = PER_ID_DIGITAL;
		data[2] = 0x03;
		data_size = 3;
	} else { //analogue
		data[0] = PER_ID_ANALOGUE;
		data[2] = 0x00;
		data[3] = ((u8) pad->x) + 128;
		data[4] = ((u8) -pad->y) + 128;
		data[5] = (((btns >> WIIU_BIT_R) & 1) << 7) - 1;
		data[6] = (((btns >> WIIU_BIT_L) & 1) << 7) - 1;
		data_size = 7;
	}

	data[1] =
		(((btns >> WIIU_BIT_Y) & 1)     << PAD_D0_B)    |
		(((btns >> WIIU_BIT_B) & 1)     << PAD_D0_A)    |
		(((btns >> WIIU_BIT_A) & 1)     << PAD_D0_C)    |
		(((btns >> WIIU_BIT_PLUS) & 1)  << PAD_D0_STR)  |
		(((btns >> WIIU_BIT_UP) & 1)    << PAD_D0_UP)   |
		(((btns >> WIIU_BIT_DOWN) & 1)  << PAD_D0_DOWN) |
		(((btns >> WIIU_BIT_LEFT) & 1)  << PAD_D0_LEFT) |
		(((btns >> WIIU_BIT_RIGHT) & 1) << PAD_D0_RIGHT);
	data[1] = ~data[1];
	data[2] |=
		(((btns >> WIIU_BIT_L) & 1)  << PAD_D1_L) |
		(((btns >> WIIU_BIT_X) & 1)  << PAD_D1_X) |
		(((btns >> WIIU_BIT_ZL) & 1) << PAD_D1_Y) |
		(((btns >> WIIU_BIT_ZR) & 1) << PAD_D1_Z) |
		(((btns >> WIIU_BIT_R) & 1)  << PAD_D1_R);
	data[2] = ~data[2];
	return data_size;
}

u32 _per_ProcessPeripheral(u8 *data, Joypad *pad)
{
	u32 size = 0;
	switch(pad->type) {
		case PAD_TYPE_NONE:    size = 1; data[0] = PER_ID_NONE; break;
		case PAD_TYPE_GCPAD:   size = per_GCToSat(data, pad); break;
		case PAD_TYPE_WIIMOTE: size = per_WiiToSat(data, pad); break;
		case PAD_TYPE_CLASSIC: size = per_ClassicToSat(data, pad); break;
		case PAD_TYPE_N64PAD:  size = per_N64ToSat(data, pad); break;
		case PAD_TYPE_WIIUPAD: size = per_WiiUToSat(data, pad); break;
	}
	return size;
}

u32 per_updatePads()
{
	//Reset ports
	exit_code = 0;
	per_data.data_sent = 0;
	per_data.data_size = 2;
	per_data.data[0] = PER_STAT_NONE;	//Port 1
	per_data.data[1] = PER_STAT_NONE;	//Port 2

	u8 *data = per_data.data;
	u32 per_status = joypad_Poll();

	//Generate Peripheral data for SMPC
	switch (CONF_GET_OPT(CONF_OPT_USE_MULTITAP)) {
		case 0: {//No multitap
			*data = per_status & 0x1 ? PER_STAT_DIRECT : PER_STAT_NONE;
			data++;
			if (per_status & 0x1) {
				data += _per_ProcessPeripheral(data, &joypads[0]);
			}
			*data = per_status & 0x2 ? PER_STAT_DIRECT : PER_STAT_NONE;
			data++;
			if (per_status & 0x2) {
				data += _per_ProcessPeripheral(data, &joypads[1]);
			}
		} break;
		case 1: { //One multitap connected on port 1
			//setup multitap
			*data = PER_STAT_MULTITAP;
			data++;
			for (u32 i = 0; i < 6; ++i) {
				data += _per_ProcessPeripheral(data, &joypads[i]);
			}
			//add last peripheral data
			*data = per_status & (1 << 6) ? PER_STAT_DIRECT : PER_STAT_NONE;
			data++;
			data += _per_ProcessPeripheral(data, &joypads[6]);
		} break;
		case 2: { //Two multitaps connected
			//setup multitap peripheral data
			*data = PER_STAT_MULTITAP;
			data++;
			for (u32 i = 0; i < 6; ++i) {
				data += _per_ProcessPeripheral(data, &joypads[i]);
			}
			//add second multitap peripheral data
			*data = PER_STAT_MULTITAP;
			data++;
			for (u32 i = 6; i < 8; ++i) {
				data += _per_ProcessPeripheral(data, &joypads[i]);
			}
		} break;
	}

	per_data.data_size =  data - per_data.data;
	return exit_code;
}
