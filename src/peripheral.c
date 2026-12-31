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
#include <ogcsys.h>
#include <wiiuse/wpad.h>
#include <ogc/n64.h>
#include "config.h"
#include "perdev.h"
#include <ogc/usb.h>
#include <ogc/usbmouse.h>
#include <ogc/lwp.h>
#include <ogc/mutex.h>
#include <ogc/lwp_watchdog.h>
#include <wiikeyboard/usbkeyboard.h>
#include <unistd.h>
#include <string.h>

//For wii u version
#ifdef WII_U_VERSION
#include <wiidrc/wiidrc.h>

u32 wiiu_inited;
#endif /* WII_U_VERSION */


PerData per_data;
PerPad perpad[PER_PADMAX];


void per_Init(void)
{
	PAD_Init();
	WPAD_Init();
#ifdef WII_U_VERSION
	WiiDRC_Init();
	wiiu_inited = WiiDRC_Inited();
#endif
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
	per_data.ids[0] = PER_ID_DIGITAL;
}


/* A stick position scaled to -128..127 */
static s8 per_Scale(int v, int range)
{
	v = v * 127 / range;
	return v < -128 ? -128 : v > 127 ? 127 : v;
}

static s8 per_ScaleJoy(int pos, int min, int center, int max)
{
	if (pos >= center) {
		return max > center ? per_Scale(pos - center, max - center) : 0;
	}
	return center > min ? per_Scale(pos - center, center - min) : 0;
}

/* The USB mouse: what it moved since the last frame, and its buttons */
static u32 mouse_started;
static int mouse_dx, mouse_dy;
static u32 mouse_buttons;

/* The USB keyboard. Scanning blocks until the keyboard sends something, so it
 * has a thread of its own, and the frame loop reads the keys it left. */
static PerKeyboard kbd;
static uint64_t kbd_keys[4];		/* the keys held, by scan code; under kbd_lock */
static mutex_t kbd_lock = LWP_MUTEX_NULL;
static lwp_t kbd_thread_hndl = LWP_THREAD_NULL;
static volatile u32 kbd_lost;
static volatile u32 kbd_run;
static u64 kbd_last_tick;

static void kbd_event(USBKeyboard_event ev)
{
	int sc;

	// The cable was pulled, which comes from a callback where a mutex cannot
	// be taken: the thread lets go of the keys
	if (ev.type == USBKEYBOARD_DISCONNECTED) {
		kbd_lost = 1;
		return;
	}
	sc = perdev_HidToScan(ev.keyCode);
	if (sc < 0) {
		return;
	}
	LWP_MutexLock(kbd_lock);
	if (ev.type == USBKEYBOARD_PRESSED) {
		kbd_keys[sc >> 6] |= (uint64_t)1 << (sc & 63);
	} else {
		kbd_keys[sc >> 6] &= ~((uint64_t)1 << (sc & 63));
	}
	LWP_MutexUnlock(kbd_lock);
}

static void *kbd_thread(void *arg)
{
	(void) arg;

	while (kbd_run) {
		if (kbd_lost) {
			kbd_lost = 0;
			LWP_MutexLock(kbd_lock);
			memset(kbd_keys, 0, sizeof(kbd_keys));
			LWP_MutexUnlock(kbd_lock);
		}
		if (!USBKeyboard_IsConnected()) {
			// Looking for one walks the USB devices through IOS: only a few times a second
			if (USBKeyboard_Open(kbd_event) <= 0) {
				for (int t = 0; t < 25 && kbd_run; ++t) {
					usleep(10000);
				}
				continue;
			}
		}
		if (USBKeyboard_Scan() < 0) {
			usleep(10000);
		} else {
			usleep(400);
		}
	}
	return NULL;
}

static void per_StartKeyboard(void)
{
	perdev_KeyboardInit(&kbd);
	if (USBKeyboard_Initialize() < 0 || LWP_MutexInit(&kbd_lock, false) < 0) {
		return;
	}
	kbd_run = 1;
	kbd_last_tick = gettime();
	if (LWP_CreateThread(&kbd_thread_hndl, kbd_thread, NULL, NULL, 0x4000, 0x20) < 0) {
		kbd_run = 0;
	}
}

