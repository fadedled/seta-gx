# Seta GX

**_Seta GX_** is an experimental Sega Saturn emulator for the Wii. The original Yabause Wii port was heavily modified and simplified. A couple of improvements (namely CHD support and SCU emulation) come from devmiyax's [Yaba Sanshiro](https://github.com/devmiyax/yabause). The main speed improvements comes from hardware accelerated rendering by using some tricks of the Hollywood GPU and a new SH2 JIT recompiler for PPC.

This software is licensed under the GNU General Public License v2, available at: http://www.gnu.org/licenses/gpl-2.0.txt This requires any released modifications to be licensed similarly, and to have the source available.

**DISCLAIMER:** This project is experimental and in no way close to good in terms of code quality and stability (this is to be expected), so you may find a lot of bugs/crashes/softlocks.

### Features
- CUE/BIN or CHD file support.
- GameCube, Wiimote, Classic, Wii U Pro, N64 controller support.
- SD and/or USB storage.
- FPS counter option.
- USB mouse as the Saturn's Shuttle Mouse.
- USB keyboard as the Saturn keyboard.
- 3D Control Pad (analog) and Arcade Racer wheel.
- Native Video option: Makes the Wii follow the same native video configuration set by the Saturn (240p/480i for NTSC and 256p/512i for PAL).


## Installation and configuration

Download and extract the latest release. Copy the `apps/SetaGX` folder into the `apps` folder located on the root of your USB/SD card. Default paths explained below will be serched for both USB and SD card automatically so be sure to create these beforehand (Note: the paths are case sensitive).

| Item   | Default directory    | Notes   |
|--------|----------------------|---------|
| Games  | `vgames/Saturn`      | Game backups should be BIN/CUE or CHD files.   |
| Saves  | `saves/Saturn`       | filename match the game's ID.     |
| BIOS   | `apps/SetaGX`        | **In order to start the emulator, you need to provide your own Saturn BIOS.** The BIOS should be named `bios.bin` and placed in this folder. |
| Covers | `covers/Saturn`      | Must be a PNG and have the same name as the file found in the games folder. The width must be 128px and the height must be 216px or less. |

An optional config file can be setup, found in `apps/SetaGX` and named `setagx.cfg`. In it you can specify custom directory paths for all items in the table above, if an item is not specified in the config file then the default is used. Please see the example config file added in the compressed release files.

### Peripherals

By default both ports have a control pad. `port1 = mouse` (or `port2 = mouse`) in `setagx.cfg` puts a Saturn Shuttle Mouse in that port, driven by a USB mouse: the left, right and middle buttons are the Saturn's, a side button or Start on a pad is Start. The controllers then go to the port that is left. A port with the mouse selected and no mouse plugged in is an empty port.

`port1 = keyboard` (or `port2 = keyboard`) puts the Saturn keyboard in that port, driven by a USB keyboard, for games that take typing such as The Typing of the Dead and Saturn BASIC. The Saturn's keyboard has no Windows keys. Its lock lights are not driven. One key press or release goes to the game each frame, in order, and a held key repeats after 400 ms.

`port1 = 3dpad` (or `port2 = 3dpad`) puts a 3D Control Pad, with its switch on analog, in that port, for NiGHTS, Panzer Dragoon Saga and the like. The controller that goes to the port gives it the left stick and the triggers (a GameCube pad's analog triggers, or a Classic Controller's), and its stick no longer presses the directions. A controller with no analog triggers uses its L and R buttons, fully pressed. `3dpad-digital` is the pad with the switch on digital, which games see as a plain control pad, and `wheel` is the Arcade Racer wheel, steered with the stick. Controllers are given to the ports in order, as with the control pad.

## Controller Mapping

Remapping is planned, but the following is the standard mapping:

| Sega Saturn |  N64  | GameCube  | WiiMote | Classic / Wii U / Pro |
|-------------|-------|-----------|---------|-----------------------|
| D-pad       | D-pad | D-pad     | D-pad   | D-pad                 |
| A           | A     | B         | A       | Y                     |
| B           | C-V   | A         | 1       | B                     |
| C           | C->   | X         | 2       | A                     |
| X           | B     | Cstick-UP | -       | X                     |
| Y           | C-<   | Y         | B       | ZL                    |
| Z           | C-^   | Z         |         | ZR                    |
| R           | R     | R         |         | R                     |
| L           | L     | L         |         | L                     |
| Start       | Start | Start     | +       | +                     |
| **EXIT**    | Z + L | Start + Z | Home    | Home                  |

To return to the menu press the **EXIT** button(s) at the same time, this will close the game so save before doing this. In the menu you can select a game and press A/2 to start it, pressing Start/+ will open/close the options menu and pressing B/1 will return to the Homebrew Channel.

## Credits/Special Thanks

- Yabause Team: Original soure code
- Devmiyax: Updates to Yabause trough Yaba Sanshiro
- Extrems: Help on GX issues and libogc2
- emu_kidid & Pcercuei: Their continued work on WiiSX helped inspire this endeavor
- tueidj: Virtual memory code
