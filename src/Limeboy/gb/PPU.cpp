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

int Limeboy::DMG::PPU::get_bg_window_pixel(int16_t dot, int16_t scanline, uint8_t tilemap)
{
	if (dot >= 0 && scanline >= 0)
	{
		const uint8_t tmapX = dot / 8;
		const uint8_t tmapY = scanline / 8;

		const uint8_t tX = dot & 7;
		const uint8_t tY = scanline & 7;

		// Get tile number index from tilemap
		const uint8_t tileNum = DMG::mmu.memory[(tilemap == 0 ? 0x9800 : 0x9C00) + tmapY*32 + tmapX];
		const uint16_t tileAddr = (LCDC & 0b00010000) ? 0x8000 + (tileNum * 16)
													  : 0x9000 + ((int8_t)tileNum * 16);

		const uint8_t pixel_MSB = (DMG::mmu.memory[tileAddr + tY*2 + 1] >> (7-tX)) & 1;
		const uint8_t pixel_LSB = (DMG::mmu.memory[tileAddr + tY*2] >> (7-tX)) & 1;
		const uint8_t pixel = (pixel_MSB << 1) | pixel_LSB;

		return (BGP >> (pixel*2)) & 3;
	}

	return -1;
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
	LX.stall += num;
	LX.line_end -= num;
}

void Limeboy::DMG::PPU::update_objs()
{
	bool selected[40];
	memset(selected, 0, sizeof(selected));
	objs.fill({0});

	for (int o = 0; o < 10; o++)
	{
		for (int i = 0; i < 40 && !objs[o].visible; i++)
		{
			if (selected[i]) continue;

			// Check if OBJ is within scanline
			const uint8_t y = DMG::mmu.memory[0xFE00 + i*4] - 16;
			const uint8_t h = (LCDC & 0b00000100) ? 16 : 8;

			if (LY >= y && LY < (y + h))
			{
				objs[o].x = DMG::mmu.memory[0xFE01 + i*4] - 8;
				objs[o].y = y;
				objs[o].visible = true;
				selected[i] = true;

				// Read remainder of OBJ attributes
				const uint8_t attr = DMG::mmu.memory[0xFE03 + i*4];
				objs[o].vram_bank = attr >> 3 & 1;
				objs[o].obp = attr >> 4 & 1;
				objs[o].flip_x = attr >> 5 & 1;
				objs[o].flip_y = attr >> 6 & 1;
				objs[o].priority = attr >> 7 & 1;

				// Get tile number and address using OAM tilemap
				objs[o].tile_index = DMG::mmu.memory[0xFE02 + i*4];
				if (h == 16)
				{
					bool is_bottom_tile = LY >= y + 8;
					if (objs[o].flip_y) is_bottom_tile = !is_bottom_tile;

					if (is_bottom_tile)
						objs[o].tile_index |= 0x01;
					else
						objs[o].tile_index &= 0xFE;
				}
			}
		}
	}

	std::sort(objs.begin(), objs.end(), [](const struct DMG::PPU::Object& a, const DMG::PPU::Object& b){return a.x < b.x;});
}

