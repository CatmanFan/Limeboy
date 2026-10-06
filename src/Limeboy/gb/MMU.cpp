#include "Limeboy/GB.hpp"

// Hardware Registers
#define LCDC		DMG::mmu.memory[0xFF40]
#define STAT		DMG::mmu.memory[0xFF41]
#define JOYP		DMG::mmu.memory[0xFF00]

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
			if (LCDC & 0x80)
			{
				if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3) return 0xFF;
				if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2) return 0xFF;
			}

			switch (memory[0x0147])
			{
				default:
				case 0x00: // No MBC
					return memory[addr];

				case 0x01: // MBC1
				case 0x02: // MBC1+RAM
				case 0x03: // MBC1+RAM+Battery
					if (addr >= 0xA000 && addr <= 0xBFFF)
					{
						if (!mbc1.ram_enable) return 0xFF;
						else if (mbc1.banking_mode == 1 && mmu.rom.is_open())
						{
							char byte;
							mmu.rom.seekg(((mbc1.ram_bank_num & 0b11) << 12) | (addr & 0x3FFF), std::ios::beg);
							mmu.rom.get(byte);
							return byte;
						}
					}

					if (addr >= 0x4000 && addr <= 0x7FFF && rom.is_open())
					{
						if ((mbc1.rom_bank_num & 0b11111) == 0) mbc1.rom_bank_num |= 1;

						// printf("[MBC1] ROM bank: %02X\n", mbc1.rom_bank_num);
						char byte;
						mmu.rom.seekg(0x4000*mbc1.rom_bank_num + (addr & 0x3FFF), std::ios::beg);
						mmu.rom.get(byte);
						return byte;
					}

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

		case 0xFF04: // Timer DIV
			memory[addr] = 0;
			break;

		case 0xFF46: // Bare emulation of OAM DMA
			memory[addr] = value;
			memcpy(&memory[0xFE00], &memory[value << 8], 0x9F);
			break;

		default:
			if (LCDC & 0x80)
			{
				// Block writing to VRAM if it is being accessed by the PPU
				// (This affects static block visibility in Tetris due to using BG/Window)
				// if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3) return;

				// Block writing to OAM if it is being accessed by the PPU
				if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2) return;
			}

			switch (memory[0x0147])
			{
				default:
				case 0x00: // No MBC
					if (addr >= 0x8000) memory[addr] = value;
					break;

				case 0x01: // MBC1
				case 0x02: // MBC1+RAM
				case 0x03: // MBC1+RAM+Battery
					// RAM Enable register
					if (addr >= 0x0000 && addr <= 0x1FFF)
						mbc1.ram_enable = value & 0x0A;

					// ROM Bank Number register
					else if (addr >= 0x2000 && addr <= 0x3FFF)
						mbc1.rom_bank_num = value & 0b11111;

					else if (addr >= 0x4000 && addr <= 0x5FFF)
					{
						// Upper Bits of ROM Bank register (1 MiB or larger ROM)
						if (memory[0x0148] >= 0x05) {
							mbc1.rom_bank_num &= 0b11111;
							mbc1.rom_bank_num |= (value & 0b1100000);
						}

						// RAM Bank register (32 KiB RAM)
						else if (memory[0x0149] == 0x03)
							mbc1.ram_bank_num = value & 0b11;
					}

					// Banking Mode Select register
					else if (addr >= 0x6000 && addr <= 0x7FFF)
						mbc1.banking_mode = value & 1;

					// Block RAM writing if disabled
					else if (!(addr >= 0xA000 && addr <= 0xBFFF && !mbc1.ram_enable))
						memory[addr] = value;
					break;
			}
			break;
	}
}