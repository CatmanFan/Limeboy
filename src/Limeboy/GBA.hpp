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
			uint32_t CPSR;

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

			enum A7TDMI_CondFlags
			{
				fN = 0x80000000,
				fZ = 0x40000000,
				fC = 0x20000000,
				fV = 0x10000000,
				fI = 0x00000080,
				fF = 0x00000040,
				fT = 0x00000020
			};
			enum A7TDMI_ModeFlags
			{
				UserMode = 0b10000,
				FIQMode = 0b10001,
				IRQMode = 0b10010,
				SupervisorMode = 0b10011,
				AbortMode = 0b10111,
				UndefinedMode = 0b11011,
				SystemMode = 0b11111,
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

			void arm_shift_reg_alu(uint32_t &value, bool &carry_out, uint8_t opcode, uint8_t Rm);
			void arm_shift_reg_ldr_str(uint32_t &value, uint8_t opcode, uint8_t Rm);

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

			void enter_exception(uint8_t vector)
			{
				switch (vector)
				{
					// Reset
					default:
					case 0x00:
						R14_svc = R[15];
						SPSR_svc = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | fF | SupervisorMode;
						R[15] = 0x0000'0000;
						break;

					// Undefined Instr.
					case 0x04:
						R14_und = R[15];
						SPSR_und = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | UndefinedMode;
						R[15] = 0x0000'0004;
						break;

					// SWI
					case 0x08:
						R14_svc = R[15] - ((CPSR & fT) ? 2 : 4); // hotfix
						SPSR_svc = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | SupervisorMode;
						R[15] = 0x0000'0008;
						break;

					// Prefetch Abort
					case 0x0C:
						R14_abt = R[15];
						SPSR_abt = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | AbortMode;
						R[15] = 0x0000'000C;
						break;

					// Data Abort
					case 0x10:
						R14_abt = R[15];
						SPSR_abt = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | AbortMode;
						R[15] = 0x0000'0010;
						break;

					// 26-bit Exceeded
					case 0x14:
						R14_svc = R[15];
						SPSR_svc = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | SupervisorMode;
						R[15] = 0x0000'0014;
						break;

					// IRQ
					case 0x18:
						R14_irq = R[15] + 4; // hotfix
						SPSR_irq = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | IRQMode;
						R[15] = 0x0000'0018;
						break;

					// FIQ
					case 0x1C:
						R14_fiq = R[15];
						SPSR_fiq = CPSR;
						CPSR &= ~(fT | SystemMode);
						CPSR |= fI | fF | FIQMode;
						R[15] = 0x0000'001C;
						break;
				}
			}

			void step()
			{
				if (cycles && cycles--) return;

				execute(); // stage 3
				fetch(); // stage 1
				decode(); // stage 2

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

			static void dma_call(int num)
			{
				if (DMA[num].enabled)
				{
					/*printf("[DMA%d] Transferring %d %s from %08X to %08X\n", num,
							DMA[num].chunk_size,
							DMA[num].chunk_32bit ? "words" : "halfwords",
							DMA[num].source_addr,
							DMA[num].dest_addr);
					printf("       Repeat: %d, IRQ: %d, Timing: %d, DestCtrl: %d, SrcCtrl: %d\n",
							DMA[num].repeat,
							DMA[num].use_irq,
							DMA[num].timing_mode,
							DMA[num].dest_adj,
							DMA[num].source_adj);*/

					for (int i = 0; i < DMA[num].chunk_size; i++)
					{
						uint32_t dest_addr = DMA[num].dest_addr;
						uint32_t source_addr = DMA[num].source_addr;

						if (DMA[num].chunk_32bit)
							write32(dest_addr, read32(source_addr, false), false);
						else
							write16(dest_addr, read16(source_addr, false), false);

						switch (DMA[num].dest_adj)
						{
							default:
							case 0:
								dest_addr += DMA[num].chunk_32bit ? 4 : 2;
								break;
							case 1:
								dest_addr -= DMA[num].chunk_32bit ? 4 : 2;
								break;
							case 2:
								// Do nothing
								break;
							case 3: // Reset at repeat
								dest_addr += DMA[num].chunk_32bit ? 4 : 2;
								break;
						}

						switch (DMA[num].source_adj)
						{
							default:
							case 0:
								source_addr += DMA[num].chunk_32bit ? 4 : 2;
								break;
							case 1:
								source_addr -= DMA[num].chunk_32bit ? 4 : 2;
								break;
							case 2:
							case 3:
								// Do nothing
								break;
						}
					}

					if (DMA[num].use_irq)
						AGB::bus.request_interrupt(num == 3 ? 0x0800 : num == 2 ? 0x0400 : num == 1 ? 0x0200 : 0x0100);

					// Automatically disable if repeat is not set, else hold until condition is next true.
					if (!DMA[num].repeat)
					{
						DMA[num].enabled = false;

						int offset = num * 12;
						uint16_t control = 0;
						control |= (DMA[num].dest_adj & 3) << 5;
						control |= (DMA[num].source_adj & 3) << 7;
						control |= DMA[num].repeat << 9;
						control |= DMA[num].chunk_32bit << 10;
						control |= DMA[num].game_pak << 11;
						control |= (DMA[num].timing_mode & 3) << 12;
						control |= DMA[num].use_irq << 14;
						control |= DMA[num].enabled << 15;
						write16(0x040000BA + offset, control, false);
					}
				}
			}

			static void dma_update(int num)
			{
				int offset = num * 12;
				uint16_t control = read16(0x040000BA + offset, false);
				DMA[num] =
				{
					.source_addr  = read32(0x040000B0 + offset, false),
					.source_adj = control >> 5 & 3,
					.dest_addr    = read32(0x040000B4 + offset, false),
					.dest_adj = control >> 7 & 3,

					.enabled = (control & 0x8000) != 0,
					.repeat = (control & 0x0200) != 0,
					.use_irq = (control & 0x4000) != 0,
					.timing_mode = control >> 12 & 3,

					.chunk_size   = read16(0x040000B8 + offset, false),
					.chunk_32bit = (control & 0x0400) != 0,

					.game_pak = (control & 0x0800) != 0
				};

				if (DMA[num].chunk_size == 0)
					DMA[num].chunk_size = num == 3 ? 0x10000 : 0x4000;

				if (DMA[num].timing_mode == 0)
					dma_call(num);
			}

			static uint8_t read8(uint32_t addr, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x00000000:
						addr &= 0x3FFF;
						return BIOS[addr];
					case 0x02000000:
						addr &= 0x3FFFF;
						return EWRAM[addr];
					case 0x03000000:
						addr &= 0x7FFF;
						return IWRAM[addr];
					case 0x04000000:
						addr &= 0x3FF;
						return IO[addr];
					case 0x05000000:
						addr &= 0x3FF;
						return PalRAM[addr];
					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;
						return VRAM[addr];
					case 0x07000000:
						addr &= 0x3FF;
						return OAM[addr];
					case 0x08000000:
					case 0x09000000:
					case 0x0A000000:
					case 0x0B000000:
					case 0x0C000000:
					case 0x0D000000:
						addr &= 0x1FFFFFF;
						return FlashROM[addr];
					default:
						// 32KB is mirrored twice, then 64KB onwards.
						if (addr >= 0x0E000000 && addr <= 0x0FFFFFFF)
						{
							addr &= (addr < 0x0E010000) ? 0x7FFF : 0xFFFF;
							return SRAM[addr];
						}
						return 0;
				}
			}
			static uint16_t read16(uint32_t addr, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x00000000:
						addr &= 0x3FFF;
						return BIOS[addr] | (BIOS[addr+1] << 8);
					case 0x02000000:
						addr &= 0x3FFFF;
						return EWRAM[addr] | (EWRAM[addr+1] << 8);
					case 0x03000000:
						addr &= 0x7FFF;
						return IWRAM[addr] | (IWRAM[addr+1] << 8);
					case 0x04000000:
						addr &= 0x3FF;
						return IO[addr] | (IO[addr+1] << 8);
					case 0x05000000:
						addr &= 0x3FF;
						return PalRAM[addr] | (PalRAM[addr+1] << 8);
					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;
						return VRAM[addr] | (VRAM[addr+1] << 8);
					case 0x07000000:
						addr &= 0x3FF;
						return OAM[addr] | (OAM[addr+1] << 8);
					case 0x08000000:
					case 0x09000000:
					case 0x0A000000:
					case 0x0B000000:
					case 0x0C000000:
					case 0x0D000000:
						addr &= 0x1FFFFFF;
						return FlashROM[addr] | (FlashROM[addr+1] << 8);
					default:
						return 0;
				}
			}
			static uint32_t read32(uint32_t addr, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x00000000:
						addr &= 0x3FFF;
						return BIOS[addr] | (BIOS[addr+1] << 8) | (BIOS[addr+2] << 16) | (BIOS[addr+3] << 24);
					case 0x02000000:
						addr &= 0x3FFFF;
						return EWRAM[addr] | (EWRAM[addr+1] << 8) | (EWRAM[addr+2] << 16) | (EWRAM[addr+3] << 24);
					case 0x03000000:
						addr &= 0x7FFF;
						return IWRAM[addr] | (IWRAM[addr+1] << 8) | (IWRAM[addr+2] << 16) | (IWRAM[addr+3] << 24);
					case 0x04000000:
						addr &= 0x3FF;
						return IO[addr] | (IO[addr+1] << 8) | (IO[addr+2] << 16) | (IO[addr+3] << 24);
					case 0x05000000:
						addr &= 0x3FF;
						return PalRAM[addr] | (PalRAM[addr+1] << 8) | (PalRAM[addr+2] << 16) | (PalRAM[addr+3] << 24);
					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;
						return VRAM[addr] | (VRAM[addr+1] << 8) | (VRAM[addr+2] << 16) | (VRAM[addr+3] << 24);
					case 0x07000000:
						addr &= 0x3FF;
						return OAM[addr] | (OAM[addr+1] << 8) | (OAM[addr+2] << 16) | (OAM[addr+3] << 24);
					case 0x08000000:
					case 0x09000000:
					case 0x0A000000:
					case 0x0B000000:
					case 0x0C000000:
					case 0x0D000000:
						addr &= 0x1FFFFFF;
						return FlashROM[addr] | (FlashROM[addr+1] << 8) | (FlashROM[addr+2] << 16) | (FlashROM[addr+3] << 24);
					default:
						return 0;
				}
			}

			static void update_io(uint32_t addr, uint16_t value)
			{
				if (addr != 0x202)
				{
					if (addr == 0 && ((value & 3) != (IO[addr] & 3) || (value & 3) == 0))
						printf("Mode%d set\n", value & 3);

					IO[addr] = value & 0xFF;
					IO[addr+1] = value >> 8;
				}

				switch (addr)
				{
					default:
						break;

					// DISPCNT
					case 0x000:
					{
						AGB::ppu.BG[2].affine = (value & 3) >= 1;
						AGB::ppu.BG[3].affine = (value & 3) == 2;
						AGB::ppu.BG[0].visible = (value & 0x0100) != 0;
						AGB::ppu.BG[1].visible = (value & 0x0200) != 0;
						AGB::ppu.BG[2].visible = (value & 0x0400) != 0;
						AGB::ppu.BG[3].visible = (value & 0x0800) != 0;
						AGB::ppu.OBJ.visible = (value & 0x1000) != 0;
						AGB::ppu.WIN[0].used = (value & 0x2000) != 0;
						AGB::ppu.WIN[1].used = (value & 0x4000) != 0;
						AGB::ppu.WINOBJ.used = (value & 0x8000) != 0;
						break;
					}

					case 0x008:
					case 0x00A:
					case 0x00C:
					case 0x00E:
					{
						uint8_t i = (addr - 0x008) >> 1;

						AGB::ppu.BG[i].priority = value & 0b11;
						AGB::ppu.BG[i].tile_block = value >> 2 & 0b11;
						AGB::ppu.BG[i].mosaic = value >> 6 & 1;
						AGB::ppu.BG[i].is_8bit = value >> 7 & 1;
						AGB::ppu.BG[i].map_block = value >> 8 & 0x1F;
						AGB::ppu.BG[i].wraparound = value >> 13 & 1;

						switch (value >> 14 & 0b11)
						{
							default:
							case 0b00:
								AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 32;
								break;

							case 0b01:
								AGB::ppu.BG[i].map_w = 64;
								AGB::ppu.BG[i].map_h = 32;
								break;

							case 0b10:
								AGB::ppu.BG[i].map_w = 32;
								AGB::ppu.BG[i].map_h = 64;
								break;

							case 0b11:
								AGB::ppu.BG[i].map_w = AGB::ppu.BG[i].map_h = 64;
								break;
						}
						break;
					}

					case 0x010:
					case 0x014:
					case 0x018:
					case 0x01C:
					{
						uint8_t i = (addr - 0x010) >> 2;
						AGB::ppu.BG[i].offset_x = value;
						break;
					}

					case 0x012:
					case 0x016:
					case 0x01A:
					case 0x01E:
					{
						uint8_t i = (addr - 0x012) >> 2;
						AGB::ppu.BG[i].offset_y = value;
						break;
					}

					case 0x040:
						AGB::ppu.WIN[0].x2 = value & 0xFF;
						AGB::ppu.WIN[0].x1 = value >> 8;
						if (AGB::ppu.WIN[0].x1 > AGB::ppu.WIN[0].x2 || AGB::ppu.WIN[0].x2 > 240)
							AGB::ppu.WIN[0].x2 = 240;
						break;
					case 0x042:
						AGB::ppu.WIN[1].x2 = value & 0xFF;
						AGB::ppu.WIN[1].x1 = value >> 8;
						if (AGB::ppu.WIN[1].x1 > AGB::ppu.WIN[1].x2 || AGB::ppu.WIN[1].x2 > 240)
							AGB::ppu.WIN[1].x2 = 240;
						break;
					case 0x044:
						AGB::ppu.WIN[0].y2 = value & 0xFF;
						AGB::ppu.WIN[0].y1 = value >> 8;
						break;
					case 0x046:
						AGB::ppu.WIN[1].y2 = value & 0xFF;
						AGB::ppu.WIN[1].y1 = value >> 8;
						break;
					case 0x048:
						AGB::ppu.WIN[0].show_bg[0] = (value & 0x0001) != 0;
						AGB::ppu.WIN[0].show_bg[1] = (value & 0x0002) != 0;
						AGB::ppu.WIN[0].show_bg[2] = (value & 0x0004) != 0;
						AGB::ppu.WIN[0].show_bg[3] = (value & 0x0008) != 0;
						AGB::ppu.WIN[0].show_obj = (value & 0x0010) != 0;
						AGB::ppu.WIN[0].color_special_effect = (value & 0x0020) != 0;

						AGB::ppu.WIN[1].show_bg[0] = (value & 0x0100) != 0;
						AGB::ppu.WIN[1].show_bg[1] = (value & 0x0200) != 0;
						AGB::ppu.WIN[1].show_bg[2] = (value & 0x0400) != 0;
						AGB::ppu.WIN[1].show_bg[3] = (value & 0x0800) != 0;
						AGB::ppu.WIN[1].show_obj = (value & 0x1000) != 0;
						AGB::ppu.WIN[1].color_special_effect = (value & 0x2000) != 0;
						break;
					case 0x04A:
						AGB::ppu.WINOUT.show_bg[0] = (value & 0x0001) != 0;
						AGB::ppu.WINOUT.show_bg[1] = (value & 0x0002) != 0;
						AGB::ppu.WINOUT.show_bg[2] = (value & 0x0004) != 0;
						AGB::ppu.WINOUT.show_bg[3] = (value & 0x0008) != 0;
						AGB::ppu.WINOUT.show_obj = (value & 0x0010) != 0;
						AGB::ppu.WINOUT.color_special_effect = (value & 0x0020) != 0;

						AGB::ppu.WINOBJ.show_bg[0] = (value & 0x0100) != 0;
						AGB::ppu.WINOBJ.show_bg[1] = (value & 0x0200) != 0;
						AGB::ppu.WINOBJ.show_bg[2] = (value & 0x0400) != 0;
						AGB::ppu.WINOBJ.show_bg[3] = (value & 0x0800) != 0;
						AGB::ppu.WINOBJ.show_obj = (value & 0x1000) != 0;
						AGB::ppu.WINOBJ.color_special_effect = (value & 0x2000) != 0;
						break;

					// DMA is written from smallest (0xB0) to largest (0xB3), highest to lowest priority (DMA0->3).
					// Word count+control are treated as a single 32-bit register
					case 0x0BA:
						dma_update(0);
						break;
					case 0x0C6:
						dma_update(1);
						break;
					case 0x0D2:
						dma_update(2);
						break;
					case 0x0DE:
						dma_update(3);
						break;

					case 0x100:
					case 0x104:
					case 0x108:
					case 0x10C:
					{
						// printf("Timer%d write 16\n", (addr - 0x100) / 4);
						uint8_t i = (addr - 0x100) >> 2;
						AGB::timers.reload[i] = value;
						break;
					}

					case 0x102:
					case 0x106:
					case 0x10A:
					case 0x10E:
					{
						// printf("Timer%d control write 16\n", (addr - 0x100) / 4);
						uint8_t i = (addr - 0x102) >> 2;

						AGB::timers.divisor[i] = (value & 3) == 3 ? 1024
										  : (value & 3) == 2 ? 256
										  : (value & 3) == 1 ? 64
										  : 1;
						AGB::timers.countup_timing[i] = (value & 0x04) != 0;
						if (AGB::timers.active[i] != (value & 0x40))
							AGB::timers.counter[i] = AGB::timers.reload[i];
						AGB::timers.active[i] = (value & 0x40) != 0;
						AGB::timers.irq[i] = (value & 0x80) != 0;
						break;
					}

					case 0x202:
					{
						IO[addr] &= ~(value & 0xFF);
						IO[addr+1] &= ~(value >> 8);
						break;
					}
				}
			}

			static void write8(uint32_t addr, uint8_t value, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x02000000:
						addr &= 0x3FFFF;
						EWRAM[addr] = value;
						break;

					case 0x03000000:
						addr &= 0x7FFF;
						IWRAM[addr] = value;
						break;

					case 0x04000000:
						addr &= 0x3FF;
						if (update_reg)
						{
							if (addr & 1)
								update_io(addr & ~1, IO[addr & ~1] | (value << 8));
							else
								IO[addr] = value;
						}
						else
						{
							if (addr == 0x203) {
								printf("write IF (8b)\n");
								IO[addr] &= ~value;
							}
							else
								IO[addr] = value;
						}
						break;

					case 0x05000000:
						// Copy write to upper 8-bits of halfword (STRB)
						addr &= 0x3FF;
						PalRAM[addr] = value;
						PalRAM[addr+1] = value;
						break;

					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;

						// Copy write to upper 8-bits of halfword (STRB to BG)
						if (addr < ((IO[0] & 0b111) >= 3 ? 0x14000 : 0x10000))
						{
							VRAM[addr] = value;
							VRAM[addr+1] = value;
						}
						break;

					default:
						// 32KB is mirrored twice, then 64KB onwards.
						if (addr >= 0x0E000000 && addr <= 0x0FFFFFFF)
						{
							addr &= (addr < 0x0E010000) ? 0x7FFF : 0xFFFF;
							SRAM[addr] = value;
						}
						break;
				}
			}
			static void write16(uint32_t addr, uint16_t value, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x02000000:
						addr &= 0x3FFFF;
						EWRAM[addr] = value & 0xFF;
						EWRAM[addr+1] = value >> 8;
						break;

					case 0x03000000:
						addr &= 0x7FFF;
						IWRAM[addr] = value & 0xFF;
						IWRAM[addr+1] = value >> 8;
						break;

					case 0x04000000:
						addr &= 0x3FF;
						if (update_reg)
							update_io(addr, value);
						else
						{
							if (addr == 0x202) {
								IO[addr] &= ~(value & 0xFF);
								IO[addr+1] &= ~(value >> 8);
							}
							else {
								IO[addr] = value & 0xFF;
								IO[addr+1] = value >> 8;
							}
						}
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8;
						break;

					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;
						VRAM[addr] = value & 0xFF;
						VRAM[addr+1] = value >> 8;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value & 0xFF;
						OAM[addr+1] = value >> 8;
						break;

					default:
						break;
				}
			}
			static void write32(uint32_t addr, uint32_t value, bool update_reg = true)
			{
				switch (addr & 0xFF000000)
				{
					case 0x02000000:
						addr &= 0x3FFFF;
						EWRAM[addr] = value & 0xFF;
						EWRAM[addr+1] = value >> 8 & 0xFF;
						EWRAM[addr+2] = value >> 16 & 0xFF;
						EWRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x03000000:
						addr &= 0x7FFF;
						IWRAM[addr] = value & 0xFF;
						IWRAM[addr+1] = value >> 8 & 0xFF;
						IWRAM[addr+2] = value >> 16 & 0xFF;
						IWRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x04000000:
						addr &= 0x3FF;
						if (update_reg) {
							update_io(addr, value & 0xFFFF);
							update_io(addr+2, value >> 16);
						}
						else {
							IO[addr] = value & 0xFF;
							IO[addr+1] = value >> 8 & 0xFF;
							IO[addr+2] = value >> 16 & 0xFF;
							IO[addr+3] = value >> 24 & 0xFF;
						}
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8 & 0xFF;
						PalRAM[addr+2] = value >> 16 & 0xFF;
						PalRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x06000000:
						addr &= 0x1FFFF;
						if (addr >= 0x18000)
							addr &= 0x7FFF;
						VRAM[addr] = value & 0xFF;
						VRAM[addr+1] = value >> 8 & 0xFF;
						VRAM[addr+2] = value >> 16 & 0xFF;
						VRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value & 0xFF;
						OAM[addr+1] = value >> 8 & 0xFF;
						OAM[addr+2] = value >> 16 & 0xFF;
						OAM[addr+3] = value >> 24 & 0xFF;
						break;

					default:
						break;
				}
			}

			static void request_interrupt(uint16_t flag)
			{
				uint16_t IE = read16(0x04000200, false);

				if ((IO[0x208] & 1) // interrupts not disabled...
				 && (IE & flag) // ...and corresponding flag is enabled...
				 && !(cpu.CPSR & ARM7TDMI::fI)) // ...and CPSR no interrupt bit is unset
				{
					// then request interrupt
					// printf("requested interrupt %02X\n", flag);

					// This is done manually
					uint16_t IF = IO[0x202] | (IO[0x203] << 8);
					IF |= flag;
					IO[0x202] = IF & 0xFF;
					IO[0x203] = IF >> 8 & 0xFF;

					cpu.enter_exception(0x18);
				}
			}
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
				bool is_8bit;
				bool wraparound;
				uint16_t offset_x;
				uint16_t offset_y;
				void draw_mode0(int screen_x, int screen_y);
			} BG[4];

			static inline struct OBJ
			{
				bool visible;
				struct ObjAttr
				{
					bool visible;

					// Attribute 0
					uint8_t y;
					bool rotation_scale;
					bool double_sized;
					uint8_t mode;
					bool mosaic;
					uint8_t shape;

					// Attribute 1
					uint16_t x;
					bool h_flip;
					bool v_flip;
					uint8_t w;
					uint8_t h;
					uint16_t tile_num;
				} attr[128];
			} OBJ;

			static inline struct Window
			{
				bool used;

				uint8_t x1;
				uint8_t x2;
				uint8_t y1;
				uint8_t y2;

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
					{
						AGB::bus.request_interrupt(i == 3 ? 0x40 : i == 2 ? 0x20 : i == 1 ? 0x10 : 0x08);
					}
				}
				else
					counter[i]++;

				AGB::bus.write16(0x4000100 + (i << 2), counter[i], false);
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
						if (cycles[i] >= divisor[i])
						{
							cycles[i] = 0;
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
		void set_keypad_input(uint16_t bit, bool set) { uint16_t reg = bus.read16(0x04000130); bus.write16(0x04000130, set ? (reg & ~bit) : (reg | bit)); }

		/** Main **/
		AGB()
		{
		}
		static inline bool must_log = false;

		void reset()
		{
			cpu = ARM7TDMI();
			cpu.reset();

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
				cpu.register_set(ARM7TDMI::PC, 0x08000000);
				bus.IO[0x300] = 0x01; // POSTFLG
			}
		}

		void step()
		{
			cpu.step();
			ppu.step();
			timers.step();
		}

		void run_frame()
		{
			for (int i = 0; i < 280896; i++) {
				step();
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