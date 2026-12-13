/*  Copyright 2005 Guillaume Duhamel
    Copyright 2005-2006 Theo Berkau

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

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <ctype.h>

#include "memory.h"
#include "cart.h"
#include "cs2.h"
#include "debug.h"
#include "error.h"
#ifdef USE_SH2_OLD
	#include "sh2old/sh2core.h"
#else
	#include "sh2/sh2.h"
	#include "sh2/drc/compiler.h"
#endif
#include "scsp.h"
#include "scu.h"
#include "smpc.h"
#include "vdp1.h"
#include "vdp2.h"
#include "yabause.h"
#include "vm/vm.h"
//#include "sh2/sh2.h"

//////////////////////////////////////////////////////////////////////////////

WriteFunc8 mem_write8_arr[0x100];
WriteFunc16 mem_write16_arr[0x100];
WriteFunc32 mem_write32_arr[0x100];

ReadFunc8 mem_read8_arr[0x100];
ReadFunc16 mem_read16_arr[0x100];
ReadFunc32 mem_read32_arr[0x100];

u8 mem_r_cycles[0x100];
u8 mem_w_cycles[0x100];


//Mask for repeating memorymap sections
u32 read_mask[0x800];
u32 write_mask[0x800];

//Will we need more?
#if 0
u32 read8_mask[0x800];
u32 read16_mask[0x800];
u32 read32_mask[0x800];
u32 write8_mask[0x800];
u32 write16_mask[0x800];
u32 write32_mask[0x800];
#endif

u8 wram[WRAM_SIZE];
u8 *bios_rom;
u8 *bup_ram;
u8 *unmapped_page;

/* This flag is set to 1 on every write to backup RAM.  Ports can freely
 * check or clear this flag to determine when backup RAM has been written,
 * e.g. for implementing autosave of backup RAM. */
u8 bup_ram_written;

//////////////////////////////////////////////////////////////////////////////

u8 * T1MemoryInit(u32 size)
{
//#ifdef PSP  // FIXME: could be ported to all arches, but requires stdint.h
              //        for uintptr_t
#if defined(PSP) || defined(GEKKO)
   u8 * base;
   u8 * mem;

   if ((base = calloc((size * sizeof(u8)) + sizeof(u8 *) + 64, 1)) == NULL)
      return NULL;

   mem = base + sizeof(u8 *);
   mem = mem + (64 - ((uintptr_t) mem & 63));
   *(u8 **)(mem - sizeof(u8 *)) = base; // Save base pointer below memory block

   return mem;
#else
   return calloc(size, sizeof(u8));
#endif
}

//////////////////////////////////////////////////////////////////////////////

void T1MemoryDeInit(u8 * mem)
{
//#ifdef PSP
#if defined(PSP) || defined(GEKKO)
   if (mem)
      free(*(u8 **)(mem - sizeof(u8 *)));
#else
   if (mem) //avoid crash
	   free(mem);
#endif
}

//////////////////////////////////////////////////////////////////////////////

T3Memory * T3MemoryInit(u32 size)
{
   T3Memory * mem;

   if ((mem = (T3Memory *) calloc(1, sizeof(T3Memory))) == NULL)
      return NULL;

   if ((mem->base_mem = (u8 *) calloc(size, sizeof(u8))) == NULL)
      return NULL;

   mem->mem = mem->base_mem + size;

   return mem;
}

//////////////////////////////////////////////////////////////////////////////

void T3MemoryDeInit(T3Memory * mem)
{
   if(mem->base_mem)
	   free(mem->base_mem);
   if(mem)
	   free(mem);
}

//////////////////////////////////////////////////////////////////////////////

