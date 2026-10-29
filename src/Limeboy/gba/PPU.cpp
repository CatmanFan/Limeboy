#include "Limeboy/GBA.hpp"
using namespace Limeboy;

#define IO_DISPCNT 0x04000000
#define IO_DISPSTAT 0x04000004
#define IO_VCOUNT 0x04000006

void Limeboy::AGB::PPU::step()
{
	// Check if current X and Y coordinates are within drawing area
	if (x_current < 960 && !(x_current & 0b11) && y_current < 160)
	{
		uint16_t DISPCNT = AGB::bus.read16(IO_DISPCNT, false);
		const int pos = y_current*240 + x_current/4;
		// lcd[pos] = 0x000000FF;
		lcd[pos] = 0xFFFFFFFF;
		// For funsies!: As a debug, draw EBU testcard if LCD is off
		/*lcd[pos] = x_current >= 840 ? 0x000000FF
				 : x_current >= 720 ? 0x0000C0FF
				 : x_current >= 600 ? 0xC00000FF
				 : x_current >= 480 ? 0xC000C0FF
				 : x_current >= 360 ? 0x00C000FF
				 : x_current >= 240 ? 0x00C0C0FF
				 : x_current >= 120 ? 0xC0C000FF
				 : 0xFFFFFFFF;*/

		if (DISPCNT & 0x80) // Forced Blank bit
			goto update_DISPSTAT;

		// *****************
		// BG
		// *****************
		switch (DISPCNT & 0b111)
		{
			default:
				break;

			case 3:
			case 4:
			case 5:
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