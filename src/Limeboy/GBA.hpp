#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
#include <stdarg.h>

#include <vector>

namespace Limeboy
{
	struct AGB
	{
		static inline struct ARM7TDMI
		{
			uint32_t R[16];
			uint32_t R8_fiq, R9_fiq, R10_fiq, R11_fiq, R12_fiq, R13_fiq, R14_fiq, SPSR_fiq;
			uint32_t R13_svc, R14_svc, SPSR_svc;
			uint32_t R13_abt, R14_abt, SPSR_abt;
			uint32_t R13_irq, R14_irq, SPSR_irq;
			uint32_t R13_und, R14_und, SPSR_und;
			enum A7TDMI_Regs
			{
				R0 = 0,
				R1 = 1,
				R2 = 2,
				R3 = 3,
				R4 = 4,
				R5 = 5,
				R6 = 6,
				R7 = 7,
				R8 = 8,
				R9 = 9,
				R10 = 10,
				R11 = 11,
				R12 = 12,
				R13 = 13,
				R14 = 14,
				R15 = 15,
				SP,
				LR,
				PC,
				SPSR
			};
			uint32_t CPSR;

			enum A7TDMI_CpsrFlags
			{
				fN = 0x80000000,
				fZ = 0x40000000,
				fC = 0x20000000,
				fV = 0x10000000,
				fI = 0x00000080,
				fF = 0x00000040,
				fT = 0x00000020,

				UserMode = 0x00000010,
				FIQMode = 0x00000011,
				IRQMode = 0x00000012,
				SupervisorMode = 0x00000013,
				AbortMode = 0x00000017,
				UndefinedMode = 0x0000001B,
				SystemMode = 0x0000001F
			};

			void reset()
			{
				enter_exception(0x00);
				flush_pipeline();
			}

			uint32_t register_read(int index, int pc_offset = 0);
			void register_set(int index, uint32_t value);

			ARM7TDMI()
			{
				R[0] = 0;
				R[1] = 0;
				R[2] = 0;
				R[3] = 0;
				R[4] = 0;
				R[5] = 0;
				R[6] = 0;
				R[7] = 0;
				R[8] = 0;
				R[9] = 0;
				R[10] = 0;
				R[11] = 0;
				R[12] = 0;
				R[13] = 0;
				R[14] = 0;
				R[15] = 0;

				R8_fiq = R9_fiq = R10_fiq = R11_fiq =
				R12_fiq = R13_fiq = R14_fiq = SPSR_fiq = 0;

				R13_svc = R14_svc = SPSR_svc = 0;
				R13_abt = R14_abt = SPSR_abt = 0;
				R13_irq = R14_irq = SPSR_irq = 0;
				R13_und = R14_und = SPSR_und = 0;

				CPSR = 0;
				reset();
			}

			enum ARM7TDMI_Instr
			{
				ARM_Unknown = 0,
				THUMB_Unknown,

				ARM_MUL_MLA = 2,
				ARM_MULL_MLAL,
				ARM_SWP,
				ARM_LDRH_STRH,
				ARM_LDRSB_LDRSH,
				ARM_MRS,
				ARM_MSR_Reg,
				ARM_MSR_Imm,
				ARM_BX,
				ARM_DataProc_ImmS,
				ARM_DataProc_RegS,
				ARM_DataProc_Undef,
				ARM_DataProc_ImmV,
				ARM_LDR_STR_Imm,
				ARM_LDR_STR_Reg,
				ARM_LDM_STM,
				ARM_B_BL,
				ARM_STC_LDC,
				ARM_CDP,
				ARM_MCR_MRC,
				ARM_SWI,

				THUMB_ADD_SUB = 23,
				THUMB_LSL_LSR_ASR,
				THUMB_MOV_CMP_ADD_SUB,
				THUMB_DataProc,
				THUMB_BX,
				THUMB_ADD_CMP_MOV_HighReg,
				THUMB_LDR_RelPC,
				THUMB_LDRH_STRH_Reg,
				THUMB_LDRSH_LDRSB_Reg,
				THUMB_LDR_STR_Reg,
				THUMB_LDRB_STRB_Reg,
				THUMB_LDR_STR_Imm,
				THUMB_LDRB_STRB_Imm,
				THUMB_LDRH_STRH_Imm,
				THUMB_LDR_STR_RelSP,
				THUMB_ADD_sp_pc,
				THUMB_ADD_SUB_sp,
				THUMB_PUSH_POP,
				THUMB_LDM_STM,
				THUMB_SWI,
				THUMB_Bcc_Undef,
				THUMB_Bcc_Cond,
				THUMB_B_Uncond,
				THUMB_BL_BLX_Prefix,
				THUMB_BL_Suffix
			};

			size_t cycles = 0;

			size_t pipeline_next_fetch;
			bool pipeline_needs_flush;
			struct Pipeline
			{
				union
				{
					uint16_t halfword;
					uint32_t word;
				};
				uint32_t addr;
				bool filled;
				enum ARM7TDMI_Instr type;
			};
			struct Pipeline pipelines[3];

			void arm_bx(struct Pipeline &instr);
			void arm_b_bl(struct Pipeline &instr);
			void arm_mul_mla(struct Pipeline &instr);
			void arm_mull_mlal(struct Pipeline &instr);
			void arm_swp(struct Pipeline &instr);
			void arm_ldr_str(struct Pipeline &instr);
			void arm_data_proc(struct Pipeline &instr);
			void arm_mrs(struct Pipeline &instr);
			void arm_msr(struct Pipeline &instr);
			void arm_swi(struct Pipeline &instr);
			void arm_ldrh_strh_ldrsb_ldrsh(struct Pipeline &instr);
			void arm_ldm_stm(struct Pipeline &instr);

			void thumb_bx(struct Pipeline &instr);
			void thumb_bcc(struct Pipeline &instr);
			void thumb_b(struct Pipeline &instr);
			void thumb_bl_blx(struct Pipeline &instr);
			void thumb_swi(struct Pipeline &instr);
			void thumb_ldr_relpc(struct Pipeline &instr);
			void thumb_lsl_lsr_asr(struct Pipeline &instr);
			void thumb_mov_cmp_add_sub(struct Pipeline &instr);
			void thumb_ldr_str_reg(struct Pipeline &instr);
			void thumb_ldr_str_imm(struct Pipeline &instr);
			void thumb_add_sub(struct Pipeline &instr);
			void thumb_push_pop(struct Pipeline &instr);
			void thumb_add_sub_sp(struct Pipeline &instr);
			void thumb_data_proc(struct Pipeline &instr);
			void thumb_ldm_stm(struct Pipeline &instr);
			void thumb_add_cmp_mov_hi(struct Pipeline &instr);
			void thumb_ldr_str_sp(struct Pipeline &instr);
			void thumb_add_sp_or_pc(struct Pipeline &instr);
			void thumb_ldrh_strh_ldrsh_ldrsb_reg(struct Pipeline &instr);
			void thumb_ldrh_strh_imm(struct Pipeline &instr);

			void fetch();
			void decode();
			void execute();
			void flush_pipeline()
			{
				pipeline_needs_flush = false;
				pipeline_next_fetch = 0;
				pipelines[0] = { 0 };
				pipelines[1] = { 0 };
				pipelines[2] = { 0 };
			}

			inline void enter_exception(uint8_t vector)
			{
				uint32_t mode = 0;
				uint32_t pc_vector = 0;

				switch (vector)
				{
					// Reset
					default:
					case 0x00:
						mode = fF | SupervisorMode;
						pc_vector = 0x0000;

						R14_svc = R[15];
						SPSR_svc = CPSR;
						printf("[ARM7TDMI] Reset\n");
						break;

					// SWI
					case 0x08:
						mode = SupervisorMode;
						pc_vector = 0x0008;

						R14_svc = R[15] - ((CPSR & fT) ? 2 : 4);
						SPSR_svc = CPSR;

						// AGB::breakpoint = true;
						printf("[ARM7TDMI] SWI\n");
						break;

					// IRQ
					case 0x18:
						mode = IRQMode;
						pc_vector = 0x0018;

						R14_irq = R[15] + 4;
						SPSR_irq = CPSR;

						// AGB::breakpoint = true;
						printf("[ARM7TDMI] IRQ\n");
						break;

					// Undefined Instr.
					/*case 0x04:
						mode = UndefinedMode;
						R13_und = register_read(R13);
						R14_und = R[15];
						SPSR_und = CPSR;

						pc_vector = 0x0004;
						break;

					// Prefetch Abort
					case 0x0C:
						mode = AbortMode;
						R13_abt = register_read(R13);
						R14_abt = R[15];
						SPSR_abt = CPSR;

						pc_vector = 0x000C;
						break;

					// Data Abort
					case 0x10:
						mode = AbortMode;
						R13_abt = register_read(R13);
						R14_abt = R[15];
						SPSR_abt = CPSR;

						pc_vector = 0x0010;
						break;

					// 26-bit Exceeded
					case 0x14:
						mode = SupervisorMode;
						R13_svc = register_read(R13);
						R14_svc = R[15];
						SPSR_svc = CPSR;

						pc_vector = 0x0014;
						break;

					// FIQ
					case 0x1C:
						mode = fF | FIQMode;
						R8_fiq = register_read(R8);
						R9_fiq = register_read(R9);
						R10_fiq = register_read(R10);
						R11_fiq = register_read(R11);
						R12_fiq = register_read(R12);
						R13_fiq = register_read(R13);
						R14_fiq = R[15];
						SPSR_fiq = CPSR;

						pc_vector = 0x001C;
						break;*/
				}

				// Only change CPSR mode once all banked registers have been swapped
				CPSR &= ~(fT | 0b1111);
				CPSR |= (fI | mode);
				R[15] = pc_vector;
				pipeline_needs_flush = true;
			}

			void step()
			{
				if (cycles && cycles--) return;

				execute(); // stage 3
				fetch(); // stage 1
				decode(); // stage 2

				// Service IRQ
				uint16_t IME = AGB::bus.IO[0x208] | (AGB::bus.IO[0x209] << 8);
				uint16_t IF = AGB::bus.IO[0x202] | (AGB::bus.IO[0x203] << 8);
				uint16_t IE = AGB::bus.IO[0x200] | (AGB::bus.IO[0x201] << 8);
				if ((IME & 1) != 0 && (IE & IF) != 0 && (CPSR & fI) == 0)
					cpu.enter_exception(0x18);

				if (pipeline_needs_flush)
					flush_pipeline();
				else
				{
					pipeline_next_fetch = (pipeline_next_fetch + 1) % 3;
					R[15] += (CPSR & fT) ? 2 : 4;
				}
			}
		} cpu;