static u8 FASTCALL UnhandledMemoryReadByte(USED_IF_DEBUG u32 addr)
{
	//char str_mem[64];
	//sprintf(str_mem, "Unhandled byte read %08x %08x", addr);
	//osd_MsgAdd(300, 300, 0xFFFF00FF, str_mem);
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

static u16 FASTCALL UnhandledMemoryReadWord(USED_IF_DEBUG u32 addr)
{
	//char str_mem[64];
	//sprintf(str_mem, "Unhandled word read %08x %08x", addr);
	//osd_MsgAdd(300, 300, 0xFFFF00FF, str_mem);
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

static u32 FASTCALL UnhandledMemoryReadLong(USED_IF_DEBUG u32 addr)
{
	//char str_mem[64];
	//sprintf(str_mem, "Unhandled long read %08x %08x", addr);
	//osd_MsgAdd(300, 300, 0xFFFF00FF, str_mem);
	return 0;
}

//////////////////////////////////////////////////////////////////////////////

static void FASTCALL UnhandledMemoryWriteByte(USED_IF_DEBUG u32 addr, UNUSED u8 val)
{
   LOG("Unhandled byte write %08X\n", (unsigned int)addr);
}

//////////////////////////////////////////////////////////////////////////////

static void FASTCALL UnhandledMemoryWriteWord(USED_IF_DEBUG u32 addr, UNUSED u16 val)
{
   LOG("Unhandled word write %08X\n", (unsigned int)addr);
}

//////////////////////////////////////////////////////////////////////////////

static void FASTCALL UnhandledMemoryWriteLong(USED_IF_DEBUG u32 addr, UNUSED u32 val)
{
	LOG("Unhandled long write %08X\n", (unsigned int)addr);
}

//////////////////////////////////////////////////////////////////////////////

u8  FASTCALL bios_Read8(u32 addr)
{
	return bios_rom[addr & (BIOS_SIZE - 1)];
}


u16 FASTCALL bios_Read16(u32 addr)
{
	return *((u16*) (bios_rom + (addr & (BIOS_SIZE - 1))));
}


u32 FASTCALL bios_Read32(u32 addr)
{
	return *((u32*) (bios_rom + (addr & (BIOS_SIZE - 1))));
}

//////////////////////////////////////////////////////////////////////////////

u8 FASTCALL bup_Read8(u32 addr)
{
	return bup_ram[(addr & (BACKUP_RAM_SIZE - 1)) >> 1] | (-(~addr & 1));
}

void FASTCALL bup_Write8(u32 addr, u8 val)
{
	bup_ram[(addr & (BACKUP_RAM_SIZE - 1)) >> 1] = val;
	bup_ram_written = 1;
}

//////////////////////////////////////////////////////////////////////////////

u8 FASTCALL wram_Read8(u32 addr)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	return wram[addr];
}

u16 FASTCALL wram_Read16(u32 addr)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	return *((u16*) (wram + addr));
}

u32 FASTCALL wram_Read32(u32 addr)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	return *((u32*) (wram + addr));
}

void FASTCALL wram_Write8(u32 addr, u8 val)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	drc_blocks[addr >> 1] = 0;
	wram[addr] = val;
}

void FASTCALL wram_Write16(u32 addr, u16 val)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	drc_blocks[addr >> 1] = 0;
	*((u16*) (wram + addr)) = val;
}

void FASTCALL wram_Write32(u32 addr, u32 val)
{
	addr = (addr | ((addr >> 6) & HIGH_WRAM_SIZE)) & (WRAM_SIZE - 1);
	u32 i = addr >> 1;
	drc_blocks[i+1] = (drc_blocks[i] = 0);
	*((u32*) (wram + addr)) = val;
}


//////////////////////////////////////////////////////////////////////////////


static u8 FASTCALL discr_Vdp2ScuRead8(u32 addr)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		return ScuReadByte(addr);
	}
	return Vdp2ReadByte(addr);
}

static u16 FASTCALL discr_Vdp2ScuRead16(u32 addr)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		return ScuReadWord(addr);
	}
	return Vdp2ReadWord(addr);
}

static u32 FASTCALL discr_Vdp2ScuRead32(u32 addr)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		return ScuReadLong(addr);
	}
	return Vdp2ReadLong(addr);
}

static void FASTCALL discr_Vdp2ScuWrite8(u32 addr, u8 val)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		ScuWriteByte(addr, val);
	} else {
		Vdp2WriteByte(addr, val);
	}
}

static void FASTCALL discr_Vdp2ScuWrite16(u32 addr, u16 val)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		ScuWriteWord(addr, val);
	} else {
		Vdp2WriteWord(addr, val);
	}
}

static void FASTCALL discr_Vdp2ScuWrite32(u32 addr, u32 val)
{
	if ((addr & 0x0FFF0000) == 0x05FE0000) {
		ScuWriteLong(addr, val);
		return;
	} else {
		Vdp2WriteLong(addr, val);
	}
}

//////////////////////////////////////////////////////////////////////////////

//XXX: optimize this

#define clock_shift 	1

inline u32 getMemClock(u32 addr) {

  addr = addr & 0xDFFFFFFF;

  // CPU bus 1
  if (addr >= 0x000000 && addr < 0x00300000) { //LO and other
    return 22 >> clock_shift;
  }

  // A bus
  else if (addr >= 0x02000000 && addr < 0x05800000) {
    return 80 >> clock_shift;
  }

  // B bus
  else if (addr >= 0x05A00000 && addr < 0x05E80000) { //Wrong
    return 80 >> clock_shift;
  }
  else if (addr >= 0x05f00000 && addr < 0x06100000) { //HI WRAM
    return (16 >> clock_shift);
  }
  return 0;
}

//////////////////////////////////////////////////////////////////////////////

