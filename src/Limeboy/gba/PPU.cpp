#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT AGB::bus.IO[0x000]
#define IO_DISPSTAT AGB::bus.IO[0x004]
#define IO_DISPSTAT_LYC AGB::bus.IO[0x005]
#define IO_VCOUNT AGB::bus.IO[0x006]

void Limeboy::AGB::PPU::OBJ::ObjAttr::draw(uint8_t &lcd_r, uint8_t &lcd_g, uint8_t &lcd_b, int screen_x, int screen_y)
{
	// if (mode == ObjMode::Invisible)
		// return;

	// Get tile coordinates
	int tx = (screen_x - x) / 8;
	int ty = (screen_y - y) / 8;
	if (h_flip) tx = (w / 8) - tx - 1;
	if (v_flip) ty = (h / 8) - ty;

	int px = (screen_x - x) & 7;
	int py = (screen_y - y) & 7;
	if (h_flip) px = 7 - px;
	if (v_flip) py = 7 - py;
	int p = py * 8 + px;

	uint16_t tile;
	bool is_1D = (AGB::bus.IO[0] & 0x40) != 0;
	if (is_8bpp)
	{
		if (is_1D)
			tile = tile_first_num + (ty*2) * (w / 8) + (tx*2);
		else
			tile = tile_first_num + 32 * ty + (tx*2);
	}
	else if (is_1D)
			tile = tile_first_num + ty * (w / 8) + tx;
	else
		tile = tile_first_num + 32 * ty + tx;

	uint32_t tile_addr = 0x10000 + 32 * tile;
	uint8_t color_num;
	if (is_8bpp)
		color_num = AGB::bus.VRAM[tile_addr + p];
	else
		color_num = p & 1 ? AGB::bus.VRAM[tile_addr + p/2] >> 4
						  : AGB::bus.VRAM[tile_addr + p/2] & 0xF;

	if (color_num > 0)
	{
		if (!is_8bpp)
			color_num = (palette_bank * 16) + (color_num & 0xF);

		uint16_t color = AGB::bus.PalRAM[0x200 + color_num*2] | (AGB::bus.PalRAM[0x201 + color_num*2] << 8);
		lcd_r = ((color & 0x1F) * 255) / 31;
		lcd_g = ((color >> 5 & 0x1F) * 255) / 31;
		lcd_b = ((color >> 10 & 0x1F) * 255) / 31;
	}
}

void Limeboy::AGB::PPU::BG::draw_mode0(uint8_t &lcd_r, uint8_t &lcd_g, uint8_t &lcd_b, int screen_x, int screen_y)
{
	int tilemap_x = ((screen_x + offset_x) / 8) & (map_w-1);
	int tilemap_y = ((screen_y + offset_y) / 8) & (map_h-1);
	uint8_t tile_x = (screen_x + offset_x) & 7;
	uint8_t tile_y = (screen_y + offset_y) & 7;

	// Get address of map entry and extract attributes
	int block_num = (tilemap_y / 32) * (map_w / 256) + (tilemap_x / 32);
	int offset = (32 * (tilemap_y & 31) + (tilemap_x & 31)) << 1;
	uint32_t map_entry_addr = 2048 * (map_block + block_num) + offset;
	uint16_t map_entry = AGB::bus.VRAM[map_entry_addr] | (AGB::bus.VRAM[map_entry_addr+1] << 8);

	if (map_entry & 0x0400)
		tile_x = 7 - tile_x;
	if (map_entry & 0x0800)
		tile_y = 7 - tile_y;

	// Extract tile based on map entry's tile number
	uint8_t tile_num = map_entry & 0x1FF;
	uint32_t tile_addr;
	uint8_t pixel_color;
	if (is_8bpp)
	{
		tile_addr = (0x4000 * tile_block) + (64 * tile_num);
		pixel_color = AGB::bus.VRAM[tile_addr + (tile_y * 8) + tile_x];
	}
	else
	{
		tile_addr = (0x4000 * tile_block) + (32 * tile_num);
		pixel_color = AGB::bus.VRAM[tile_addr + (tile_y * 4) + (tile_x / 2)] >> ((tile_x & 1) ? 4 : 0) & 0xF;
	}

	if (pixel_color > 0)
	{
		if (!is_8bpp)
		{
			uint8_t palette_bank = map_entry >> 12;
			pixel_color = (palette_bank * 16) + (pixel_color & 0xF);
		}

		uint16_t color = AGB::bus.PalRAM[pixel_color << 1] | (AGB::bus.PalRAM[(pixel_color << 1) + 1] << 8);
		lcd_r = ((color & 0x1F) * 255) / 31;
		lcd_g = ((color >> 5 & 0x1F) * 255) / 31;
		lcd_b = ((color >> 10 & 0x1F) * 255) / 31;
	}
}