void per_InitDevices(void)
{
	if (!mouse_started && (conf.port_device[0] == PERDEV_MOUSE || conf.port_device[1] == PERDEV_MOUSE)) {
		USB_Initialize();
		MOUSE_Init();
		mouse_started = 1;
	}
	if (!kbd_run && (conf.port_device[0] == PERDEV_KEYBOARD || conf.port_device[1] == PERDEV_KEYBOARD)) {
		per_StartKeyboard();
	}
}

/* The keyboard's block for INTBACK, once a frame: the keys that were pressed or
 * let go since the last one go to the Saturn, one at a time. */
/* The 3D pad and the wheel take the next controller in line, like a control pad
 * does. Without one in that place the port is empty. */
static PerWheel per_wheel[2];

static u32 per_AddAnalog(u8 *dst, u32 port, u32 pad, u32 present)
{
	PerReport rep;
	const PerPad *p = &perpad[pad];

	if (!present) {
		dst[0] = PER_STAT_NONE;
		return 1;
	}
	if (conf.port_device[port] == PERDEV_WHEEL) {
		perdev_EncodeWheel(&rep, &per_wheel[port], p->btn, p->ax);
	} else {
		/* a controller with no analog triggers has its L and R buttons for them */
		int l = p->lt ? p->lt : (p->btn & PAD_DI_L) ? 255 : 0;
		int r = p->rt ? p->rt : (p->btn & PAD_DI_R) ? 255 : 0;

		perdev_Encode3DPad(&rep, p->btn, p->ax, p->ay, l, r, conf.port_device[port] == PERDEV_3DPAD);
	}
	dst[0] = PER_STAT_DIRECT;
	dst[1] = rep.id;
	memcpy(dst + 2, rep.data, rep.len);
	return 2 + rep.len;
}

static u32 per_AddKeyboard(u8 *dst)
{
	uint64_t keys[4];
	u64 now = gettime();
	int us = (int) ticks_to_microsecs(now - kbd_last_tick);

	kbd_last_tick = now;
	if (!kbd_run || !USBKeyboard_IsConnected()) {
		dst[0] = PER_STAT_NONE;
		return 1;
	}
	LWP_MutexLock(kbd_lock);
	memcpy(keys, kbd_keys, sizeof(keys));
	LWP_MutexUnlock(kbd_lock);
	perdev_KeyboardUpdate(&kbd, keys, us);

	dst[0] = PER_STAT_DIRECT;
	dst[1] = PERDEV_ID_KEYBOARD;
	perdev_EncodeKeyboard(&kbd, dst + 2);
	return 2 + PERDEV_KEYBOARD_BYTES;
}

static void per_PollMouse(void)
{
	mouse_event ev;

	if (!mouse_started)
		return;
	for (int i = 0; i < 64 && MOUSE_GetEvent(&ev) > 0; ++i) {
		mouse_dx += ev.rx;
		mouse_dy += ev.ry;
		mouse_buttons = ev.button;
	}
}

/* The mouse's block for INTBACK: the port status, its ID and three bytes. A
 * mouse that is not plugged in is a port with nothing in it. */
static u32 per_AddMouse(u8 *dst, u32 any_pad_buttons)
{
	if (!mouse_started || !MOUSE_IsConnected()) {
		mouse_dx = mouse_dy = 0;
		dst[0] = PER_STAT_NONE;
		return 1;
	}
	/* left, right and middle are the first three bits. Start is a side button or the pad's */
	u32 buttons = (mouse_buttons & 0x7) | ((mouse_buttons & 0x18) ? 0x8 : 0) |
			((any_pad_buttons & PAD_DI_STR) ? 0x8 : 0);

	dst[0] = PER_STAT_DIRECT;
	dst[1] = PERDEV_ID_MOUSE;
	perdev_EncodeMouse(mouse_dx, mouse_dy, buttons, dst + 2);
	mouse_dx = mouse_dy = 0;
	return 2 + PERDEV_MOUSE_BYTES;
}

