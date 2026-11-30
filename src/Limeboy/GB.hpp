#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
#include <deque>
#include <functional>
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>

namespace Limeboy
{
	struct DMG
	{
		static inline struct CPU
		{
			std::deque<std::function<void()>> ops;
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

		static inline struct Timer
		{
			static inline uint16_t div;
			static inline uint8_t div_cycles;
			static inline int post_overflow_cycles;
			static inline bool prev_edge;

			#define TIMA DMG::mmu.memory[0xFF05]
			#define TMA DMG::mmu.memory[0xFF06]
			#define TAC DMG::mmu.memory[0xFF07]

			void step()
			{
				// DIV is incremented every 256 T-cycles, unless CPU is in STOP mode
				if (!DMG::cpu.fSTOP)
				{
					if (div_cycles == 0xFF)
					{
						div_cycles = 0;
						div++;
						DMG::mmu.memory[0xFF04] = div & 0xFF;
					}
					else
						div_cycles++;
				}

				if (post_overflow_cycles > 0)
				{
					post_overflow_cycles--;
					if (post_overflow_cycles == 0)
					{
						// Set to TMA value and poll Timer interrupt
						TIMA = TMA;
						DMG::cpu.request_int(0b00100);
					}
				}
				else
				{
					bool use_TIMA = TAC & 0x04;
					uint8_t rate = TAC & 0b11;
					uint8_t DIV_bit = rate == 1 ? (div & 0x0008)
									: rate == 2 ? (div & 0x0020)
									: rate == 3 ? (div & 0x0080)
									: (div & 0x0200);

					bool current_edge = DIV_bit != 0 && use_TIMA;
					if (prev_edge && !current_edge)
					{
						// Increment !
						if (TIMA == 0xFF) {
							TIMA = 0;
							post_overflow_cycles = 4;
						}
						else
							TIMA++;
					}
					prev_edge = current_edge;
				}
			}

			void reset()
			{
				div = 0;
				div_cycles = 0;
				prev_edge = false;
			}

			Timer()
			{
				reset();
			}

			#undef TAC
			#undef TMA
			#undef TIMA
		} timer;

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

		static inline struct APU
		{
			size_t cycles = 0;

			int16_t samples[512];
			int sample_count = 0;

			bool duty_step_patterns[4][8] =
			{
				{1,1,1,1,1,1,1,0},
				{0,1,1,1,1,1,1,0},
				{0,1,1,1,1,0,0,0},
				{1,0,0,0,0,0,0,1},
			};

			static inline struct
			{
				int cycles;
				int duty_steps;
				uint8_t duty_step_type;
				int length_timer;

				int8_t volume;
				int volume_sweepCycles;
				int volume_sweepRate;
				bool volume_increasingEnv;

				int freq; // Real note frequency
			} CH_Sq[2];

			void step();
			APU();
			~APU();
		} apu;

		static inline struct MMU
		{
			static inline uint8_t memory[0x10000];

			static inline std::vector<uint8_t> rom;
			static inline std::vector<uint8_t> ram;
			int rom_banks;
			int ram_banks;

			static inline struct MBC1
			{
				uint8_t rom_bank_lower;
				uint8_t rom_bank_upper;

				uint8_t ram_bank;
				bool ram_enable;

				bool adv_bank_switch;

				MBC1()
				{
					adv_bank_switch = false;

					rom_bank_lower = 0x01;
					rom_bank_upper = 0x00;

					ram_bank = 0x00;
					ram_enable = false;

					// copy first two ROM banks
					if (MMU::rom.size() >= 0x8000)
						memcpy(&MMU::memory[0x0000], &MMU::rom[0x0000], 0x8000);

					// copy first RAM bank
					if (MMU::ram.size() >= 0x2000)
						memcpy(&MMU::memory[0xA000], &MMU::ram[0x0000], 0x2000);
				}
			} mbc1;

			static inline uint8_t bootrom[0x100];
			static inline bool bootrom_active;
			static inline bool bootrom_loaded;

			uint8_t read8(uint16_t addr);
			void write8(uint16_t addr, uint8_t value);

			static inline void reset()
			{
				mbc1 = MBC1();

				// bootrom data
				if (bootrom_loaded)
					bootrom_active = true;

				// hardware registers
				mmu.memory[0xFF00] = 0x0F; // Set all buttons released
				memset(&mmu.memory[0xFF01], 0, 0xFE);

				// clear other RAM banks
				memset(&mmu.memory[0x8000], 0, 0x2000); // VRAM
				memset(&mmu.memory[0xA000], 0, 0x2000); // exRAM
				memset(&mmu.memory[0xC000], 0, 0x1000); // WRAM
				memset(&mmu.memory[0xD000], 0, 0x1000); // WRAM
			}

			MMU()
			{
				memset(memory, 0, sizeof(memory));
				memset(bootrom, 0, sizeof(bootrom));

				bootrom_active = bootrom_loaded = false;
			}

			~MMU()
			{
				rom.clear();
			}
		} mmu;

		DMG() {}
		~DMG() {}

		static inline bool must_log = false;
		static inline bool is_cgb_system = false;
		static inline bool is_cgb_doubleSpeed = false;
		uint32_t *get_video() { return ppu.lcd; }

		/// Simulates the reset routine of the CPU and clears other relevant parts.
		void reset()
		{
			cpu.reset();
			mmu.reset();
			timer.reset();

			if (!mmu.bootrom_loaded)
			{
				// Simulate hand-off to cartridge ROM
				// assume DMG (not DMG0) boot ROM

				cpu.A = is_cgb_system ? 0x11 : 0x01;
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
				if (mmu.rom[0x14D] == 0x00)
					cpu.fH = cpu.fC = false;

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
				mmu.memory[0xFFFF] = 0x00;

				// CGB registers
				mmu.memory[0xFF4C] = is_cgb_system ? 0x00 : 0x04;
				mmu.memory[0xFF4D] = 0x00;
				mmu.memory[0xFF56] = 0x00;
				mmu.memory[0xFF6C] = 0x00;
				mmu.memory[0xFF70] = 0x00;
				mmu.memory[0xFF72] = 0x00;
				mmu.memory[0xFF73] = 0x00;
				mmu.memory[0xFF74] = 0x00;
				mmu.memory[0xFF75] = 0x00;
			}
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
			timer.step();
			cpu.step();
			ppu.step();
			apu.step();

			if (is_cgb_doubleSpeed) {
				timer.step();
				cpu.step();
			}

			// Unload boot ROM if needed to allow space for interrupt vectors
			if (mmu.bootrom_active && cpu.PC >= 0x100)
				mmu.bootrom_active = false;
		}

		void run_frame()
		{
			for (int i = 0; i < 70221; i++)
				step();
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
					mmu.bootrom_loaded = true;
				}
			}
			else
			{
				mmu.rom.clear();
				std::ifstream rom_fs(path.c_str(), std::ios::binary);
				if (rom_fs.is_open())
				{
					rom_fs.seekg(0, std::ios::end);
					size_t size = static_cast<size_t>(rom_fs.tellg());
					mmu.rom.reserve(size);
					mmu.rom.resize(size, 0);

					rom_fs.seekg(0, std::ios::beg);
					rom_fs.read((char*)&mmu.rom[addr], size);

					switch (mmu.rom[0x0148])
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

					switch (mmu.rom[0x0149])
					{
						default: mmu.ram_banks = 0; break;
						case 0x02: mmu.ram_banks = 1; break;
						case 0x03: mmu.ram_banks = 4; break;
						case 0x04: mmu.ram_banks = 16; break;
						case 0x05: mmu.ram_banks = 8; break;
					}

					size = mmu.ram_banks * 0x2000;
					mmu.ram.reserve(size);
					mmu.ram.resize(size, 0);

					switch (mmu.rom[0x0147])
					{
						default: printf("Loaded ROM"); break;
						case 0x00: memcpy(&MMU::memory[0x0000], &MMU::rom[0x0000], 0x8000);
								   printf("Loaded unmapped ROM"); break;
						case 0x08: memcpy(&MMU::memory[0x0000], &MMU::rom[0x0000], 0x8000);
								   memcpy(&MMU::memory[0xA000], &MMU::ram[0x0000], 0x2000);
								   printf("Loaded unmapped ROM+RAM"); break;
						case 0x09: memcpy(&MMU::memory[0x0000], &MMU::rom[0x0000], 0x8000);
								   memcpy(&MMU::memory[0xA000], &MMU::ram[0x0000], 0x2000);
								   printf("Loaded unmapped ROM+RAM+Battery"); break;
						case 0x01: mmu.mbc1 = MMU::MBC1(); printf("Loaded MBC1 ROM"); break;
						case 0x02: mmu.mbc1 = MMU::MBC1(); printf("Loaded MBC1 ROM+RAM"); break;
						case 0x03: mmu.mbc1 = MMU::MBC1(); printf("Loaded MBC1 ROM+RAM+Battery"); break;
						case 0x05: printf("Loaded MBC2 ROM"); break;
						case 0x06: printf("Loaded MBC2 ROM+Battery"); break;
						case 0x0B: printf("Loaded MMM01 ROM"); break;
						case 0x0C: printf("Loaded MMM01 ROM+RAM"); break;
						case 0x0D: printf("Loaded MMM01 ROM+RAM+Battery"); break;
					}

					switch (mmu.rom[0x0143])
					{
						case 0x80: printf(", optimized for CGB"); break;
						case 0xC0: printf(", which is CGB-exclusive"); break;
					}
					printf(": ");
					for (int i = 0; i < 16; i++)
					{
						if (mmu.rom[0x0134+i] == 0x00) break;
						else printf("%c", mmu.rom[0x0134+i]);
					}
					printf("\n");
				}
			}
		}
	};
}