void Limeboy::AGB::PPU::draw(int x, int scanline)
{
	const int pos = (scanline * 240) + x;
	uint8_t r = 0xFF, g = 0xFF, b = 0xFF;

	// *****************
	// BG
	// *****************
	const uint8_t DISPCNT = AGB::bus.IO[0x00];
	const uint8_t mode = DISPCNT & 0b111;
	switch (mode)
	{
		default:
			break;

		case 0:
		case 1:
		case 2:
			{
				// Draw color 0 of BG Palette 0 as backdrop
				uint16_t color = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
				r = ((color & 0x1F) * 255) / 31;
				g = ((color >> 5 & 0x1F) * 255) / 31;
				b = ((color >> 10 & 0x1F) * 255) / 31;

				// Sort by priority
				for (int i = 0; i < 4; i++)
				{
					// Draw BG0-3 if matches priority and window conditions fit
					for (int bg = 0; bg < 4; bg++)
					{
						bool draw = BG[bg].visible && BG[bg].priority == i;

						if (WIN[0].used || WIN[1].used || WINOBJ.used)
						{
							bool is_winin = false;

							// Check OBJ attributes
							if (OBJ.visible && WINOBJ.used)
							{
								// TO-DO
								is_winin = true;
							}

							else if (WIN[1].used && x >= WIN[1].x1 && x < WIN[1].x2
											&& scanline >= WIN[1].y1 && scanline < WIN[1].y2)
							{
								draw = draw && WIN[1].show_bg[bg];
								is_winin = true;
							}

							else if (WIN[0].used && x >= WIN[0].x1 && x < WIN[0].x2
											&& scanline >= WIN[0].y1 && scanline < WIN[0].y2)
							{
								draw = draw && WIN[0].show_bg[bg];
								is_winin = true;
							}

							if (!is_winin)
								draw = draw && WINOUT.show_bg[bg];
						}

						if (draw)
							BG[bg].draw_mode0(r, g, b, x, scanline);
					}
				}
			}
			break;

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

				r = ((color & 0x1F) * 255) / 31;
				g = ((color >> 5 & 0x1F) * 255) / 31;
				b = ((color >> 10 & 0x1F) * 255) / 31;
			}
			break;
	}

	// *****************
	// OBJ
	// *****************
	if (OBJ.visible)
	{
		for (int i = 0; i < 128; i++)
		{
			if (x >= OBJ.attr[i].x && x < (OBJ.attr[i].x + OBJ.attr[i].w)
			 && scanline >= OBJ.attr[i].y && scanline < (OBJ.attr[i].y + OBJ.attr[i].h))
			{
				OBJ.attr[i].draw(r, g, b, x, scanline);
			}
		}
	}

	// Apply dark filter (3DS VC)
	r = (r << 7) / 181;
	g = (g << 7) / 181;
	b = (b << 7) / 181;

	lcd[pos] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
}

void Limeboy::AGB::PPU::step()
{
	x_current++;

	// *******************
	// HBlank START
	// *******************
	if (x_current == 1006)
	{
		// If Forced Blank bit is unset, draw current scanline
		update_obj();
		if ((AGB::bus.IO[0x00] & 0x80) == 0 && y_current < 160) {
			for (int x = 0; x < 240; x++)
				draw(x, y_current);
		}

		// Set HBlank bit in DISPSTAT
		IO_DISPSTAT |= 0b000'010;
		if (IO_DISPSTAT & 0b010'000)
			AGB::bus.IO[0x202] |= 0x02;

		// Send DMA calls
		if (AGB::bus.DMA[0].timing_mode == 2)
			AGB::bus.dma_call(0);
		if (AGB::bus.DMA[1].timing_mode == 2)
			AGB::bus.dma_call(1);
		if (AGB::bus.DMA[2].timing_mode == 2)
			AGB::bus.dma_call(2);
		if (AGB::bus.DMA[3].timing_mode == 2 || (y_current >= 2 && y_current < 162 && AGB::bus.DMA[3].timing_mode == 3))
			AGB::bus.dma_call(3);
	}

	// *******************
	// HBlank END
	// *******************
	else if (x_current >= 1232)
	{
		// Unset HBlank bit in DISPSTAT
		IO_DISPSTAT &= ~0b000'010;

		// Increment scanline
		x_current = 0;
		AGB::bus.IO[0x006] = y_current = y_current + 1;

		// *******************
		// VBlank START
		// *******************
		if (y_current == 160) // VBlank start
		{
			// Trigger VBlank IRQ if it is enabled
			IO_DISPSTAT |= 0b000'001;
			if (IO_DISPSTAT & 0b001'000)
				AGB::bus.IO[0x202] |= 0x01;

			// Send DMA calls
			if (AGB::bus.DMA[0].timing_mode == 1)
				AGB::bus.dma_call(0);
			if (AGB::bus.DMA[1].timing_mode == 1)
				AGB::bus.dma_call(1);
			if (AGB::bus.DMA[2].timing_mode == 1)
				AGB::bus.dma_call(2);
			if (AGB::bus.DMA[3].timing_mode == 1)
				AGB::bus.dma_call(3);
		}

		// *******************
		// VBlank END (new frame)
		// *******************
		if (y_current == 227)
			IO_DISPSTAT &= ~0b000'001;
		if (y_current >= 228)
			y_current = 0;

		// *******************
		// LYC
		// *******************
		if (y_current == IO_DISPSTAT_LYC) // LYC
		{
			// Trigger LYC IRQ if it is enabled, and likewise set VCount Triggered Status bit.
			IO_DISPSTAT |= 0b000'100;
			if (IO_DISPSTAT & 0b100'000)
				AGB::bus.IO[0x202] |= 0x04;
		}
		else
			IO_DISPSTAT &= ~0b000'100;
	}
}