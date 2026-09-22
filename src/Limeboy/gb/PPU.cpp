#include "Limeboy/GB.hpp"

// Hardware Registers
#define LCDC		DMG::mmu.memory[0xFF40]
#define STAT		DMG::mmu.memory[0xFF41]
#define SCY			DMG::mmu.memory[0xFF42]
#define SCX			DMG::mmu.memory[0xFF43]
#define LY			DMG::mmu.memory[0xFF44]
#define LYC			DMG::mmu.memory[0xFF45]
#define BGP			DMG::mmu.memory[0xFF47]
#define OBP0		DMG::mmu.memory[0xFF48]
#define OBP1		DMG::mmu.memory[0xFF49]
#define WY			DMG::mmu.memory[0xFF4A]
#define WX			DMG::mmu.memory[0xFF4B]

#define SET_MODE(V)	{ STAT &= ~0b11; STAT |= V; }

using namespace Limeboy;

uint8_t Limeboy::DMG::PPU::get_bg_window_pixel(size_t dot, size_t scanline, bool isWindow)
{
	const uint8_t tmX = dot / 8;
	const uint8_t tmY = scanline / 8;

	// Get tile number index from tilemap
	const uint8_t tileNum = DMG::mmu.memory[((LCDC & (isWindow ? 0b01000000 : 0b00001000)) == 0 ? 0x9800 : 0x9C00) + tmY*32 + tmX];
	const uint16_t tileData_Addr = !(LCDC & 0x10) && tileNum < 128 ? 0x9000 : 0x8000;
	const uint16_t tileAddr = tileData_Addr + tileNum*16;

	const uint8_t tileX = dot % 8;
	const uint8_t tileY = scanline % 8;

	const uint8_t LSB = (DMG::mmu.memory[tileAddr + tileY*2] >> (7-tileX)) & 1;
	const uint8_t MSB = (DMG::mmu.memory[tileAddr + tileY*2 + 1] >> (7-tileX)) & 1;
	const uint8_t color_id = (MSB << 1) | LSB;

	return (BGP >> (color_id<<1)) & 3;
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

			lcd[y*160+x] = dmg_palette[3];

			if (LCDC & 0x80)
			{
				// Draw BG layer
				if (!((LCDC & 0b00100000) && WX == 7 && WY == 0))
				{
					x_adj = x + SCX;
					y_adj = y + SCY;

					if (x_adj < 160 && y_adj < 144)
					{
						uint8_t color = get_bg_window_pixel(x_adj, y_adj, false);
						switch (color)
						{
							case 1: lcd[y*160+x] = dmg_palette[2]; break;
							case 2: lcd[y*160+x] = dmg_palette[1]; break;
							case 3: lcd[y*160+x] = dmg_palette[0]; break;
						}
					}
				}

				// Draw Window layer
				if ((LCDC & 0b00100000) && WX >= 0 && WX <= 166 && WY >= 0 && WY <= 143)
				{
					x_adj = x + SCX;
					y_adj = y + SCY;

					if (x < 160 && y < 144)
					{
						uint8_t color = get_bg_window_pixel(x, y, true);
						switch (color)
						{
							case 1: lcd[y*160+x] = dmg_palette[2]; break;
							case 2: lcd[y*160+x] = dmg_palette[1]; break;
							case 3: lcd[y*160+x] = dmg_palette[0]; break;
						}
					}
				}
			}

			/// Debug pixel
			/*x++;
			if (x >= 160) { x = 0; y = (y+1) % 160; }
			lcd[y*160+x] = 0x000000FF;*/
		}
		if (dot == hsync_dot)	SET_MODE(0)
	}

	if (dot >= 455)
	{
		dot = 0;
		LY = (LY + 1) % 154;

		if (WY == LY)
			y_condition = true;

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