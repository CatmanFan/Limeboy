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

using namespace Limeboy;

uint8_t Limeboy::DMG::PPU::get_bg_window_pixel(size_t dot, size_t scanline, uint8_t bit)
{
	const uint8_t tmX = dot / 8;
	const uint8_t tmY = scanline / 8;

	// Get tile number index from tilemap
	const uint8_t tileNum = DMG::mmu.memory[((LCDC & bit) ? 0x9C00 : 0x9800) + tmY*32 + tmX];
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
		DMG::cpu.request_int(2);
	}
}

void Limeboy::DMG::PPU::set_mode(size_t mode)
{
	STAT &= ~3;
	STAT |= mode;
	set_stat_line();
}

void Limeboy::DMG::PPU::add_penalty(size_t num)
{
	LX.stalled += num;
	LX.max -= num;
}

void Limeboy::DMG::PPU::step()
{
	if (LX.stalled != 0)
	{
		LX.stalled--;
		return;
	}

	// Report STAT[2] (LYC==LY bit) every 4 dots (or M-cycle)
	if (LX.current % 4 == 0)
	{
		if (LYC == LY) {
			STAT |= 0x04;
			set_stat_line();
		}
		else
			STAT &= ~0x04;
	}

	if (LY < 144)
	{
		if (LX.current < 80 && (STAT & 3) != 2) set_mode(2);
		if (LX.current >= 252 && (STAT & 3) != 0) set_mode(0);
		if (LX.current >= 80 && LX.current < 252 && (STAT & 3) != 3) { set_mode(3); add_penalty(SCX % 8); }

		render_dot = (LX.current - 80) - (SCX % 8);
		if (render_dot >= 0 && render_dot < 160)
		{
			// set macros for X,Y, and declare ints for adjusting coords.
			int x = render_dot;
			int y = LY;
			int x_adj, y_adj;

			// For funsies!: As a debug, draw EBU testcard if LCD is off
			lcd[y*160+x] = (LCDC & 0x80) ? palette.bg[0] : x >= 140 ? 0x000000FF
														 : x >= 120 ? 0x0000C0FF
														 : x >= 100 ? 0xC00000FF
														 : x >= 80 ? 0xC000C0FF
														 : x >= 60 ? 0x00C000FF
														 : x >= 40 ? 0x00C0C0FF
														 : x >= 20 ? 0xC0C000FF
														 : 0xFFFFFFFF;

			if (LCDC & 0x80)
			{
				// Draw BG layer
				if ((LCDC & 0x01) && !((LCDC & 0x21) == 0x21 && WX == 7 && WY == 0))
				{
					x_adj = (x + SCX) % 256;
					y_adj = (y + SCY) % 256;
					uint8_t color = get_bg_window_pixel(x_adj, y_adj, 1 << 3);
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
					x_adj = WX == 7 && WY == 0 ? x : x + (WX - 7);
					y_adj = WX == 7 && WY == 0 ? y : y + WY;
					uint8_t color = get_bg_window_pixel(x_adj, y_adj, 1 << 6);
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
						bool drawn = false;

						// Skip if BG+Window priority
						if ((obj_attr & 0x80) && lcd[y*160+x] != palette.bg[0])
							continue;

						else if (x >= obj_x && y >= obj_y
						 && x < obj_x+8 && y < obj_y+obj_h
						 && x < 160 && y < 144)
						{
							// Get tile number and address using OAM tilemap
							uint8_t tileNum = DMG::mmu.memory[0xFE02 + (obj*4)];
							bool is_second_tile = false;
							if (obj_h == 16)
							{
								is_second_tile = y >= obj_y+8;
								if (obj_attr & 0x40) is_second_tile = !is_second_tile;
								if (is_second_tile)
									tileNum |= 0x01;
								else
									tileNum &= 0xFE;
							}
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
								case 1: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[0] : palette.obj0[0]; drawn = true; break;
								case 2: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[1] : palette.obj0[1]; drawn = true; break;
								case 3: lcd[y*160+x] = (obj_attr & 0x10) ? palette.obj1[2] : palette.obj0[2]; drawn = true; break;
							}

							if (x == obj_x)
							{
								if (DMG::mmu.memory[0xFE01 + (obj*4)] == 0) add_penalty(11);
								else
								{
									add_penalty(6);
								}
							}

							if (drawn) break;
						}
					}
				}
			}

			/// Draw debug pixel that tells us where the current dot is
			/*x++;
			if (x >= 160) { x = 0; y = (y+1) % 160; }
			lcd[y*160+x] = 0x000000FF;*/
		}
	}

	LX.current++;
	if (LX.current >= LX.max)
	{
		LX.current = 0;
		LX.max = 456;
		LY = (LY + 1) % 154;

		if (WY == LY)
			y_condition = true;

		// Set VBlank behaviour
		if (LY == 144)
		{
			DMG::cpu.request_int(1);
			y_condition = false;
			set_mode(1);
		}
	}
}