/* The controllers that go to a 3D pad or a wheel have their stick read as an
 * axis, so it must not also press the directions. A bit for each controller. */
static u32 per_analog_pads;

static void per_FindAnalogPads(void)
{
	u32 pad = 0;

	per_analog_pads = 0;
	for (u32 port = 0; port < 2; ++port) {
		u32 dev = conf.port_device[port];

		if (dev == PERDEV_MOUSE || dev == PERDEV_KEYBOARD)
			continue;
		if (dev == PERDEV_3DPAD || dev == PERDEV_WHEEL)
			per_analog_pads |= 1 << pad;
		pad++;
	}
}

static void per_N64ToSat(u32 indx, u32 *exit_code)
{
	//s8 axis_x = perpad[indx].x;
	//s8 axis_y = perpad[indx].y;
	//TODO: only do this when using the ANALOGUE controller
	u32 btns = perpad[indx].btn;
	*exit_code |= (btns & (N64_BUTTON_L | N64_BUTTON_Z)) == (N64_BUTTON_L | N64_BUTTON_Z);
	//TODO: UNCOMMENT

	//N64 controller is basically a Saturn controller, no need for remap
	u32 sat_btns =
	(((btns >> N64_BIT_CD) & 1)    << PAD_DI_BIT_B) |
	(((btns >> N64_BIT_A) & 1)     << PAD_DI_BIT_A) |
	(((btns >> N64_BIT_CR) & 1)    << PAD_DI_BIT_C) |
	(((btns >> N64_BIT_STR) & 1)   << PAD_DI_BIT_STR) |
	(((btns >> N64_BIT_UP) & 1)    << PAD_DI_BIT_UP) |
	(((btns >> N64_BIT_DOWN) & 1)  << PAD_DI_BIT_DOWN) |
	(((btns >> N64_BIT_LEFT) & 1)  << PAD_DI_BIT_LEFT) |
	(((btns >> N64_BIT_RIGHT) & 1) << PAD_DI_BIT_RIGHT) |
	(((btns >> N64_BIT_L) & 1)     << PAD_DI_BIT_L) |
	(((btns >> N64_BIT_B) & 1)     << PAD_DI_BIT_X) |
	(((btns >> N64_BIT_CL) & 1)    << PAD_DI_BIT_Y) |
	(((btns >> N64_BIT_CU) & 1)    << PAD_DI_BIT_Z) |
	(((btns >> N64_BIT_R) & 1)     << PAD_DI_BIT_R) |
	0x0400;	//First 2 bits must be 0
	perpad[indx].btn = sat_btns;
}


static void per_GCToSat(u32 indx, u32 *exit_code)
{
	s8 axis_x = perpad[indx].x;
	s8 axis_y = perpad[indx].y;
	//TODO: only do this when using the ANALOGUE controller
	u32 btns = perpad[indx].btn | ((per_analog_pads >> indx) & 1 ? 0 : GC_AXIS_TO_DIGITAL(axis_x, axis_y));
	//Use C-stick as another button
	btns |=  (u32) ((perpad[indx].sy > 32) | (perpad[indx].sy < -32)) << GC_BIT_Z2;
	*exit_code |= (btns & (PAD_BUTTON_START | PAD_TRIGGER_Z)) == (PAD_BUTTON_START | PAD_TRIGGER_Z);

	//TODO: get the user defined bits for the buttons
	u32 sat_btns =
		(((btns >> GC_BIT_A) & 1) << PAD_DI_BIT_B) |
		(((btns >> GC_BIT_B) & 1) << PAD_DI_BIT_A) |
		(((btns >> GC_BIT_X) & 1) << PAD_DI_BIT_C) |
		(((btns >> GC_BIT_STR) & 1) << PAD_DI_BIT_STR) |
		(((btns >> GC_BIT_UP) & 1) << PAD_DI_BIT_UP) |
		(((btns >> GC_BIT_DOWN) & 1) << PAD_DI_BIT_DOWN) |
		(((btns >> GC_BIT_LEFT) & 1) << PAD_DI_BIT_LEFT) |
		(((btns >> GC_BIT_RIGHT) & 1) << PAD_DI_BIT_RIGHT) |
		(((btns >> GC_BIT_L) & 1) << PAD_DI_BIT_L) |
		(((btns >> GC_BIT_Z2) & 1) << PAD_DI_BIT_X) |
		(((btns >> GC_BIT_Y) & 1) << PAD_DI_BIT_Y) |
		(((btns >> GC_BIT_Z) & 1) << PAD_DI_BIT_Z) |
		(((btns >> GC_BIT_R) & 1) << PAD_DI_BIT_R) |
		0x0400;	//First 2 bits must be 0
	perpad[indx].btn = sat_btns;
}