static void mem_MaskFill(u8 *mem, u32 start, u32 end, u32 mask, u32 rcycles, u32 wcycles, u32 pp)
{
	u32 r_mask = (mask | start) & (pp >> 1 ? 0xFFFFFFFF : 0x0);
	u32 w_mask = (mask | start) & ((~pp) & 1 ? 0xFFFFFFFF : 0x0);
	start >>= 16;
	end >>= 16;
	u32 i = start;
	for (; i <= end; ++i) {
		read_mask[i] = r_mask;
		write_mask[i] = w_mask;
		mem_r_cycles[(i >> 3) & 0xFF] = rcycles;
		mem_w_cycles[(i >> 3) & 0xFF] = wcycles;
	}

	mask++;
	if (mask < PAGE_SIZE) {
		mask = PAGE_SIZE;
	}
	if (mem) { //Map memory
		//VM_MemMap(mem, start, mask, pp);
	}
}



static void FillMemoryArea(unsigned short start, unsigned short end,
                           ReadFunc8 r8func, ReadFunc16 r16func,
                           ReadFunc32 r32func, WriteFunc8 w8func,
                           WriteFunc16 w16func, WriteFunc32 w32func)
{
   int i;

   for (i=start; i < end; i++)
   {
      mem_read8_arr[i] = r8func;
      mem_read16_arr[i] = r16func;
      mem_read32_arr[i] = r32func;
      mem_write8_arr[i] = w8func;
      mem_write16_arr[i] = w16func;
      mem_write32_arr[i] = w32func;
   }
}

//////////////////////////////////////////////////////////////////////////////
//TODO: move this to mem_init and use a mem_Reset
void mem_allocate(void)
{
	//Should be in MEM1
	//wram = (u8*) memalign(PAGE_SIZE, 0x200000);
	Vdp1Ram = (u8*) memalign(PAGE_SIZE, 0x80000);
	unmapped_page = (u8*) memalign(PAGE_SIZE, PAGE_SIZE);
	//wii_vram = (u8*) memalign(32, 0x80000);	//Should be done in another place
	//Vdp1FrameBuffer = (u8*) memalign(PAGE_SIZE, 0x80000);


	//Should be in MEM2
	//We allocate about 12 MiB for storing the following:
	// BIOS ROM  - 512KiB
	// Sound RAM - 512KiB
	// VDP1 FB   - 512KiB
	// Cart Data - 4MiB
	// BUP RAM   - 32KiB
	u8 *base = mem2_memalign(PAGE_SIZE, 12*1024*1024);
	bios_rom = base;
	Vdp1FrameBuffer = bios_rom + BACKUP_RAM_SIZE;
	SoundRam = Vdp1FrameBuffer + VDP1_FB_SIZE;
	cart.data = SoundRam + AUDIO_RAM_SIZE;
	bup_ram = cart.data + CART_4MB_SIZE;
}


void mem_Init(void)
{
	memset(wram, 0x0, WRAM_SIZE);
	memset(bios_rom, 0x0, BIOS_SIZE);
	memset(bup_ram, 0x0, BACKUP_RAM_SIZE);
}

void mem_Free(void)
{
	if (Vdp1Ram) {
		free(Vdp1Ram);
	}
	if (bios_rom) {
		mem2_free(bios_rom);
		bios_rom = 0;
	}
}

