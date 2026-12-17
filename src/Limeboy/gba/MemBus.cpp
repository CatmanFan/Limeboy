#include "Limeboy/GBA.hpp"

using namespace Limeboy;

void Limeboy::AGB::MemBus::dma_call(int num)
{
	if (DMA[num].enabled)
	{
		/*printf("[DMA%d] Transferring %d %s from %08X to %08X\n", num,
				DMA[num].chunk_size,
				DMA[num].chunk_32bit ? "words" : "halfwords",
				DMA[num].source_addr,
				DMA[num].dest_addr);
		printf("       Repeat: %d, IRQ: %d, Timing: %d, DestCtrl: %d, SrcCtrl: %d\n",
				DMA[num].repeat,
				DMA[num].use_irq,
				DMA[num].timing_mode,
				DMA[num].dest_adj,
				DMA[num].source_adj);*/

		uint32_t dest_addr = DMA[num].dest_addr;
		uint32_t source_addr = DMA[num].source_addr;

		for (int i = 0; i < DMA[num].chunk_size; i++)
		{
			if (DMA[num].chunk_32bit)
				write32(dest_addr, read32(source_addr));
			else
				write16(dest_addr, read16(source_addr));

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
			AGB::bus.IO[0x203] |= (num == 3 ? 0x08 : num == 2 ? 0x04 : num == 1 ? 0x02 : 0x01);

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

			IO[0x0BA + offset] = control & 0xFF;
			IO[0x0BA + offset + 1] = control >> 8;
		}
	}
}

void Limeboy::AGB::MemBus::dma_update(int num)
{
	int offset = num * 12;
	uint16_t control = read16(0x040000BA + offset);
	DMA[num] =
	{
		.source_addr  = read32(0x040000B0 + offset),
		.source_adj = static_cast<uint8_t>(control >> 5 & 3),
		.dest_addr    = read32(0x040000B4 + offset),
		.dest_adj = static_cast<uint8_t>(control >> 7 & 3),

		.enabled = (control & 0x8000) != 0,
		.repeat = (control & 0x0200) != 0,
		.use_irq = (control & 0x4000) != 0,
		.timing_mode = static_cast<uint8_t>(control >> 12 & 3),

		.chunk_size   = read16(0x040000B8 + offset),
		.chunk_32bit = (control & 0x0400) != 0,

		.game_pak = (control & 0x0800) != 0
	};

	if (DMA[num].chunk_size == 0)
		DMA[num].chunk_size = num == 3 ? 0x10000 : 0x4000;

	if (DMA[num].timing_mode == 0)
		dma_call(num);
}

uint8_t Limeboy::AGB::MemBus::read8(uint32_t addr)
{
	if (addr >= 0x00000000 && addr <= 0x00FFFFFF)
		return BIOS[addr & 0x3FFF];
	else if (addr >= 0x02000000 && addr <= 0x02FFFFFF)
		return EWRAM[addr & 0x3FFFF];
	else if (addr >= 0x03000000 && addr <= 0x03FFFFFF)
		return IWRAM[addr & 0x7FFF];
	else if (addr >= 0x04000000 && addr <= 0x04FFFFFF)
		return IO[addr & 0x3FF];
	else if (addr >= 0x05000000 && addr <= 0x05FFFFFF)
		return PalRAM[addr & 0x3FF];
	else if (addr >= 0x06000000 && addr <= 0x06FFFFFF)
	{
		addr &= 0x1FFFF;
		if (addr >= 0x18000)
			addr &= 0x7FFF;
		return VRAM[addr];
	}
	else if (addr >= 0x07000000 && addr <= 0x07FFFFFF)
		return OAM[addr & 0x3FF];
	else if (addr >= 0x08000000 && addr <= 0x0DFFFFFF)
		return FlashROM[addr & 0x1FFFFFF];
	// 32KB is mirrored twice, then 64KB onwards.
	else if (addr >= 0x0E000000 && addr <= 0x0FFFFFFF)
		return SRAM[addr & ((addr < 0x0E010000) ? 0x7FFF : 0xFFFF)];
	else
		return 0;
}