static void per_WiiToSat(u32 indx, u32 *exit_code)
{
	s8 axis_x = 0;
	s8 axis_y = 0;
	//TODO: only do this when using the ANALOGUE controller
	u32 btns = perpad[indx].btn | CLASSIC_AXIS_TO_DIGITAL(axis_x, axis_y);
	*exit_code |= (btns & WPAD_BUTTON_HOME);

	//TODO: get the user defined bits for the buttons
	u32 sat_btns =
	(((btns >> WII_BIT_A) & 1) << PAD_DI_BIT_A) |
	(((btns >> WII_BIT_1) & 1) << PAD_DI_BIT_B) |
	(((btns >> WII_BIT_2) & 1) << PAD_DI_BIT_C) |
	(((btns >> WII_BIT_PLUS) & 1) << PAD_DI_BIT_STR) |
	(((btns >> WII_BIT_RIGHT) & 1) << PAD_DI_BIT_UP) |
	(((btns >> WII_BIT_LEFT) & 1) << PAD_DI_BIT_DOWN) |
	(((btns >> WII_BIT_UP) & 1) << PAD_DI_BIT_LEFT) |
	(((btns >> WII_BIT_DOWN) & 1) << PAD_DI_BIT_RIGHT) |
	//(((btns >> WII_BIT_L) & 1) << PAD_DI_BIT_L) |
	(((btns >> WII_BIT_MINUS) & 1) << PAD_DI_BIT_X) |
	(((btns >> WII_BIT_B) & 1) << PAD_DI_BIT_Y) |
	//(((btns >> WII_BIT_ZR) & 1) << PAD_DI_BIT_Z) |
	//(((btns >> WII_BIT_R) & 1) << PAD_DI_BIT_R) |
	0x0400;	//First 2 bits must be 0
	perpad[indx].btn = sat_btns;
}

static void per_ClassicToSat(u32 indx, u32 *exit_code)
{
	s8 axis_x = perpad[indx].x;
	s8 axis_y = perpad[indx].y;
	//TODO: only do this when using the ANALOGUE controller

	u32 btns = perpad[indx].btn;
	btns |= (per_analog_pads >> indx) & 1 ? 0 : CLASSIC_AXIS_TO_DIGITAL(axis_x, axis_y);
	*exit_code |= (btns & WPAD_CLASSIC_BUTTON_HOME) | (btns & WPAD_BUTTON_HOME);

	//TODO: get the user defined bits for the buttons
	u32 sat_btns =
	(((btns >> WCL_BIT_Y) & 1) << PAD_DI_BIT_A) |
	(((btns >> WCL_BIT_B) & 1) << PAD_DI_BIT_B) |
	(((btns >> WCL_BIT_A) & 1) << PAD_DI_BIT_C) |
	(((btns >> WCL_BIT_PLUS) & 1) << PAD_DI_BIT_STR) |
	(((btns >> WCL_BIT_UP) & 1) << PAD_DI_BIT_UP) |
	(((btns >> WCL_BIT_DOWN) & 1) << PAD_DI_BIT_DOWN) |
	(((btns >> WCL_BIT_LEFT) & 1) << PAD_DI_BIT_LEFT) |
	(((btns >> WCL_BIT_RIGHT) & 1) << PAD_DI_BIT_RIGHT) |
	(((btns >> WCL_BIT_L) & 1) << PAD_DI_BIT_L) |
	(((btns >> WCL_BIT_X) & 1) << PAD_DI_BIT_X) |
	(((btns >> WCL_BIT_ZL) & 1) << PAD_DI_BIT_Y) |
	(((btns >> WCL_BIT_ZR) & 1) << PAD_DI_BIT_Z) |
	(((btns >> WCL_BIT_R) & 1) << PAD_DI_BIT_R) |
	0x0400;	//First 2 bits must be 0
	perpad[indx].btn = sat_btns;
}

