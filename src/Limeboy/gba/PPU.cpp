#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT AGB::bus.IO[0x000]
#define IO_DISPCNT_1 AGB::bus.IO[0x001]
#define IO_DISPSTAT AGB::bus.IO[0x004]
#define IO_DISPSTAT_LYC AGB::bus.IO[0x005]
#define IO_VCOUNT AGB::bus.IO[0x006]
#define IO_BLDCNT AGB::bus.IO[0x050]

bool Limeboy::AGB::PPU::OBJ::ObjAttr::draw(uint16_t &rgb555, int screen_x, int screen_y)
{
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
	bool is_1D = (IO_DISPCNT & 0x40) != 0;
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

		rgb555 = AGB::bus.PalRAM[0x200 + color_num*2] | (AGB::bus.PalRAM[0x201 + color_num*2] << 8);
		return true;
	}
	return false;
}

bool Limeboy::AGB::PPU::BG::draw(uint16_t &rgb555, int screen_x, int screen_y)
{
	if (!visible)
		return false;

	switch (IO_DISPCNT & 0b111)
	{
		default:
			return false;

		case 0:
		case 1:
		case 2:
		{
			int tilemap_x = ((screen_x + offset_x) & (map_w-1)) >> 3;
			int tilemap_y = ((screen_y + offset_y) & (map_h-1)) >> 3;

			// Get address of map entry and extract attributes
			int offset = (32 * (tilemap_y % 32) + tilemap_x % 32) * 2;
			uint32_t mapEntry_addr = 2048 * (map_block + ((tilemap_y / 32) * (map_w / 256) + (tilemap_x / 32))) + offset;
			uint16_t mapEntry = AGB::bus.VRAM[mapEntry_addr] | (AGB::bus.VRAM[mapEntry_addr+1] << 8);

			uint8_t tile_x = (screen_x + offset_x) & 7;
			uint8_t tile_y = (screen_y + offset_y) & 7;
			if (mapEntry & 0x0400)
				tile_x = 7 - tile_x;
			if (mapEntry & 0x0800)
				tile_y = 7 - tile_y;

			// Extract tile based on map entry's tile number
			uint8_t tileIndex = mapEntry & 0x1FF;
			uint32_t tileAddr;
			uint8_t pxlColor;
			if (is_8bpp)
			{
				tileAddr = (0x4000 * tile_block) + (64 * tileIndex);
				pxlColor = AGB::bus.VRAM[tileAddr + (tile_y * 8) + tile_x];
			}
			else
			{
				tileAddr = (0x4000 * tile_block) + (32 * tileIndex);
				pxlColor = AGB::bus.VRAM[tileAddr + (tile_y * 4) + (tile_x / 2)] & 0xF;
			}

			if (pxlColor > 0)
			{
				if (!is_8bpp)
				{
					uint8_t palBank = mapEntry >> 12;
					pxlColor = 16 * palBank + pxlColor;
				}

				rgb555 = AGB::bus.PalRAM[pxlColor << 1] | (AGB::bus.PalRAM[(pxlColor << 1) + 1] << 8);
				return true;
			}
			return false;
		}

		case 3:
		case 4:
		case 5:
		{
			rgb555 = 0;
			const int pos = (screen_y * 240) + screen_x;
			if ((IO_DISPCNT & 0b111) >= 4) {
				uint8_t palette_index = AGB::bus.VRAM[((IO_DISPCNT & 0x10) ? 0xA000 : 0x000) + pos];
				rgb555 = (AGB::bus.PalRAM[palette_index*2+1] << 8) | AGB::bus.PalRAM[palette_index*2];
			} else {
				rgb555 = (AGB::bus.VRAM[pos*2+1] << 8) | AGB::bus.VRAM[pos*2];
			}
			return true;
		}
	}
}

void Limeboy::AGB::PPU::draw(int x, int scanline)
{
	const int pos = (scanline * 240) + x;
	bool drawn = false;
	bool in_WinObj = false;
	bool in_Win0 = x >= WIN[0].x1 && x < WIN[0].x2 && scanline >= WIN[0].y1 && scanline < WIN[0].y2;
	bool in_Win1 = x >= WIN[1].x1 && x < WIN[1].x2 && scanline >= WIN[1].y1 && scanline < WIN[1].y2;

	// Set to backdrop color, this is fallback for if every other layer is not visible.
	uint16_t rgb555 = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);

	for (int p = 0; p < 4 && !drawn; p++)
	{
		// *****************
		// OBJ
		// *****************
		for (int i = 0; i < 128; i++)
		{
			if ((x & 0x1FF) >= (OBJ.attr[i].x & 0x1FF) && (x & 0x1FF) < ((OBJ.attr[i].x + OBJ.attr[i].w) & 0x1FF)
			 && (scanline & 0xFF) >= (OBJ.attr[i].y & 0xFF) && (scanline & 0xFF) < ((OBJ.attr[i].y + OBJ.attr[i].h) & 0xFF))
			{
				if (OBJ.attr[i].mode == OBJ::ObjAttr::ObjMode::Invisible) {
					in_WinObj = true;
					continue;
				}

				if (OBJ.attr[i].priority != p)
					continue;

				if (OBJ.attr[i].draw(rgb555, x,scanline))
					goto end;
			}
		}

		// *****************
		// BG
		// *****************
		for (int bg = 0; bg < 4 && !drawn; bg++)
		{
			if (BG[bg].priority != p)
				continue;

			if (IO_DISPCNT_1 & 0xE0)
			{
				bool must_draw = false;
				if (WIN[0].used && !must_draw)
					must_draw = WIN[0].show_bg[bg] && in_Win0;
				if (WIN[1].used && !must_draw)
					must_draw = WIN[1].show_bg[bg] && in_Win1;
				if (WINOBJ.used && !must_draw)
					must_draw = WINOBJ.show_bg[bg] && in_WinObj;
				if (!must_draw)
					must_draw = WINOUT.show_bg[bg];
				if (!must_draw)
					continue;
			}

			if (BG[bg].draw(rgb555, x,scanline))
				goto end;
		}
	}

	end:
	// Convert to RGB888
	uint8_t r = ((rgb555 & 0x1F) * 255) / 31;
	uint8_t g = ((rgb555 >> 5 & 0x1F) * 255) / 31;
	uint8_t b = ((rgb555 >> 10 & 0x1F) * 255) / 31;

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
		if ((IO_DISPCNT & 0x80) == 0 && y_current < 160 && !AGB::skip_frame) {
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
		IO_VCOUNT = y_current = y_current + 1;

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