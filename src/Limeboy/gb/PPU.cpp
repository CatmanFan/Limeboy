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

#define SET_MODE(V)	{ STAT &= ~0b11; STAT |= V; set_stat_line(); }

using namespace Limeboy;

uint8_t Limeboy::DMG::PPU::get_bg_window_pixel(size_t dot, size_t scanline, bool isWindow)
{
	const uint8_t tmX = dot / 8;
	const uint8_t tmY = scanline / 8;

	// Get tile number index from tilemap
	const uint8_t tileNum = DMG::mmu.memory[((LCDC & (isWindow ? 0x40 : 0x08)) ? 0x9C00 : 0x9800) + tmY*32 + tmX];
	const uint16_t tileData_Addr = !(LCDC & 0x10) && tileNum < 128 ? 0x9000 : 0x8000;
	const uint16_t tileAddr = tileData_Addr + tileNum*16;

	const uint8_t tileX = dot % 8;
	const uint8_t tileY = scanline % 8;

	const uint8_t LSB = (DMG::mmu.memory[tileAddr + tileY*2] >> (7-tileX)) & 1;
	const uint8_t MSB = (DMG::mmu.memory[tileAddr + tileY*2 + 1] >> (7-tileX)) & 1;
	const uint8_t color_id = (MSB << 1) | LSB;

	return (BGP >> (color_id<<1)) & 3;
}

void Limeboy::DMG::PPU::set_stat_line()
{
	bool old_stat_line = stat_line;
	stat_line = (LYC == LY && (STAT & 0x40))
			 || ((STAT & 0b11) == 0 && (STAT & 0x08))
			 || ((STAT & 0b11) == 1 && (STAT & 0x10))
			 || ((STAT & 0b11) == 2 && (STAT & 0x20));

	if (old_stat_line != stat_line && old_stat_line == false)
	{
		DMG::cpu.raise_irq(2);
	}
}

void Limeboy::DMG::PPU::step()
{
	// Report STAT[2] (LYC==LY bit) every 4 dots (or M-cycle)
	if (dot % 4 == 0)
	{
		if (LYC == LY) {
			STAT |= 0x04;
			set_stat_line();
		}
		else
			STAT &= ~0x04;
	}

	// Set VBlank behaviour
	if (LY == 144)
	{
		SET_MODE(1)
		DMG::cpu.raise_irq(1);
	}

	if (LY < 144)
	{
		render_dot = (dot - 80) - (SCX % 8);
		size_t hsync_dot = 252 + (SCX % 8);

		if (dot == 0)			SET_MODE(2)
		// if (dot == 80)			SET_MODE(3)
		if (render_dot >= 0 && render_dot < 160)
		{
			// set macros for X,Y, and declare ints for adjusting coords.
			int x = render_dot;
			int y = LY;
			int x_adj, y_adj;

			lcd[y*160+x] = palette.bg[0];

			if (LCDC & 0x80)
			{
				// Draw BG layer
				if ((LCDC & 0x01) && !((LCDC & 0x21) == 0x21 && WX == 7 && WY == 0))
				{
					x_adj = (x + SCX) % 256;
					y_adj = (y + SCY) % 256;
					uint8_t color = get_bg_window_pixel(x_adj, y_adj, false);
					switch (color)
					{
						case 1: lcd[y*160+x] = palette.bg[1]; break;
						case 2: lcd[y*160+x] = palette.bg[2]; break;
						case 3: lcd[y*160+x] = palette.bg[3]; break;
					}
				}

				// Draw Window layer
				if ((LCDC & 0x20) && WX >= 0 && WX <= 166 && WY >= 0 && WY <= 143)
				{
					x_adj = x + (WX - 7);
					y_adj = y + WY;
					uint8_t color = get_bg_window_pixel(x_adj, y_adj, true);
					switch (color)
					{
						// case 0: lcd[y*160+x] = palette.bg[0]; break;
						case 1: lcd[y*160+x] = palette.bg[1]; break;
						case 2: lcd[y*160+x] = palette.bg[2]; break;
						case 3: lcd[y*160+x] = palette.bg[3]; break;
					}
				}

				// Draw OBJ
				if (LCDC & 0b00000010)
				{
					// To-Do: implement 10 obj per scanline limit?
					for (int obj = 0; obj < 40; obj++)
					{
						// Read OBJ attributes from OAM
						int obj_x = DMG::mmu.memory[0xFE01 + (obj*4)] - 8;
						int obj_y = DMG::mmu.memory[0xFE00 + (obj*4)] - 16;
						uint8_t obj_attr = DMG::mmu.memory[0xFE03 + (obj*4)];
						uint8_t obj_h = (LCDC & 0b00000100) ? 16 : 8;

						// Skip if BG+Window priority
						if ((obj_attr & 0x80) && lcd[y*160+x] != palette.bg[0])
							continue;

						else if (x >= obj_x && y >= obj_y
						 && x < obj_x+8 && y < obj_y+obj_h
						 && x < 160 && y < 144)
						{
							// Get tile number and address using OAM tilemap
							const uint8_t tileNum = DMG::mmu.memory[0xFE02 + (obj*4)];
							const uint16_t tileAddr = 0x8000 + tileNum*16;

							// Get tile pixel coordinates
							const uint8_t tileX = (x-obj_x) % 8;
							const uint8_t tileY = (y-obj_y) % 8;

							// Extract and decode color index from tiledata
							const uint8_t LSB = (DMG::mmu.memory[tileAddr + ((obj_attr & 0x40) ? 7-tileY : tileY)*2] >> ((obj_attr & 0x20) ? tileX : 7-tileX)) & 1;
							const uint8_t MSB = (DMG::mmu.memory[tileAddr + ((obj_attr & 0x40) ? 7-tileY : tileY)*2 + 1] >> ((obj_attr & 0x20) ? tileX : 7-tileX)) & 1;
							const uint8_t color_id = (MSB << 1) | LSB;
							uint8_t color = (((obj_attr & 0x10) ? OBP1 : OBP0) >> (color_id<<1)) & 3;
							switch (color)
							{
								default: break;
								case 1: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[0] : palette.obj0[0]; break;
								case 2: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[1] : palette.obj0[1]; break;
								case 3: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[2] : palette.obj0[2]; break;
							}
						}
					}
				}
			}

			/// Draw debug pixel that tells us where the current dot is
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
	}
	else
		dot++;
}