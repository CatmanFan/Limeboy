#include "Limeboy/GBA.hpp"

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
	std::fill(buffer,buffer+GBA_LCD_WIDTH,0x8000);
	std::fill(win,win+240,false);
	std::fill(displayed,displayed+240,0);
	if (!visible)
		return;

	uint8_t mosaicX = (IO_MOSAIC_H & 0xF) + 1;
	uint8_t mosaicY = (IO_MOSAIC_H >> 4) + 1;

	// int cycleCost = (IO_DISPCNT_L & 0x20) ? 954 : 1210;
	for (uint8_t objReal = 0; objReal < 128; objReal++)
	{
		int Y;
		int dy;
		int16_t PA, PB, PC, PD;
		bool isAffine = false;
		uint8_t obj = ~objReal & 127;
		int adjY = attr[obj].mosaic && mosaicY > 1 ? scanline - (scanline % mosaicY) : scanline;

		switch (attr[obj].type)
		{
			case ObjAttr::ObjType::Hide:
				continue;

			default:
			case ObjAttr::ObjType::Default:
			{
				Y = attr[obj].v_flip ? (attr[obj].y + attr[obj].h - (adjY+1)) & 0xFF : (adjY - attr[obj].y) & 0xFF;
				if (Y >= attr[obj].h)
					continue;
				break;
			}

			case ObjAttr::ObjType::Affine:
			case ObjAttr::ObjType::AffineDouble:
			{
				int boxH = attr[obj].type == ObjAttr::ObjType::AffineDouble ? attr[obj].h : attr[obj].h >> 1;
				dy = ((adjY - attr[obj].y) & 0xFF) - boxH;
				if (dy <= ~boxH || dy >= boxH)
					continue;

				PA = AGB::bus.read16(0x07000006 + 32*attr[obj].matrixNum);
				PB = AGB::bus.read16(0x0700000E + 32*attr[obj].matrixNum);
				PC = AGB::bus.read16(0x07000016 + 32*attr[obj].matrixNum);
				PD = AGB::bus.read16(0x0700001E + 32*attr[obj].matrixNum);
				isAffine = true;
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

				int dx = (((attr[obj].mosaic && mosaicX > 1 ? X - (X % mosaicX) : X) - attr[obj].x) & 0x1FF) - boxW;
				if (dx <= ~boxW || dx >= boxW)
					continue;

				X_target = X;
				X_tile = (((PA * dx + PB * dy) / 256) + attr[obj].w / 2) & 0x1FF;
				Y = (((PC * dx + PD * dy) / 256) + attr[obj].h / 2) & 0xFF;

				if (X_tile >= attr[obj].w || Y >= attr[obj].h)
					continue;
			}
			else
			{
				X_tile = attr[obj].mosaic && mosaicX > 1 ? X - (X % mosaicX) : X;
				X_target = attr[obj].h_flip ? (attr[obj].x + attr[obj].w - (X+1)) & 0x1FF : (attr[obj].x + X) & 0x1FF;

				if (X_target < 0 || X_target >= GBA_LCD_WIDTH)
					continue;
			}

			if (displayed[X_target] > 0 && attr[obj].priority > attr[displayed[X_target]].priority)
				continue;

			// Extract the tile number starting from tile #1
			int selectedTile;
			bool is_1D = IO_DISPCNT_L & 0x40;
			int tX = X_tile >> 3;
			int tY = Y >> 3;
			int pX = X_tile & 7;
			int pY = Y & 7;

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
					buffer[X_target] = (AGB::bus.PalRAM[0x200+pxlColorIndex+1] << 8) | AGB::bus.PalRAM[0x200+pxlColorIndex];
				} else {
					pxlColor <<= 1;
					buffer[X_target] = (AGB::bus.PalRAM[0x200+pxlColor+1] << 8) | AGB::bus.PalRAM[0x200+pxlColor];
				}

				buffer[X_target] &= ~0x8000;
				displayed[X_target] = obj;
				// cycleCost--;
			}
			// if (cycleCost <= 0) break;
		}
		// if (cycleCost <= 0) break;
	}
}

