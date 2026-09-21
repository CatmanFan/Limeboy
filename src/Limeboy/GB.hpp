#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>

namespace Limeboy
{
	struct DMG
	{
		static inline struct CPU
		{
			static inline uint8_t A = 0;
			static inline uint8_t B = 0;
			static inline uint8_t C = 0;
			static inline uint8_t D = 0;
			static inline uint8_t E = 0;
			static inline uint8_t H = 0;
			static inline uint8_t L = 0;
			static inline uint16_t SP = 0;
			static inline uint16_t PC = 0;

			static inline bool fZ = false;
			static inline bool fN = false;
			static inline bool fH = false;
			static inline bool fC = false;

			static inline bool fIME = false;
			static inline bool fHALT = false;
			static inline bool fSTOP = false;

			void raise_irq(uint8_t value)
			{
				// fIME = true;
				DMG::mmu.memory[0xFF0F] |= value;
			}

			size_t run();
			size_t handle_interrupts();
		} cpu;

		static inline struct PPU
		{
			size_t frame;
			bool y_cond;

			uint8_t bg[256*256];
			uint8_t window[256*256];
			uint32_t combined[160*144];

			void step();
			void create_bg_window_tilemap(size_t scanline, bool isWindow);
		} ppu;

		uint32_t *get_video() { return ppu.combined; }
		bool bios_loaded = false;

		static inline struct MMU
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

			uint8_t read8(uint16_t addr);
			void write8(uint16_t addr, uint8_t value);

			MMU()
			{
				memset(mmu.memory, 0, sizeof(mmu.memory));
			}

			~MMU()
			{
				if (mmu.rom.is_open()) mmu.rom.close();
			}
		} mmu;

		DMG() {}
		~DMG() {}

		static inline bool must_log = false;

		static inline int cpu_cycles = 0;
		static inline int ppu_cycles = 0;
		static inline int timer_cycles = 0;
		static inline int timer_div_cycles = 0;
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
				// hardware registers
				memset(&mmu.memory[0xFF04], 0, 0xFFFF-0xFF04);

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

		static void tick_hardware(int cycles)
		{
			for (; cycles > 0; cycles--)
			{
				if (ppu_cycles > 0) { ppu_cycles--; }
				if (ppu_cycles <= 0)
				{
					ppu_cycles += 456;
					ppu.step();
				}

				#define DIV mmu.memory[0xFF04]
				#define TIMA mmu.memory[0xFF05]
				#define TMA mmu.memory[0xFF06]
				#define TAC mmu.memory[0xFF07]

				if (timer_div_cycles > 0) { timer_div_cycles--; }
				if (timer_div_cycles <= 0)
				{
					timer_div_cycles += 256;
					DIV++;
				}

				if (timer_cycles > 0) { timer_cycles--; }
				if (timer_cycles <= 0)
				{
					switch (TAC & 0b11)
					{
						case 0: timer_cycles += 1024; break;
						case 1: timer_cycles += 16; break;
						case 2: timer_cycles += 64; break;
						case 3: timer_cycles += 256; break;
					}

					if (TAC & 0b100)
					{
						if (TIMA == 0xFF)
						{
							// Set to TMA value and poll Timer interrupt
							TIMA = TMA;
							cpu.raise_irq(0b00100);
						}
						else
							TIMA++;
					}
				}

				#undef TAC
				#undef TMA
				#undef TIMA
				#undef DIV
			}
		}

		void step()
		{
			cpu.handle_interrupts();
			cpu.run();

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
			for (int cycles = 0; cycles < 70224;)
			{
				cycles += cpu.handle_interrupts();
				cycles += cpu.run();

				// Unload boot ROM if needed to allow space for interrupt vectors
				if (!bios_loaded) continue;
				if (cpu.PC >= 0x100)
				{
					mmu.rom.seekg(0, std::ios::beg);
					mmu.rom.read((char*)&mmu.memory[0], 0x8000);
					bios_loaded = false;
				}
			}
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
					size_t size = static_cast<size_t>(mmu.rom.tellg());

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