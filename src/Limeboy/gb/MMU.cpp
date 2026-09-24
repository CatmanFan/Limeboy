#include "Limeboy/GB.hpp"

// Hardware Registers
#define LCDC		DMG::mmu.memory[0xFF40]
#define STAT		DMG::mmu.memory[0xFF41]

using namespace Limeboy;

uint8_t DMG::MMU::read8(uint16_t addr)
{
	switch (addr)
	{
		case 0xFF00:
			switch (memory[addr] & 0b00110000)
			{
				default:
					return (memory[addr] & 0xF0) |  0x0F;
				case 0x10: // SsBA
					return 0x30 | (!DMG::b_start << 3) | (!DMG::b_select << 2) | (!DMG::b_b << 1) | !DMG::b_a;
				case 0x20: // D-Pad
					return 0x20 | (!DMG::b_down << 3) | (!DMG::b_up << 2) | (!DMG::b_left << 1) | !DMG::b_right;
				case 0x00: // SsBA + D-Pad
					return (!(DMG::b_start || DMG::b_down) << 3) | (!(DMG::b_select || DMG::b_up) << 2) | (!(DMG::b_b || DMG::b_left) << 1) | !(DMG::b_a || DMG::b_right);
			}
			break;

		case 0xFF41:
			return ((LCDC & 0x80) ? (memory[addr] & 0b01111000) : (memory[addr] & 0b01111111)) | 0b10000000;

		default:
			// Access denied if VRAM/OAM is being accessed by PPU
			if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3) return 0xFF;
			if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2) return 0xFF;

			switch (memory[0x0147])
			{
				default:
				case 0x00: // No MBC
					return memory[addr];

				case 0x01: // MBC1
				case 0x02: // MBC1+RAM
				case 0x03: // MBC1+RAM+Battery
					// Block RAM reading if disabled
					// if (addr >= 0xA000 && addr <= 0xBFFF && !mbc1.ram_enable)
						// return 0xFF;

					return memory[addr];
			}
			break;
	}
}

void DMG::MMU::write8(uint16_t addr, uint8_t value)
{
	switch (addr)
	{
		case 0xFF01:
			memory[addr] = value;
			if (memory[0xFF02] == 0x81)
			{
				// char c = memory[addr];
				// printf("%c", c);
				memory[0xFF02] = 0x0;
			}
			break;

		case 0xFF40:
			// printf("LCDC write %02X\n", value);
			memory[addr] = value;
			if (!(value & 0b00100000)) DMG::ppu.y_condition = false;
			break;

		case 0xFF04:
		case 0xFF44:
			memory[addr] = 0;
			break;

		case 0xFF46: // Bare emulation of OAM DMA
			memory[addr] = value;
			memcpy(&memory[0xFE00], &memory[value << 8], 0x9F);
			break;

		default:
			// Access denied if VRAM/OAM is being accessed by PPU
			if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3) return;
			if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2) return;

			switch (memory[0x0147])
			{
				default:
				case 0x00: // No MBC
					if (addr >= 0x8000) memory[addr] = value;
					break;

				case 0x01: // MBC1
				case 0x02: // MBC1+RAM
				case 0x03: // MBC1+RAM+Battery
					const uint8_t orig_rom_bank = mbc1.rom_bank_num;

					// RAM Enable register
					if (addr >= 0x0000 && addr <= 0x1FFF)
						mbc1.ram_enable = value & 0x0A;

					// ROM Bank Number register
					else if (addr >= 0x2000 && addr <= 0x3FFF)
						mbc1.rom_bank_num = value & 0x1F;

					else if (addr >= 0x4000 && addr <= 0x5FFF)
					{
						// Upper Bits of ROM Bank register
						if (mbc1.banking_mode == 0)	{
							mbc1.rom_bank_num &= 0x1F;
							mbc1.rom_bank_num |= (value & 0b11) << 5;
						}

						// RAM Bank register
						else mbc1.ram_bank_num = value & 0b11;
					}

					// Banking Mode Select register
					else if (addr >= 0x6000 && addr <= 0x7FFF)
						mbc1.banking_mode = value & 1;

					// Block RAM writing if disabled
					// else if (addr >= 0xA000 && addr <= 0xBFFF && !mbc1.ram_enable)
						// return;

					else
						memory[addr] = value;

					// Switch ROM bank in ifstream
					if (mbc1.rom_bank_num == 0) mbc1.rom_bank_num = 1;
					if (rom.is_open() && orig_rom_bank != mbc1.rom_bank_num)
					{
						// printf("[MBC1] ROM bank: %02X\n", mbc1.rom_bank_num);
						mmu.rom.seekg(0x4000*mbc1.rom_bank_num, std::ios::beg);
						mmu.rom.read((char*)&mmu.memory[0x4000], 0x4000);
					}
					break;
			}
			break;
	}
}