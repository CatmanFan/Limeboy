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

			struct Transaction
			{
				uint32_t kind;
				uint32_t size;
				uint32_t addr;
				uint32_t data;
				uint32_t cycle;
				uint32_t access;

				uint32_t opcode;
				uint32_t base_addr;

				bool written;
			};
			std::vector<struct Transaction> transactions;
			struct Unpredictable
			{
				bool R[16];
				bool R8_fiq, R9_fiq, R10_fiq, R11_fiq, R12_fiq, R13_fiq, R14_fiq, SPSR_fiq;
				bool R13_svc, R14_svc, SPSR_svc;
				bool R13_abt, R14_abt, SPSR_abt;
				bool R13_irq, R14_irq, SPSR_irq;
				bool R13_und, R14_und, SPSR_und;
				bool CPSR;
				Unpredictable()
				{
					R[0] = false;
					R[1] = false;
					R[2] = false;
					R[3] = false;
					R[4] = false;
					R[5] = false;
					R[6] = false;
					R[7] = false;
					R[8] = false;
					R[9] = false;
					R[10] = false;
					R[11] = false;
					R[12] = false;
					R[13] = false;
					R[14] = false;
					R[15] = false;
					R8_fiq = R9_fiq = R10_fiq = R11_fiq = R12_fiq = R13_fiq = R14_fiq = SPSR_fiq = false;
					R13_svc = R14_svc = SPSR_svc = false;
					R13_abt = R14_abt = SPSR_abt = false;
					R13_irq = R14_irq = SPSR_irq = false;
					R13_und = R14_und = SPSR_und = false;
					CPSR = false;
				}
			} unpredictable;

			enum A7TDMI_Regs
			{
				R0,
				R1,
				R2,
				R3,
				R4,
				R5,
				R6,
				R7,
				R8,
				R9,
				R10,
				R11,
				R12,
				R13,
				R14,
				R15,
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

			inline void modeSwitch(enum A7TDMI_ModeFlags mode)
			{
				;
			}

			void reset()
			{
				R14_svc = R[15];
				SPSR_svc = CPSR;
				CPSR &= ~0x1F;
				CPSR |= 0b10011 | fI | fF;
				CPSR &= ~fT;

				R[15] = 0x00000000;
			}

			uint32_t register_read(int index, int pc_offset = 0);
			void register_set(int index, uint32_t value);
			void register_unpredictable(int index);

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

				flush_pipeline();

				// Imitates reset behaviour
				// Copy PC and CPSR to R14_svc and SPSR_svc, then sets them to values prescribed in ARM Architecture Reference Manual.
				SPSR_svc = CPSR;
				CPSR = 0b1'1'010011;
				R14_svc = R[15];
				R[15] = 0x00000000;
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

			void arm_shift_reg(uint8_t opcode, uint8_t Rm, uint32_t &value, bool &carry_out);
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

			void execute_irq()
			{
				R13_irq = register_read(R13);
				R14_irq = R[15] + (CPSR & fT ? 2 : 4);
				SPSR_irq = CPSR;
				CPSR &= ~SystemMode;
				CPSR &= ~fT;
				CPSR |= IRQMode;
				CPSR |= fI;
				R[15] = 0x00000018; // switch PC to BIOS IRQ vector
				pipeline_needs_flush = true;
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
					printf("[DMA%d] Transferring %d %s from %08X to %08X\n", num,
							DMA[num].chunk_size,
							DMA[num].chunk_32bit ? "words" : "halfwords",
							DMA[num].source_addr,
							DMA[num].dest_addr);
					printf("       Repeat: %d, IRQ: %d, Timing: %d, DestCtrl: %d, SrcCtrl: %d\n",
							DMA[num].repeat,
							DMA[num].use_irq,
							DMA[num].timing_mode,
							DMA[num].dest_adj,
							DMA[num].source_adj);

					for (int i = 0; i < DMA[num].chunk_size; i++)
					{
						uint32_t dest_addr = DMA[num].dest_addr;
						uint32_t source_addr = DMA[num].source_addr;

						if (DMA[num].chunk_32bit)
							write32_raw(dest_addr, read32_raw(source_addr));
						else
							write16_raw(dest_addr, read16_raw(source_addr));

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
						write16_raw(0x040000BA + offset, control);
					}
				}
			}

			static void dma_update(int num)
			{
				int offset = num * 12;
				uint16_t control = read16_raw(0x040000BA + offset);
				DMA[num] =
				{
					.source_addr  = read32_raw(0x040000B0 + offset),
					.source_adj = control >> 5 & 3,
					.dest_addr    = read32_raw(0x040000B4 + offset),
					.dest_adj = control >> 7 & 3,

					.enabled = (control & 0x8000) != 0,
					.repeat = (control & 0x0200) != 0,
					.use_irq = (control & 0x4000) != 0,
					.timing_mode = control >> 12 & 3,

					.chunk_size   = read16_raw(0x040000B8 + offset),
					.chunk_32bit = (control & 0x0400) != 0,

					.game_pak = (control & 0x0800) != 0
				};

				if (DMA[num].chunk_size == 0)
					DMA[num].chunk_size = num == 3 ? 0x10000 : 0x4000;

				if (DMA[num].timing_mode == 0)
					dma_call(num);
			}

			static uint8_t read8_raw(uint32_t addr)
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
						addr &= 0x17FFF;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							return SRAM[addr & 0xFFFF];
						}
						return 0;
				}
			}
			static uint16_t read16_raw(uint32_t addr)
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
						addr &= 0x17FFF;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							return SRAM[addr] | (SRAM[addr+1] << 8);
						}
						return 0;
				}
			}
			static uint32_t read32_raw(uint32_t addr)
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
						addr &= 0x17FFF;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							return SRAM[addr] | (SRAM[addr+1] << 8) | (SRAM[addr+2] << 16) | (SRAM[addr+3] << 24);
						}
						return 0;
				}
			}

			static void write8_raw(uint32_t addr, uint8_t value)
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
						IO[addr] = value;
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
						VRAM[addr] = value;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value;
						break;

					default:
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr & 0xFFFF] = value;
						}
						break;
				}
			}
			static void write16_raw(uint32_t addr, uint16_t value)
			{
				switch (addr & 0xFF000000)
				{
					case 0x02000000:
						addr &= 0x3FFFF;
						EWRAM[addr] = value & 0xFF;
						EWRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x03000000:
						addr &= 0x7FFF;
						IWRAM[addr] = value & 0xFF;
						IWRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x04000000:
						addr &= 0x3FF;
						IO[addr] = value & 0xFF;
						IO[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
						VRAM[addr] = value & 0xFF;
						VRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value & 0xFF;
						OAM[addr+1] = value >> 8 & 0xFF;
						break;

					default:
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr] = value & 0xFF;
							SRAM[addr+1] = value >> 8 & 0xFF;
						}
						break;
				}
			}
			static void write32_raw(uint32_t addr, uint32_t value)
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
						IO[addr] = value & 0xFF;
						IO[addr+1] = value >> 8 & 0xFF;
						IO[addr+2] = value >> 16 & 0xFF;
						IO[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8 & 0xFF;
						PalRAM[addr+2] = value >> 16 & 0xFF;
						PalRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr] = value & 0xFF;
							SRAM[addr+1] = value >> 8 & 0xFF;
							SRAM[addr+2] = value >> 16 & 0xFF;
							SRAM[addr+3] = value >> 24 & 0xFF;
						}
						break;
				}
			}

			static uint8_t read8(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+1) return cpu.transactions[i].data >> 8 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+2) return cpu.transactions[i].data >> 16 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+3) return cpu.transactions[i].data >> 24 & 0xFF;
				}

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
						addr &= 0x17FFF;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF) return SRAM[addr & 0xFFFF];
						return 0;
				}
			}
			static uint16_t read16(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data & 0xFFFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+2) return cpu.transactions[i].data >> 16 & 0xFFFF;

					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr) return cpu.transactions[i].opcode & 0xFFFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr+2) return cpu.transactions[i].opcode >> 16 & 0xFFFF;
				}

				return (read8(addr+1) << 8) | read8(addr);
			}
			static uint32_t read32(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2)
					{
						if ((addr & ~0x03) == cpu.transactions[i].addr)
							return cpu.transactions[i].data;
						else if ((addr & ~0x03) == cpu.transactions[i].base_addr)
							return cpu.transactions[i].opcode;
					}
				}

				return (read8(addr+3) << 24) | (read8(addr+2) << 16) | (read8(addr+1) << 8) | read8(addr);
			}

			static void write8(uint32_t addr, uint8_t value)
			{
				/*for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr && (value == (cpu.transactions[i].data & 0xFF) || value == (cpu.transactions[i].data >> 24 & 0xFF))) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+1 && (value == (cpu.transactions[i].data >> 8 & 0xFF) || value == (cpu.transactions[i].data >> 16 & 0xFF))) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+2 && (value == (cpu.transactions[i].data >> 16 & 0xFF) || value == (cpu.transactions[i].data >> 8 & 0xFF))) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+3 && (value == (cpu.transactions[i].data >> 24 & 0xFF) || value == (cpu.transactions[i].data & 0xFF))) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}*/

				switch (addr & 0xFF000000)
				{
					// TO-DO: Verify if BIOS is read-only
					/*case 0x00000000:
						addr %= 0x4000;
						BIOS[addr] = value;
						break;*/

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
						IO[addr] = value;
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
						VRAM[addr] = value;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value;
						break;

					default:
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr & 0xFFFF] = value;
						}
						break;
				}
			}
			static void write16(uint32_t addr, uint16_t value)
			{
				/*for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && (addr & ~0x01) == cpu.transactions[i].addr && value == cpu.transactions[i].data) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %04X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}*/

				switch (addr & 0xFF000000)
				{
					case 0x02000000:
						addr &= 0x3FFFF;
						EWRAM[addr] = value & 0xFF;
						EWRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x03000000:
						addr &= 0x7FFF;
						IWRAM[addr] = value & 0xFF;
						IWRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x04000000:
						addr &= 0x3FF;
						if (addr == 0 && (IO[0] & 0b111) != (value & 0b111))
							printf("Mode%d set\n", value & 0b111);
						IO[addr] = value & 0xFF;
						IO[addr+1] = value >> 8 & 0xFF;

						if (addr == 0x000)
						{
							ppu.BG[0].visible = (value & 0x0100) != 0;
							ppu.BG[1].visible = (value & 0x0200) != 0;
							ppu.BG[2].visible = (value & 0x0400) != 0;
							ppu.BG[3].visible = (value & 0x0800) != 0;
						}

						if (addr == 0x202)
						{
							uint16_t IE = read16_raw(0x04000200);
							uint16_t IF = read16_raw(0x04000202);
							printf("[IRQ] IE: %04X, IF: %04X (16bit write)\n", IE, IF);

							for (int i = 0; i < 14; i++)
							{
								uint8_t flag = 1 << i;
								if ((IE & flag) & (IF & flag)) {
									cpu.execute_irq();
								}
							}
						}
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
						VRAM[addr] = value & 0xFF;
						VRAM[addr+1] = value >> 8 & 0xFF;
						break;

					case 0x07000000:
						addr &= 0x3FF;
						OAM[addr] = value & 0xFF;
						OAM[addr+1] = value >> 8 & 0xFF;
						break;

					default:
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr] = value & 0xFF;
							SRAM[addr+1] = value >> 8 & 0xFF;
						}
						break;
				}
			}
			static void write32(uint32_t addr, uint32_t value)
			{
				/*for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && (addr & ~0x03) == cpu.transactions[i].addr && value == cpu.transactions[i].data) {
						cpu.transactions[i].written = true;
						if (AGB::must_log) printf("written %08X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}*/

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
						IO[addr] = value & 0xFF;
						IO[addr+1] = value >> 8 & 0xFF;
						IO[addr+2] = value >> 16 & 0xFF;
						IO[addr+3] = value >> 24 & 0xFF;

						if (addr == 0x000)
						{
							ppu.BG[0].visible = (value & 0x0100) != 0;
							ppu.BG[1].visible = (value & 0x0200) != 0;
							ppu.BG[2].visible = (value & 0x0400) != 0;
							ppu.BG[3].visible = (value & 0x0800) != 0;
						}

						if ((addr & 0xFFE) == 0x202)
						{
							uint16_t IE = read16_raw(0x04000200);
							uint16_t IF = read16_raw(0x04000202);
							printf("[IRQ] IE: %04X, IF: %04X (32bit write)\n", IE, IF);

							for (int i = 0; i < 14; i++)
							{
								uint8_t flag = 1 << i;
								if ((IE & flag) & (IF & flag)) {
									cpu.execute_irq();
								}
							}
						}

						// DMA is written from smallest (0xB0) to largest (0xB3), highest to lowest priority (DMA0->3).
						// Word count+control are treated as a single 32-bit register
						if ((addr & 0xFE) == 0xB8)
							dma_update(0);
						if ((addr & 0xFE) == 0xC4)
							dma_update(1);
						if ((addr & 0xFE) == 0xD0)
							dma_update(2);
						if ((addr & 0xFE) == 0xDC)
							dma_update(3);
						break;

					case 0x05000000:
						addr &= 0x3FF;
						PalRAM[addr] = value & 0xFF;
						PalRAM[addr+1] = value >> 8 & 0xFF;
						PalRAM[addr+2] = value >> 16 & 0xFF;
						PalRAM[addr+3] = value >> 24 & 0xFF;
						break;

					case 0x06000000:
						if ((addr & 0xFFFFF) >= 0x18000) addr %= 0x8000;
						else addr %= 0x18000;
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
						if (addr >= 0x0E000000 && addr <= 0x0E00FFFF)
						{
							addr &= 0xFFFF;
							SRAM[addr] = value & 0xFF;
							SRAM[addr+1] = value >> 8 & 0xFF;
							SRAM[addr+2] = value >> 16 & 0xFF;
							SRAM[addr+3] = value >> 24 & 0xFF;
						}
						break;
				}
			}

			static void request_interrupt(uint16_t flag)
			{
				uint16_t IE = read16_raw(0x04000200);
				uint16_t IF = read16_raw(0x04000202);

				if ((read16_raw(0x04000208) & 1) // interrupts not disabled...
				 && (IE & flag)) // ...and corresponding flag is enabled
				{
					// then request interrupt
					IF &= ~flag;
					write16_raw(0x04000202, IF);
					// printf("requested interrupt %02X\n", flag);
				}
			}
		} bus;

		static inline struct PPU
		{
			uint32_t lcd[240*160];
			size_t x_current;
			size_t y_current;
			static inline struct
			{
				bool visible;
				bool affine;

				/*   Bit   Expl.
				  0-1   BG Priority           (0-3, 0=Highest)
				  2-3   Character Base Block  (0-3, in units of 16 KBytes) (=BG Tile Data)
				  6     Mosaic                (0=Disable, 1=Enable)
				  7     Colors/Palettes       (0=16/16, 1=256/1)
				  8-12  Screen Base Block     (0-31, in units of 2 KBytes) (=BG Map Data)
				  14-15 Screen Size (0-3) */

				uint8_t priority;
				bool mosaic;
				uint8_t map_block;
				uint8_t map_size;
				uint8_t tile_block;
				bool is_8bit;
				bool wraparound;
			} BG[4];

			PPU()
			{
				for (int i = 0; i < 240*160; i++)
					lcd[i] = 0x000000FF;
			}

			void step();
		} ppu;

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
			cpu.register_set(ARM7TDMI::PC, 0x08000000); // skip BIOS boot sequence
			bus.IO[0x300] = 0x01; // POSTFLG
			bus.IO[0x204] = bus.IO[0x205] = 0; // WAITCNT
			bus.IO[0x130] = bus.IO[0x131] = 0xFF; // KEYINPUT
		}

		void step()
		{
			cpu.step();
			ppu.step();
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