void Limeboy::DMG::PPU::step()
{
	if (LX.stall)
	{
		LX.stall--;
		return;
	}

	if (LY < 144)
	{
		if (LX.current == 0)
		{
			set_mode(2); /// OAM Scan
		}
		else if (LX.current == 80)
		{
			update_objs();
			set_mode(3); /// Draw
			add_penalty(SCX & 7);
		}
		else if (LX.current == 240)
			set_mode(0); /// HBlank

		// Report STAT every 4 T-cycles
		if ((LX.current & 3) == 0)
		{
			if (LY == LYC) {
				STAT |= 0x04;
				set_stat_line();
			}
			else
				STAT &= ~0x04;
		}

		if (LX.current >= 80 && LX.current < 240)
		{
			// set macros for X,Y, and declare ints for adjusting coords.
			int x = LX.current - 80;
			int y = LY;
			const int pos = y*160+x;
			lcd[pos] = palette.bg[0];

			// For funsies!: As a debug, draw EBU testcard if LCD is off
			/*lcd[pos] = (LCDC & 0x80) ? palette.bg[0] : x >= 140 ? 0x000000FF
														 : x >= 120 ? 0x0000C0FF
														 : x >= 100 ? 0xC00000FF
														 : x >= 80 ? 0xC000C0FF
														 : x >= 60 ? 0x00C000FF
														 : x >= 40 ? 0x00C0C0FF
														 : x >= 20 ? 0xC0C000FF
														 : 0xFFFFFFFF;*/

			if (LCDC & 0x80)
			{
				const int bg_x = (SCX+x) & 0xFF;
				const int bg_y = (SCY+y) & 0xFF;
				const int bg_pixel = get_bg_window_pixel(bg_x, bg_y, LCDC & 0b00001000);

				int window_x = -1;
				int window_y = -1;
				int window_pixel = -1;

				// Draw BG layer (which always wraps around)
				if (LCDC & 0b00000001)
					lcd[pos] = palette.bg[bg_pixel];

				// Draw Window layer
				if ((LCDC & 0b00100001) == 0b00100001 && y >= WY) /// CGB Mode ignores bit 0
				{
					window_x = x - WX+7;
					window_y = window_status.line;
					window_pixel = get_bg_window_pixel(window_x, window_y, LCDC & 0b01000000);

					if (window_pixel >= 0)
					{
						window_status.line_drawn = true;
						lcd[pos] = palette.bg[window_pixel];
					}
				}

				// Draw OBJ
				if (LCDC & 0b00000010)
				{
					// Read OBJ attributes from OAM
					for (int i = 0; i < 10; i++)
					{
						// Skip if BG+Window priority
						if (objs[i].priority && (window_pixel > 0 || bg_pixel > 0))
							continue;

						if (objs[i].visible)
						{
							if (x >= objs[i].x && x < objs[i].x+8)
							{
								// Get tile pixel coordinates
								uint8_t tX = (x - objs[i].x) % 8;
								uint8_t tY = (y - objs[i].y) % 8;
								if (objs[i].flip_x) tX = 7 - tX;
								if (objs[i].flip_y) tY = 7 - tY;

								const uint16_t tileAddr = 0x8000 + objs[i].tile_index*16;

								// Extract and decode color index from tiledata
								const uint8_t pixel_MSB = (DMG::mmu.memory[tileAddr + tY*2 + 1] >> (7-tX)) & 1;
								const uint8_t pixel_LSB = (DMG::mmu.memory[tileAddr + tY*2] >> (7-tX)) & 1;
								const uint8_t pixel = (pixel_MSB << 1) | pixel_LSB;

								const uint8_t color = ((objs[i].obp == 1 ? OBP1 : OBP0) >> (pixel*2)) & 3;
								switch (color)
								{
									case 1: lcd[pos] = objs[i].obp == 1 ? palette.obj1[0] : palette.obj0[0]; break;
									case 2: lcd[pos] = objs[i].obp == 1 ? palette.obj1[1] : palette.obj0[1]; break;
									case 3: lcd[pos] = objs[i].obp == 1 ? palette.obj1[2] : palette.obj0[2]; break;
								}

								if (x == objs[i].x)
								{
									int dots = (window_x >= 0 && window_y >= 0 ? (window_x & 7) : (bg_x & 7));
									add_penalty(dots <= 0 ? 6 : dots+6);
								}
								break;
							}
							else if (objs[i].x == -8)
								add_penalty(11);
						}
					}
				}
			}
		}
	}

	LX.current++;
	if (LX.current >= LX.line_end)
	{
		// Reset LX and increment LY
		LX.current = 0;
		LX.stall = 0;
		LX.line_end = 456;

		LY = (LY+1) % 154;
		if (window_status.line_drawn)
		{
			window_status.line++;
			window_status.line_drawn = false;
		}

		if (LY == 144)
		{
			// VBLank mode
			set_mode(1);
			DMG::cpu.request_int(1);
			window_status.y_cond = false;
			window_status.line = 0;
			window_status.line_drawn = false;
		}
	}
}