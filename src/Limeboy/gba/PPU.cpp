#include "Limeboy/GBA.hpp"
using namespace Limeboy;

void Limeboy::AGB::PPU::step()
{
	// Update PPU, assume Mode4
	uint8_t DISPCNT = AGB::bus.IO[0];
	switch (DISPCNT & 0b111)
	{
		default:
			break;

		case 3:
		case 4:
		{
			uint16_t color = 0;
			for (int y = 0; y < 160; y++)
			{
				for (int x = 0; x < 240; x++)
				{
					if ((DISPCNT & 0b111) == 4) {
						uint8_t palette_index = AGB::bus.VRAM[((DISPCNT & 0x10) ? 0xA000 : 0x000) + (y*240+x)];
						color = (AGB::bus.PalRAM[palette_index+1] << 8) | AGB::bus.PalRAM[palette_index];
					} else {
						color = (AGB::bus.VRAM[(y*240+x)*2+1] << 8) | AGB::bus.VRAM[(y*240+x)*2];
					}
					uint8_t r = ((color & 0b11111) * 255) / 31;
					uint8_t g = ((color >> 5 & 0b11111) * 255) / 31;
					uint8_t b = ((color >> 10 & 0b11111) * 255) / 31;
					lcd[(y*240+x)] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
				}
			}
			break;
		}
	}
}