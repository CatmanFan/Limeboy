#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT_L AGB::bus.IO[0x000]
#define IO_DISPCNT_H AGB::bus.IO[0x001]
#define IO_DISPSTAT AGB::bus.IO[0x004]
#define IO_DISPSTAT_LYC AGB::bus.IO[0x005]
#define IO_VCOUNT AGB::bus.IO[0x006]

#define IO_MOSAIC_L AGB::bus.IO[0x04C]
#define IO_MOSAIC_H AGB::bus.IO[0x04D]

#define IO_BLDCNT_L AGB::bus.IO[0x050]
#define IO_BLDCNT_H AGB::bus.IO[0x051]
#define IO_BLDALPHA_L AGB::bus.IO[0x052]
#define IO_BLDALPHA_H AGB::bus.IO[0x053]
#define IO_BLDY AGB::bus.IO[0x054]

#define GBA_LCD_WIDTH 240
#define GBA_LCD_HEIGHT 160

void Limeboy::AGB::PPU::OBJ::draw_scanline(int scanline)
{
	const int pos = scanline*GBA_LCD_WIDTH;
	std::fill(&buffer[pos],&buffer[pos+GBA_LCD_WIDTH],0x8000);
	std::fill(win,win+240,false);
	std::fill(displayed,displayed+240,0);
	if (!visible)
		return;

	for (int x = 0; x < GBA_LCD_WIDTH; x++)
	{
		for (int obj = 0; obj < 128; obj++)
		{
			int objX;
			int objY;

			switch (attr[obj].type)
			{
				case ObjAttr::ObjType::Hide:
					continue;

				default:
				case ObjAttr::ObjType::Default:
					{
						if (attr[obj].h_flip)
							objX = (~(x - attr[obj].x) + attr[obj].w) & 0x1FF;
						else
							objX = (x - attr[obj].x) & 0x1FF;

						if (attr[obj].v_flip)
							objY = (uint8_t)(~((uint8_t)scanline - attr[obj].y) + attr[obj].h);
						else
							objY = (uint8_t)((uint8_t)scanline - attr[obj].y);

						if (objY < 0 || objY >= attr[obj].h)
							continue;
						if (objX < 0 || objX >= attr[obj].w)
							continue;
					}
					break;

				case ObjAttr::ObjType::Affine:
				case ObjAttr::ObjType::AffineDouble:
					{
						int cx = attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].w : attr[obj].w >> 1;
						int cy = attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].h : attr[obj].h >> 1;
						int w = attr[obj].x + (attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].w << 1 : attr[obj].w);
						int h = attr[obj].y + (attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].h << 1 : attr[obj].h);

						if (x < attr[obj].x || x >= w)
							continue;
						if (scanline < attr[obj].y || scanline >= h)
							continue;

						int16_t PA = AGB::bus.read16(0x07000006 + 32*attr[obj].matrixNum);
						int16_t PB = AGB::bus.read16(0x0700000E + 32*attr[obj].matrixNum);
						int16_t PC = AGB::bus.read16(0x07000016 + 32*attr[obj].matrixNum);
						int16_t PD = AGB::bus.read16(0x0700001E + 32*attr[obj].matrixNum);

						int dx = (x - attr[obj].x) - cx;
						int dy = (scanline - attr[obj].y) - cy;

						int tx = (PA * dx + PB * dy) / 256;
						int ty = (PC * dx + PD * dy) / 256;

						objX = tx + (int)(attr[obj].w >> 1);
						objY = ty + (int)(attr[obj].h >> 1);

						if (objY < 0 || objY >= attr[obj].h)
							continue;
						if (objX < 0 || objX >= attr[obj].w)
							continue;
					}
					break;
			}

			// Extract the tile number starting from tile #1
			uint16_t selectedTile;
			bool is_1D = IO_DISPCNT_L & 0x40;
			uint8_t tileRow = objY >> 3;
			uint8_t tileColumn = objX >> 3;
			uint8_t tile_y = objY & 7;
			uint8_t tile_x = objX & 7;

			if (attr[obj].is_8bpp) {
				tileColumn *= 2;
				tileRow *= is_1D ? 2 : 1;
			}

			if (is_1D)
				selectedTile = attr[obj].tileNum + tileRow * (attr[obj].w >> 3) + tileColumn;
			else
				selectedTile = attr[obj].tileNum + (attr[obj].is_8bpp ? 32 : 8)*tileRow + tileColumn;

			// Extract the palette number from the tile byte
			uint32_t tileAddr = 0x10000 + 32*selectedTile;
			int pxlColor;
			if (attr[obj].is_8bpp)
				pxlColor = AGB::bus.VRAM[tileAddr + tile_y*8 + tile_x];
			else
				pxlColor = (AGB::bus.VRAM[tileAddr + tile_y*4 + tile_x/2] >> ((tile_x & 1) ? 4 : 0)) & 0xF;

			if (pxlColor == 0)
				continue;

			// Finally extract the color itself from palette RAM
			if (attr[obj].visibility == ObjAttr::ObjMode::OBJWindow)
			{
				win[x] = true;
			}
			else
			{
				if (!attr[obj].is_8bpp) {
					int pxlColorIndex = (16 * attr[obj].palBank) + pxlColor;
					pxlColorIndex <<= 1;
					buffer[pos+x] |= (AGB::bus.PalRAM[0x200+pxlColorIndex+1] << 8) | AGB::bus.PalRAM[0x200+pxlColorIndex];
				} else {
					pxlColor <<= 1;
					buffer[pos+x] |= (AGB::bus.PalRAM[0x200+pxlColor+1] << 8) | AGB::bus.PalRAM[0x200+pxlColor];
				}

				buffer[pos+x] &= ~0x8000;
				displayed[x] = obj;
				break;
			}
		}
	}

	// Mosaic for OBJ buffer
	// *************************************
}