		/** Bus **/
		static inline struct MemBus
		{
			static inline uint8_t BIOS[0x4000]; // BIOS ROM
			static inline uint8_t EWRAM[0x40000]; // "slow" external RAM
			static inline uint8_t IWRAM[0x8000]; // "fast" internal RAM
			static inline uint8_t IO[0x400];

			// Used by 2D Graphics Engine
			static inline uint8_t PalRAM[0x400];
			static inline uint8_t VRAM[0x18000];
			static inline uint8_t OAM[0x400];

			static inline uint8_t FlashROM[0x2000000];
			static inline uint8_t SRAM[0x10000];
			static inline struct
			{
				uint32_t source_addr;
				int source_adj;
				uint32_t dest_addr;
				int dest_adj;

				bool enabled;
				bool repeat;
				bool use_irq;
				int timing_mode;

				int chunk_size;
				bool chunk_32bit;

				bool game_pak;
			} DMA[4];

			MemBus()
			{
				memset(BIOS, 0, sizeof(BIOS));
				memset(EWRAM, 0, sizeof(EWRAM));
				memset(IWRAM, 0, sizeof(IWRAM));
				memset(IO, 0, sizeof(IO));

				memset(PalRAM, 0, sizeof(PalRAM));
				memset(VRAM, 0, sizeof(VRAM));
				memset(OAM, 0, sizeof(OAM));

				memset(FlashROM, 0, sizeof(FlashROM));
				memset(SRAM, 0, sizeof(SRAM));
			}

			static inline void request_interrupt(uint16_t flag)
			{
				IO[0x202] |= flag & 0xFF;
				IO[0x203] |= flag >> 8;
			}

			static void dma_call(int num);
			static void dma_update(int num);

			static uint8_t read8(uint32_t addr, bool update_reg = true);
			static uint16_t read16(uint32_t addr, bool update_reg = true);
			static uint32_t read32(uint32_t addr, bool update_reg = true);

			static void update_io(uint32_t addr, uint16_t value);
			static void write8(uint32_t addr, uint8_t value, bool update_reg = true);
			static void write16(uint32_t addr, uint16_t value, bool update_reg = true);
			static void write32(uint32_t addr, uint32_t value, bool update_reg = true);
		} bus;