void Limeboy::AGB::PPU::BG::draw_scanline(int scanline)
{
	std::fill(buffer,buffer+GBA_LCD_WIDTH,0x8000);
	if (!visible)
		return;

	uint8_t mosaicX = (IO_MOSAIC_L & 0xF) + 1;
	uint8_t mosaicY = (IO_MOSAIC_L >> 4) + 1;
	if (mosaic && mosaicY > 1)
		scanline = scanline - (scanline % mosaicY);

	const uint8_t bgMode = IO_DISPCNT_L & 0b111;
	switch (bgMode)
	{
		case 0:
		case 1:
		case 2:
		{
			if (has_affine)
			{
				for (int sx = 0; sx < GBA_LCD_WIDTH; sx++)
				{
					int x = mosaic ? sx - (sx % (IO_MOSAIC_L & 0xF)) : sx;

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

					if (pxlColor == 0)
						continue;

					// Finally extract the color itself from palette RAM
					buffer[sx] = (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];
					buffer[sx] &= ~0x8000;
				}
			}
			else
			{
				int tilemap_y = (scanline + offset_y) & (map_h-1);
				uint8_t tile_y = tilemap_y & 7;
				tilemap_y /= 8;

				for (int sx = 0; sx < GBA_LCD_WIDTH; sx++)
				{
					int x = mosaic && mosaicX > 1 ? sx - (sx % mosaicX) : sx;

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
						buffer[sx] = (AGB::bus.PalRAM[pxlColorIndex*2+1] << 8) | AGB::bus.PalRAM[pxlColorIndex*2];
					}
					else
						buffer[sx] = (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

					buffer[sx] &= ~0x8000;
				}
			}
			break;
		}

		case 3:
			for (int sx = 0; sx < GBA_LCD_WIDTH; sx++)
			{
				int x = mosaic && mosaicX > 1 ? sx - (sx % mosaicX) : sx;

				uint32_t pixelIndex = (scanline*GBA_LCD_WIDTH+x) << 1;
				buffer[sx] = (AGB::bus.VRAM[pixelIndex+1] << 8) | AGB::bus.VRAM[pixelIndex];
			}
			break;

		case 4:
		case 5:
		{
			const bool isFrame1 = IO_DISPCNT_L & 0x10;
			for (int sx = 0; sx < GBA_LCD_WIDTH; sx++)
			{
				int x = mosaic && mosaicX > 1 ? sx - (sx % mosaicX) : sx;

				uint8_t pxlColor = AGB::bus.VRAM[(isFrame1 ? 0xA000 : 0x000) + (scanline*GBA_LCD_WIDTH+x)];
				buffer[sx] |= (AGB::bus.PalRAM[pxlColor*2+1] << 8) | AGB::bus.PalRAM[pxlColor*2];

				if (pxlColor > 0)
					buffer[sx] &= ~0x8000;
			}
			break;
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
						lcd[scanline*GBA_LCD_WIDTH+x] = (r << 24) | (g << 16) | (b << 8) | 0xFF;

	BG[0].draw_scanline(scanline);
	BG[1].draw_scanline(scanline);
	BG[2].draw_scanline(scanline);
	BG[3].draw_scanline(scanline);
	OBJ.draw_scanline(scanline);

	uint8_t BLDCNT_type;
	uint8_t BLDCNT_firstTarget = IO_BLDCNT_L & 0b111111;
	uint8_t BLDCNT_secondTarget = IO_BLDCNT_H & 0b111111;

	uint8_t priorities[5] =
	{
		OBJ.attr[OBJ.displayed[0]].priority,
		BG[0].priority,
		BG[1].priority,
		BG[2].priority,
		BG[3].priority
	};

	for (int x = 0; x < GBA_LCD_WIDTH; x++)
	{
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
		bool windowFlags[5] = { true, true, true, true };
		bool windowFlags_fx = true;
		priorities[0] = OBJ.attr[OBJ.displayed[x]].priority;
		uint16_t *layers[5] =
		{
			&OBJ.buffer[x],
			&BG[0].buffer[x],
			&BG[1].buffer[x],
			&BG[2].buffer[x],
			&BG[3].buffer[x]
		};

		if (WIN[0].used || WIN[1].used || WINOBJ.used)
		{
			bool in_Win0 = x >= WIN[0].x1 && x < WIN[0].x2 && scanline >= WIN[0].y1 && scanline < WIN[0].y2;
			bool in_Win1 = x >= WIN[1].x1 && x < WIN[1].x2 && scanline >= WIN[1].y1 && scanline < WIN[1].y2;

			windowFlags[0] = WINOUT.show_obj;
			windowFlags[1] = WINOUT.show_bg[0];
			windowFlags[2] = WINOUT.show_bg[1];
			windowFlags[3] = WINOUT.show_bg[2];
			windowFlags[4] = WINOUT.show_bg[3];
			windowFlags_fx = WINOUT.color_special_effect;

			if (WINOBJ.used && OBJ.win[x])
			{
				windowFlags[0] = WINOBJ.show_obj;
				windowFlags[1] = WINOBJ.show_bg[0];
				windowFlags[2] = WINOBJ.show_bg[1];
				windowFlags[3] = WINOBJ.show_bg[2];
				windowFlags[4] = WINOBJ.show_bg[3];
				windowFlags_fx = WINOBJ.color_special_effect;
			}
			if (WIN[1].used && in_Win1)
			{
				windowFlags[0] = WIN[1].show_obj;
				windowFlags[1] = WIN[1].show_bg[0];
				windowFlags[2] = WIN[1].show_bg[1];
				windowFlags[3] = WIN[1].show_bg[2];
				windowFlags[4] = WIN[1].show_bg[3];
				windowFlags_fx = WIN[1].color_special_effect;
			}
			if (WIN[0].used && in_Win0)
			{
				windowFlags[0] = WIN[0].show_obj;
				windowFlags[1] = WIN[0].show_bg[0];
				windowFlags[2] = WIN[0].show_bg[1];
				windowFlags[3] = WIN[0].show_bg[2];
				windowFlags[4] = WIN[0].show_bg[3];
				windowFlags_fx = WIN[0].color_special_effect;
			}
		}
		// ******************************

		uint16_t rgb555 = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
		uint16_t rgb555_B = rgb555;
		BLDCNT_type = IO_BLDCNT_L >> 6 & 3;
		bool BLDCNT_needsBlending = true;
		bool hasSemiTransparentObj = false;
		uint8_t firstLayer = 5;
		uint8_t secondLayer = 5;

		// ******************************
		// Circle through each layer by priority
		// ******************************
		for (int p = 4; p >= 0; p--)
		{
			for (int layer = 4; layer >= 0; layer--)
			{
				if (priorities[layer] == p && windowFlags[layer] && !(*layers[layer] & 0x8000))
				{
					secondLayer = firstLayer;
					firstLayer = layer == 0 ? 4 : layer-1;

					if (layer == 0 && OBJ.attr[OBJ.displayed[x]].visibility == OBJ::ObjAttr::ObjMode::SemiTransparent)
						hasSemiTransparentObj = true;

					rgb555_B = rgb555;
					rgb555 = *layers[layer];
				}
			}
		}

		if (BLDCNT_type == 1)
			BLDCNT_needsBlending = (BLDCNT_secondTarget & (1 << secondLayer));
		else if (hasSemiTransparentObj)
		{
			BLDCNT_type = 1;
			BLDCNT_needsBlending = (BLDCNT_secondTarget & (1 << secondLayer));
		}

		// ******************************

		// Convert to RGB888
		uint8_t r = (rgb555 & 0x1F);
		uint8_t g = (rgb555 >> 5 & 0x1F);
		uint8_t b = (rgb555 >> 10 & 0x1F);

		if (windowFlags_fx && BLDCNT_needsBlending && (BLDCNT_firstTarget & (1 << firstLayer)))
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

void Limeboy::AGB::PPU::reset()
{
	std::fill(lcd, lcd+(240*160), 0x000000FF);
	std::fill(OBJ.buffer,OBJ.buffer+240,0x8000);

	cycle = 0;
	LY = 0;

	BG[0] = {0};
	BG[1] = {0};
	BG[2] = {0};
	BG[3] = {0};

	// Default size
	BG[0].map_w = BG[0].map_h = 256;
	BG[1].map_w = BG[1].map_h = 256;
	BG[2].map_w = BG[2].map_h = 256;
	BG[3].map_w = BG[3].map_h = 256;
}

void Limeboy::AGB::PPU::hblank_start()
{
	// draw current scanline
	if (LY < GBA_LCD_HEIGHT && AGB::draw_frame)
		draw_composite_scanline(LY);

	// vcounter register updates, hblank bit cleared, vblank bit updated (actually triggered on cycle 0)
	IO_VCOUNT = LY = LY + 1;
	IO_DISPSTAT &= ~0b000'010;

	if (LY == 160)
	{
		IO_DISPSTAT |= 0b000'001;

		// vblank IRQ trigger (actually triggered on cycle 1)
		if (IO_DISPSTAT & 0b001'000) AGB::bus.IO[0x202] |= 0x01;

		// vblank DMA (actually triggered on cycle 2)
		if (AGB::bus.DMA[0].timing_mode == 1) AGB::bus.dma_call(0);
		if (AGB::bus.DMA[1].timing_mode == 1) AGB::bus.dma_call(1);
		if (AGB::bus.DMA[2].timing_mode == 1) AGB::bus.dma_call(2);
		if (AGB::bus.DMA[3].timing_mode == 1) AGB::bus.dma_call(3);
	}
	else if (LY == 228)
	{
		LY = 0;
		IO_DISPSTAT &= ~0b000'001;
	}

	// vcounter bit updated (actually triggered on cycle 1)
	if (LY == IO_DISPSTAT_LYC)
	{
		IO_DISPSTAT |= 0b000'100;

		// vcounter IRQ trigger (actually triggered on cycle 2)
		if (IO_DISPSTAT & 0b100'000) AGB::bus.IO[0x202] |= 0x04;
	}
	else
		IO_DISPSTAT &= ~0b000'100;
}

void Limeboy::AGB::PPU::hblank_end()
{
	// hblank bit set (actually triggered on cycle 1007)
	IO_DISPSTAT |= 0b000'010;

	// hblank IRQ trigger (actually triggered on cycle 1008)
	if (IO_DISPSTAT & 0b010'000) AGB::bus.IO[0x202] |= 0x02;

	// hblank DMA (actually triggered on cycle 1009)
	if (AGB::bus.DMA[0].timing_mode == 2) AGB::bus.dma_call(0);
	if (AGB::bus.DMA[1].timing_mode == 2) AGB::bus.dma_call(1);
	if (AGB::bus.DMA[2].timing_mode == 2) AGB::bus.dma_call(2);
	if (AGB::bus.DMA[3].timing_mode == 2 || (LY >= 2 && LY < 162 && AGB::bus.DMA[3].timing_mode == 3))
		AGB::bus.dma_call(3);
}

void Limeboy::AGB::PPU::step()
{
	cycle++;

	if (cycle == 1232)
	{
		cycle = 0;
		hblank_start();
	}

	else if (cycle == 1008)
	{
		hblank_end();
	}
}