#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
// #include <deque>
// #include <functional>
#include <cmath>
#include <algorithm>
#include <array>

namespace Limeboy
{
	struct DMG
	{
		static inline struct CPU
		{
			// std::deque<std::function<void()>> ops;
			uint8_t opcode;
			uint8_t tmp_8[2];
			uint16_t tmp_16[2];
			static inline uint8_t cycles = 0;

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
			static inline bool fHANG = false;

			inline uint16_t BC_get() { uint16_t v = B; v <<= 8; v |= C; return v; }
			inline uint16_t DE_get() { uint16_t v = D; v <<= 8; v |= E; return v; }
			inline uint16_t HL_get() { uint16_t v = H; v <<= 8; v |= L; return v; }
			inline uint16_t AF_get() { uint16_t v = A; v <<= 8; v |= (fZ << 7); v |= (fN << 6); v |= (fH << 5); v |= (fC << 4); return v; }

			void step();
			inline void request_int(uint8_t flag) { DMG::mmu.memory[0xFF0F] |= flag; }
			inline void handle_interrupts(uint8_t flag);

			inline void reset()
			{
				cycles = 0;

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
				fHANG = false;
			}
			CPU() { reset(); }
		} cpu;

		static inline struct PPU
		{
			struct
			{
				int current;
				int stall;
				int line_end = 456;
			} LX;
			struct
			{
				uint8_t line;
				bool line_drawn;
				bool y_cond;
			} window_status;

			struct Object
			{
				bool visible;
				uint8_t obj_id;

				int x;
				int y;

				uint8_t tile_index;
				bool flip_x;
				bool flip_y;
				uint8_t obp;
				bool vram_bank; /// CGB Mode only
				bool priority;
			};
			std::array<struct Object, 10> objs;

			int render_dot;
			bool stat_line;

			// TO-DO: FIFO?

			// for VRAM viewer?
			uint32_t bg[256*256];
			uint32_t window[256*256];
			uint32_t obj[256*256];
			uint32_t lcd[160*144];
			struct
			{
				uint32_t bg[4];
				uint32_t obj0[3];
				uint32_t obj1[3];
			} palette;

			void step();
			inline int get_bg_window_pixel(int16_t dot, int16_t scanline, uint8_t tilemap);
			inline uint8_t get_obj_pixel(int16_t dot, int16_t scanline, uint8_t obj);
			inline void update_objs();
			inline void set_stat_line();
			inline void set_mode(uint8_t mode);
			inline void add_penalty(size_t num);
			inline void draw(uint8_t x, uint8_t y);

			PPU()
			{
				// 3DS Virtual Console (1)
				palette.bg[0] = 0xceceadFF;
				palette.obj1[0] = palette.obj0[0] = palette.bg[1] = 0xa5a58cFF;
				palette.obj1[1] = palette.obj0[1] = palette.bg[2] = 0x6b6b52FF;
				palette.obj1[2] = palette.obj0[2] = palette.bg[3] = 0x292919FF;

				// 3DS Virtual Console (2)
				// palette.bg[0] = 0xbdff21FF;
				// palette.obj1[0] = palette.obj0[0] = palette.bg[1] = 0x9cef29FF;
				// palette.obj1[1] = palette.obj0[1] = palette.bg[2] = 0x5a8c42FF;
				// palette.obj1[2] = palette.obj0[2] = palette.bg[3] = 0x4a4a4aFF;

				// Greyscale (used by dmg-acid2)
				// palette.bg[0] = 0xFFFFFFFF;
				// palette.obj1[0] = palette.obj0[0] = palette.bg[1] = 0xAAAAAAFF;
				// palette.obj1[1] = palette.obj0[1] = palette.bg[2] = 0x555555FF;
				// palette.obj1[2] = palette.obj0[2] = palette.bg[3] = 0x000000FF;

				// GBC palette 1
				// palette.bg[0] = 0xFFFFFFFF;
				// palette.bg[1] = 0x8B8CDEFF;
				// palette.bg[2] = 0x53528CFF;
				// palette.bg[3] = 0x000000FF;

				// palette.obj0[0] = 0xFFAD63FF;
				// palette.obj0[1] = 0x833100FF;
				// palette.obj0[2] = 0x000000FF;

				// palette.obj1[0] = 0xFF8584FF;
				// palette.obj1[1] = 0x943A3AFF;
				// palette.obj1[2] = 0x000000FF;

				// GBC palette 2 (used by dmg-acid2)
				// palette.bg[0] = 0xFFFFFFFF;
				// palette.bg[1] = 0x7BFF30FF;
				// palette.bg[2] = 0x0163C6FF;
				// palette.bg[3] = 0x000000FF;

				// palette.obj0[0] = 0xFF8584FF;
				// palette.obj0[1] = 0x943A3AFF;
				// palette.obj0[2] = 0x000000FF;

				// palette.obj1[0] = 0xFF8584FF;
				// palette.obj1[1] = 0x943A3AFF;
				// palette.obj1[2] = 0x000000FF;
			}
		} ppu;