#ifdef WII_U_VERSION
static void per_WiiUToSat(u32 indx, u32 *exit_code)
{
	s8 axis_x = perpad[indx].x;
	s8 axis_y = perpad[indx].y;
	//TODO: only do this when using the ANALOGUE controller

	u32 btns = perpad[indx].btn;
	btns |= CLASSIC_AXIS_TO_DIGITAL(axis_x, axis_y);
	*exit_code |= (btns & WIIDRC_BUTTON_HOME);

	//TODO: get the user defined bits for the buttons
	u32 sat_btns =
	(((btns >> WIIU_BIT_Y) & 1) << PAD_DI_BIT_A) |
	(((btns >> WIIU_BIT_B) & 1) << PAD_DI_BIT_B) |
	(((btns >> WIIU_BIT_A) & 1) << PAD_DI_BIT_C) |
	(((btns >> WIIU_BIT_PLUS) & 1) << PAD_DI_BIT_STR) |
	(((btns >> WIIU_BIT_UP) & 1) << PAD_DI_BIT_UP) |
	(((btns >> WIIU_BIT_DOWN) & 1) << PAD_DI_BIT_DOWN) |
	(((btns >> WIIU_BIT_LEFT) & 1) << PAD_DI_BIT_LEFT) |
	(((btns >> WIIU_BIT_RIGHT) & 1) << PAD_DI_BIT_RIGHT) |
	(((btns >> WIIU_BIT_L) & 1) << PAD_DI_BIT_L) |
	(((btns >> WIIU_BIT_X) & 1) << PAD_DI_BIT_X) |
	(((btns >> WIIU_BIT_ZL) & 1) << PAD_DI_BIT_Y) |
	(((btns >> WIIU_BIT_ZR) & 1) << PAD_DI_BIT_Z) |
	(((btns >> WIIU_BIT_R) & 1) << PAD_DI_BIT_R) |
	0x0400;	//First 2 bits must be 0
	perpad[indx].btn = sat_btns;
}
#endif /* WII_U_VERSION */