		static inline struct PPU
		{
			static inline uint32_t lcd[240*160];
			size_t x_current;
			uint16_t y_current;
			static inline struct BG
			{
				bool visible;
				bool affine;
				uint8_t priority;
				bool mosaic;
				uint8_t map_block;
				uint8_t map_w;
				uint8_t map_h;
				uint8_t tile_block;
				bool is_8bpp;
				bool wraparound;
				uint16_t offset_x;
				uint16_t offset_y;
				void draw_mode0(uint8_t &lcd_r, uint8_t &lcd_g, uint8_t &lcd_b, int screen_x, int screen_y);
			} BG[4];

			static inline struct OBJ
			{
				bool visible;
				struct ObjAttr
				{
					enum ObjMode
					{
						None = 0,
						Affine = 1,
						Invisible = 2,
						AffineDouble = 3
					} mode;
					int x;
					int y;
					int w;
					int h;

					uint8_t priority;
					bool mosaic;

					bool h_flip;
					bool v_flip;
					uint16_t tile_first_num;

					bool is_8bpp;
					uint8_t palette_bank;
					void draw(uint8_t &lcd_r, uint8_t &lcd_g, uint8_t &lcd_b, int screen_x, int screen_y);
				} attr[128];
			} OBJ;

			static inline struct Window
			{
				bool used;

				int x1;
				int x2;
				int y1;
				int y2;

				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
			} WIN[2];

			static inline struct
			{
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
			} WINOUT;

			static inline struct
			{
				bool used;
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
			} WINOBJ;

			PPU()
			{
				for (int i = 0; i < 240*160; i++)
					lcd[i] = 0x000000FF;
			}

			inline void update_obj()
			{
				for (int i = 0; i < 128; i++)
				{
					int addr = i*8;

					const uint16_t attr0 = AGB::bus.OAM[addr] | (AGB::bus.OAM[addr+1] << 8);
					const uint16_t attr1 = AGB::bus.OAM[addr+2] | (AGB::bus.OAM[addr+3] << 8);
					const uint16_t attr2 = AGB::bus.OAM[addr+4] | (AGB::bus.OAM[addr+5] << 8);
					// const uint16_t attr3 = AGB::bus.OAM[addr+6] | (AGB::bus.OAM[addr+7] << 8);

					OBJ.attr[i].y = attr0 & 0xFF;
					OBJ.attr[i].mode = static_cast<OBJ::ObjAttr::ObjMode>((attr0 >> 8) & 3);
					OBJ.attr[i].mosaic = (attr0 >> 12) & 1;
					OBJ.attr[i].is_8bpp = (attr0 >> 13) & 1;

					OBJ.attr[i].x = attr1 & 0x1FF;
					OBJ.attr[i].h_flip = (attr1 >> 12) & 1;
					OBJ.attr[i].v_flip = (attr1 >> 13) & 1;

					uint8_t shape = (attr0 >> 14) & 3;
					uint8_t size = (attr1 >> 14) & 3;
					if (shape == 2)
					{
						if (size == 3) {
							OBJ.attr[i].w = 32; OBJ.attr[i].h = 64;
						} else if (size == 2) {
							OBJ.attr[i].w = 16; OBJ.attr[i].h = 32;
						} else if (size == 1) {
							OBJ.attr[i].w = 8; OBJ.attr[i].h = 32;
						} else {
							OBJ.attr[i].w = 8; OBJ.attr[i].h = 16;
						}
					}
					else if (shape == 1)
					{
						if (size == 3) {
							OBJ.attr[i].w = 64; OBJ.attr[i].h = 32;
						} else if (size == 2) {
							OBJ.attr[i].w = 32; OBJ.attr[i].h = 16;
						} else if (size == 1) {
							OBJ.attr[i].w = 32; OBJ.attr[i].h = 8;
						} else {
							OBJ.attr[i].w = 16; OBJ.attr[i].h = 8;
						}
					}
					else
					{
						if (size == 3)
							OBJ.attr[i].w = OBJ.attr[i].h = 64;
						else if (size == 2)
							OBJ.attr[i].w = OBJ.attr[i].h = 32;
						else if (size == 1)
							OBJ.attr[i].w = OBJ.attr[i].h = 16;
						else
							OBJ.attr[i].w = OBJ.attr[i].h = 8;
					}

					OBJ.attr[i].tile_first_num = attr2 & 0x3FF;
					OBJ.attr[i].priority = (attr2 >> 10) & 3;
					OBJ.attr[i].palette_bank = (attr2 >> 12) & 0xF;
				}
			}

			inline void draw(int x, int scanline)
			{
				const int pos = (scanline * 240) + x;
				uint8_t r = 0xFF, g = 0xFF, b = 0xFF;

				// *****************
				// BG
				// *****************
				const uint8_t DISPCNT = AGB::bus.IO[0x00];
				const uint8_t mode = DISPCNT & 0b111;
				switch (mode)
				{
					default:
						break;

					case 0:
					case 1:
					case 2:
						{
							// Draw color 0 of BG Palette 0 as backdrop
							uint16_t color = AGB::bus.PalRAM[0] | (AGB::bus.PalRAM[1] << 8);
							r = ((color & 0x1F) * 255) / 31;
							g = ((color >> 5 & 0x1F) * 255) / 31;
							b = ((color >> 10 & 0x1F) * 255) / 31;

							// Sort by priority
							for (int i = 0; i < 4; i++)
							{
								// Draw BG0-3 if matches priority and window conditions fit
								for (int bg = 0; bg < 4; bg++)
								{
									bool draw = BG[bg].visible && BG[bg].priority == i;

									/*if (WIN[0].used || WIN[1].used || WINOBJ.used)
									{
										bool is_winin = false;

										// Check OBJ attributes
										if (OBJ.visible && WINOBJ.used)
										{
											// TO-DO
											is_winin = true;
										}

										else if (WIN[1].used && x >= WIN[1].x1 && x < WIN[1].x2
														&& scanline >= WIN[1].y1 && scanline < WIN[1].y2)
										{
											draw = draw && WIN[1].show_bg[bg];
											is_winin = true;
										}

										else if (WIN[0].used && x >= WIN[0].x1 && x < WIN[0].x2
														&& scanline >= WIN[0].y1 && scanline < WIN[0].y2)
										{
											draw = draw && WIN[0].show_bg[bg];
											is_winin = true;
										}

										if (!is_winin)
											draw = draw && WINOUT.show_bg[bg];
									}*/

									if (draw)
										BG[bg].draw_mode0(r, g, b, x, scanline);
								}
							}
						}
						break;

					case 3:
					case 4:
					case 5:
						BG[2].visible = AGB::bus.IO[0x01] & 0x04;
						if (BG[2].visible)
						{
							uint16_t color = 0;
							if ((DISPCNT & 0b111) >= 4) {
								uint8_t palette_index = AGB::bus.VRAM[((DISPCNT & 0x10) ? 0xA000 : 0x000) + pos];
								color = (AGB::bus.PalRAM[palette_index*2+1] << 8) | AGB::bus.PalRAM[palette_index*2];
							} else {
								color = (AGB::bus.VRAM[pos*2+1] << 8) | AGB::bus.VRAM[pos*2];
							}

							r = ((color & 0x1F) * 255) / 31;
							g = ((color >> 5 & 0x1F) * 255) / 31;
							b = ((color >> 10 & 0x1F) * 255) / 31;
						}
						break;
				}

				// *****************
				// OBJ
				// *****************
				if (OBJ.visible)
				{
					for (int i = 0; i < 128; i++)
					{
						if (x >= OBJ.attr[i].x && x < (OBJ.attr[i].x + OBJ.attr[i].w)
						 && scanline >= OBJ.attr[i].y && scanline < (OBJ.attr[i].y + OBJ.attr[i].h))
						{
							OBJ.attr[i].draw(r, g, b, x, scanline);
						}
					}
				}

				// Apply dark filter (3DS VC)
				// r = (r << 7) / 181;
				// g = (g << 7) / 181;
				// b = (b << 7) / 181;

				lcd[pos] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
			}
			void step();
			void reset()
			{
				x_current = 0;
				y_current = 0;

				BG[0] = {0};
				BG[1] = {0};
				BG[2] = {0};
				BG[3] = {0};
			}
		} ppu;

