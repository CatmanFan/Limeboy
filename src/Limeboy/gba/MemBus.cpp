#include "Limeboy/GBA.hpp"

using namespace Limeboy;

void Limeboy::AGB::MemBus::dma_call(int num)
{
	if (DMA[num].enabled)
	{
		printf("[DMA%d] Transferring %d %s from %08X to %08X\n", num,
				DMA[num].chunk_size,
				DMA[num].chunk_32bit ? "words" : "halfwords",
				DMA[num].source_addr,
				DMA[num].dest_addr);
		printf("       Repeat: %d, IRQ: %d, Timing: %d, DestCtrl: %d, SrcCtrl: %d\n",
				DMA[num].repeat,
				DMA[num].use_irq,
				DMA[num].timing_mode,
				DMA[num].dest_adj,
				DMA[num].source_adj);

		for (int i = 0; i < DMA[num].chunk_size; i++)
		{
			uint32_t dest_addr = DMA[num].dest_addr;
			uint32_t source_addr = DMA[num].source_addr;

			if (DMA[num].chunk_32bit)
				write32(dest_addr, read32(source_addr, false), false);
			else
				write16(dest_addr, read16(source_addr, false), false);

			switch (DMA[num].dest_adj)
			{
				default:
				case 0:
					dest_addr += DMA[num].chunk_32bit ? 4 : 2;
					break;
				case 1:
					dest_addr -= DMA[num].chunk_32bit ? 4 : 2;
					break;
				case 2:
					// Do nothing
					break;
				case 3: // Reset at repeat
					dest_addr += DMA[num].chunk_32bit ? 4 : 2;
					break;
			}

			switch (DMA[num].source_adj)
			{
				default:
				case 0:
					source_addr += DMA[num].chunk_32bit ? 4 : 2;
					break;
				case 1:
					source_addr -= DMA[num].chunk_32bit ? 4 : 2;
					break;
				case 2:
				case 3:
					// Do nothing
					break;
			}
		}

		if (DMA[num].use_irq)
			AGB::bus.request_interrupt(num == 3 ? 0x0800 : num == 2 ? 0x0400 : num == 1 ? 0x0200 : 0x0100);

		// Automatically disable if repeat is not set, else hold until condition is next true.
		if (!DMA[num].repeat)
		{
			DMA[num].enabled = false;

			int offset = num * 12;
			uint16_t control = 0;
			control |= (DMA[num].dest_adj & 3) << 5;
			control |= (DMA[num].source_adj & 3) << 7;
			control |= DMA[num].repeat << 9;
			control |= DMA[num].chunk_32bit << 10;
			control |= DMA[num].game_pak << 11;
			control |= (DMA[num].timing_mode & 3) << 12;
			control |= DMA[num].use_irq << 14;
			control |= DMA[num].enabled << 15;
			write16(0x040000BA + offset, control, false);
		}
	}
}

void Limeboy::AGB::MemBus::dma_update(int num)
{
	int offset = num * 12;
	uint16_t control = read16(0x040000BA + offset, false);
	DMA[num] =
	{
		.source_addr  = read32(0x040000B0 + offset, false),
		.source_adj = control >> 5 & 3,
		.dest_addr    = read32(0x040000B4 + offset, false),
		.dest_adj = control >> 7 & 3,

		.enabled = (control & 0x8000) != 0,
		.repeat = (control & 0x0200) != 0,
		.use_irq = (control & 0x4000) != 0,
		.timing_mode = control >> 12 & 3,

		.chunk_size   = read16(0x040000B8 + offset, false),
		.chunk_32bit = (control & 0x0400) != 0,

		.game_pak = (control & 0x0800) != 0
	};

	if (DMA[num].chunk_size == 0)
		DMA[num].chunk_size = num == 3 ? 0x10000 : 0x4000;

	if (DMA[num].timing_mode == 0)
		dma_call(num);
}

