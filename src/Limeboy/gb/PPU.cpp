#include "Limeboy/GB.hpp"

// Hardware Registers
#define LCDC		DMG::mmu.memory[0xFF40]
#define STAT		DMG::mmu.memory[0xFF41]
#define SCY			DMG::mmu.memory[0xFF42]
#define SCX			DMG::mmu.memory[0xFF43]
#define LY			DMG::mmu.memory[0xFF44]
#define LYC			DMG::mmu.memory[0xFF45]
#define BGP			DMG::mmu.memory[0xFF47]
#define WY			DMG::mmu.memory[0xFF4A]
#define WX			DMG::mmu.memory[0xFF4B]

// *********************
// Palettes
// *********************
// 3DS Virtual Console
// #define PPU_BLACK 0x292918FF
// #define PPU_DGREY 0x6B6B52FF
// #define PPU_LGREY 0xA5A58CFF
// #define PPU_WHITE 0xCECEADFF

// Greyscale
#define PPU_BLACK 0x000000FF
#define PPU_DGREY 0x555555FF
#define PPU_LGREY 0xAAAAAAFF
#define PPU_WHITE 0xE0E0E0FF
// *********************

using namespace Limeboy;

void Limeboy::DMG::PPU::create_bg_window_tilemap(size_t scanline, bool isWindow)
{
	memset(&bg[256*scanline], 0, 256*sizeof(uint32_t));
	if (!(LCDC & 1)) return;

	const uint8_t tmY = scanline / 8;
	for (uint8_t tmX = 0; tmX < 32; tmX++)
	{
		const uint16_t tileMap_addr = LCDC & (isWindow ? 0x40 : 0x08) ? 0x9C00 : 0x9800;
		const uint8_t tileNum = DMG::mmu.memory[tileMap_addr + tmY*32 + tmX];
		const uint16_t tileData_Addr = !(LCDC & 0x10) && tileNum < 128 ? 0x9000 : 0x8000;
		const uint16_t tileAddr = tileData_Addr + tileNum*16;

		const uint8_t tileY = scanline % 8;
		for (uint8_t tileX = 0; tileX < 8; tileX++)
		{
			const uint8_t LSB = (DMG::mmu.memory[tileAddr + tileY*2] >> (7-tileX)) & 1;
			const uint8_t MSB = (DMG::mmu.memory[tileAddr + tileY*2 + 1] >> (7-tileX)) & 1;
			const uint8_t color_id = (MSB << 1) | LSB;

			uint8_t *buffer = isWindow ? window : bg;

			buffer [(tmY*8+tileY)*256+(tmX*8+tileX)] = (BGP >> (color_id<<1)) & 3;
		}
	}
}

void Limeboy::DMG::PPU::step()
{
	if (LY < 144)
	{
		// Boot ROM uses 10010001 for LCDC bits.
		// Enable LCD/PPU, enable BG+Window, use 0x8000-0x8FFF as tile data area
		create_bg_window_tilemap(LY, false);

		int y = LY;
		for (int x = 0; x < 160; x++)
		{
			// Draw BG layer
			uint8_t x_adj = x+SCX;
			uint8_t y_adj = y+SCY;
			if ((LCDC & 0x80) && x_adj < 160 && y_adj < 144)
			{
				int color = bg[y_adj*256+x_adj];
				switch (color)
				{
					default:
					case 0: combined[y*160+x] = PPU_WHITE; break;
					case 1: combined[y*160+x] = PPU_LGREY; break;
					case 2: combined[y*160+x] = PPU_DGREY; break;
					case 3: combined[y*160+x] = PPU_BLACK; break;
				}
			}
			else
			{
				combined[y*160+x] = PPU_WHITE;
			}
		}

		// LY=LYC
		if (LYC == LY)
		{
			STAT |= 0x04; // LYC == LY flag

			// STAT interrupt signal
			if (STAT & 0x40)
				DMG::cpu.raise_irq(0x02);
		}
	}

	if (LY == 153) LY = 0; else LY++;

	if (LY == 144)
	{
		STAT &= ~0b11;
		STAT |= 0b01; // set to mode 1

		// VBlank interrupt signal
		DMG::cpu.raise_irq(0b00001);

		// STAT interrupt signal
		if (STAT & 0b0010'0'00)
			DMG::cpu.raise_irq(0b00010);
	}

	if (LY == 0)
	{
		STAT &= ~0b11;
		STAT |= 0b00; // set to mode 0
	}
}