void MappedMemoryInit()
{
#if 0
	//Number of pages: 2 + 4 +1 + 1 + 128 + 128 + 1 + 128 + 1 + 1 + 1 + 4
	//Now we would have 545 pages used
	VM_Init(1024*1024, 256*1024);	//DFUK
	//VM_BATSet(0, general_ram, 0x00000000u, BL_ENC_4M);			//LOW_RAM_BASE

	//VM_MemMap(MINIT_BASE, 0x01000000u, PAGE_SIZE, VM_PP_NA);	//MINIT (4 bytes)
	//VM_MemMap(SINIT_BASE, 0x01800000u, PAGE_SIZE, VM_PP_NA);	//SINIT (4 bytes)
	//XXX: This fakes a non conected cartridge
	//VM_MemMap(CS2_REG_BASE, 0x05800000u, PAGE_SIZE, VM_PP_NA);	//CS2 (CD Regs) (64 bytes)
	//VM_BATSet(2, AUDIO_RAM_BASE, 0x05A00000u, BL_ENC_512K);	//AudioRAM	(512 KiB) BAT
	//VM_MemMap(SCSP_REG_BASE, 0x05B00000u, PAGE_SIZE, VM_PP_NA);	//SCSP Regs (dunno)
	//VM_MemMap(Vdp1Ram, 0x05C00000u, VDP1_RAM_SIZE, VM_PP_NA);	//VDP1 VRAM (512 KiB)
	//VM_MemMap(Vdp1FrameBuffer, 0x05C80000u, VDP1_FB_SIZE, VM_PP_NA);	//VDP1 FrameBuffer (512 KiB)
	//VM_MemMap(VDP1_REG_BASE, 0x05D00000u, PAGE_SIZE, VM_PP_NA);	//VDP1 Regs (24 bytes)
	//VM_MemMap(memory, 0x00000000u, 0x200000, VM_PP_NA);	//VDP2 VRAM (512 KiB)
	//VM_MemMap(VDP2_CRAM_BASE, 0x05F00000u, PAGE_SIZE, VM_PP_NA);	//VDP2 CRAM (4 KiB)
	//VM_MemMap(VDP2_REG_BASE, 0x05F80000u, PAGE_SIZE, VM_PP_NA);	//VDP2 Regs (288 bytes)
	//VM_MemMap(SCU_REG_BASE, 0x05FE0000u, PAGE_SIZE, VM_PP_NA);	//SCU Regs (208 bytes)
	//VM_BATSet(1, HIGH_RAM_BASE, 0x06000000u, BL_ENC_1M);	//HIGH_RAM_BASE

#endif

	mem_MaskFill(0, 0x00000000, 0x07FFFFFF, 0, 1, 1, VM_PP_NA); // Init all
	mem_MaskFill(bios_rom,              0x00000000, 0x000FFFFF, 0x7FFFF, 2, 2, VM_PP_RO); //BIOS Rom
	mem_MaskFill(unmapped_page,         0x00100000, 0x0017FFFF,    0x7F, 4, 2, VM_PP_NA); //SMPC Regs
	mem_MaskFill(bup_ram,               0x00180000, 0x001FFFFF,  0xFFFF, 2, 2, VM_PP_NA); //BUP RAM
	mem_MaskFill(wram,                  0x00200000, 0x002FFFFF, 0xFFFFF, 2, 2, VM_PP_RW); //Low RAM
	mem_MaskFill(unmapped_page,         0x01000000, 0x017FFFFF,     0x0, 4, 2, VM_PP_NA); //MINIT
	mem_MaskFill(unmapped_page,         0x01800000, 0x01FFFFFF,     0x0, 4, 2, VM_PP_NA); //SINIT
	mem_MaskFill(unmapped_page,         0x02000000, 0x03FFFFFF,     0x0, 2, 2, VM_PP_NA); //CS0 (can change)
	mem_MaskFill(unmapped_page,         0x04000000, 0x04FFFFFF,     0x0, 2, 2, VM_PP_NA); //CS1 (can change)
	mem_MaskFill(unmapped_page,         0x05800000, 0x058FFFFF,    0x3F, 40, 40, VM_PP_NA); //CS2
	mem_MaskFill(SoundRam,              0x05A00000, 0x05AFFFFF, 0x7FFFF, 40, 2, VM_PP_RW); //AUDIO RAM (can change)
	mem_MaskFill(unmapped_page,         0x05B00000, 0x05BFFFFF,   0xFFF, 40, 2, VM_PP_NA); //SCSP Regs
	mem_MaskFill(Vdp1Ram,               0x05C00000, 0x05C7FFFF, 0x7FFFF, 22, 2, VM_PP_NA); //VDP1 VRAM
	mem_MaskFill(Vdp1FrameBuffer,       0x05C80000, 0x05CFFFFF, 0x3FFFF, 22, 2, VM_PP_NA); //VDP1 FB
	mem_MaskFill(unmapped_page,         0x05D00000, 0x05D7FFFF,    0x1F, 14, 2, VM_PP_NA); //VDP1 Regs
	mem_MaskFill(Vdp2Ram,               0x05E00000, 0x05EFFFFF, 0x7FFFF, 20, 2, VM_PP_RW); //VDP2 VRAM
	mem_MaskFill(unmapped_page,         0x05F00000, 0x05F7FFFF,   0xFFF, 20, 2, VM_PP_RW); //VDP2 CRAM
	mem_MaskFill(unmapped_page,         0x05F80000, 0x05FBFFFF,   0x1FF, 20, 2, VM_PP_NA); //VDP2 Regs
	mem_MaskFill(unmapped_page,         0x05FE0000, 0x05FEFFFF,    0xFF, 4, 2, VM_PP_NA); //SCU Regs
	mem_MaskFill(wram + HIGH_WRAM_SIZE, 0x06000000, 0x07FFFFFF, 0xFFFFF, 2, 2, VM_PP_RW); //High RAM
	//Handler for sh2 memory mapping
#if 0
	VM_MemMap(unmapped_page, 0x10000000, PAGE_SIZE, VM_PP_NA);
#endif
   // Initialize everyting to unhandled to begin with
   FillMemoryArea(0x00, 0x100, &UnhandledMemoryReadByte,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &UnhandledMemoryWriteByte,
                                &UnhandledMemoryWriteWord,
                                &UnhandledMemoryWriteLong);

   // Fill the rest
   //Bios Rom
   FillMemoryArea(0x00, 0x02, &bios_Read8,
                                &bios_Read16,
                                &bios_Read32,
                                &UnhandledMemoryWriteByte,		//XXX: This should be read only
                                &UnhandledMemoryWriteWord,		//XXX: This should be read only
                                &UnhandledMemoryWriteLong);		//XXX: This should be read only
   //SMPC Regs
   FillMemoryArea(0x02, 0x03, &SmpcReadByte,
                                &SmpcReadWord,
                                &SmpcReadLong,
                                &SmpcWriteByte,
                                &SmpcWriteWord,
                                &SmpcWriteLong);
   //Backup Ram
   FillMemoryArea(0x03, 0x04, &bup_Read8,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &bup_Write8,
                                &UnhandledMemoryWriteWord,
                                &UnhandledMemoryWriteLong);
   //Work RAM Low
   FillMemoryArea(0x04, 0x06, &wram_Read8,
                                &wram_Read16,
                                &wram_Read32,
                                &wram_Write8,
                                &wram_Write16,
                                &wram_Write32);
#ifdef USE_SH2_OLD
   //Master SH2 Init
   FillMemoryArea(0x20, 0x30, &UnhandledMemoryReadByte,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &UnhandledMemoryWriteByte,
                                &SSH2InputCaptureWriteWord,
                                &UnhandledMemoryWriteLong);
   //Slave SH2 Init
   FillMemoryArea(0x30, 0x40, &UnhandledMemoryReadByte,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &UnhandledMemoryWriteByte,
                                &MSH2InputCaptureWriteWord,
                                &UnhandledMemoryWriteLong);
#else
   //Master SH2 Init
   FillMemoryArea(0x20, 0x30, &UnhandledMemoryReadByte,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &UnhandledMemoryWriteByte,
                                &sh2_SSH2InputCaptureWrite16,
                                &UnhandledMemoryWriteLong);
   //Slave SH2 Init
   FillMemoryArea(0x30, 0x40, &UnhandledMemoryReadByte,
                                &UnhandledMemoryReadWord,
                                &UnhandledMemoryReadLong,
                                &UnhandledMemoryWriteByte,
                                &sh2_MSH2InputCaptureWrite16,
                                &UnhandledMemoryWriteLong);
#endif
   //CS0
   FillMemoryArea(0x40, 0x80,   cs0_read8, cs0_read16, cs0_read32,
								cs0_write8, cs0_write16, cs0_write32);
   //CS1
	FillMemoryArea(0x80, 0xA0,  cs1_Read8, cs1_Read16, cs1_Read32,
								cs1_Write8, cs1_Write16, cs1_Write32);
   //CS2 (CD-ROM Regs)
   FillMemoryArea(0xB0, 0xB2,   cs0_read8, Cs2ReadWord, Cs2ReadLong,
								cs0_write8, Cs2WriteWord, Cs2WriteLong);
#ifndef SCSP_PLUGIN
   FillMemoryArea(0xB4, 0xB6, &SoundRamReadByte,
                                &SoundRamReadWord,
                                &SoundRamReadLong,
                                &SoundRamWriteByte,
                                &SoundRamWriteWord,
                                &SoundRamWriteLong);
#else
   FillMemoryArea(0xB4, 0xB6, SCSCore->SoundRamReadByte,
                                SCSCore->SoundRamReadWord,
                                SCSCore->SoundRamReadLong,
                                SCSCore->SoundRamWriteByte,
                                SCSCore->SoundRamWriteWord,
                                SCSCore->SoundRamWriteLong);
#endif
#ifndef SCSP_PLUGIN
   FillMemoryArea(0xB6, 0xB8, &scsp_r_b,
                                &scsp_r_w,
                                &scsp_r_d,
                                &scsp_w_b,
                                &scsp_w_w,
                                &scsp_w_d);
#else
   FillMemoryArea(0xB6, 0xB8, SCSCore->ReadByte,
                                SCSCore->ReadWord,
                                SCSCore->ReadLong,
                                SCSCore->WriteByte,
                                SCSCore->WriteWord,
                                SCSCore->WriteLong);
#endif
	//VDP1 VRAM
   FillMemoryArea(0xB8, 0xB9, &Vdp1RamReadByte,
                                &Vdp1RamReadWord,
                                &Vdp1RamReadLong,
                                &Vdp1RamWriteByte,
                                &Vdp1RamWriteWord,
                                &Vdp1RamWriteLong);
   //VDP1 Framebuffer
   FillMemoryArea(0xB9, 0xBA, &Vdp1FrameBufferReadByte,
                                &Vdp1FrameBufferReadWord,
                                &Vdp1FrameBufferReadLong,
                                &Vdp1FrameBufferWriteByte,
                                &Vdp1FrameBufferWriteWord,
                                &Vdp1FrameBufferWriteLong);
   FillMemoryArea(0xBA, 0xBC, &Vdp1ReadByte,
                                &Vdp1ReadWord,
                                &Vdp1ReadLong,
                                &Vdp1WriteByte,
                                &Vdp1WriteWord,
                                &Vdp1WriteLong);
   FillMemoryArea(0xBC, 0xBE, &Vdp2RamReadByte,
                                &Vdp2RamReadWord,
                                &Vdp2RamReadLong,
                                &Vdp2RamWriteByte,
                                &Vdp2RamWriteWord,
                                &Vdp2RamWriteLong);
   FillMemoryArea(0xBE, 0xBF, &Vdp2ColorRamReadByte,
                                &Vdp2ColorRamReadWord,
                                &Vdp2ColorRamReadLong,
                                &Vdp2ColorRamWriteByte,
                                &Vdp2ColorRamWriteWord,
                                &Vdp2ColorRamWriteLong);
   FillMemoryArea(0xBF, 0xC0, &discr_Vdp2ScuRead8,
                                &discr_Vdp2ScuRead16,
                                &discr_Vdp2ScuRead32,
                                &discr_Vdp2ScuWrite8,
                                &discr_Vdp2ScuWrite16,
                                &discr_Vdp2ScuWrite32);
    FillMemoryArea(0xC0, 0x100, &wram_Read8,
                                &wram_Read16,
                                &wram_Read32,
                                &wram_Write8,
                                &wram_Write16,
                                &wram_Write32);
}