void Limeboy::AGB::MemBus::request_interrupt(uint16_t flag)
{
	uint16_t IE = read16(0x04000200, false);

	if ((IO[0x208] & 1) // interrupts not disabled...
	 && (IE & flag) // ...and corresponding flag is enabled...
	 && (AGB::cpu.CPSR & AGB::ARM7TDMI::A7TDMI_CondFlags::fI) == 0) // ...and CPSR interrupt flag not set
	{
		// then request interrupt
		// printf("requested interrupt %02X\n", flag);

		// This is done manually
		uint16_t IF = read16(0x04000202, false);
		write16(0x04000202, IF | flag, false);

		cpu.enter_exception(0x18);

		// AGB::breakpoint = true;
		// printf("Hit IRQ (flag: %04X) breakpoint\n", flag);
	}
}

uint8_t Limeboy::AGB::MemBus::read8(uint32_t addr, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x00000000:
			addr &= 0x3FFF;
			return BIOS[addr];

		case 0x02000000:
			addr &= 0x3FFFF;
			return EWRAM[addr];

		case 0x03000000:
			addr &= 0x7FFF;
			return IWRAM[addr];

		case 0x04000000:
			addr &= 0x3FF;
			return IO[addr];

		case 0x05000000:
			addr &= 0x3FF;
			return PalRAM[addr];

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;
			return VRAM[addr];

		case 0x07000000:
			addr &= 0x3FF;
			return OAM[addr];

		case 0x08000000:
		case 0x09000000:
		case 0x0A000000:
		case 0x0B000000:
		case 0x0C000000:
		case 0x0D000000:
			addr &= 0x1FFFFFF;
			return FlashROM[addr];

		default:
			// 32KB is mirrored twice, then 64KB onwards.
			if (addr >= 0x0E000000 && addr <= 0x0FFFFFFF)
			{
				addr &= (addr < 0x0E010000) ? 0x7FFF : 0xFFFF;
				return SRAM[addr];
			}
			return 0;
	}
}

uint16_t Limeboy::AGB::MemBus::read16(uint32_t addr, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x00000000:
			addr &= 0x3FFF;
			return BIOS[addr] | (BIOS[addr+1] << 8);

		case 0x02000000:
			addr &= 0x3FFFF;
			return EWRAM[addr] | (EWRAM[addr+1] << 8);

		case 0x03000000:
			addr &= 0x7FFF;
			return IWRAM[addr] | (IWRAM[addr+1] << 8);

		case 0x04000000:
			addr &= 0x3FF;
			return IO[addr] | (IO[addr+1] << 8);

		case 0x05000000:
			addr &= 0x3FF;
			return PalRAM[addr] | (PalRAM[addr+1] << 8);

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;
			return VRAM[addr] | (VRAM[addr+1] << 8);

		case 0x07000000:
			addr &= 0x3FF;
			return OAM[addr] | (OAM[addr+1] << 8);

		case 0x08000000:
		case 0x09000000:
		case 0x0A000000:
		case 0x0B000000:
		case 0x0C000000:
		case 0x0D000000:
			addr &= 0x1FFFFFF;
			return FlashROM[addr] | (FlashROM[addr+1] << 8);

		default:
			return 0;
	}
}

uint32_t Limeboy::AGB::MemBus::read32(uint32_t addr, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x00000000:
			addr &= 0x3FFF;
			return BIOS[addr] | (BIOS[addr+1] << 8) | (BIOS[addr+2] << 16) | (BIOS[addr+3] << 24);

		case 0x02000000:
			addr &= 0x3FFFF;
			return EWRAM[addr] | (EWRAM[addr+1] << 8) | (EWRAM[addr+2] << 16) | (EWRAM[addr+3] << 24);

		case 0x03000000:
			addr &= 0x7FFF;
			return IWRAM[addr] | (IWRAM[addr+1] << 8) | (IWRAM[addr+2] << 16) | (IWRAM[addr+3] << 24);

		case 0x04000000:
			addr &= 0x3FF;
			return IO[addr] | (IO[addr+1] << 8) | (IO[addr+2] << 16) | (IO[addr+3] << 24);

		case 0x05000000:
			addr &= 0x3FF;
			return PalRAM[addr] | (PalRAM[addr+1] << 8) | (PalRAM[addr+2] << 16) | (PalRAM[addr+3] << 24);

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;
			return VRAM[addr] | (VRAM[addr+1] << 8) | (VRAM[addr+2] << 16) | (VRAM[addr+3] << 24);

		case 0x07000000:
			addr &= 0x3FF;
			return OAM[addr] | (OAM[addr+1] << 8) | (OAM[addr+2] << 16) | (OAM[addr+3] << 24);

		case 0x08000000:
		case 0x09000000:
		case 0x0A000000:
		case 0x0B000000:
		case 0x0C000000:
		case 0x0D000000:
			addr &= 0x1FFFFFF;
			return FlashROM[addr] | (FlashROM[addr+1] << 8) | (FlashROM[addr+2] << 16) | (FlashROM[addr+3] << 24);

		default:
			return 0;
	}
}

