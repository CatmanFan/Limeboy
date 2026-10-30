#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT 0x04000000
#define IO_DISPSTAT 0x04000004
#define IO_VCOUNT 0x04000006

void Limeboy::AGB::PPU::BG::draw_mode0(int screen_x, int screen_y)
{
	int tilemap_x = ((screen_x + offset_x) >> 3) & (map_w-1);
	int tilemap_y = ((screen_y + offset_y) >> 3) & (map_h-1);
	uint8_t tile_x = (screen_x + offset_x) & 7;
	uint8_t tile_y = (screen_y + offset_y) & 7;

	// tilemap_x = tilemap_y = 0;

	int block_num = (tilemap_y / 32) * (map_w / 256) + (tilemap_x / 32);
	int offset = 2 * (32 * (tilemap_y & 31) + (tilemap_x & 31));
	uint32_t entry_addr = ((map_block + block_num) * 2048) + offset;

	// Affine: entry is 1 byte consisting of tile number, palette is 256/1 (8bit)

	uint16_t entry = AGB::bus.VRAM[entry_addr] | (AGB::bus.VRAM[entry_addr+1] << 8);
	bool h_flip = entry >> 10 & 1;
	bool v_flip = entry >> 11 & 1;
	uint8_t palette_bank = entry >> 12;
	uint8_t tile_num = entry & 0x1FF;

	if (h_flip)
		tile_x = 7 - tile_x;
	if (v_flip)
		tile_y = 7 - tile_y;

	uint32_t tile_addr;
	uint8_t color_num;
	if (is_8bit)
	{
		tile_addr = (tile_block * 16384) + (tile_y * 8 + tile_x);
		color_num = AGB::bus.VRAM[tile_addr];
	}
	else
	{
		tile_addr = (tile_block * 16384) + (tile_num * 32) + (tile_y * 4);
		color_num = AGB::bus.VRAM[tile_addr+(tile_x>>1)] >> ((tile_x & 1) ? 4 : 0) & 0xF;
	}

	if (color_num > 0)
	{
		if (!is_8bit)
			color_num = (palette_bank * 16) + (color_num & 0xF);

		uint16_t color = AGB::bus.PalRAM[color_num << 1] | (AGB::bus.PalRAM[(color_num << 1) + 1] << 8);
		uint8_t r = ((color & 0x1F) * 255) / 31;
		uint8_t g = ((color >> 5 & 0x1F) * 255) / 31;
		uint8_t b = ((color >> 10 & 0x1F) * 255) / 31;
		lcd[screen_y*240+screen_x] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
	}
}