//////////////////////////////////////////////////////////////////////////////


//XXX: Beware the commented lines, they could be important
//XXX: Very important, must mask the sectors repeating to have an acurate real memory map
#ifdef USE_SH2_OLD
u8 FASTCALL mem_Read8(u32 addr)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//dunno
			addr &= 0x0FFFFFFF;
			return mem_read8_arr[(addr >> 19) & 0xFF](addr);
		case 0x3:	//Adress Array, read/write space
			return 0;
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			return DataArrayReadByte(addr);
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				return OnchipReadByte(addr & 0x1FF);
			//}
	}
	return UnhandledMemoryReadByte(addr);
}


u16 FASTCALL mem_Read16(u32 addr)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//dunno
			addr &= 0x0FFFFFFF;
			return mem_read16_arr[(addr >> 19) & 0xFF](addr);
		case 0x3:	//Adress Array, read/write space
			return 0;
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			return DataArrayReadWord(addr);
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				return OnchipReadWord(addr & 0x1FF);
			//}
	}
	return UnhandledMemoryReadWord(addr);
}


u32 FASTCALL mem_Read32(u32 addr)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//dunno
			addr &= 0x0FFFFFFF;
			return mem_read32_arr[(addr >> 19) & 0xFF](addr);
		case 0x3:	//Adress Array, read/write space
			return AddressArrayReadLong(addr);
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			return DataArrayReadLong(addr);
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				return OnchipReadLong(addr & 0x1FF);
			//}
	}
	return UnhandledMemoryReadLong(addr);
}


