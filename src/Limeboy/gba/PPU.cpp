#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT 0x04000000
#define IO_DISPSTAT 0x04000004
#define IO_VCOUNT 0x04000006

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

	int block_num = (tilemap_y / 32) * (map_w / 256) + (tilemap_x / 32);
	int offset = 2 * (32 * (tilemap_y & 31) + (tilemap_x & 31));
	uint32_t entry_addr = ((map_block + block_num) * 2048) + offset;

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
	if (is_8bpp)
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
		if (!is_8bpp)
			color_num = (palette_bank * 16) + (color_num & 0xF);

		uint16_t color = AGB::bus.PalRAM[color_num << 1] | (AGB::bus.PalRAM[(color_num << 1) + 1] << 8);
		lcd_r = ((color & 0x1F) * 255) / 31;
		lcd_g = ((color >> 5 & 0x1F) * 255) / 31;
		lcd_b = ((color >> 10 & 0x1F) * 255) / 31;
	}
}

void Limeboy::AGB::PPU::step()
{
	x_current++;

	// *******************
	// HBlank START
	// *******************
	if (x_current == 1004)
	{
		// If Forced Blank bit is unset, draw current scanline
		update_obj();
		if ((AGB::bus.IO[0x00] & 0x80) == 0 && y_current < 160) {
			for (int x = 0; x < 240; x++)
				draw(x, y_current);
		}

		// Set HBlank bit in DISPSTAT
		uint16_t DISPSTAT = AGB::bus.read16(IO_DISPSTAT, false);
		DISPSTAT |= 0x02;
		AGB::bus.write16(IO_DISPSTAT, DISPSTAT, false);

		// Trigger HBlank IRQ if it is enabled
		if (DISPSTAT & 0b010000)
			AGB::bus.request_interrupt(0x0002);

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
		uint16_t DISPSTAT = AGB::bus.read16(IO_DISPSTAT, false);
		DISPSTAT &= ~0x02;

		// Increment scanline
		x_current = 0;
		y_current++;

		// *******************
		// VBlank START
		// *******************
		if (y_current == 160) // VBlank start
		{
			// Set VBlank bit in DISPSTAT
			DISPSTAT |= 0x01;

			// Trigger VBlank IRQ if it is enabled
			if (DISPSTAT & 0b001000)
				AGB::bus.request_interrupt(0x0001);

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
		else if (y_current >= 228) // New composite, VBlank end
		{
			// Unset VBlank bit in DISPSTAT
			DISPSTAT &= ~0x01;

			// Switch frame (BG Modes 4/5)
			if (DISPSTAT & 0x10)
				DISPSTAT |= 0x10;
			else
				DISPSTAT &= ~0x10;

			// Reset scanline
			y_current = 0;
		}

		// *******************
		// LYC
		// *******************
		if (y_current == (DISPSTAT >> 8)) // LYC
		{
			// Trigger LYC IRQ if it is enabled, and likewise set VCount Triggered Status bit.
			if (DISPSTAT & 0b100000)
			{
				AGB::bus.request_interrupt(0x0004);
				DISPSTAT |= 0b100;
			}
		}

		AGB::bus.write16(IO_DISPSTAT, DISPSTAT, false);
		AGB::bus.write16(IO_VCOUNT, y_current, false);
	}
}