uint16_t Limeboy::AGB::MemBus::read16(uint32_t addr)
{
	if (addr >= 0x00000000 && addr <= 0x00FFFFFF)
	{
		addr &= 0x3FFF;
		return BIOS[addr] | (BIOS[addr+1] << 8);
	}
	else if (addr >= 0x02000000 && addr <= 0x02FFFFFF)
	{
		addr &= 0x3FFFF;
		return EWRAM[addr] | (EWRAM[addr+1] << 8);
	}
	else if (addr >= 0x03000000 && addr <= 0x03FFFFFF)
	{
		addr &= 0x7FFF;
		return IWRAM[addr] | (IWRAM[addr+1] << 8);
	}
	else if (addr >= 0x04000000 && addr <= 0x04FFFFFF)
	{
		addr &= 0x3FF;
		return IO[addr] | (IO[addr+1] << 8);
	}
	else if (addr >= 0x05000000 && addr <= 0x05FFFFFF)
	{
		addr &= 0x3FF;
		return PalRAM[addr] | (PalRAM[addr+1] << 8);
	}
	else if (addr >= 0x06000000 && addr <= 0x06FFFFFF)
	{
		addr &= 0x1FFFF;
		if (addr >= 0x18000)
			addr &= 0x7FFF;
		return VRAM[addr] | (VRAM[addr+1] << 8);
	}
	else if (addr >= 0x07000000 && addr <= 0x07FFFFFF)
	{
		addr &= 0x3FF;
		return OAM[addr] | (OAM[addr+1] << 8);
	}
	else if (addr >= 0x08000000 && addr <= 0x0DFFFFFF)
	{
		addr &= 0x1FFFFFF;
		return FlashROM[addr] | (FlashROM[addr+1] << 8);
	}
	else
		return 0;
}

uint32_t Limeboy::AGB::MemBus::read32(uint32_t addr)
{
	if (addr >= 0x00000000 && addr <= 0x00FFFFFF)
	{
		addr &= 0x3FFF;
		return BIOS[addr] | (BIOS[addr+1] << 8) | (BIOS[addr+2] << 16) | (BIOS[addr+3] << 24);
	}
	else if (addr >= 0x02000000 && addr <= 0x02FFFFFF)
	{
		addr &= 0x3FFFF;
		return EWRAM[addr] | (EWRAM[addr+1] << 8) | (EWRAM[addr+2] << 16) | (EWRAM[addr+3] << 24);
	}
	else if (addr >= 0x03000000 && addr <= 0x03FFFFFF)
	{
		addr &= 0x7FFF;
		return IWRAM[addr] | (IWRAM[addr+1] << 8) | (IWRAM[addr+2] << 16) | (IWRAM[addr+3] << 24);
	}
	else if (addr >= 0x04000000 && addr <= 0x04FFFFFF)
	{
		addr &= 0x3FF;
		return IO[addr] | (IO[addr+1] << 8) | (IO[addr+2] << 16) | (IO[addr+3] << 24);
	}
	else if (addr >= 0x05000000 && addr <= 0x05FFFFFF)
	{
		addr &= 0x3FF;
		return PalRAM[addr] | (PalRAM[addr+1] << 8) | (PalRAM[addr+2] << 16) | (PalRAM[addr+3] << 24);
	}
	else if (addr >= 0x06000000 && addr <= 0x06FFFFFF)
	{
		addr &= 0x1FFFF;
		if (addr >= 0x18000)
			addr &= 0x7FFF;
		return VRAM[addr] | (VRAM[addr+1] << 8) | (VRAM[addr+2] << 16) | (VRAM[addr+3] << 24);
	}
	else if (addr >= 0x07000000 && addr <= 0x07FFFFFF)
	{
		addr &= 0x3FF;
		return OAM[addr] | (OAM[addr+1] << 8) | (OAM[addr+2] << 16) | (OAM[addr+3] << 24);
	}
	else if (addr >= 0x08000000 && addr <= 0x0DFFFFFF)
	{
		addr &= 0x1FFFFFF;
		return FlashROM[addr] | (FlashROM[addr+1] << 8) | (FlashROM[addr+2] << 16) | (FlashROM[addr+3] << 24);
	}
	else
		return 0;
}