void FASTCALL mem_Write8(u32 addr, u8 val)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//dunno
			addr &= 0x0FFFFFFF;
			mem_write8_arr[(addr >> 19) & 0xFF](addr, val); return;
		case 0x3:	//Adress Array, read/write space
			break;
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			DataArrayWriteByte(addr, val); return;
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				OnchipWriteByte(addr & 0x1FF, val);
				return;
			//}
	}
	UnhandledMemoryWriteByte(addr, val);
}


void FASTCALL mem_Write16(u32 addr, u16 val)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//dunno
			addr &= 0x0FFFFFFF;
			mem_write16_arr[(addr >> 19) & 0xFF](addr, val); return;
		case 0x3:	//Adress Array, read/write space
			break;
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			DataArrayWriteWord(addr, val); return;
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				OnchipWriteWord(addr & 0x1FF, val);
				return;
			//}
	}
	UnhandledMemoryWriteWord(addr, val);
}


void FASTCALL mem_Write32(u32 addr, u32 val)
{
	switch(addr >> 29) {
		case 0x0:	//Cache area
		case 0x1:	//Cache-through area
		case 0x5:	//Dunno
			addr &= 0x0FFFFFFF;
			mem_write32_arr[(addr >> 19) & 0xFF](addr, val); return;
		case 0x3:	//Adress Array, read/write space
			AddressArrayWriteLong(addr, val); return;
		case 0x2:	//Associative purge space
		case 0x6:	//Data Array, read/write space	(DataCache)
			DataArrayWriteLong(addr, val); return;
		case 0x7:	//On-chip peripheral modules
			//if (addr >= 0xFFFFFE00) {
				OnchipWriteLong(addr & 0x1FF, val);
				return;
			//}
	}
	UnhandledMemoryWriteLong(addr, val);
}
#endif

