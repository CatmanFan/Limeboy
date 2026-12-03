#include "Limeboy/GB.hpp"

// Hardware Registers
#define LCDC		DMG::mmu.memory[0xFF40]
#define STAT		DMG::mmu.memory[0xFF41]
#define JOYP		DMG::mmu.memory[0xFF00]

using namespace Limeboy;

uint8_t Limeboy::DMG::MMU::read8(uint16_t addr)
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

		case 0xFF4D:
		case 0xFF6C:
		case 0xFF70:
			if (!DMG::CGB.model)
				return 0xFF;
			else
				return memory[addr];

		case 0xFF41:
			if (LCDC & 0x80)
				return memory[addr];
			else
				return memory[addr] & 0b01111000;

		default:
			// Access denied if VRAM/OAM is being accessed by PPU
			if (LCDC & 0x80)
			{
				if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3)
					return 0xFF;
				if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2)
					return 0xFF;
			}

			if (bootrom_active && addr < bootrom.size())
				return bootrom[addr];

			switch (rom[0x0147])
			{
				// No MBC
				default:
				case 0x00:
					return memory[addr];

				// MBC1
				case 0x01: case 0x02: case 0x03:
				{
					if (addr >= 0xA000 && addr < 0xC000 && !mbc1.ram_enable)
						return 0xFF;
					else
						return memory[addr];
				}
			}
			break;
	}
}