void Limeboy::AGB::MemBus::update_io(uint32_t addr)
{
	const uint16_t value = (IO[addr+1] << 8) | IO[addr];

	switch (addr)
	{
		default:
			break;

		// DISPCNT
		case 0x000:
		{
			AGB::ppu.BG[2].affine.enabled = (value & 3) >= 1;
			AGB::ppu.BG[3].affine.enabled = (value & 3) == 2;
			AGB::ppu.BG[0].visible = value & 0x0100;
			AGB::ppu.BG[1].visible = value & 0x0200;
			AGB::ppu.BG[2].visible = value & 0x0400;
			AGB::ppu.BG[3].visible = value & 0x0800;
			AGB::ppu.OBJ.visible = value & 0x1000;
			AGB::ppu.WIN[0].used = value & 0x2000;
			AGB::ppu.WIN[1].used = value & 0x4000;
			AGB::ppu.WINOBJ.used = value & 0x8000;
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
			AGB::ppu.BG[i].map_block = value >> 8 & 0b11111;
			AGB::ppu.BG[i].wraparound = value >> 13 & 1;

			uint8_t size = value >> 14 & 3;
			if (AGB::ppu.BG[i].affine.enabled)
			{
				switch (size)
				{
					default:
					case 0:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 128;
						break;

					case 1:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 256;
						break;

					case 2:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 512;
						break;

					case 3:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 1024;
						break;
				}
			}
			else
			{
				switch (size)
				{
					default:
					case 0:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 256;
						break;

					case 1:
						AGB::ppu.BG[i].map_w = 512;
						AGB::ppu.BG[i].map_h = 256;
						break;

					case 2:
						AGB::ppu.BG[i].map_w = 256;
						AGB::ppu.BG[i].map_h = 512;
						break;

					case 3:
						AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 512;
						break;
				}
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

		// BG2Px, BG2X, BG2Y
		case 0x020: AGB::ppu.BG[2].affine.PA = value; break;
		case 0x022: AGB::ppu.BG[2].affine.PB = value; break;
		case 0x024: AGB::ppu.BG[2].affine.PC = value; break;
		case 0x026: AGB::ppu.BG[2].affine.PD = value; break;
		case 0x028: AGB::ppu.BG[2].affine.X = value | (IO[addr+2] << 16) | (IO[addr+3] << 24); break;
		case 0x02C: AGB::ppu.BG[2].affine.Y = value | (IO[addr+2] << 16) | (IO[addr+3] << 24); break;

		// BG3Px, BG3X, BG3Y
		case 0x030: AGB::ppu.BG[3].affine.PA = value; break;
		case 0x032: AGB::ppu.BG[3].affine.PB = value; break;
		case 0x034: AGB::ppu.BG[3].affine.PC = value; break;
		case 0x036: AGB::ppu.BG[3].affine.PD = value; break;
		case 0x038: AGB::ppu.BG[3].affine.X = value | (IO[addr+2] << 16) | (IO[addr+3] << 24); break;
		case 0x03C: AGB::ppu.BG[3].affine.Y = value | (IO[addr+2] << 16) | (IO[addr+3] << 24); break;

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
			AGB::ppu.WIN[0].show_bg[0] = value & 0x0001;
			AGB::ppu.WIN[0].show_bg[1] = value & 0x0002;
			AGB::ppu.WIN[0].show_bg[2] = value & 0x0004;
			AGB::ppu.WIN[0].show_bg[3] = value & 0x0008;
			AGB::ppu.WIN[0].show_obj = value & 0x0010;
			AGB::ppu.WIN[0].color_special_effect = value & 0x0020;

			AGB::ppu.WIN[1].show_bg[0] = value & 0x0100;
			AGB::ppu.WIN[1].show_bg[1] = value & 0x0200;
			AGB::ppu.WIN[1].show_bg[2] = value & 0x0400;
			AGB::ppu.WIN[1].show_bg[3] = value & 0x0800;
			AGB::ppu.WIN[1].show_obj = value & 0x1000;
			AGB::ppu.WIN[1].color_special_effect = value & 0x2000;
			break;

		// WINOUT
		case 0x04A:
			AGB::ppu.WINOUT.show_bg[0] = value & 0x0001;
			AGB::ppu.WINOUT.show_bg[1] = value & 0x0002;
			AGB::ppu.WINOUT.show_bg[2] = value & 0x0004;
			AGB::ppu.WINOUT.show_bg[3] = value & 0x0008;
			AGB::ppu.WINOUT.show_obj = value & 0x0010;
			AGB::ppu.WINOUT.color_special_effect = value & 0x0020;

			AGB::ppu.WINOBJ.show_bg[0] = value & 0x0100;
			AGB::ppu.WINOBJ.show_bg[1] = value & 0x0200;
			AGB::ppu.WINOBJ.show_bg[2] = value & 0x0400;
			AGB::ppu.WINOBJ.show_bg[3] = value & 0x0800;
			AGB::ppu.WINOBJ.show_obj = value & 0x1000;
			AGB::ppu.WINOBJ.color_special_effect = value & 0x2000;
			break;

		case 0x082:
			AGB::apu.Ch_DMA[0].doubleVolume = value & 0x0004;
			AGB::apu.Ch_DMA[0].rightSound = value & 0x0100;
			AGB::apu.Ch_DMA[0].leftSound = value & 0x0200;
			AGB::apu.Ch_DMA[0].timer = value >> 10 & 1;
			AGB::apu.Ch_DMA[1].doubleVolume = value & 0x0008;
			AGB::apu.Ch_DMA[1].rightSound = value & 0x1000;
			AGB::apu.Ch_DMA[1].leftSound = value & 0x2000;
			AGB::apu.Ch_DMA[1].timer = value >> 14 & 1;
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

		// TMxCNT
		case 0x102:
		case 0x106:
		case 0x10A:
		case 0x10E:
		{
			uint8_t i = (addr & 0x00C) >> 2;

			bool prev_active = AGB::timers.t[i].active;
			AGB::timers.t[i].active = value & 0b10000000;

			if (!prev_active && AGB::timers.t[i].active)
			{
				uint8_t divisor = value & 3;
				AGB::timers.t[i].divisor = divisor == 3 ? 1024
									   : divisor == 2 ? 256
									   : divisor == 1 ? 64
									   : 1;
				AGB::timers.t[i].cycles = 0;
				AGB::timers.t[i].countup_timing = value & 0b00000100;
				AGB::timers.t[i].irq = value & 0b01000000;

				AGB::timers.t[i].counter = AGB::timers.t[i].reload;
				IO[(addr & ~2)] = AGB::timers.t[i].counter & 0xFF;
				IO[(addr & ~2)+1] = AGB::timers.t[i].counter >> 8;
			}
			break;
		}
	}
}

void Limeboy::AGB::MemBus::update_oam(uint32_t addr)
{
	addr &= ~7;
	int i = addr >> 3;

	const uint16_t attr0 = AGB::bus.OAM[addr] | (AGB::bus.OAM[addr+1] << 8);
	const uint16_t attr1 = AGB::bus.OAM[addr+2] | (AGB::bus.OAM[addr+3] << 8);
	const uint16_t attr2 = AGB::bus.OAM[addr+4] | (AGB::bus.OAM[addr+5] << 8);
	// const uint16_t attr3 = AGB::bus.OAM[addr+6] | (AGB::bus.OAM[addr+7] << 8);

	AGB::ppu.OBJ.attr[i].y = attr0 & 0xFF;
	AGB::ppu.OBJ.attr[i].type = (attr0 >> 8) & 3;
	AGB::ppu.OBJ.attr[i].visibility = (attr0 >> 10) & 3;
	AGB::ppu.OBJ.attr[i].mosaic = (attr0 >> 10) & 1;
	AGB::ppu.OBJ.attr[i].mosaic = (attr0 >> 12) & 1;
	AGB::ppu.OBJ.attr[i].is_8bpp = (attr0 >> 13) & 1;

	AGB::ppu.OBJ.attr[i].x = attr1 & 0x1FF;
	// Flip V/H is ignored with affine bit
	if (attr0 & 0x0100) {
		AGB::ppu.OBJ.attr[i].matrixNum = (attr1 >> 9) & 0x1F;
	} else {
		AGB::ppu.OBJ.attr[i].h_flip = (attr1 >> 12) & 1;
		AGB::ppu.OBJ.attr[i].v_flip = (attr1 >> 13) & 1;
	}

	uint8_t shape = (attr0 >> 14) & 3;
	uint8_t size = (attr1 >> 14) & 3;
	if (shape == 2)
	{
		if (size == 3) {
			AGB::ppu.OBJ.attr[i].w = 32; AGB::ppu.OBJ.attr[i].h = 64;
		} else if (size == 2) {
			AGB::ppu.OBJ.attr[i].w = 16; AGB::ppu.OBJ.attr[i].h = 32;
		} else if (size == 1) {
			AGB::ppu.OBJ.attr[i].w = 8; AGB::ppu.OBJ.attr[i].h = 32;
		} else {
			AGB::ppu.OBJ.attr[i].w = 8; AGB::ppu.OBJ.attr[i].h = 16;
		}
	}
	else if (shape == 1)
	{
		if (size == 3) {
			AGB::ppu.OBJ.attr[i].w = 64; AGB::ppu.OBJ.attr[i].h = 32;
		} else if (size == 2) {
			AGB::ppu.OBJ.attr[i].w = 32; AGB::ppu.OBJ.attr[i].h = 16;
		} else if (size == 1) {
			AGB::ppu.OBJ.attr[i].w = 32; AGB::ppu.OBJ.attr[i].h = 8;
		} else {
			AGB::ppu.OBJ.attr[i].w = 16; AGB::ppu.OBJ.attr[i].h = 8;
		}
	}
	else
	{
		if (size == 3)
			AGB::ppu.OBJ.attr[i].w = AGB::ppu.OBJ.attr[i].h = 64;
		else if (size == 2)
			AGB::ppu.OBJ.attr[i].w = AGB::ppu.OBJ.attr[i].h = 32;
		else if (size == 1)
			AGB::ppu.OBJ.attr[i].w = AGB::ppu.OBJ.attr[i].h = 16;
		else
			AGB::ppu.OBJ.attr[i].w = AGB::ppu.OBJ.attr[i].h = 8;
	}

	AGB::ppu.OBJ.attr[i].tileNum = attr2 & 0x3FF;
	AGB::ppu.OBJ.attr[i].priority = (attr2 >> 10) & 3;
	AGB::ppu.OBJ.attr[i].palBank = attr2 >> 12;
}

void Limeboy::AGB::MemBus::write8(uint32_t addr, uint8_t value, bool update_reg)
{
	switch (addr & 0xFF000000)
	{
		case 0x02000000:
			EWRAM[addr & 0x3FFFF] = value;
			break;

		case 0x03000000:
			IWRAM[addr & 0x7FFF] = value;
			break;

		case 0x04000000:
			if (!update_reg)
				IO[addr & 0x3FF] = value;
			else if (addr == 0x04000202 || addr == 0x04000203)
				IO[addr & 0x3FF] &= ~value;
			else
			{
				IO[addr & 0x3FF] = value;

				// If value is written to register in 8-bit pairs, only update on the second write
				if (addr & 1) update_io(addr & 0x3FE);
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
				SRAM[addr & ((addr < 0x0E010000) ? 0x7FFF : 0xFFFF)] = value;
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
			if (!update_reg)
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8;
			}
			else if (addr == 0x202)
			{
				IO[addr] &= ~(value & 0xFF);
				IO[addr+1] &= ~(value >> 8);
			}
			else if (addr == 0x100 || addr == 0x104 || addr == 0x108 || addr == 0x10C)
			{
				// TMxD
				AGB::timers.t[(addr & 0x00F) >> 2].reload = value;
			}
			else
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8;
				update_io(addr);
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

			if (((addr & 7) == 0x04 || (addr & 7) == 0x06) && update_reg)
				update_oam(addr);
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
			if (!update_reg)
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8 & 0xFF;
				IO[addr+2] = value >> 16 & 0xFF;
				IO[addr+3] = value >> 24 & 0xFF;
			}
			else if (addr == 0x200)
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8 & 0xFF;
				IO[addr+2] &= ~(value >> 16 & 0xFF);
				IO[addr+3] &= ~(value >> 24 & 0xFF);
			}
			else if (addr == 0x100 || addr == 0x104 || addr == 0x108 || addr == 0x10C)
			{
				// TMxD
				AGB::timers.t[(addr & 0x00F) >> 2].reload = value & 0xFFFF;

				// TMxCNT
				IO[addr+2] = value >> 16 & 0xFF;
				IO[addr+3] = value >> 24 & 0xFF;
				update_io(addr+2);
			}
			else
			{
				IO[addr] = value & 0xFF;
				IO[addr+1] = value >> 8 & 0xFF;
				IO[addr+2] = value >> 16 & 0xFF;
				IO[addr+3] = value >> 24 & 0xFF;

				update_io(addr);
				update_io(addr+2);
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

			if (!(addr & 3) && update_reg)
				update_oam(addr);
			break;

		default:
			break;
	}
}