		uint32_t *get_video() { return ppu.lcd; }

		static inline struct MMU
		{
			static inline std::ifstream rom;

			static inline uint8_t bootrom[0x100];
			static inline bool bootrom_active = false;
			static inline bool bootrom_loaded = false;

			static inline uint8_t memory[0x10000];
			static inline struct
			{
				bool ram_enable;
				uint8_t rom_bank_num;
				uint8_t ram_bank_num;
				uint8_t banking_mode;
			} mbc1;
			uint16_t rom_banks;

			inline void mbc1_update_ram_bank()
			{
				rom.seekg((mbc1.ram_bank_num & 0b11) << 12, std::ios::beg);
				rom.read((char *)&memory[0xA000], 0x1FFF);
			}

			inline void mbc1_update_rom_bank()
			{
				if ((mbc1.rom_bank_num & 0b11111) == 0)
					mbc1.rom_bank_num |= 1;
				if (mbc1.rom_bank_num >= rom_banks)
					mbc1.rom_bank_num -= rom_banks;

				rom.seekg(mbc1.rom_bank_num * 0x4000, std::ios::beg);
				rom.read((char *)&memory[0x4000], 0x3FFF);
			}

			uint8_t read8(uint16_t addr);
			void write8(uint16_t addr, uint8_t value);

			static inline void reset()
			{
				// clear RAM banks
				memset(&memory[0x8000], 0, 0x2000*sizeof(uint8_t)); // VRAM
				memset(&memory[0xA000], 0, 0x2000*sizeof(uint8_t)); // exRAM
				memset(&memory[0xC000], 0, 0x1000*sizeof(uint8_t)); // WRAM
				memset(&memory[0xD000], 0, 0x1000*sizeof(uint8_t)); // WRAM

				// hardware registers
				memory[0xFF00] = 0x0F; // Set all buttons released
				memset(&memory[0xFF01], 0, 0xFE);

				// membank controllers
				mbc1 = {0};

				// bootrom data
				if (bootrom_loaded)
				{
					memcpy(&memory[0], &bootrom[0], 0x100);
					bootrom_active = true;
				}
			}

			MMU()
			{
				memset(memory, 0, sizeof(memory));
				memset(bootrom, 0, sizeof(bootrom));
			}

			~MMU()
			{
				if (mmu.rom.is_open()) mmu.rom.close();
			}
		} mmu;

		DMG() {}
		~DMG() {}

		static inline uint16_t timer_cycles = 0;
		static inline uint8_t timer_div_cycles = 0;
		static inline bool must_log = false;