void Limeboy::AGB::MemBus::update_io(uint32_t addr, uint16_t value)
{
	switch (addr)
	{
		default:
			break;

		// DISPCNT
		case 0x000:
		{
			AGB::ppu.BG[2].affine = (value & 3) >= 1;
			AGB::ppu.BG[3].affine = (value & 3) == 2;
			AGB::ppu.BG[0].visible = (value & 0x0100) != 0;
			AGB::ppu.BG[1].visible = (value & 0x0200) != 0;
			AGB::ppu.BG[2].visible = (value & 0x0400) != 0;
			AGB::ppu.BG[3].visible = (value & 0x0800) != 0;
			AGB::ppu.OBJ.visible = (value & 0x1000) != 0;
			AGB::ppu.WIN[0].used = (value & 0x2000) != 0;
			AGB::ppu.WIN[1].used = (value & 0x4000) != 0;
			AGB::ppu.WINOBJ.used = (value & 0x8000) != 0;
			break;
		}

		// BGxCNT (Background Control)
		case 0x008:
		case 0x00A:
		case 0x00C:
		case 0x00E:
		{
			uint8_t i = (addr - 0x008) >> 1;

			AGB::ppu.BG[i].priority = value & 0b11;
			AGB::ppu.BG[i].tile_block = value >> 2 & 0b11;
			AGB::ppu.BG[i].mosaic = value >> 6 & 1;
			AGB::ppu.BG[i].is_8bpp = value >> 7 & 1;
			AGB::ppu.BG[i].map_block = value >> 8 & 0x1F;
			AGB::ppu.BG[i].wraparound = value >> 13 & 1;

			switch (value >> 14 & 0b11)
			{
				default:
				case 0b00:
					AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 32;
					break;

				case 0b01:
					AGB::ppu.BG[i].map_w = 64;
					AGB::ppu.BG[i].map_h = 32;
					break;

				case 0b10:
					AGB::ppu.BG[i].map_w = 32;
					AGB::ppu.BG[i].map_h = 64;
					break;

				case 0b11:
					AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 64;
					break;
			}
			break;
		}

		// BGxHOFS (Background Scroll)
		case 0x010:
		case 0x014:
		case 0x018:
		case 0x01C:
		{
			uint8_t i = (addr - 0x010) / 4;
			AGB::ppu.BG[i].offset_x = value;
			break;
		}

		// BGxVOFS (Background Scroll)
		case 0x012:
		case 0x016:
		case 0x01A:
		case 0x01E:
		{
			uint8_t i = (addr - 0x012) / 4;
			AGB::ppu.BG[i].offset_y = value;
			break;
		}

		// WINxH
		case 0x040:
		case 0x042:
		{
			uint8_t i = (addr - 0x040) / 2;
			AGB::ppu.WIN[i].x2 = value & 0xFF;
			AGB::ppu.WIN[i].x1 = value >> 8;
			if (AGB::ppu.WIN[i].x1 > AGB::ppu.WIN[i].x2 || AGB::ppu.WIN[i].x2 > 240)
				AGB::ppu.WIN[i].x2 = 240;
			break;
		}

		// WIN0V
		case 0x044:
		case 0x046:
		{
			uint8_t i = (addr - 0x044) / 2;
			AGB::ppu.WIN[i].y2 = value & 0xFF;
			AGB::ppu.WIN[i].y1 = value >> 8;
			break;
		}

		// WININ
		case 0x048:
			AGB::ppu.WIN[0].show_bg[0] = (value & 0x0001) != 0;
			AGB::ppu.WIN[0].show_bg[1] = (value & 0x0002) != 0;
			AGB::ppu.WIN[0].show_bg[2] = (value & 0x0004) != 0;
			AGB::ppu.WIN[0].show_bg[3] = (value & 0x0008) != 0;
			AGB::ppu.WIN[0].show_obj = (value & 0x0010) != 0;
			AGB::ppu.WIN[0].color_special_effect = (value & 0x0020) != 0;

			AGB::ppu.WIN[1].show_bg[0] = (value & 0x0100) != 0;
			AGB::ppu.WIN[1].show_bg[1] = (value & 0x0200) != 0;
			AGB::ppu.WIN[1].show_bg[2] = (value & 0x0400) != 0;
			AGB::ppu.WIN[1].show_bg[3] = (value & 0x0800) != 0;
			AGB::ppu.WIN[1].show_obj = (value & 0x1000) != 0;
			AGB::ppu.WIN[1].color_special_effect = (value & 0x2000) != 0;
			break;

		// WINOUT
		case 0x04A:
			AGB::ppu.WINOUT.show_bg[0] = (value & 0x0001) != 0;
			AGB::ppu.WINOUT.show_bg[1] = (value & 0x0002) != 0;
			AGB::ppu.WINOUT.show_bg[2] = (value & 0x0004) != 0;
			AGB::ppu.WINOUT.show_bg[3] = (value & 0x0008) != 0;
			AGB::ppu.WINOUT.show_obj = (value & 0x0010) != 0;
			AGB::ppu.WINOUT.color_special_effect = (value & 0x0020) != 0;

			AGB::ppu.WINOBJ.show_bg[0] = (value & 0x0100) != 0;
			AGB::ppu.WINOBJ.show_bg[1] = (value & 0x0200) != 0;
			AGB::ppu.WINOBJ.show_bg[2] = (value & 0x0400) != 0;
			AGB::ppu.WINOBJ.show_bg[3] = (value & 0x0800) != 0;
			AGB::ppu.WINOBJ.show_obj = (value & 0x1000) != 0;
			AGB::ppu.WINOBJ.color_special_effect = (value & 0x2000) != 0;
			break;

		// DMAxCNT
		// DMA is written from smallest (0xB0) to largest (0xB3), highest to lowest priority (DMA0->3).
		// Word count+control are treated as a single 32-bit register
		case 0x0BA:
			dma_update(0);
			break;
		case 0x0C6:
			dma_update(1);
			break;
		case 0x0D2:
			dma_update(2);
			break;
		case 0x0DE:
			dma_update(3);
			break;

		// TMxD
		case 0x100:
		case 0x104:
		case 0x108:
		case 0x10C:
		{
			// printf("Timer%d write 16\n", (addr - 0x100) / 4);
			uint8_t i = (addr - 0x100) / 4;
			AGB::timers.reload[i] = value;
			AGB::bus.write16(0x4000100 + (i*4), AGB::timers.counter[i], false);
			break;
		}

		// TMxCNT
		case 0x102:
		case 0x106:
		case 0x10A:
		case 0x10E:
		{
			// printf("Timer%d control write 16\n", (addr - 0x100) / 4);
			uint8_t i = (addr - 0x102) >> 2;

			AGB::timers.divisor[i] = (value & 3) == 3 ? 1024
							  : (value & 3) == 2 ? 256
							  : (value & 3) == 1 ? 64
							  : 1;
			AGB::timers.countup_timing[i] = (value & 0x04) != 0;
			if (AGB::timers.active[i] != (value & 0x40))
				AGB::timers.counter[i] = AGB::timers.reload[i];
			AGB::timers.active[i] = (value & 0x40) != 0;
			AGB::timers.irq[i] = (value & 0x80) != 0;
			break;
		}
	}
}

