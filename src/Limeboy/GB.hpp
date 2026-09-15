#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
#include <stdarg.h>

namespace Limeboy
{
	struct DMG
	{
		static inline struct CPU
		{
			uint8_t A, B, C, D, E, H, L;
			uint16_t SP;
			static inline uint16_t PC = 0;
			bool fZ, fN, fH, fC;
			bool fIME, fHALT, fSTOP;

			uint16_t get_AF() { return (A << 8) | (fZ << 7) | (fN << 6) | (fH << 5) | (fC << 4); }
			uint16_t get_BC() { return (B << 8) | C; }
			uint16_t get_DE() { return (D << 8) | E; }
			uint16_t get_HL() { return (H << 8) | L; }

			void set_AF(uint16_t value) { A = value >> 8 & 0xFF; fZ = value & 0x80; fN = value & 0x40; fH = value & 0x20; fC = value & 0x10; }
			void set_BC(uint16_t value) { B = value >> 8 & 0xFF; C = value & 0xFF; }
			void set_DE(uint16_t value) { D = value >> 8 & 0xFF; E = value & 0xFF; }
			void set_HL(uint16_t value) { H = value >> 8 & 0xFF; L = value & 0xFF; }

			uint8_t read_SP_u8()
			{
				uint8_t byte = DMG::mmu.memory[SP]; SP++;
				return byte;
			}
			uint16_t read_SP_u16()
			{
				uint8_t LSB = DMG::mmu.memory[SP]; SP++;
				uint8_t MSB = DMG::mmu.memory[SP]; SP++;
				return (MSB << 8) | LSB;
			}
			void write_SP_u8(uint8_t value)
			{
				SP--; DMG::mmu.memory[SP] = value;
			}
			void write_SP_u16(uint16_t value)
			{
				SP--; DMG::mmu.memory[SP] = (value & 0xFF00) >> 8;
				SP--; DMG::mmu.memory[SP] = value & 0xFF;
			}

			uint16_t get_PC(size_t value = 1)
			{
				if (fHALT) { value = 0; fHALT = false; }
				return PC + value;
			}
			void inc_PC(size_t value = 1)
			{
				if (fHALT) { value = 0; fHALT = false; }
				PC += value;
			}

			size_t step();
			size_t handle_interrupts();

			CPU()
			{
				A = 0;
				B = 0;
				C = 0;
				D = 0;
				E = 0;
				H = 0;
				L = 0;
				SP = 0;
				PC = 0;
				fZ = false;
				fN = false;
				fH = false;
				fC = false;
				fIME = false;
				fHALT = false;
				fSTOP = false;
			}
		} cpu;

		struct PPU
		{
			size_t frame;
			bool y_cond;

			uint8_t bg[256*256];
			uint8_t window[256*256];
			uint32_t combined[160*144];

			void step();
			void create_bg_tilemap();
			void create_window_tilemap();
		} ppu;

		uint32_t *get_video() { return ppu.combined; }
		bool bios_loaded = false;

		static struct MMU
		{
			static inline std::ifstream rom;
			static inline uint8_t memory[0x10000];
			static inline struct
			{
				bool ram_enable;
				uint8_t rom_bank_num;
				uint8_t ram_bank_num;
				uint8_t banking_mode;
			} mbc1;

			static uint8_t read8(uint16_t addr)
			{
				return memory[addr];
			}

			static uint16_t read16(uint16_t addr)
			{
				// GameBoy binary data is little-endian !!! Do not make this mistake
				return (memory[addr+1] << 8) | memory[addr];
			}