		static inline struct Timers
		{
			uint16_t counter[4];
			uint16_t reload[4];
			int divisor[4];
			bool overflowed[4];
			int cycles[4];
			bool countup_timing[4];
			bool irq[4];
			bool active[4];

			void reset()
			{
				active[0] = active[1] = active[2] = active[3] = false;
				cycles[0] = cycles[1] = cycles[2] = cycles[3] = 0;
				divisor[0] = divisor[1] = divisor[2] = divisor[3] = 1;
				counter[0] = counter[1] = counter[2] = counter[3] = 0;
				reload[0] = reload[1] = reload[2] = reload[3] = 0;
			}

			void increment(int i)
			{
				if (counter[i] == 0xFFFF)
				{
					// printf("[TM%d] Overflow\n", i);
					counter[i] = reload[i];
					overflowed[i] = true;

					if (irq[i])
						AGB::bus.request_interrupt(i == 3 ? 0x40
												 : i == 2 ? 0x20
												 : i == 1 ? 0x10
												 : 0x08);
				}
				else
					counter[i]++;

				AGB::bus.write16(0x04000100 + (i << 2), counter[i], false);
			}

			void step()
			{
				for (int i = 0; i < 4; i++)
				{
					if (!active[i])
						continue;

					if (i > 0 && overflowed[i - 1] && countup_timing[i])
					{
						increment(i);
						overflowed[i - 1] = false;
					}
					else
					{
						cycles[i]++;
						while (cycles[i] >= divisor[i])
						{
							cycles[i] -= divisor[i];
							increment(i);
						}
					}
				}
			}

			Timers()
			{
				reset();
			}
		}
		timers;