		/// Simulates the reset routine of the CPU and clears other relevant parts.
		void reset()
		{
			mmu.reset();
			cpu.reset();
			timer_cycles = 0;
			timer_div_cycles = 0;

			if (!mmu.bootrom_active)
			{
				// Simulate hand-off to cartridge ROM
				// assume DMG (not DMG0) boot ROM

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
				if (mmu.rom.is_open())
				{
					char checksum;
					mmu.rom.seekg(0x14D, std::ios::beg);
					mmu.rom.get(checksum);
					if (checksum == 0x00) cpu.fH = cpu.fC = false;
				}

				cpu.fIME = false;
				cpu.fHALT = false;
				cpu.fSTOP = false;
				cpu.fHANG = false;

				// Hardware registers
				mmu.memory[0xFF00] = 0xCF;
				mmu.memory[0xFF01] = 0x00;
				mmu.memory[0xFF02] = 0x7E;
				mmu.memory[0xFF04] = 0xAB;
				mmu.memory[0xFF05] = 0x00;
				mmu.memory[0xFF06] = 0x00;
				mmu.memory[0xFF07] = 0xF8;
				mmu.memory[0xFF0F] = 0xE1;
				mmu.memory[0xFF10] = 0x80;
				mmu.memory[0xFF11] = 0xBF;
				mmu.memory[0xFF12] = 0xF3;
				mmu.memory[0xFF13] = 0xFF;
				mmu.memory[0xFF14] = 0xBF;
				mmu.memory[0xFF16] = 0x3F;
				mmu.memory[0xFF17] = 0x00;
				mmu.memory[0xFF18] = 0xFF;
				mmu.memory[0xFF19] = 0xBF;
				mmu.memory[0xFF1A] = 0x7F;
				mmu.memory[0xFF1B] = 0xFF;
				mmu.memory[0xFF1C] = 0x9F;
				mmu.memory[0xFF1D] = 0xFF;
				mmu.memory[0xFF1E] = 0xBF;
				mmu.memory[0xFF20] = 0xFF;
				mmu.memory[0xFF21] = 0x00;
				mmu.memory[0xFF22] = 0x00;
				mmu.memory[0xFF23] = 0xBF;
				mmu.memory[0xFF24] = 0x77;
				mmu.memory[0xFF25] = 0xF3;
				mmu.memory[0xFF26] = 0xF1;
				mmu.memory[0xFF40] = 0x91;
				mmu.memory[0xFF41] = 0x85;
				mmu.memory[0xFF42] = 0x00;
				mmu.memory[0xFF43] = 0x00;
				mmu.memory[0xFF44] = 0x00;
				mmu.memory[0xFF45] = 0x00;
				mmu.memory[0xFF46] = 0xFF;
				mmu.memory[0xFF47] = 0xFC;
				mmu.memory[0xFF4A] = 0x00;
				mmu.memory[0xFF4B] = 0x00;

				// Hardware registers (CGB/AGB)
				// mmu.memory[0xFF4C] = ??;
				mmu.memory[0xFF4D] = 0x7E;
				mmu.memory[0xFF4F] = 0xFE;
				mmu.memory[0xFF51] = 0xFF;
				mmu.memory[0xFF52] = 0xFF;
				mmu.memory[0xFF53] = 0xFF;
				mmu.memory[0xFF54] = 0xFF;
				mmu.memory[0xFF55] = 0xFF;
				mmu.memory[0xFF56] = 0x3E;
				// mmu.memory[0xFF68] = ??;
				// mmu.memory[0xFF69] = ??;
				// mmu.memory[0xFF6A] = ??;
				// mmu.memory[0xFF6B] = ??;
				mmu.memory[0xFF70] = 0xF8;
				mmu.memory[0xFFFF] = 0x00;
			}
		}

		static void update_timer()
		{
			#define DIV mmu.memory[0xFF04]
			#define TIMA mmu.memory[0xFF05]
			#define TMA mmu.memory[0xFF06]
			#define TAC mmu.memory[0xFF07]

			// DIV is incremented every 256 T-cycles
			if (timer_div_cycles == 0xFF)
			{
				timer_div_cycles = 0;
				if (!cpu.fSTOP) DIV++;
			}
			else
				timer_div_cycles++;

			if (timer_cycles == 0)
			{
				switch (TAC & 0b11)
				{
					case 0: timer_cycles = 1024; break;
					case 1: timer_cycles = 16; break;
					case 2: timer_cycles = 64; break;
					case 3: timer_cycles = 256; break;
				}

				if (TAC & 0b100)
				{
					if (TIMA == 0xFF)
					{
						// Set to TMA value and poll Timer interrupt
						TIMA = TMA;
						cpu.request_int(0b00100);
					}
					else
						TIMA++;
				}
			}
			else
				timer_cycles--;

			#undef TAC
			#undef TMA
			#undef TIMA
			#undef DIV
		}

