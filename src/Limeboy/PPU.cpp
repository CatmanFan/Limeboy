#include "Limeboy/GB.hpp"

using namespace Limeboy;

void Limeboy::DMG::PPU::create_bg()
{
	memset(bg, 0xFFFFFFFF, sizeof(bg));

	uint16_t BG_tilemap  = DMG::mmu.memory[0xFF40] & 0x08 ? 0x9C00 : 0x9800;
	uint16_t WD_tilemap  = DMG::mmu.memory[0xFF40] & 0x40 ? 0x9C00 : 0x9800;
	uint16_t tilearea    = DMG::mmu.memory[0xFF40] & 0x10 ? 0x8000 : 0x9000;

	for (int tile = 0; tile < 20; tile++)
	{
		uint16_t tile_addr = tilearea == 0x9000 && tile >= 128 ? tilearea+(0x8000*16) : tilearea+(tile*16);

		for (int line = 0; line < 8; line++)
		{
			for (int pixel = 0; pixel < 8; pixel++)
			{
				uint8_t left_bit = (DMG::mmu.memory[tile_addr+line*2+1] >> (7-pixel)) & 2;
				uint8_t right_bit = (DMG::mmu.memory[tile_addr+line*2] >> (7-pixel)) & 1;
				bg[(line+DMG::mmu.memory[0xFF42])*160+pixel+(tile*8)] = right_bit | (left_bit << 1);
			}
		}
	}
}

void Limeboy::DMG::PPU::step()
{
	if (DMG::mmu.memory[0xFF44] == 144)
	{
		DMG::mmu.memory[0xFF0F] |= 0x01; // VBlank interrupt signal
		// printf("VBlank %lld\n", frame++);
		for (int i = 0; i < 160*144; i++)
		{
			combined[i] = bg[i] == 3 ? 0xFFFFFFFF
						: bg[i] == 2 ? 0xAAAAAAFF
						: bg[i] == 1 ? 0x555555FF
						: 0x000000FF;
		}
	}

	else if (DMG::mmu.memory[0xFF44] < 144)
	{
		// Boot ROM uses 10010001 for LCDC bits.
		// Enable LCD/PPU, enable BG+Window, use 0x8000-0x8FFF as tile data area
		if (DMG::mmu.memory[0xFF40] & 0x80)
		{
			create_bg();
		}
		else
		{
			memset(combined, 0x000000FF, sizeof(combined));
		}
	}

	DMG::mmu.memory[0xFF44] = (DMG::mmu.memory[0xFF44] + 1) % 154;
}