//////////////////////////////////////////////////////////////////////////////

int LoadBios(const char *filename)
{
	return T123Load(bios_rom, BIOS_SIZE, 2, filename);
}

//////////////////////////////////////////////////////////////////////////////


struct BUPHeader {
	u8 magic[4];
	u8 _padding0[12];
	//Dir Structure
	u8 save_name[12];
	u8 comment[11];
	u8 lang;
	u32 date;
	u32 size;
	u32 _padding1;
	u32 date_repeat;
	u32 _padding3;
	u32 _padding4;
} bup_header = {.magic = {'V', 'm', 'e', 'm'}};

#define BUP_MAX_SAVEFILE    (32*1024)
#define BUP_HEADER_SIZE     (64)

static u32 *bup_savefile;

void bup_Format()
{
	const char *BupHeader =
		"BackUpRam FormatBackUpRam FormatBackUpRam FormatBackUpRam Format";
	// clear contents
	bzero(bup_ram, BUP_MAX_SAVEFILE);
	// fill with header
	u32 *src = (u32*) BupHeader;
	u32 *dst = (u32*) bup_ram;
	for (u32 i = 0; i < (BUP_HEADER_SIZE >> 2); ++i) {
		dst[i] = src[i];
	}
}

void bup_ReadSave(const char *filename)
{
	bup_Format();
	FILE *fp;
 	if ((fp = fopen(filename, "rb")) == NULL) {
		return;
	}

	// calculate file size
	fseek(fp, 0, SEEK_END);
	u32 filesize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	// should fit in bup ram
	if (filesize < BUP_MAX_SAVEFILE) {
		fread(bup_ram, 1, filesize, fp);
	}
	fclose(fp);
	bup_ram_written = 0;
}

/* Returns the index of the last nonzero value in arr, or -1 if none exists
   (or if count == 0). */
s32 __LastNonzero(const u32 *arr, u32 count) {
	const u32 *p = arr + count;

	while (p > arr) {
		p--;
		if (*p != 0) {
			return (s32)(p - arr);
		}
	}
	return -1;
}

void bup_WriteSave(const char *filename)
{
	if (!bup_ram_written) {
		return;
	}

	// get last non zero value
	s32 last_value = __LastNonzero((u32*) (bup_ram), (BUP_MAX_SAVEFILE) >> 2);
	if (last_value == -1) {
		return;
	}
	//align 16 bytes
	last_value = (last_value + 0x4) & ~0x3;

	FILE *fp;
 	if ((fp = fopen(filename, "wb")) == NULL) {
		return;
	}
	fwrite(bup_ram, 1, last_value << 2, fp);
	fclose(fp);
	bup_ram_written = 0;
}


u32 BupLastUsedBlock(void)
{
	u32 *bup_addr = (u32*) bup_ram;
	u32 last_block = 1;

	for (u32 i = 0x20 * 2; i < 512*0x20; i += 0x20) {
		// Find a block with the start of a save
		if (((bup_addr[i] & 0x00FF00FF << 8) | (bup_addr[i+1] & 0x00FF00FF)) == 0x80000000) {
			u32 block_num = 0;
			//Get list of data blocks
			u32 block_list = i + 0x11;
			while ((block_num = (bup_addr[block_list] & 0x00FF00FF)) != 0) {
				block_num = (block_num & 0xFF) | (block_num >> 8);
				last_block = MAX(block_num, last_block);
				++block_list;
				//TODO: Sometimes lists extend blocks,
				//if ((block_list & 0x1F) == 0) {
					//Confirm that the block is a data block
					//if (((bup_addr[block_list] & 0x00FF00FF << 8) |
					// 		(bup_addr[block_list+1] & 0x00FF00FF)) == 0) {
					//	block_list += 2;
					//}
				//}
			}
			//Skip rest of blocks, they are just data blocks
			i = last_block * 0x20;
		}
	}

	return last_block;
}