void Limeboy::AGB::PPU::step()
{
	// Check if current X and Y coordinates are within drawing area
	if (x_current < 960 && !(x_current & 0b11) && y_current < 160)
	{
		uint16_t DISPCNT = AGB::bus.read16(IO_DISPCNT, false);
		const int pos = (y_current * 240) + (x_current >> 2);
		lcd[pos] = 0xFFFFFFFF;

		if (DISPCNT & 0x80) // Forced Blank bit
			goto update_DISPSTAT;

		// *****************
		// BG
		// *****************
		uint8_t mode = DISPCNT & 0b111;
		switch (mode)
		{
			default:
				break;

			case 0:
			{
				// Draw color 0 of BG Palette 0 as backdrop
				uint16_t color = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
				uint8_t r = ((color & 0x1F) * 255) / 31;
				uint8_t g = ((color >> 5 & 0x1F) * 255) / 31;
				uint8_t b = ((color >> 10 & 0x1F) * 255) / 31;
				lcd[pos] = (r << 24) | (g << 16) | (b << 8) | 0xFF;

				for (int i = 0; i < 4; i++)
				{
					uint16_t BGxCNT = AGB::bus.read16(0x04000008 + (i<<1), false);
					BG[i].affine = (i == 2 && mode >= 1) || (i == 3 && mode == 2);
					BG[i].visible = DISPCNT >> (8+i) & 1;

					BG[i].priority = BGxCNT & 0b11;
					BG[i].tile_block = BGxCNT >> 2 & 0b11;
					BG[i].mosaic = BGxCNT >> 6 & 1;
					BG[i].is_8bit = BGxCNT >> 7 & 1;
					BG[i].map_block = BGxCNT >> 8 & 0x1F;
					BG[i].wraparound = BGxCNT >> 13 & 1;
					BG[i].offset_x = AGB::bus.read16(0x04000010 + (i<<1), false);
					BG[i].offset_y = AGB::bus.read16(0x04000012 + (i<<1), false);
					switch (BGxCNT >> 14 & 0b11)
					{
						default:
						case 0b00:
							BG[i].map_w = BG[i].map_h = 32;
							break;

						case 0b01:
							BG[i].map_w = 64;
							BG[i].map_h = 32;
							break;

						case 0b10:
							BG[i].map_w = 32;
							BG[i].map_h = 64;
							break;

						case 0b11:
							BG[i].map_w = BG[i].map_h = 64;
							break;
					}
				}

				if (BG[3].visible) BG[3].draw_mode0(x_current >> 2, y_current);
				if (BG[2].visible) BG[2].draw_mode0(x_current >> 2, y_current);
				if (BG[1].visible) BG[1].draw_mode0(x_current >> 2, y_current);
				if (BG[0].visible) BG[0].draw_mode0(x_current >> 2, y_current);
				break;
			}

			case 3:
			case 4:
			case 5:
				BG[2].visible = AGB::bus.IO[0x01] & 0x04;
				if (BG[2].visible)
				{
					uint16_t color = 0;
					if ((DISPCNT & 0b111) >= 4) {
						uint8_t palette_index = AGB::bus.VRAM[((DISPCNT & 0x10) ? 0xA000 : 0x000) + pos];
						color = (AGB::bus.PalRAM[palette_index*2+1] << 8) | AGB::bus.PalRAM[palette_index*2];
					} else {
						color = (AGB::bus.VRAM[pos*2+1] << 8) | AGB::bus.VRAM[pos*2];
					}
					uint8_t r = ((color & 0x1F) * 255) / 31;
					uint8_t g = ((color >> 5 & 0x1F) * 255) / 31;
					uint8_t b = ((color >> 10 & 0x1F) * 255) / 31;
					lcd[pos] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
				}
				break;
		}
	}

	update_DISPSTAT:
	// Increment X coordinate and related values
	x_current++;
	uint16_t DISPSTAT = AGB::bus.read16(IO_DISPSTAT, false);
	if (x_current == 1006) // Reached HBlank state
	{
		// Write HBlank bit to DISPSTAT
		DISPSTAT |= 0x02;
		AGB::bus.write16(IO_DISPSTAT, DISPSTAT, false);
		AGB::bus.request_interrupt(0x02);

		for (int i = 0; i < 4; i++) {
			if (AGB::bus.DMA[i].timing_mode == 2)
				AGB::bus.dma_call(i);
		}

		if (y_current >= 2 && y_current < 162 && AGB::bus.DMA[3].timing_mode == 3)
			AGB::bus.dma_call(3);
	}

	if (x_current >= 1232) // Reached new line
	{
		x_current = 0;
		y_current++;
		DISPSTAT &= ~0x02; // Clean HBlank bit

		if (y_current == AGB::bus.IO[4]) // LYC
		{
			// Write LYC bit to DISPSTAT
			DISPSTAT |= 0x04;
			AGB::bus.request_interrupt(0x10);
		}
		else
		{
			DISPSTAT &= ~0x04;
		}

		if (y_current == 160) // Reached VBlank
		{
			// Write VBlank bit to DISPSTAT
			DISPSTAT |= 0x01;
			AGB::bus.request_interrupt(0x01);

			for (int i = 0; i < 4; i++) {
				if (AGB::bus.DMA[i].timing_mode == 1)
					AGB::bus.dma_call(i);
			}
		}

		if (y_current >= 228) // Composite blank
		{
			y_current = 0;
			DISPSTAT &= ~0x01; // Clean VBlank bit

			// Switch frame (BG Modes 4/5)
			if (DISPSTAT & 0x10)
				DISPSTAT |= 0x10;
			else
				DISPSTAT &= ~0x10;
		}

		AGB::bus.write16(IO_DISPSTAT, DISPSTAT, false);
		AGB::bus.write16(IO_VCOUNT, y_current, false);
	}
}