			static void write8(uint16_t addr, uint8_t value)
			{
				switch (addr)
				{
					case 0xFF01:
						memory[addr] = value;
						if (memory[0xff02] == 0x81)
						{
							// char c = memory[addr];
							// printf("%c", c);
							memory[0xff02] = 0x0;
						}
						break;

					case 0xFF40:
						// printf("LCDC write %02X\n", value);
						memory[addr] = value;
						break;

					case 0xFF04:
					case 0xFF44:
						memory[addr] = 0;
						break;

					default:
						switch (memory[0x0147])
						{
							default:
							case 0x00: // No MBC
								if (addr >= 0x8000) memory[addr] = value;
								break;

							case 0x01: // MBC1
								bool switched_bank = false;

								if (addr >= 0x0000 && addr <= 0x1FFF)
								{
									mbc1.ram_enable = (value & 0x0F) == 0x0A;
									return;
								}
								else if (addr >= 0x2000 && addr <= 0x3FFF)
								{
									value = value == 0 ? 1 : value;
									if (mbc1.rom_bank_num != value) { switched_bank = true; }
									mbc1.rom_bank_num = value;
								}
								else if (addr >= 0x4000 && addr <= 0x5FFF)
								{
									if (mbc1.banking_mode == 0)
									{
										mbc1.rom_bank_num |= (value & 0b11) << 5;
										switched_bank = true;
									}
									else
									{
										mbc1.ram_bank_num = value & 0b11;
										return;
									}
								}
								else if (addr >= 0x6000 && addr <= 0x7FFF)
								{
									mbc1.banking_mode = value & 1;
									return;
								}
								else
								{
									memory[addr] = value;
									return;
								}
								
								if (rom.is_open() & switched_bank)
								{
									printf("[MBC1] ROM bank: %02X\n", mbc1.rom_bank_num);
									mmu.rom.seekg(0x4000*mbc1.rom_bank_num, std::ios::beg);
									mmu.rom.read((char*)&mmu.memory[0x4000], 0x4000);
								}
								break;
						}
						break;
				}
			}

			static void write16(uint16_t addr, uint16_t value)
			{
				if (addr >= 0x8000)
				{
					memory[addr+1] = (value & 0xFF00) >> 8;
					memory[addr] = value & 0xFF;
				}
			}
		} mmu;

		DMG()
		{
			memset(mmu.memory, 0, sizeof(mmu.memory));
		}
		~DMG()
		{
			if (mmu.rom.is_open()) mmu.rom.close();
		}

		static inline bool must_log = false;
		static void log(const char* fmt, ...)
		{
			if (must_log)
			{
				// Copy arguments to string and allocate buffer
				char szBuff[512];
				va_list args;
				va_start(args, fmt);
				vsnprintf(szBuff, sizeof(szBuff), fmt, args);
				va_end(args);
				printf("[%04X] %s\n", cpu.PC, szBuff);
			}
		}

		int cpu_cycles = 0;
		int ppu_cycles = 0;
		int timer_cycles = 0;
		int timer_div_cycles = 0;
		void reset()
		{
			cpu_cycles = 0;
			ppu_cycles = 0;
			timer_cycles = 0;
			timer_div_cycles = 0;

			// clear RAM banks
			memset(&mmu.memory[0x8000], 0, 0x2000*sizeof(uint8_t)); // VRAM
			memset(&mmu.memory[0xA000], 0, 0x2000*sizeof(uint8_t)); // exRAM
			memset(&mmu.memory[0xC000], 0, 0x1000*sizeof(uint8_t)); // WRAM
			memset(&mmu.memory[0xD000], 0, 0x1000*sizeof(uint8_t)); // WRAM

			// when using BIOS
			if (bios_loaded)
				cpu = CPU();
			else
			{
				// registers
				mmu.memory[0xFF05] = 0x00;
				mmu.memory[0xFF06] = 0x00;
				mmu.memory[0xFF07] = 0x00;
				mmu.memory[0xFF10] = 0x80;
				mmu.memory[0xFF11] = 0xBF;
				mmu.memory[0xFF12] = 0xF3;
				mmu.memory[0xFF14] = 0xBF;
				mmu.memory[0xFF16] = 0x3F;
				mmu.memory[0xFF17] = 0x00;
				mmu.memory[0xFF19] = 0xBF;
				mmu.memory[0xFF1A] = 0x7F;
				mmu.memory[0xFF1B] = 0xFF;
				mmu.memory[0xFF1C] = 0x9F;
				mmu.memory[0xFF1E] = 0xBF;
				mmu.memory[0xFF20] = 0xFF;
				mmu.memory[0xFF21] = 0x00;
				mmu.memory[0xFF22] = 0x00;
				mmu.memory[0xFF23] = 0xBF;
				mmu.memory[0xFF24] = 0x77;
				mmu.memory[0xFF25] = 0xF3;
				mmu.memory[0xFF26] = 0xF1;
				mmu.memory[0xFF40] = 0x91;
				mmu.memory[0xFF42] = 0x00;
				mmu.memory[0xFF43] = 0x00;
				mmu.memory[0xFF45] = 0x00;
				mmu.memory[0xFF47] = 0xFC;
				mmu.memory[0xFF48] = 0xFF;
				mmu.memory[0xFF49] = 0xFF;
				mmu.memory[0xFF4A] = 0x00;
				mmu.memory[0xFF4B] = 0x00;
				mmu.memory[0xFFFF] = 0x00;

				// membank controllers
				mmu.mbc1 = {0};

				// assume DMG boot ROM type
				cpu.A = 0x01;
				cpu.B = 0x00;
				cpu.C = 0x13;
				cpu.D = 0x00;
				cpu.E = 0xD8;
				cpu.H = 0x01;
				cpu.L = 0x4D;
				cpu.SP = 0xFFFE;
				cpu.PC = 0x0100;

				cpu.fZ = true;
				cpu.fN = false;
				cpu.fH = true;
				cpu.fC = true;

				cpu.fIME = false;
				cpu.fHALT = false;
				cpu.fSTOP = false;
			}
		}

