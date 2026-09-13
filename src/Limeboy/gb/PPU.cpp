#include "Limeboy/GB.hpp"

#define PPU_BLACK 0x292918FF
#define PPU_DGREY 0x6B6B52FF
#define PPU_LGREY 0xA5A58CFF
#define PPU_WHITE 0xCECEADFF

using namespace Limeboy;

void Limeboy::DMG::PPU::create_bg_tilemap()
{
	memset(bg, 0, sizeof(bg));

	uint_fast16_t tilearea = DMG::mmu.memory[0xFF40] & 0x10 ? 0x8000 : 0x9000;

	for (uint_fast8_t tile_y = 0; tile_y < 32; tile_y++)
	{
		for (uint_fast8_t tile_x = 0; tile_x < 32; tile_x++)
		{
			uint_fast8_t tile = DMG::mmu.memory[(DMG::mmu.memory[0xFF40] & 0x08 ? 0x9C00 : 0x9800) + tile_y*32 + tile_x];
			uint_fast8_t *tile_addr = tilearea == 0x9000 && tile >= 128 ? &DMG::mmu.memory[tilearea+(0x8000*16)] : &DMG::mmu.memory[tilearea+(tile*16)];
			for (uint_fast8_t line = 0; line < 8; line++)
			{
				for (uint_fast8_t pixel = 0; pixel < 8; pixel++)
				{
					uint_fast8_t lsb = (*(tile_addr+line*2) >> (7-pixel)) & 0b01;
					uint_fast8_t msb = (*(tile_addr+line*2+1) >> (7-pixel)) & 0b01;
					uint_fast8_t color_id = (lsb << 1) | msb;
					uint_fast8_t color = (DMG::mmu.memory[0xFF47] >> (color_id<<1)) & 0b11;
					bg[(tile_y*8+line)*256+(tile_x*8+pixel)] = color;
				}
			}
		}
	}
}

void Limeboy::DMG::PPU::create_window_tilemap()
{
	memset(window, 0, sizeof(window));
	if ((DMG::mmu.memory[0xFF40] & 0x20) == 0) return;

	uint16_t tilearea = DMG::mmu.memory[0xFF40] & 0x10 ? 0x8000 : 0x9000;

	for (int tile_y = 0; tile_y < 32; tile_y++)
	{
		for (int tile_x = 0; tile_x < 32; tile_x++)
		{
			uint8_t tile = DMG::mmu.memory[(DMG::mmu.memory[0xFF40] & 0x40 ? 0x9C00 : 0x9800) + tile_y*32 + tile_x];
			uint8_t *tile_addr = tilearea == 0x9000 && tile >= 128 ? &DMG::mmu.memory[tilearea+(0x8000*16)] : &DMG::mmu.memory[tilearea+(tile*16)];
			for (int line = 0; line < 8; line++)
			{
				for (int pixel = 0; pixel < 8; pixel++)
				{
					uint8_t lsb = (*(tile_addr+line*2) >> (7-pixel)) & 0b01;
					uint8_t msb = (*(tile_addr+line*2+1) >> (7-pixel)) & 0b01;
					uint8_t color_id = (lsb << 1) | msb;
					uint8_t color = (DMG::mmu.memory[0xFF47] >> (color_id<<1)) & 0b11;
					window[(tile_y*8+line)*256+(tile_x*8+pixel)] = color;
				}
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

		create_bg_tilemap();
		create_window_tilemap();

		for (int i = 0; i < 160*144; i++) { combined[i] = PPU_WHITE; } // memset is not reliable
		if (DMG::mmu.memory[0xFF40] & 0x80)
		{
			for (uint8_t frame_y = 0; frame_y < 144; frame_y++)
			{
				for (uint8_t frame_x = 0; frame_x < 160; frame_x++)
				{
					// Draw BG layer
					{
						uint8_t x = frame_x + DMG::mmu.memory[0xFF43];
						uint8_t y = frame_y + DMG::mmu.memory[0xFF42];

						if (x >= 0 && y >= 0 && x < 160 && y < 144)
						{
							combined[frame_y*160+frame_x] = bg[y*256+x] == 3 ? PPU_BLACK : bg[y*256+x] == 2 ? PPU_DGREY : bg[y*256+x] == 1 ? PPU_LGREY : PPU_WHITE;
						}
					}

					// Draw Window layer
					if (DMG::mmu.memory[0xFF4B] <= 166 && DMG::mmu.memory[0xFF4A] <= 143)
					{
						uint8_t x = frame_x + (DMG::mmu.memory[0xFF4B] == 7 ? 0 : DMG::mmu.memory[0xFF4B]);
						uint8_t y = frame_y + DMG::mmu.memory[0xFF4A];

						if (x >= 0 && y >= 0 && x < 160 && y < 144 && window[y*256+x])
						{
							combined[frame_y*160+frame_x] = window[y*256+x] == 3 ? PPU_BLACK : window[y*256+x] == 2 ? PPU_DGREY : window[y*256+x] == 1 ? PPU_LGREY : PPU_WHITE;
						}
					}
				}
			}
		}

		y_cond = false;
	}

	else if (DMG::mmu.memory[0xFF44] < 144)
	{
		// Set Y condition to true if scanline equal to WY (Window Y)
		if (DMG::mmu.memory[0xFF4A] == DMG::mmu.memory[0xFF44])
			y_cond = true;

		// Boot ROM uses 10010001 for LCDC bits.
		// Enable LCD/PPU, enable BG+Window, use 0x8000-0x8FFF as tile data area
		// size_t scanline = DMG::mmu.memory[0xFF42] + DMG::mmu.memory[0xFF44];
	}

	DMG::mmu.memory[0xFF44] = (DMG::mmu.memory[0xFF44] + 1) % 154;
}