		static inline bool b_up = false;
		static inline bool b_down = false;
		static inline bool b_left = false;
		static inline bool b_right = false;
		static inline bool b_a = false;
		static inline bool b_b = false;
		static inline bool b_start = false;
		static inline bool b_select = false;

		void step()
		{
			cpu.step();
			ppu.step();
			update_timer();

			// Unload boot ROM if needed to allow space for interrupt vectors
			if (mmu.bootrom_active && cpu.PC > 0x100)
			{
				mmu.rom.seekg(0, std::ios::beg);
				mmu.rom.read((char*)&mmu.memory[0], 0x100);
				mmu.bootrom_active = false;
			}
		}

		void run_frame()
		{
			do {
				step();
			} while (DMG::mmu.memory[0xFF44] != 0 /* LY */ || ppu.LX.current != 0);
		}

		void load_file(uint16_t addr, const std::string &path, bool is_bootrom)
		{
			if (is_bootrom)
			{
				std::ifstream bootrom_fs(path.c_str(), std::ios::binary);
				if (bootrom_fs.is_open())
				{
					bootrom_fs.seekg(0, std::ios::beg);
					bootrom_fs.read((char*)mmu.bootrom, 0x100);
					bootrom_fs.close();

					memcpy(mmu.memory, mmu.bootrom, sizeof(mmu.bootrom));
					mmu.bootrom_active = true;
					mmu.bootrom_loaded = true;
				}
			}
			else
			{
				if (mmu.rom.is_open())
					mmu.rom.close();

				mmu.rom.open(path.c_str(), std::ios::binary);
				if (mmu.rom.is_open())
				{
					mmu.rom.seekg(0, std::ios::end);
					size_t size = static_cast<size_t>(mmu.rom.tellg());

					// Always read first 16KB ROM bank
					mmu.rom.seekg(0, std::ios::beg);
					mmu.rom.read((char*)&mmu.memory[addr], (size > 0x8000 ? 0x8000 : size));

					switch (mmu.memory[0x0148])
					{
						default: mmu.rom_banks = 2; break;
						case 0x01: mmu.rom_banks = 4; break;
						case 0x02: mmu.rom_banks = 8; break;
						case 0x03: mmu.rom_banks = 16; break;
						case 0x04: mmu.rom_banks = 32; break;
						case 0x05: mmu.rom_banks = 64; break;
						case 0x06: mmu.rom_banks = 128; break;
						case 0x07: mmu.rom_banks = 256; break;
						case 0x08: mmu.rom_banks = 512; break;
						case 0x52: mmu.rom_banks = 72; break;
						case 0x53: mmu.rom_banks = 80; break;
						case 0x54: mmu.rom_banks = 96; break;
					}

					switch (mmu.memory[0x0147])
					{
						default: printf("Loaded ROM"); break;
						case 0x00: printf("Loaded unmapped ROM"); break;
						case 0x08: printf("Loaded unmapped ROM+RAM"); break;
						case 0x09: printf("Loaded unmapped ROM+RAM+Battery"); break;
						case 0x01: printf("Loaded MBC1 ROM"); break;
						case 0x02: printf("Loaded MBC1 ROM+RAM"); break;
						case 0x03: printf("Loaded MBC1 ROM+RAM+Battery"); break;
						case 0x05: printf("Loaded MBC2 ROM"); break;
						case 0x06: printf("Loaded MBC2 ROM+Battery"); break;
						case 0x0B: printf("Loaded MMM01 ROM"); break;
						case 0x0C: printf("Loaded MMM01 ROM+RAM"); break;
						case 0x0D: printf("Loaded MMM01 ROM+RAM+Battery"); break;
					}

					switch (mmu.memory[0x0143])
					{
						case 0x80: printf(", optimized for CGB"); break;
						case 0xC0: printf(", which is CGB-exclusive"); break;
					}
					printf(": ");
					for (int i = 0; i < 16; i++)
					{
						if (mmu.memory[0x0134+i] == 0x00) break;
						else printf("%c", mmu.memory[0x0134+i]);
					}
					printf("\n");
				}
			}
		}
	};
}