		void step()
		{
			if (cpu_cycles > 0) { cpu_cycles--; }
			if (ppu_cycles > 0) { ppu_cycles--; }
			if (timer_div_cycles > 0) { timer_div_cycles--; }
			if (timer_cycles > 0) { timer_cycles--; }

			if (cpu_cycles <= 0)
			{
				cpu_cycles += cpu.step();
				cpu.handle_interrupts();
			}

			if (ppu_cycles <= 0)
			{
				ppu_cycles += 464;
				ppu.step();
			}

			if (timer_div_cycles <= 0)
			{
				timer_div_cycles += 256;
				mmu.memory[0xFF04]++;
			}

			if (timer_cycles <= 0)
			{
				timer_cycles += mmu.memory[0xFF07] & 0b11 ? 256
							  : mmu.memory[0xFF07] & 0b10 ? 64
							  : mmu.memory[0xFF07] & 0b01 ? 16
							  : 1024;

				if ((mmu.memory[0xFF07] & 0x04) == 0)
				{
					if (mmu.memory[0xFF05] == 0xFF)
					{
						// Set to TMA value and poll interrupt
						mmu.memory[0xFF05] = mmu.memory[0xFF06];
						mmu.memory[0xFF0F] |= 0x04; // Timer interrupt signal
					}
					else
						mmu.memory[0xFF05]++;
				}
			}

			// Unload boot ROM if needed to allow space for interrupt vectors
			if (!bios_loaded) return;
			if (cpu.PC >= 0x100)
			{
				mmu.rom.seekg(0, std::ios::beg);
				mmu.rom.read((char*)&mmu.memory[0], 0x8000);
				bios_loaded = false;
			}
		}

		void run_frame()
		{
			for (int i = 0; i < 70221; i++) step();
		}

		void load_file(uint16_t addr, const std::string &path, bool is_bootrom)
		{
			if (is_bootrom)
			{
				std::ifstream bootrom(path.c_str(), std::ios::binary);
				if (bootrom.is_open())
				{
					bios_loaded = true;
					bootrom.seekg(0, std::ios::beg);
					bootrom.read((char*)&mmu.memory[addr], 0x100);
					bootrom.close();
				}
			}
			else
			{
				if (mmu.rom.is_open())
					mmu.rom.close();

				mmu.rom.open(path.c_str(), std::ios::in | std::ios::binary);
				if (mmu.rom.is_open())
				{
					mmu.rom.seekg(0, std::ios::end);
					int size = mmu.rom.tellg();

					// Always read first 16KB ROM bank
					mmu.rom.seekg(0, std::ios::beg);
					mmu.rom.read((char*)&mmu.memory[addr], (size > 0x8000 ? 0x8000 : size));
					switch (mmu.memory[0x0147])
					{
						case 0x00: mmu.mbc1.rom_bank_num = 1; printf("Loaded basic ROM\n"); break;
						case 0x01: printf("Loaded MBC1 ROM\n"); break;
					}
				}
			}
		}
	};
}