void Limeboy::AGB::MemBus::write8(uint32_t addr, uint8_t value, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x02000000:
			addr &= 0x3FFFF;
			EWRAM[addr] = value;
			break;

		case 0x03000000:
			addr &= 0x7FFF;
			IWRAM[addr] = value;
			break;

		case 0x04000000:
			addr &= 0x3FF;
			if (addr == 0x202 || addr == 0x203)
				IO[addr] &= ~value;
			else
			{
				IO[addr] = value;

				// If value is written to register in 8-bit pairs, only update on the second write
				if (update_reg && (addr & 1))
					update_io(addr & ~1, IO[addr & ~1] | (value << 8));
			}
			break;

		case 0x05000000:
			// Copy write to upper 8-bits of halfword (STRB)
			addr &= 0x3FF;
			PalRAM[addr] = value;
			PalRAM[addr+1] = value;
			break;

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;

			// Copy write to upper 8-bits of halfword (STRB to BG)
			if (addr < ((IO[0] & 0b111) >= 3 ? 0x14000 : 0x10000))
			{
				VRAM[addr] = value;
				VRAM[addr+1] = value;
			}
			break;

		default:
			// 32KB is mirrored twice, then 64KB onwards.
			if (addr >= 0x0E000000 && addr <= 0x0FFFFFFF)
			{
				addr &= (addr < 0x0E010000) ? 0x7FFF : 0xFFFF;
				SRAM[addr] = value;
			}
			break;
	}
}

