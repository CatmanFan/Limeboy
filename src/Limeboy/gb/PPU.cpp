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

inline int Limeboy::DMG::PPU::get_bg_window_pixel(int16_t dot, int16_t scanline, uint8_t tilemap)
{
	/*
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
	*/

	if (dot < 0 || scanline < 0)
		return -1;

	const uint8_t tX = dot & 7;
	const uint8_t tY = scanline & 7;

	// Get tile number index from tilemap
	uint16_t tileNum;
	{
		// divide by tile w/h
		int tmapX = dot >> 3;
		int tmapY = scanline >> 3;
		tmapY <<= 5; // *= 32

		uint16_t tileNum_addr = tilemap == 0 ? 0x9800 : 0x9C00;
		tileNum_addr += tmapY;
		tileNum_addr += tmapX;
		tileNum = DMG::mmu.memory[tileNum_addr];
	}

	// Calculate address of tiledata byte
	uint16_t tileAddr;
	if (LCDC & 0b00010000)
	{
		tileAddr = tileNum * 16;
		tileAddr += 0x8000;
	}
	else
	{
		tileAddr = 0x9000;
		tileAddr += ((int8_t)tileNum * 16);
	}

	// Extract and decode color index from tiledata
	uint8_t pixel;
	{
		tileAddr += (tY * 2);
		uint8_t tX_bit = 7 - tX;
		uint8_t bit1 = DMG::mmu.memory[tileAddr + 1];
		uint8_t bit2 = DMG::mmu.memory[tileAddr];
		bit1 >>= tX_bit;
		bit1 &= 1;
		bit2 >>= tX_bit;
		bit2 &= 1;

		pixel = bit1 << 1;
		pixel |= bit2;
	}

	int result = DMG::mmu.memory[0xFF47];
	pixel <<= 1;
	result >>= pixel;
	result &= 3;
	return result;
}

inline uint8_t Limeboy::DMG::PPU::get_obj_pixel(int16_t dot, int16_t scanline, uint8_t obj)
{
	// Get tile pixel coordinates
	uint8_t tX = dot - objs[obj].x;
	uint8_t tY = scanline - objs[obj].y;
	tX &= 7;
	tY &= 7;
	if (objs[obj].flip_x)
		tX = 7 - tX;
	if (objs[obj].flip_y)
		tY = 7 - tY;

	// Calculate address of tiledata byte
	uint16_t tileAddr = 0x8000;
	tileAddr += (objs[obj].tile_index*16);

	// Extract and decode color index from tiledata
	uint8_t pixel;
	{
		tileAddr += (tY * 2);
		uint8_t tX_bit = 7 - tX;
		uint8_t bit1 = DMG::mmu.memory[tileAddr + 1];
		uint8_t bit2 = DMG::mmu.memory[tileAddr];
		bit1 >>= tX_bit;
		bit1 &= 1;
		bit2 >>= tX_bit;
		bit2 &= 1;

		pixel = bit1 << 1;
		pixel |= bit2;
	}

	uint8_t result = objs[obj].obp == 1 ? OBP1 : OBP0;
	pixel <<= 1;
	result >>= pixel;
	result &= 3;
	return result;
}

inline void Limeboy::DMG::PPU::set_stat_line()
{
	bool old_stat_line = stat_line;

	stat_line = LYC == LY && (STAT & 0x40);
	stat_line = stat_line || ((STAT & 0b11) == 0 && (STAT & 0x08));
	stat_line = stat_line || ((STAT & 0b11) == 1 && (STAT & 0x10));
	stat_line = stat_line || ((STAT & 0b11) == 2 && (STAT & 0x20));

	if (stat_line && !old_stat_line)
		DMG::cpu.request_int(2);
}

inline void Limeboy::DMG::PPU::set_mode(uint8_t mode)
{
	STAT &= ~3;
	STAT |= mode;
	set_stat_line();
}

inline void Limeboy::DMG::PPU::add_penalty(size_t num)
{
	LX.stall += num;
	LX.line_end -= num;
}

inline void Limeboy::DMG::PPU::update_objs()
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

inline void Limeboy::DMG::PPU::draw(uint8_t x, uint8_t y)
{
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
		bool bg_window_drawn = false;

		// Draw BG layer (which always wraps around)
		if (LCDC & 0b00000001)
		{
			const int bg_x = (SCX+x) & 0xFF;
			const int bg_y = (SCY+y) & 0xFF;
			const int bg_pixel = get_bg_window_pixel(bg_x, bg_y, LCDC & 0b00001000);

			lcd[pos] = palette.bg[bg_pixel];
			bg_window_drawn = true;
		}

		// Draw Window layer
		if ((LCDC & 0b00100001) == 0b00100001 && y >= WY) /// CGB Mode ignores bit 0
		{
			int window_x = x - WX+7;
			int window_y = window_status.line;
			int window_pixel = get_bg_window_pixel(window_x, window_y, LCDC & 0b01000000);

			if (window_pixel >= 0)
			{
				window_status.line_drawn = true;
				lcd[pos] = palette.bg[window_pixel];
				bg_window_drawn = true;
			}
		}

		// Draw OBJ
		if (LCDC & 0b00000010)
		{
			// Read OBJ attributes from OAM
			for (int i = 0; i < 10; i++)
			{
				if (objs[i].priority && bg_window_drawn)
					continue;

				if (objs[i].visible)
				{
					// Not needed if we're drawing line-by-line instead of pixel-by-pixel?
					// if (objs[i].x == -8) {
						// add_penalty(11);
						// continue;
					// }

					if (!(x >= objs[i].x && x < objs[i].x+8))
						continue;

					if (x == objs[i].x)
					{
						// int dots = (window_x >= 0 && window_y >= 0 ? (window_x & 7) : (bg_x & 7));
						// add_penalty(dots <= 0 ? 6 : dots+6);
						add_penalty(6);
					}

					const uint8_t obj_pixel = get_obj_pixel(x, y, i);
					if (obj_pixel > 0)
					{
						if (objs[i].obp == 1)
							lcd[pos] = palette.obj1[obj_pixel-1];
						else
							lcd[pos] = palette.obj0[obj_pixel-1];
					}
					return;
				}
			}
		}
	}
}

void Limeboy::DMG::PPU::step()
{
	if (LX.stall == 0)
	{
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
			{
				for (uint8_t x = 0; x < 160; x++)
					draw(x, LY);
				set_mode(0); /// HBlank
			}

			// Report STAT every 4 T-cycles
			// if ((LX.current & 3) == 0)
			{
				if (LY == LYC)
				{
					STAT |= 0x04;
					set_stat_line();
				}
				else
					STAT &= ~0x04;
			}
		}

		LX.current++;
		if (LX.current == LX.line_end)
		{
			// Reset LX and increment LY
			LX.current = 0;
			LX.stall = 0;
			LX.line_end = 456;

			LY++;
			if (LY == 154)
				LY = 0;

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
	else
		LX.stall--;
}