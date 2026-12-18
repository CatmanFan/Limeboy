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

	// int cycleCost = (IO_DISPCNT_L & 0x20) ? 954 : 1210;
	for (uint8_t objReal = 0; objReal < 128; objReal++)
	{
		int Y;
		int dy;
		int16_t PA, PB, PC, PD;
		bool isAffine = false;
		uint8_t obj = ~objReal & 127;

		switch (attr[obj].type)
		{
			case ObjAttr::ObjType::Hide:
				continue;

			default:
			case ObjAttr::ObjType::Default:
			{
				Y = attr[obj].v_flip ? (attr[obj].y + attr[obj].h - (scanline+1)) & 0xFF : (scanline - attr[obj].y) & 0xFF;
				if (Y >= attr[obj].h)
					continue;
				break;
			}

			case ObjAttr::ObjType::Affine:
			case ObjAttr::ObjType::AffineDouble:
			{
				isAffine = true;

				int boxH = attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].h : attr[obj].h >> 1;

				dy = ((scanline - attr[obj].y) & 0xFF) - boxH;
				if (dy <= ~boxH || dy >= boxH) continue;

				PA = AGB::bus.read16(0x07000006 + 32*attr[obj].matrixNum);
				PB = AGB::bus.read16(0x0700000E + 32*attr[obj].matrixNum);
				PC = AGB::bus.read16(0x07000016 + 32*attr[obj].matrixNum);
				PD = AGB::bus.read16(0x0700001E + 32*attr[obj].matrixNum);
				break;
			}
		}

		for (int X = 0; X < (isAffine ? GBA_LCD_WIDTH : attr[obj].w); X++)
		{
			int X_target; // The scanline X-coordinate
			uint16_t X_tile;

			if (isAffine)
			{
				int boxW = attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].w : attr[obj].w >> 1;

				int dx = ((X - attr[obj].x) & 0x1FF) - boxW;
				if (dx <= ~boxW || dx >= boxW) continue;

				X_target = X;
				X_tile = (((PA * dx + PB * dy) / 256) + attr[obj].w / 2) & 0x1FF;
				Y = (((PC * dx + PD * dy) / 256) + attr[obj].h / 2) & 0xFF;

				if (X_tile >= attr[obj].w)
					continue;
				if (Y >= attr[obj].h)
					continue;
			}
			else
			{
				X_tile = X;
				X_target = attr[obj].h_flip ? (attr[obj].x + attr[obj].w - (X+1)) & 0x1FF : (attr[obj].x + X) & 0x1FF;

				if (X_target < 0 || X_target >= GBA_LCD_WIDTH)
					continue;
			}

			if (displayed[X_target] > 0 && attr[obj].priority > attr[displayed[X_target]].priority)
				continue;

			// Extract the tile number starting from tile #1
			uint16_t selectedTile;
			bool is_1D = IO_DISPCNT_L & 0x40;
			uint8_t tX = X_tile >> 3;
			uint8_t tY = Y >> 3;
			uint8_t pX = X_tile & 7;
			uint8_t pY = Y & 7;

			if (is_1D)
				selectedTile = attr[obj].tileNum + (attr[obj].is_8bpp ? tY * 2 : tY) * (attr[obj].w / 8) + (attr[obj].is_8bpp ? tX * 2 : tX);
			else
				selectedTile = attr[obj].tileNum + 32 * tY + (attr[obj].is_8bpp ? tX * 2 : tX);

			// Extract the palette number from the tile byte
			uint32_t tileAddr = 0x10000 + 32*selectedTile;
			int pxlColor;
			if (attr[obj].is_8bpp)
				pxlColor = AGB::bus.VRAM[tileAddr + pY*8 + pX];
			else
				pxlColor = (AGB::bus.VRAM[tileAddr + pY*4 + pX/2] >> ((pX & 1) ? 4 : 0)) & 0xF;

			if (pxlColor == 0)
				continue;

			// Finally extract the color itself from palette RAM
			if (attr[obj].visibility == ObjAttr::ObjMode::OBJWindow)
				win[X_target] = true;
			else
			{
				if (!attr[obj].is_8bpp) {
					int pxlColorIndex = (16 * attr[obj].palBank) + pxlColor;
					pxlColorIndex <<= 1;
					buffer[pos+X_target] = (AGB::bus.PalRAM[0x200+pxlColorIndex+1] << 8) | AGB::bus.PalRAM[0x200+pxlColorIndex];
				} else {
					pxlColor <<= 1;
					buffer[pos+X_target] = (AGB::bus.PalRAM[0x200+pxlColor+1] << 8) | AGB::bus.PalRAM[0x200+pxlColor];
				}

				buffer[pos+X_target] &= ~0x8000;
				displayed[X_target] = obj;
				// cycleCost--;
			}
			// if (cycleCost <= 0) break;
		}
		// if (cycleCost <= 0) break;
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
		case 0:
		case 1:
		case 2:
		{
			if (has_affine)
			{
				/*for (int x = 0; x < GBA_LCD_WIDTH; x++)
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
				}*/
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
					int pxlColor;
					if (is_8bpp)
						pxlColor = AGB::bus.VRAM[tileAddr + tile_yAdj*8 + tile_x];
					else
						pxlColor = AGB::bus.VRAM[tileAddr + tile_yAdj*4 + tile_x/2] >> ((tile_x & 1) ? 4 : 0) & 0xF;

					if (pxlColor == 0)
						continue;

					// Finally extract the color itself from palette RAM
					if (!is_8bpp)
					{
						int pxlColorIndex = (16 * mapEntry.palBank + pxlColor);
						buffer[pos+x] = (AGB::bus.PalRAM[pxlColorIndex*2+1] << 8) | AGB::bus.PalRAM[pxlColorIndex*2];
					}
					else
						buffer[pos+x] = (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

					buffer[pos+x] &= ~0x8000;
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

		if (mosaicX > 0 && mosaicY > 0)
		{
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
}

void Limeboy::AGB::PPU::draw_composite_scanline(int scanline)
{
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

	uint8_t BLDCNT_type;
	uint8_t BLDCNT_firstTarget = IO_BLDCNT_L & 0b111111;
	uint8_t BLDCNT_secondTarget = IO_BLDCNT_H & 0b111111;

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
		bool windowFlags_BG0 = true;
		bool windowFlags_BG1 = true;
		bool windowFlags_BG2 = true;
		bool windowFlags_BG3 = true;
		bool windowFlags_OBJ = true;
		bool windowFlags_fx = true;

		if (WIN[0].used || WIN[1].used || WINOBJ.used)
		{
			bool in_Win0 = WIN[0].used && x >= WIN[0].x1 && x < WIN[0].x2 && scanline >= WIN[0].y1 && scanline < WIN[0].y2;
			bool in_Win1 = WIN[1].used && x >= WIN[1].x1 && x < WIN[1].x2 && scanline >= WIN[1].y1 && scanline < WIN[1].y2;
			bool in_WinObj = WINOBJ.used && OBJ.visible && OBJ.win[x];

			if (in_Win0)
			{
				windowFlags_BG0 = WIN[0].show_bg[0];
				windowFlags_BG1 = WIN[0].show_bg[1];
				windowFlags_BG2 = WIN[0].show_bg[2];
				windowFlags_BG3 = WIN[0].show_bg[3];
				windowFlags_OBJ = WIN[0].show_obj;
				windowFlags_fx = WIN[0].color_special_effect;
			}
			else if (in_Win1)
			{
				windowFlags_BG0 = WIN[1].show_bg[0];
				windowFlags_BG1 = WIN[1].show_bg[1];
				windowFlags_BG2 = WIN[1].show_bg[2];
				windowFlags_BG3 = WIN[1].show_bg[3];
				windowFlags_OBJ = WIN[1].show_obj;
				windowFlags_fx = WIN[1].color_special_effect;
			}
			else if (in_WinObj)
			{
				windowFlags_BG0 = WINOBJ.show_bg[0];
				windowFlags_BG1 = WINOBJ.show_bg[1];
				windowFlags_BG2 = WINOBJ.show_bg[2];
				windowFlags_BG3 = WINOBJ.show_bg[3];
				windowFlags_OBJ = WINOBJ.show_obj;
				windowFlags_fx = WINOBJ.color_special_effect;
			}
			else
			{
				windowFlags_BG0 = WINOUT.show_bg[0];
				windowFlags_BG1 = WINOUT.show_bg[1];
				windowFlags_BG2 = WINOUT.show_bg[2];
				windowFlags_BG3 = WINOUT.show_bg[3];
				windowFlags_OBJ = WINOUT.show_obj;
				windowFlags_fx = WINOUT.color_special_effect;
			}
		}
		// ******************************

		uint16_t rgb555 = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
		uint16_t rgb555_B = rgb555;
		BLDCNT_type = IO_BLDCNT_L >> 6 & 3;
		bool BLDCNT_needsBlending = windowFlags_fx && BLDCNT_type > 1 && (BLDCNT_firstTarget & 0b100000);

		// ******************************
		// Circle through each layer by priority
		// ******************************
		for (int p = 0; p < 4; p++)
		{
			bool priorityAttr_BG0 = BG[0].priority == p;
			bool priorityAttr_BG1 = BG[1].priority == p;
			bool priorityAttr_BG2 = BG[2].priority == p;
			bool priorityAttr_BG3 = BG[3].priority == p;
			bool priorityAttr_OBJ = priorityAttr_BG3 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[3].priority
								  : priorityAttr_BG2 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[2].priority
								  : priorityAttr_BG1 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[1].priority
								  : priorityAttr_BG0 ? OBJ.attr[OBJ.displayed[x]].priority == p && p >= BG[0].priority
								  : OBJ.attr[OBJ.displayed[x]].priority == p;

			if (priorityAttr_OBJ && windowFlags_OBJ && !(OBJ.buffer[pixelPos] & 0x8000))
			{
				rgb555_B = rgb555 = OBJ.buffer[pixelPos];

				if (windowFlags_fx) {
					if (OBJ.attr[OBJ.displayed[x]].visibility == OBJ::ObjAttr::ObjMode::SemiTransparent)
					{
						if ((BLDCNT_secondTarget & 0b000001) && !(BG[0].buffer[pixelPos] & 0x8000))
						{
							rgb555_B = BG[0].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							BLDCNT_type = 1;
							break;
						}
						else if ((BLDCNT_secondTarget & 0b000010) && !(BG[1].buffer[pixelPos] & 0x8000))
						{
							rgb555_B = BG[1].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							BLDCNT_type = 1;
							break;
						}
						else if ((BLDCNT_secondTarget & 0b000100) && !(BG[2].buffer[pixelPos] & 0x8000))
						{
							rgb555_B = BG[2].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							BLDCNT_type = 1;
							break;
						}
						else if ((BLDCNT_secondTarget & 0b001000) && !(BG[3].buffer[pixelPos] & 0x8000))
						{
							rgb555_B = BG[3].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							BLDCNT_type = 1;
							break;
						}
						else if (BLDCNT_secondTarget & 0b100000)
						{
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
							BLDCNT_type = 1;
							break;
						}
					}

					if (BLDCNT_type == 1 && (BLDCNT_firstTarget & 0b010000))
					{
						BLDCNT_needsBlending = false;
						if ((BLDCNT_secondTarget & 0b000001) && !(BG[0].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[0].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b000010) && !(BG[1].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[1].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b000100) && !(BG[2].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[2].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b001000) && !(BG[3].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[3].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if (BLDCNT_secondTarget & 0b100000) {
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
							break;
						}
					}
					else
						BLDCNT_needsBlending = BLDCNT_firstTarget & 0b010000;
				}

				break;
			}
			else if (priorityAttr_BG0 && windowFlags_BG0 && !(BG[0].buffer[pixelPos] & 0x8000))
			{
				rgb555_B = rgb555 = BG[0].buffer[pixelPos];

				if (windowFlags_fx) {
					if (BLDCNT_type == 1 && (BLDCNT_firstTarget & 0b000001))
					{
						BLDCNT_needsBlending = false;
						if ((BLDCNT_secondTarget & 0b000010) && !(BG[1].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[1].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b000100) && !(BG[2].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[2].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b001000) && !(BG[3].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[3].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if (BLDCNT_secondTarget & 0b100000) {
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
							break;
						}
					}
					else
						BLDCNT_needsBlending = BLDCNT_firstTarget & 0b000001;
				}

				break;
			}
			else if (priorityAttr_BG1 && windowFlags_BG1 && !(BG[1].buffer[pixelPos] & 0x8000))
			{
				rgb555_B = rgb555 = BG[1].buffer[pixelPos];

				if (windowFlags_fx) {
					if (BLDCNT_type == 1 && (BLDCNT_firstTarget & 0b000010))
					{
						BLDCNT_needsBlending = false;
						if ((BLDCNT_secondTarget & 0b000100) && !(BG[2].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[2].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if ((BLDCNT_secondTarget & 0b001000) && !(BG[3].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[3].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if (BLDCNT_secondTarget & 0b100000) {
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
							break;
						}
					}
					else
						BLDCNT_needsBlending = BLDCNT_firstTarget & 0b000010;
				}

				break;
			}
			else if (priorityAttr_BG2 && windowFlags_BG2 && !(BG[2].buffer[pixelPos] & 0x8000))
			{
				rgb555_B = rgb555 = BG[2].buffer[pixelPos];

				if (windowFlags_fx) {
					if (BLDCNT_type == 1 && (BLDCNT_firstTarget & 0b000100))
					{
						BLDCNT_needsBlending = false;
						if ((BLDCNT_secondTarget & 0b001000) && !(BG[3].buffer[pixelPos] & 0x8000)) {
							rgb555_B = BG[3].buffer[pixelPos];
							BLDCNT_needsBlending = true;
							break;
						}
						if (BLDCNT_secondTarget & 0b100000) {
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
							break;
						}
					}
					else
						BLDCNT_needsBlending = BLDCNT_firstTarget & 0b000100;
				}

				break;
			}
			else if (priorityAttr_BG3 && windowFlags_BG3 && !(BG[3].buffer[pixelPos] & 0x8000))
			{
				rgb555_B = rgb555 = BG[3].buffer[pixelPos];

				if (windowFlags_fx) {
					if (BLDCNT_type == 1 && (BLDCNT_firstTarget & 0b001000))
					{
						if (BLDCNT_secondTarget & 0b100000) {
							rgb555_B = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							BLDCNT_needsBlending = true;
						} else
							BLDCNT_needsBlending = false;
					}
					else
						BLDCNT_needsBlending = BLDCNT_firstTarget & 0b001000;
				}

				break;
			}

			#undef RGB_APPLY
		}

		// ******************************

		// Convert to RGB888
		uint8_t r = (rgb555 & 0x1F);
		uint8_t g = (rgb555 >> 5 & 0x1F);
		uint8_t b = (rgb555 >> 10 & 0x1F);

		if (BLDCNT_needsBlending)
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
	if (y_current < GBA_LCD_HEIGHT && AGB::draw_frame)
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
	{
		y_current = 0;
		frame_ready = true;
	}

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