void Limeboy::DMG::MMU::write8(uint16_t addr, uint8_t value)
{
	switch (addr)
	{
		case 0xFF26: // Audio: AUDENA
			memory[addr] = value;
			if (!(value & 0x80))
				memset(&memory[0xFF10], 0, 0x16);
			break;

		case 0xFF10: // Audio: AUD1SWEEP
			if (memory[0xFF26] & 0x80)
			{
				memory[addr] = value;
				// TO-DO
			}
			break;

		case 0xFF11: // Audio: AUD1LEN
		case 0xFF16: // Audio: AUD2LEN
			if (memory[0xFF26] & 0x80)
			{
				memory[addr] = value;
				bool is_SqCh2 = addr == 0xFF16;

				DMG::APU::CH_Sq[is_SqCh2].duty_step_type = value >> 6 & 3;
			}
			break;

		case 0xFF14: // Audio: AUD1HIGH
		case 0xFF19: // Audio: AUD2HIGH
			if (memory[0xFF26] & 0x80)
			{
				memory[addr] = value;
				bool is_SqCh2 = addr == 0xFF19;

				DMG::APU::CH_Sq[is_SqCh2].freq = ((memory[addr] & 0b111) << 8) | memory[addr-1];
				DMG::APU::CH_Sq[is_SqCh2].freq = 131072 / (2048 - DMG::APU::CH_Sq[is_SqCh2].freq);

				if (value & 0x80) // Trigger
				{
					DMG::APU::CH_Sq[is_SqCh2].length_timer = memory[is_SqCh2 ? 0xFF16 : 0xFF11] & 0x1F;

					// Reset volume envelope
					uint8_t AUDENV = memory[is_SqCh2 ? 0xFF17 : 0xFF12];
					DMG::APU::CH_Sq[is_SqCh2].volume = AUDENV >> 4 & 0xF;
					DMG::APU::CH_Sq[is_SqCh2].volume_increasingEnv = AUDENV >> 3 & 1;
					DMG::APU::CH_Sq[is_SqCh2].volume_sweepRate = (AUDENV & 7) * 65536; // CPU frequency /= 64

					// Set read-only ON bit in AUDENA
					memory[0xFF26] |= (is_SqCh2 ? 0x02 : 0x01);
				}
			}
			break;

		case 0xFF12: // Audio: all other registers
		case 0xFF13:
		case 0xFF17:
		case 0xFF18:
		case 0xFF1A:
		case 0xFF1B:
		case 0xFF1C:
		case 0xFF1D:
		case 0xFF1E:
		case 0xFF20:
		case 0xFF21:
		case 0xFF22:
		case 0xFF23:
		case 0xFF24:
		case 0xFF25:
			if (memory[0xFF26] & 0x80)
				memory[addr] = value;
			break;

		case 0xFF01: // IO: SB (serial transfer data)
			memory[addr] = value;
			if (memory[0xFF02] == 0x81)
			{
				// char c = memory[addr];
				// printf("%c", c);
				memory[0xFF02] = 0x00;
			}
			break;

		case 0xFF04: // IO: DIV
			memory[addr] = 0;
			DMG::timer.div = 0;
			break;

		case 0xFF05: // IO: TIMA
			if (DMG::timer.post_overflow_cycles == 0)
				memory[addr] = value;
			else
			{
				memory[addr] = value;
				DMG::timer.post_overflow_cycles = 0;
				printf("[Timer] TIMA reload cancelled\n");
			}
			break;

		case 0xFF0F: // IO: IF
			if ((memory[addr] & value) == value)
				memory[addr] &= ~value;
			else
				memory[addr] |= value;
			break;

		case 0xFF40:
			// printf("LCDC write %02X\n", value);
			memory[addr] = value;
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
				// if (addr >= 0x8000 && addr <= 0x9FFF && (DMG::mmu.memory[0xFF41] & 0b11) == 3)
					// return;

				// Block writing to OAM if it is being accessed by the PPU
				if (addr >= 0xFE00 && addr <= 0xFE9F && (DMG::mmu.memory[0xFF41] & 0b11) >= 2)
					return;
			}

			switch (rom[0x0147])
			{
				// No MBC
				default:
				case 0x00:
					if (addr >= 0x8000)
						memory[addr] = value;
					break;

				// MBC1
				case 0x01: case 0x02: case 0x03:
				{
					// RAM Enable Register
					if (addr >= 0x0000 && addr < 0x2000)
						mbc1.ram_enable = (value & 0xF) == 0xA;

					// ROM Bank Register
					if (addr >= 0x2000 && addr < 0x4000)
					{
						const uint8_t prev_bank = mbc1.rom_bank_lower | mbc1.rom_bank_upper;
						mbc1.rom_bank_lower = std::max(value & 0x1F, 1);
						const uint8_t new_bank = mbc1.rom_bank_lower | mbc1.rom_bank_upper;

						if (new_bank != prev_bank)
							memcpy(&MMU::memory[0x4000], &MMU::rom[new_bank * 0x4000], 0x4000);
					}

					// RAM Bank or Upper ROM Bank Register
					else if (addr >= 0x4000 && addr < 0x6000)
					{
						if (ram_banks == 4 && mbc1.ram_enable && mbc1.adv_bank_switch)
						{
							// Copy old RAM bank to array
							memcpy(&MMU::ram[mbc1.ram_bank * 0x2000], &MMU::memory[0xA000], 0x2000);

							// Copy existing contents of new bank to virtual memory
							mbc1.ram_bank = value & 3;
							memcpy(&MMU::memory[0xA000], &MMU::ram[mbc1.ram_bank * 0x2000], 0x2000);
						}

						else if (rom_banks >= 64 && mbc1.adv_bank_switch)
						{
							const uint8_t prev_bank = mbc1.rom_bank_lower | mbc1.rom_bank_upper;
							const uint8_t prev_bank_upper = mbc1.rom_bank_upper;
							mbc1.rom_bank_upper = (value & 3) << 5;
							const uint8_t new_bank = mbc1.rom_bank_lower | mbc1.rom_bank_upper;

							if (mbc1.rom_bank_upper != prev_bank_upper)
								memcpy(&MMU::memory[0x0000], &MMU::rom[mbc1.rom_bank_upper * 0x4000], 0x4000);
							if (new_bank != prev_bank)
								memcpy(&MMU::memory[0x4000], &MMU::rom[new_bank * 0x4000], 0x4000);
						}
					}

					// Banking Mode Register
					else if (addr >= 0x6000 && addr < 0x8000)
					{
						mbc1.adv_bank_switch = value & 1;

						// Reset if disabled
						/*if (!mbc1.adv_bank_switch && (mbc1.rom_bank_upper != 0 || mbc1.ram_bank != 0))
						{
							mbc1.ram_bank = 0;
							mbc1.rom_bank_upper = 0;

							memcpy(&MMU::memory[0x0000], &MMU::rom[0], 0x4000);
							memcpy(&MMU::memory[0xA000], &MMU::ram[0], 0x2000);
						}*/
					}

					else if (addr >= 0xA000 && addr < 0xC000 && !mbc1.ram_enable)
						return;

					else
						memory[addr] = value;
					break;
				}
			}
			break;
	}
}