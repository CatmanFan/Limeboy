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

#define SET_MODE(V)	{ STAT &= ~0b11; STAT |= V; }

// *********************
// Palettes
// *********************
// 3DS Virtual Console
#define PPU_BLACK 0x292918FF
#define PPU_DGREY 0x6B6B52FF
#define PPU_LGREY 0xA5A58CFF
#define PPU_WHITE 0xCECEADFF

// Greyscale
// #define PPU_BLACK 0x000000FF
// #define PPU_DGREY 0x555555FF
// #define PPU_LGREY 0xAAAAAAFF
// #define PPU_WHITE 0xE0E0E0FF
// *********************

using namespace Limeboy;

void Limeboy::DMG::PPU::draw_bg_window(size_t dot, size_t scanline, bool isWindow)
{
	uint8_t *buffer = isWindow ? window : bg;
	if (!(LCDC & 1))
	{
		buffer [scanline*160+dot] = 0;
		return;
	}

	const uint8_t tmX = dot / 8;
	const uint8_t tmY = scanline / 8;

	const uint16_t tileMap_addr = LCDC & (isWindow ? 0x40 : 0x08) ? 0x9C00 : 0x9800;
	const uint8_t tileNum = DMG::mmu.memory[tileMap_addr + tmY*32 + tmX];
	const uint16_t tileData_Addr = !(LCDC & 0x10) && tileNum < 128 ? 0x9000 : 0x8000;
	const uint16_t tileAddr = tileData_Addr + tileNum*16;

	const uint8_t tileX = dot % 8;
	const uint8_t tileY = scanline % 8;

	const uint8_t LSB = (DMG::mmu.memory[tileAddr + tileY*2] >> (7-tileX)) & 1;
	const uint8_t MSB = (DMG::mmu.memory[tileAddr + tileY*2 + 1] >> (7-tileX)) & 1;
	const uint8_t color_id = (MSB << 1) | LSB;
	buffer [(tmY*8+tileY)*256+(tmX*8+tileX)] = (BGP >> (color_id<<1)) & 3;
}

void Limeboy::DMG::PPU::step()
{
	if (LY == 144)
	{
		SET_MODE(1)

		// VBlank interrupt signal
		DMG::cpu.raise_irq(0b00001);

		// STAT interrupt signal
		if (STAT & 0b0010'0'00)
			DMG::cpu.raise_irq(0b00010);
	}

	if (LY < 144)
	{
		render_dot = (dot - 80) - (SCX % 8);
		size_t hsync_dot = 252 + (SCX % 8);

		if (dot == 0)			SET_MODE(2)
		// if (dot == 80)			SET_MODE(3)
		if (render_dot >= 0 && render_dot < 160)
		{
			// Boot ROM uses 10010001 for LCDC bits.
			// Enable LCD/PPU, enable BG+Window, use 0x8000-0x8FFF as tile data area
			int x = render_dot;
			int y = LY;
			uint8_t x_adj, y_adj;

			combined[y*160+x] = PPU_WHITE;

			// Draw Window layer
			x_adj = x + (WX == 7 ? 0 : WX);
			y_adj = y + WY;
			if ((LCDC & 0b10100000) == 0b10100000 && x_adj < 160 && y_adj < 144)
			{
				draw_bg_window(x, y, true);
				uint8_t color = window[y_adj*256+x_adj];
				switch (color)
				{
					case 1: combined[y*160+x] = PPU_LGREY; goto end;
					case 2: combined[y*160+x] = PPU_DGREY; goto end;
					case 3: combined[y*160+x] = PPU_BLACK; goto end;
				}
			}

			// Draw BG layer
			x_adj = x+SCX;
			y_adj = y+SCY;
			if ((LCDC & 0b10000000) && x_adj < 160 && y_adj < 144)
			{
				draw_bg_window(x, y, false);
				uint8_t color = bg[y_adj*256+x_adj];
				switch (color)
				{
					case 1: combined[y*160+x] = PPU_LGREY; goto end;
					case 2: combined[y*160+x] = PPU_DGREY; goto end;
					case 3: combined[y*160+x] = PPU_BLACK; goto end;
				}
			}

			end:
			/// Debug pixel
			;
			/*x++;
			if (x >= 160) { x = 0; y = (y+1) % 160; }
			combined[y*160+x] = PPU_BLACK;*/
		}
		if (dot == hsync_dot)	SET_MODE(0)
	}

	if (dot >= 455)
	{
		dot = 0;
		LY = (LY + 1) % 154;

		// LY=LYC
		if (LYC == LY)
		{
			STAT |= 0x04; // LYC == LY flag

			// STAT interrupt signal
			if (STAT & 0x40)
				DMG::cpu.raise_irq(0x02);
		}
		else
		{
			STAT &= ~0x04; // LYC == LY flag
		}
	}
	else
		dot++;
}