void Limeboy::AGB::MemBus::write16(uint32_t addr, uint16_t value, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x02000000:
			addr &= 0x3FFFF;
			EWRAM[addr] = value & 0xFF;
			EWRAM[addr+1] = value >> 8;
			break;

		case 0x03000000:
			addr &= 0x7FFF;
			IWRAM[addr] = value & 0xFF;
			IWRAM[addr+1] = value >> 8;
			break;

		case 0x04000000:
			addr &= 0x3FF;
			if (addr == 0x202)
			{
				IO[addr] &= ~(value & 0xFF);
				IO[addr+1] &= ~(value >> 8);
			}
			else
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8;

				if (update_reg)
					update_io(addr, value);
			}
			break;

		case 0x05000000:
			addr &= 0x3FF;
			PalRAM[addr] = value & 0xFF;
			PalRAM[addr+1] = value >> 8;
			break;

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;
			VRAM[addr] = value & 0xFF;
			VRAM[addr+1] = value >> 8;
			break;

		case 0x07000000:
			addr &= 0x3FF;
			OAM[addr] = value & 0xFF;
			OAM[addr+1] = value >> 8;
			break;

		default:
			break;
	}
}

void Limeboy::AGB::MemBus::write32(uint32_t addr, uint32_t value, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x02000000:
			addr &= 0x3FFFF;
			EWRAM[addr] = value & 0xFF;
			EWRAM[addr+1] = value >> 8 & 0xFF;
			EWRAM[addr+2] = value >> 16 & 0xFF;
			EWRAM[addr+3] = value >> 24 & 0xFF;
			break;

		case 0x03000000:
			addr &= 0x7FFF;
			IWRAM[addr] = value & 0xFF;
			IWRAM[addr+1] = value >> 8 & 0xFF;
			IWRAM[addr+2] = value >> 16 & 0xFF;
			IWRAM[addr+3] = value >> 24 & 0xFF;
			break;

		case 0x04000000:
			addr &= 0x3FF;
			IO[addr] = value & 0xFF;
			IO[addr+1] = value >> 8 & 0xFF;
			IO[addr+2] = value >> 16 & 0xFF;
			IO[addr+3] = value >> 24 & 0xFF;
			
			if (update_reg) {
				update_io(addr, value & 0xFFFF);
				update_io(addr+2, value >> 16);
			}
			break;

		case 0x05000000:
			addr &= 0x3FF;
			PalRAM[addr] = value & 0xFF;
			PalRAM[addr+1] = value >> 8 & 0xFF;
			PalRAM[addr+2] = value >> 16 & 0xFF;
			PalRAM[addr+3] = value >> 24 & 0xFF;
			break;

		case 0x06000000:
			addr &= 0x1FFFF;
			if (addr >= 0x18000)
				addr &= 0x7FFF;
			VRAM[addr] = value & 0xFF;
			VRAM[addr+1] = value >> 8 & 0xFF;
			VRAM[addr+2] = value >> 16 & 0xFF;
			VRAM[addr+3] = value >> 24 & 0xFF;
			break;

		case 0x07000000:
			addr &= 0x3FF;
			OAM[addr] = value & 0xFF;
			OAM[addr+1] = value >> 8 & 0xFF;
			OAM[addr+2] = value >> 16 & 0xFF;
			OAM[addr+3] = value >> 24 & 0xFF;
			break;

		default:
			break;
	}
}