/* Modified from libogc2's pad.c */
u32 _per_ScanJoybusPads(u32 *exit_code)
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
			perpad[i].type     = PAD_TYPE_GCPAD;
			perpad[i].x        = padstatus[i].stickX;
			perpad[i].y        = padstatus[i].stickY;
			perpad[i].sx       = padstatus[i].substickX;
			perpad[i].sy       = padstatus[i].substickY;
			perpad[i].ax       = per_Scale(padstatus[i].stickX, 100);
			perpad[i].ay       = per_Scale(padstatus[i].stickY, 100);
			perpad[i].lt       = padstatus[i].triggerL;
			perpad[i].rt       = padstatus[i].triggerR;
			perpad[i].prev_btn = perpad[i].btn;
			perpad[i].btn      = padstatus[i].button;
			per_GCToSat(i, exit_code);
			pad_status |= 1 << i;
			break;

		case PAD_ERR_NO_CONTROLLER:
			switch(SI_Probe(i)) {
			case SI_N64_CONTROLLER:
				N64_GetResponse(i, &n64status);

				switch(n64status.err) {
				case N64_ERR_READY:
					perpad[i].type     = PAD_TYPE_N64PAD;
					perpad[i].ax       = per_Scale(n64status.stickX, 80);
					perpad[i].ay       = per_Scale(n64status.stickY, 80);
					perpad[i].x        = n64status.stickX;
					perpad[i].y        = n64status.stickY;
					perpad[i].sx       = 0;
					perpad[i].sy       = 0;
					perpad[i].prev_btn = perpad[i].btn;
					perpad[i].btn      = n64status.button;
					per_N64ToSat(i, exit_code);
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


u32 per_updatePads()
{
	//Reset ports
	u32 per_num = 0;
	u32 exit_code = 0;
	per_data.data_sent = 0;
	per_data.data_size = 2;
	per_data.data[0] = PER_STAT_NONE;	//Port 1
	per_data.data[1] = PER_STAT_NONE;	//Port 2
	per_data.port2_offset = 1;

	per_FindAnalogPads();
	//The analog values are filled in by the controllers that have them
	for (u32 i = 0; i < PER_PADMAX; ++i) {
		perpad[i].ax = perpad[i].ay = 0;
		perpad[i].lt = perpad[i].rt = 0;
	}

	//Fill with joybus controllers
	u32 per_status = _per_ScanJoybusPads(&exit_code);

#ifdef WII_U_VERSION
	if (wiiu_inited && WiiDRC_Connected()) {
		WiiDRC_ScanPads();
		const struct WiiDRCData *drcdat = WiiDRC_Data();
		//Search for first free port
		while ((per_status >> per_num) & 1) {
			per_num++;
		}
		perpad[per_num].type = PAD_TYPE_WIIUPAD;
		perpad[per_num].x = (s8) drcdat->xAxisL;
		perpad[per_num].y = (s8) drcdat->yAxisL;
		perpad[per_num].prev_btn = perpad[per_num].btn;
		perpad[per_num].btn = drcdat->button;
		per_WiiUToSat(per_num, &exit_code);
		per_status |= 1 << per_num;
		++per_num;
	}
#endif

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
				perpad[per_num].type = PAD_TYPE_CLASSIC;
				perpad[per_num].x = wpad->exp.classic.ljs.pos.x - wpad->exp.classic.ljs.center.x;
				perpad[per_num].y = wpad->exp.classic.ljs.pos.y - wpad->exp.classic.ljs.center.y;
				perpad[per_num].ax = per_ScaleJoy(wpad->exp.classic.ljs.pos.x, wpad->exp.classic.ljs.min.x, wpad->exp.classic.ljs.center.x, wpad->exp.classic.ljs.max.x);
				perpad[per_num].ay = per_ScaleJoy(wpad->exp.classic.ljs.pos.y, wpad->exp.classic.ljs.min.y, wpad->exp.classic.ljs.center.y, wpad->exp.classic.ljs.max.y);
				perpad[per_num].lt = (u8)(wpad->exp.classic.l_shoulder * 255.0f);
				perpad[per_num].rt = (u8)(wpad->exp.classic.r_shoulder * 255.0f);
				perpad[per_num].prev_btn = perpad[per_num].btn;
				perpad[per_num].btn = (wpad->btns_h & 0xFFFF) | (wpad->exp.classic.btns << 16);
				per_ClassicToSat(per_num, &exit_code);
				per_status |= 1 << per_num;
				++per_num;
			} else {	//Default to wiimote
				perpad[per_num].type = PAD_TYPE_WIIMOTE;
				perpad[per_num].x = 0;
				perpad[per_num].y = 0;
				perpad[per_num].prev_btn = perpad[per_num].btn;
				perpad[per_num].btn = wpad->btns_h;
				per_WiiToSat(per_num, &exit_code);
				per_status |= 1 << per_num;
				++per_num;
			}
		}
	}

	//Fill the rest of the pads
	for (u32 i = 0; i < PER_PADMAX; ++i) {
		if (!((per_status >> i) & 1)){
			perpad[i].type = PAD_TYPE_NONE;
			perpad[i].x = 0;
			perpad[i].y = 0;
			perpad[i].sx = 0;
			perpad[i].sy = 0;
			perpad[i].ax = 0;
			perpad[i].ay = 0;
			perpad[i].lt = 0;
			perpad[i].rt = 0;
			perpad[i].btn = 0;
		}
	}


	//Generate Peripheral data for SMPC
	u32 size = 0;
	//TODO: make multitap optional (or use game id table)
	switch (CONF_GET_OPT(CONF_OPT_USE_MULTITAP)) {
		case 0: {//No multitap
			// The controllers go to the ports that have a pad in them, in order
			u32 any_btns = perpad[0].btn | perpad[1].btn | perpad[2].btn | perpad[3].btn;
			u32 pad = 0;

			per_PollMouse();
			for (u32 port = 0; port < 2; ++port) {
				if (conf.port_device[port] == PERDEV_MOUSE) {
					size += per_AddMouse(per_data.data + size, any_btns);
					continue;
				}
				if (conf.port_device[port] == PERDEV_KEYBOARD) {
					size += per_AddKeyboard(per_data.data + size);
					continue;
				}
				if (conf.port_device[port] == PERDEV_3DPAD || conf.port_device[port] == PERDEV_3DPAD_DIGITAL ||
						conf.port_device[port] == PERDEV_WHEEL) {
					size += per_AddAnalog(per_data.data + size, port, pad, per_status & (1 << pad));
					pad++;
					continue;
				}
				per_data.data[size++] = per_status & (1 << pad) ? PER_STAT_DIRECT : PER_STAT_NONE;
				if (per_status & (1 << pad)) {
					per_data.data[size++] = PER_ID_DIGITAL;
					per_data.data[size++] = ~(perpad[pad].btn & 0xFF);
					per_data.data[size++] = ~((perpad[pad].btn >> 0x8) & 0xFF);
				}
				pad++;
			}
		} break;
		case 1: { //One multitap connected on port 1
			//setup multitap
			per_data.data[size++] = PER_STAT_MULTITAP;
			for (u32 i = 0; i < 6; ++i) {
				if (perpad[i].type != PAD_TYPE_NONE) {
					per_data.data[size++] = PER_ID_DIGITAL;
					per_data.data[size++] = ~(perpad[i].btn & 0xFF);
					per_data.data[size++] = ~((perpad[i].btn >> 0x8) & 0xFF);
				} else {
					per_data.data[size++] = PER_ID_NONE;
				}
			}
			//add last peripheral data
			per_data.data[size++] = per_status & (1 << 6) ? PER_STAT_DIRECT : PER_STAT_NONE;
			if (per_status & 0x2) {
				per_data.data[size++] = PER_ID_DIGITAL;
				per_data.data[size++] = ~(perpad[6].btn & 0xFF);
				per_data.data[size++] = ~((perpad[6].btn >> 0x8) & 0xFF);
			}
		} break;
		case 2: { //Two multitaps connected
			//setup multitap peripheral data
			per_data.data[size++] = PER_STAT_MULTITAP;
			for (u32 i = 0; i < 6; ++i) {
				if (perpad[i].type != PAD_TYPE_NONE) {
					per_data.data[size++] = PER_ID_DIGITAL;
					per_data.data[size++] = ~(perpad[i].btn & 0xFF);
					per_data.data[size++] = ~((perpad[i].btn >> 0x8) & 0xFF);
				} else {
					per_data.data[size++] = PER_ID_NONE;
				}
			}
			//add second multitap peripheral data
			per_data.data[size++] = PER_STAT_MULTITAP;
			for (u32 i = 6; i < 8; ++i) {
				if (perpad[i].type != PAD_TYPE_NONE) {
					per_data.data[size++] = PER_ID_DIGITAL;
					per_data.data[size++] = ~(perpad[i].btn & 0xFF);
					per_data.data[size++] = ~((perpad[i].btn >> 0x8) & 0xFF);
				} else {
					per_data.data[size++] = PER_ID_NONE;
				}
			}
		} break;
	}

	per_data.data_size = size;
	return exit_code;
}



void per_SetMappingForType(u32 type, u32 new_mapping)
{

}