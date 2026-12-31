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

#ifndef __JOYPAD_H__
#define __JOYPAD_H__

#include <gctypes.h>


//Gamecube controller bit shifts
#define GC_BIT_LEFT				0
#define GC_BIT_RIGHT			1
#define GC_BIT_DOWN				2
#define GC_BIT_UP				3
#define GC_BIT_Z				4
#define GC_BIT_R		 		5
#define GC_BIT_L 				6
#define GC_BIT_Z2				7
#define GC_BIT_A				8
#define GC_BIT_B				9
#define GC_BIT_X				10
#define GC_BIT_Y				11
#define GC_BIT_STR				12

//Wiimote bit shifts
#define WII_BIT_LEFT 			0
#define WII_BIT_RIGHT			1
#define WII_BIT_DOWN			2
#define WII_BIT_UP				3
#define WII_BIT_PLUS			4
#define WII_BIT_2				8
#define WII_BIT_1				9
#define WII_BIT_B				10
#define WII_BIT_A				11
#define WII_BIT_MINUS			12
#define WII_BIT_HOME			15

//Classic controller bit shifts
#define WCL_BIT_R			 (1+16)
#define WCL_BIT_PLUS		 (2+16)
#define WCL_BIT_HOME		 (3+16)
#define WCL_BIT_MINUS		 (4+16)
#define WCL_BIT_L			 (5+16)
#define WCL_BIT_DOWN		 (6+16)
#define WCL_BIT_RIGHT		 (7+16)
#define WCL_BIT_UP			 (8+16)
#define WCL_BIT_LEFT		 (9+16)
#define WCL_BIT_ZR			(10+16)
#define WCL_BIT_X			(11+16)
#define WCL_BIT_A			(12+16)
#define WCL_BIT_Y		 	(13+16)
#define WCL_BIT_B 			(14+16)
#define WCL_BIT_ZL			(15+16)

//Wii U gamepad bit shifts
#define WIIU_BIT_HOME		1
#define WIIU_BIT_MINUS		2
#define WIIU_BIT_PLUS		3
#define WIIU_BIT_R			4
#define WIIU_BIT_L			5
#define WIIU_BIT_ZR			6
#define WIIU_BIT_ZL			7
#define WIIU_BIT_DOWN		8
#define WIIU_BIT_UP			9
#define WIIU_BIT_RIGHT		10
#define WIIU_BIT_LEFT		11
#define WIIU_BIT_Y			12
#define WIIU_BIT_X			13
#define WIIU_BIT_B 			14
#define WIIU_BIT_A			15

//N64 controller bit shifts
#define N64_BIT_RIGHT   0
#define N64_BIT_LEFT    1
#define N64_BIT_DOWN    2
#define N64_BIT_UP      3
#define N64_BIT_STR     4
#define N64_BIT_Z       5
#define N64_BIT_B       6
#define N64_BIT_A       7
#define N64_BIT_CR      8
#define N64_BIT_CL      9
#define N64_BIT_CD      10
#define N64_BIT_CU      11
#define N64_BIT_R       12
#define N64_BIT_L       13


#define N64_AXIS_TO_DIGITAL(x, y)		(((x < -46) << GC_BIT_LEFT)  | ((x > 46) << N64_BIT_RIGHT)  | (((y < -54) << N64_BIT_DOWN)  | ((y > 54) << N64_BIT_UP)))
#define GC_AXIS_TO_DIGITAL(x, y)		(((x < -46) << GC_BIT_LEFT)  | ((x > 46) << GC_BIT_RIGHT)  | (((y < -54) << GC_BIT_DOWN)  | ((y > 54) << GC_BIT_UP)))
#define CLASSIC_AXIS_TO_DIGITAL(x, y)	(((x < -30) << WCL_BIT_LEFT) | ((x > 30) << WCL_BIT_RIGHT) | (((y < -30) << WCL_BIT_DOWN) | ((y > 30) << WCL_BIT_UP)))
#define WIIU_AXIS_TO_DIGITAL(x, y)		(((x < -30) << WIIU_BIT_LEFT) | ((x > 30) << WIIU_BIT_RIGHT) | (((y < -30) << WIIU_BIT_DOWN) | ((y > 30) << WIIU_BIT_UP)))


enum PadType {
	PAD_TYPE_NONE,
	PAD_TYPE_GCPAD,
	PAD_TYPE_WIIMOTE,
	PAD_TYPE_CLASSIC,
	PAD_TYPE_N64PAD,
	PAD_TYPE_WIIUPAD,
	PAD_TYPE_MAX
};


typedef struct Joypad_t {
	u32 type;
	u32 btn;
	s8  x;
	s8  y;
	u8  tl;
	u8  tr;
} Joypad;

#define JOYPAD_MAX 8

extern Joypad joypads[JOYPAD_MAX];

void joypad_Init(void);
u32 joypad_Poll(void);


#endif /*__JOYPAD_H__*/