		uint32_t *get_video() { return ppu.lcd; }
		inline void set_keypad_input(uint16_t bit, bool set)
		{
			uint16_t reg = bus.IO[0x130] | (bus.IO[0x131] << 8);
			reg = set ? (reg & ~bit) : (reg | bit);
			bus.IO[0x130] = reg & 0xFF;
			bus.IO[0x131] = reg >> 8;
		}

		/** Main **/
		AGB()
		{
		}
		static inline bool must_log = false;
		static inline bool breakpoint = false;

		void reset()
		{
			cpu = ARM7TDMI(); // calls cpu.reset() and flushes pipeline

			// Clean volatile memory
			memset(bus.EWRAM, 0, sizeof(bus.EWRAM));
			memset(bus.IWRAM, 0, sizeof(bus.IWRAM));
			memset(bus.IO, 0, sizeof(bus.IO));
			memset(bus.PalRAM, 0, sizeof(bus.PalRAM));
			memset(bus.VRAM, 0, sizeof(bus.VRAM));
			memset(bus.OAM, 0, sizeof(bus.OAM));
			memset(bus.SRAM, 0, sizeof(bus.SRAM));

			bus.IO[0x130] = bus.IO[0x131] = 0xFF; // KEYINPUT
			bus.IO[0x089] = 0x02; // SOUNDBIAS

			ppu.reset();
			timers.reset();

			int data = 0;
			for (int i = 0; i < 256; i++)
				data += bus.FlashROM[i];
			if (data > 0)
			{
				// skip BIOS boot sequence
				cpu.R[15] = 0x08000000;
				cpu.R[13] = 0x03007F00;
				cpu.R13_irq = 0x03007FA0;
				cpu.R13_svc = 0x03007FE0;
				bus.IO[0x300] = 0x01; // POSTFLG
			}
		}

		void step()
		{
			breakpoint = false;
			cpu.step();
			ppu.step();
			timers.step();
		}

		void run_frame()
		{
			for (int i = 0; i < 280896; i++) {
				step();
				if (breakpoint) return;
			}
		}

		void load_file(uint32_t addr, const char* path)
		{
			std::ifstream rom(path, std::ios::binary);
			if (rom.is_open())
			{
				rom.seekg(0, std::ios::end);
				size_t size = static_cast<size_t>(rom.tellg());

				rom.seekg(0, std::ios::beg);
				if (addr == 0x00000000)
					rom.read((char*)&bus.BIOS[0], 0x4000);
				else
					rom.read((char*)&bus.FlashROM[0], size);

				rom.close();
			}
		}
	};
}