void Limeboy::AGB::PPU::BG::draw_scanline(int scanline)
{
	const int pos = scanline*GBA_LCD_WIDTH;
	std::fill(&buffer[pos],&buffer[pos+GBA_LCD_WIDTH],0x8000);
	if (!visible)
		return;

	const uint8_t bgMode = IO_DISPCNT_L & 0b111;
	switch (bgMode)
	{
		default:
			return;

		case 0:
		case 1:
		case 2:
		{
			if (affine.enabled)
			{
				for (int x = 0; x < GBA_LCD_WIDTH; x++)
				{
					int px = affine.X + affine.PA * x + affine.PB * scanline;
					int py = affine.Y + affine.PC * x + affine.PD * scanline;

					int tx = px >> 8;
					int ty = py >> 8;

					if (!wraparound && (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h))
						continue;
					else if (wraparound)
					{
						tx &= (map_w-1);
						ty &= (map_h-1);
					}

					const uint32_t mapEntryAddr = 2048 * map_block + (map_w/8) * (ty/8) + (tx/8);
					const uint8_t tileNum = AGB::bus.VRAM[mapEntryAddr];

					// Extract the palette number from the tile byte
					uint32_t tileAddr = 16384*tile_block + 64*tileNum;
					uint8_t pxlColor = AGB::bus.VRAM[tileAddr + 8 * (ty & 7) + (tx & 7)];

					// Finally extract the color itself from palette RAM
					buffer[pos+x] |= (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

					if (pxlColor > 0) buffer[pos+x] &= ~0x8000;
				}
			}
			else
			{
				int tilemap_y = (scanline + offset_y) & (map_h-1);
				uint8_t tile_y = tilemap_y & 7;
				tilemap_y /= 8;

				for (int x = 0; x < GBA_LCD_WIDTH; x++)
				{
					int tilemap_x = (x + offset_x) & (map_w-1);
					uint8_t tile_x = tilemap_x & 7;
					tilemap_x /= 8;

					// Get address of map entry and extract attributes
					int block = (tilemap_y / 32) * (map_w / 256) + (tilemap_x / 32);
					int offset = 2 * (32 * (tilemap_y & 31) + (tilemap_x & 31));
					struct
					{
						bool flipH;
						bool flipV;
						uint16_t tileNum;
						uint8_t palBank;
					} mapEntry;
					const uint32_t mapEntryAddr = 2048 * (map_block + block) + offset;
					const uint16_t mapEntryData = AGB::bus.VRAM[mapEntryAddr] | (AGB::bus.VRAM[mapEntryAddr+1] << 8);
					mapEntry.tileNum = mapEntryData & 0x3FF;
					mapEntry.flipH = (mapEntryData & 0x0400) != 0;
					mapEntry.flipV = (mapEntryData & 0x0800) != 0;
					mapEntry.palBank = mapEntryData >> 12;

					tile_x = mapEntry.flipH ? 7 - tile_x : tile_x;
					uint8_t tile_yAdj = mapEntry.flipV ? 7 - tile_y : tile_y;

					// Extract the palette number from the tile byte
					uint32_t tileAddr = 16384*tile_block + (is_8bpp ? 64 : 32)*mapEntry.tileNum;
					uint8_t pxlColor;
					if (is_8bpp)
						pxlColor = AGB::bus.VRAM[tileAddr + tile_yAdj*8 + tile_x];
					else
						pxlColor = AGB::bus.VRAM[tileAddr + tile_yAdj*4 + tile_x/2] >> ((tile_x & 1) ? 4 : 0) & 0xF;

					// Finally extract the color itself from palette RAM
					if (!is_8bpp)
					{
						uint16_t pxlColorIndex = (16 * mapEntry.palBank + pxlColor);
						buffer[pos+x] |= (AGB::bus.PalRAM[pxlColorIndex*2+1] << 8) | AGB::bus.PalRAM[pxlColorIndex*2];
					}
					else
						buffer[pos+x] |= (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

					if (pxlColor > 0) buffer[pos+x] &= ~0x8000;
				}
			}
			break;
		}

		case 3:
			for (int x = 0; x < GBA_LCD_WIDTH; x++)
			{
				uint32_t pixelIndex = (pos+x)*2;
				buffer[pos+x] = (AGB::bus.VRAM[pixelIndex+1] << 8) | AGB::bus.VRAM[pixelIndex];
			}
			break;

		case 4:
		case 5:
		{
			const bool isFrame1 = IO_DISPCNT_L & 0x10;
			for (int x = 0; x < GBA_LCD_WIDTH; x++)
			{
				uint8_t pxlColor = AGB::bus.VRAM[(isFrame1 ? 0xA000 : 0x000) + (pos+x)];
				buffer[pos+x] |= (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

				if (pxlColor > 0) buffer[pos+x] &= ~0x8000;
			}
			break;
		}
	}

	// Mosaic for BG buffer
	// *************************************
	if (mosaic)
	{
		uint8_t mosaicX = IO_MOSAIC_L & 0xF;
		uint8_t mosaicY = IO_MOSAIC_L >> 4;

		if (mosaicX == 0 && mosaicY == 0)
			return;

		for (int y = 0; y < GBA_LCD_HEIGHT; y += mosaicY) {
			for (int x = 0; x < GBA_LCD_WIDTH; x += mosaicX) {
				uint16_t col = buffer[y * GBA_LCD_WIDTH + x];
				for (int b = 0; b < mosaicY; b++) {
					int start = std::min(y + b, 159) * 240 + std::min(x, 239);
					int end = std::min(y + b, 159) * 240 + std::min(x + mosaicX, 239);
					std::fill(&buffer[start], &buffer[end], col);
				}
			}
		}
	}
}

void Limeboy::AGB::PPU::draw_composite_scanline(int scanline)
{
	if (!AGB::draw_frame)
		return;

	#define WRITE_RGB	r = (r << 3) | (r >> 2); \
						g = (g << 3) | (g >> 2); \
						b = (b << 3) | (b >> 2); \
						 \
						/* Apply dark filter (3DS VC) */ \
						r = (r << 7) / 181; \
						g = (g << 7) / 181; \
						b = (b << 7) / 181; \
						 \
						lcd[pixelPos] = (r << 24) | (g << 16) | (b << 8) | 0xFF;

	BG[0].draw_scanline(scanline);
	BG[1].draw_scanline(scanline);
	BG[2].draw_scanline(scanline);
	BG[3].draw_scanline(scanline);
	OBJ.draw_scanline(scanline);

	for (int x = 0; x < GBA_LCD_WIDTH; x++)
	{
		const int pixelPos = scanline*GBA_LCD_WIDTH+x;
		if (IO_DISPCNT_L & 0x80)
		{
			uint8_t r = 0xFF;
			uint8_t g = 0xFF;
			uint8_t b = 0xFF;
			WRITE_RGB
			continue;
		}

		// ******************************
		// Define window flags
		// ******************************
		struct
		{
			bool BG0 = true;
			bool BG1 = true;
			bool BG2 = true;
			bool BG3 = true;
			bool OBJ = true;
			bool fx = true;
		} windowFlags;

		if (WIN[0].used || WIN[1].used)
		{
			bool in_Win0 = WIN[0].used && x >= WIN[0].x1 && x < WIN[0].x2 && scanline >= WIN[0].y1 && scanline < WIN[0].y2;
			bool in_Win1 = WIN[1].used && x >= WIN[1].x1 && x < WIN[1].x2 && scanline >= WIN[1].y1 && scanline < WIN[1].y2;
			bool in_WinObj = WINOBJ.used && OBJ.visible && OBJ.win[x];

			if (in_Win0)
			{
				windowFlags.BG0 = WIN[0].show_bg[0];
				windowFlags.BG1 = WIN[0].show_bg[1];
				windowFlags.BG2 = WIN[0].show_bg[2];
				windowFlags.BG3 = WIN[0].show_bg[3];
				windowFlags.OBJ = WIN[0].show_obj;
				windowFlags.fx = WIN[0].color_special_effect;
			}
			else if (in_Win1)
			{
				windowFlags.BG0 = WIN[1].show_bg[0];
				windowFlags.BG1 = WIN[1].show_bg[1];
				windowFlags.BG2 = WIN[1].show_bg[2];
				windowFlags.BG3 = WIN[1].show_bg[3];
				windowFlags.OBJ = WIN[1].show_obj;
				windowFlags.fx = WIN[1].color_special_effect;
			}
			else if (in_WinObj)
			{
				windowFlags.BG0 = WINOBJ.show_bg[0];
				windowFlags.BG1 = WINOBJ.show_bg[1];
				windowFlags.BG2 = WINOBJ.show_bg[2];
				windowFlags.BG3 = WINOBJ.show_bg[3];
				windowFlags.OBJ = WINOBJ.show_obj;
				windowFlags.fx = WINOBJ.color_special_effect;
			}
			else
			{
				windowFlags.BG0 = WINOUT.show_bg[0];
				windowFlags.BG1 = WINOUT.show_bg[1];
				windowFlags.BG2 = WINOUT.show_bg[2];
				windowFlags.BG3 = WINOUT.show_bg[3];
				windowFlags.OBJ = WINOUT.show_obj;
				windowFlags.fx = WINOUT.color_special_effect;
			}
		}
		// ******************************

		uint16_t rgb555 = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
		uint16_t rgb555_B = rgb555;
		bool BLDCNT_enabled = IO_BLDCNT_L & 0x20;
		uint8_t BLDCNT_type = IO_BLDCNT_L >> 6 & 3;
		uint8_t BLDCNT_secondTarget = IO_BLDCNT_H & 0x3F;
		int topPriority = 0;
		int bottomPriority = 0;
		switch (BLDCNT_secondTarget)
		{
			case 0x01:
				rgb555_B = BG[0].buffer[pixelPos];
				bottomPriority = BG[0].priority;
				break;
			case 0x02:
				rgb555_B = BG[1].buffer[pixelPos];
				bottomPriority = BG[1].priority;
				break;
			case 0x04:
				rgb555_B = BG[2].buffer[pixelPos];
				bottomPriority = BG[2].priority;
				break;
			case 0x08:
				rgb555_B = BG[3].buffer[pixelPos];
				bottomPriority = BG[3].priority;
				break;
			case 0x10:
				rgb555_B = OBJ.buffer[pixelPos];
				bottomPriority = OBJ.attr[OBJ.displayed[x]].priority;
				break;
		}

		// ******************************
		// Circle through each layer by priority
		// ******************************
		struct
		{
			bool BG0;
			bool BG1;
			bool BG2;
			bool BG3;
			bool OBJ;
		} priorityAttr;

		for (int p = 0; p < 4; p++)
		{
			topPriority = p;
			priorityAttr.BG0 = BG[0].priority == p;
			priorityAttr.BG1 = BG[1].priority == p;
			priorityAttr.BG2 = BG[2].priority == p;
			priorityAttr.BG3 = BG[3].priority == p;
			priorityAttr.OBJ = /*priorityAttr.BG3 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[3].priority
							 : priorityAttr.BG2 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[2].priority
							 : priorityAttr.BG1 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[1].priority
							 : priorityAttr.BG0 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[0].priority
							 : */OBJ.attr[OBJ.displayed[x]].priority == p;

			if (priorityAttr.OBJ && windowFlags.OBJ && !(OBJ.buffer[pixelPos] & 0x8000))
			{
				rgb555 = OBJ.buffer[pixelPos];
				BLDCNT_enabled = IO_BLDCNT_L & 0x10;
				break;
			}
			else if (priorityAttr.BG0 && windowFlags.BG0 && !(BG[0].buffer[pixelPos] & 0x8000))
			{
				rgb555 = BG[0].buffer[pixelPos];
				BLDCNT_enabled = IO_BLDCNT_L & 0x01;
				break;
			}
			else if (priorityAttr.BG1 && windowFlags.BG1 && !(BG[1].buffer[pixelPos] & 0x8000))
			{
				rgb555 = BG[1].buffer[pixelPos];
				BLDCNT_enabled = IO_BLDCNT_L & 0x02;
				break;
			}
			else if (priorityAttr.BG2 && windowFlags.BG2 && !(BG[2].buffer[pixelPos] & 0x8000))
			{
				rgb555 = BG[2].buffer[pixelPos];
				BLDCNT_enabled = IO_BLDCNT_L & 0x04;
				break;
			}
			else if (priorityAttr.BG3 && windowFlags.BG3 && !(BG[3].buffer[pixelPos] & 0x8000))
			{
				rgb555 = BG[3].buffer[pixelPos];
				BLDCNT_enabled = IO_BLDCNT_L & 0x08;
				break;
			}
		}
		// ******************************

		// Convert to RGB888
		uint8_t r = (rgb555 & 0x1F);
		uint8_t g = (rgb555 >> 5 & 0x1F);
		uint8_t b = (rgb555 >> 10 & 0x1F);

		if (windowFlags.fx && BLDCNT_enabled && bottomPriority < topPriority)
		{
			switch (BLDCNT_type)
			{
				case 1: // Alpha Blend
				{
					uint8_t EVA = IO_BLDALPHA_L & 0x1F;
					uint8_t EVB = IO_BLDALPHA_H & 0x1F;
					uint8_t rB = (rgb555_B & 0x1F);
					uint8_t gB = (rgb555_B >> 5 & 0x1F);
					uint8_t bB = (rgb555_B >> 10 & 0x1F);
					r = std::min(31, (EVA*r + EVB*rB) >> 4);
					g = std::min(31, (EVA*g + EVB*gB) >> 4);
					b = std::min(31, (EVA*b + EVB*bB) >> 4);
					break;
				}

				case 2: // Brighten
				{
					uint8_t EVY = IO_BLDY & 0x1F;
					r = r + (((31-r) * EVY) >> 4);
					g = g + (((31-g) * EVY) >> 4);
					b = b + (((31-b) * EVY) >> 4);
					break;
				}

				case 3: // Darken
				{
					uint8_t EVY = IO_BLDY & 0x1F;
					r = r - ((r * EVY) >> 4);
					g = g - ((g * EVY) >> 4);
					b = b - ((b * EVY) >> 4);
					break;
				}
			}
		}

		WRITE_RGB
	}

	#undef WRITE_RGB
}

void Limeboy::AGB::PPU::hBlank_start()
{
	// If Forced Blank bit is unset, draw current scanline
	if (y_current < GBA_LCD_HEIGHT)
		draw_composite_scanline(y_current);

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

void Limeboy::AGB::PPU::hBlank_end()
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