int LoadBackupRam(const char *filename)
{
	FILE *fp;
 	if ((fp = fopen(filename, "rb")) == NULL) {
		return -1;
	}

	// Calculate file size
	fseek(fp, 0, SEEK_END);
	u32 filesize = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	if ((bup_savefile = (u32 *)malloc(BUP_MAX_SAVEFILE)) == NULL) {
		fclose(fp);
		return -1;
	}

	//Read savefile
	if (fread(&bup_savefile, 1, filesize, fp) <= sizeof(bup_header)) {
		fclose(fp);
		return -1;
	}

	bup_Format();
	u32 *dst = (u32*) &(bup_ram[0x80*2]);
	for(u32 i = 0; i < filesize >> 2; ++i) {
		u32 val = bup_savefile[i];
		*(dst++) = ((val >> 8) & 0xFF0000) | ((val >> 16) & 0xFF);
		*(dst++) = ((val << 8) & 0xFF0000) | (val & 0xFF);
	}

	free(bup_savefile);
	fclose(fp);
	return 0;
}


int SaveBackupRam(const char *filename)
{
	FILE *fp;

	//Get the last block used, if no data is written then do not save.
	u32 last_block = BupLastUsedBlock() + 1;
	if (last_block == 2) {
		return -1;
	}

 	if ((fp = fopen(filename, "wb")) == NULL) {
		return -1;
	}

	if ((bup_savefile = (u32 *)malloc(BUP_MAX_SAVEFILE)) == NULL) {
		fclose(fp);
		return -1;
	}

	u32 *src = (u32*) bup_ram;
	u32 *dst = (u32*) bup_savefile;
	for(u32 i = 2*0x20; i < last_block * 0x20; i+=2) {
		u32 v0 = src[i];
		u32 v1 = src[i+1];
		*(dst++) = ((v0 & 0xFF0000) << 8) | ((v0 & 0xFF) << 16) |
					((v1 & 0xFF0000) >> 8) | ((v1 & 0xFF));
		//*(dst++) = ((val >> 8) & 0xFF000) | ((val >> 16) & 0xFF);
		//*(dst++) = ((val << 8) & 0xFF000) | (val & 0xFF);
	}

	fwrite(bup_savefile, 1, (last_block-2) * 0x40, fp);

	free(bup_savefile);
	fclose(fp);
	return 0;

}

//////////////////////////////////////////////////////////////////////////////

void FormatBackupRam(void *mem, u32 size)
{
   int i, i2;
   u32 i3;
   u8 header[32] = {
      0xFF, 'B', 0xFF, 'a', 0xFF, 'c', 0xFF, 'k',
      0xFF, 'U', 0xFF, 'p', 0xFF, 'R', 0xFF, 'a',
      0xFF, 'm', 0xFF, ' ', 0xFF, 'F', 0xFF, 'o',
      0xFF, 'r', 0xFF, 'm', 0xFF, 'a', 0xFF, 't'
   };

   // Fill in header
   for(i2 = 0; i2 < 4; i2++)
      for(i = 0; i < 32; i++)
         T1WriteByte(mem, (i2 * 32) + i, header[i]);

   // Clear the rest
   for(i3 = 0x80; i3 < size; i3+=2)
   {
      T1WriteByte(mem, i3, 0xFF);
      T1WriteByte(mem, i3+1, 0x00);
   }
}

s32 num_dumps = 0;

void dump_memory(void)
{
	return;
	if (num_dumps > 0) {
		return;
	}

	num_dumps++;
	char fname[32];
#ifdef USE_SH2_OLD
	sprintf(fname, "sd:/memdump_int_%d.bin", num_dumps);
#else
	sprintf(fname, "sd:/memdump_drc_%d.bin", num_dumps);
#endif
	FILE *fp = fopen(fname, "wb");
	if (!fp) {
		exit(0);
	}
	//Write memory sectors
	fwrite("WRAM............", 16, 1, fp);
	fwrite(wram, 0x200000, 1, fp);
	fwrite("VDP1FB..........", 16, 1, fp);
	fwrite(Vdp1FrameBuffer, 0x80000, 1, fp);
	fwrite("VDP1RAM.........", 16, 1, fp);
	fwrite(Vdp1Ram, 0x80000, 1, fp);
	fwrite("SoundRam........", 16, 1, fp);
	fwrite(SoundRam, 0x80000, 1, fp);
	fwrite("VDP2RAM.........", 16, 1, fp);
	fwrite(Vdp2Ram, sizeof(Vdp2), 1, fp);
	fwrite("VDP2CRAM........", 16, 1, fp);
	fwrite(Vdp2ColorRam, 0x1000, 1, fp);
	fwrite("MSH2OnChip......", 16, 1, fp);
#ifdef USE_SH2_OLD
	fwrite(&MSH2->onchip, sizeof(MSH2->onchip), 1, fp);
#else
	fwrite(msh2.on_chip, sizeof(msh2.on_chip), 1, fp);
#endif
	fwrite("MSH2Regs........", 16, 1, fp);
#ifdef USE_SH2_OLD
	fwrite(&MSH2->regs, 23*4, 1, fp);
#else
	fwrite(&msh2, 23*4, 1, fp);
#endif
	fclose(fp);
}