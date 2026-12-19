#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
#include <stdarg.h>

// #define AGB_SKIP_BIOS
// #define GBA_DEBUG

#include <vector>

namespace Limeboy
{
	struct AGB
	{
		struct ARM7TDMI
		{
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

			enum A7TDMI_CpsrFlags
			{
				fN = 0x80000000,
				fZ = 0x40000000,
				fC = 0x20000000,
				fV = 0x10000000,
				fI = 0x00000080,
				fF = 0x00000040,
				fT = 0x00000020,

				UserMode = 0x00000000,
				FIQMode = 0x00000001,
				IRQMode = 0x00000002,
				SupervisorMode = 0x00000003,
				AbortMode = 0x00000007,
				UndefinedMode = 0x0000000B,
				SystemMode = 0x0000000F
			};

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

			enum A7TDMI_Exceptions
			{
				ExceptionReset = 0,
				ExceptionUndefinedInstr,
				ExceptionSWI,
				ExceptionPrefetchAbort,
				ExceptionDataAbort,
				Exception26bitExceed,
				ExceptionIRQ,
				ExceptionFIQ
			};

			void arm_bx(uint32_t opcode);
			void arm_b_bl(uint32_t opcode);
			void arm_mul_mla(uint32_t opcode);
			void arm_mull_mlal(uint32_t opcode);
			void arm_swp(uint32_t opcode);
			void arm_ldr_str(uint32_t opcode);
			void arm_data_proc(uint32_t opcode);
			void arm_mrs(uint32_t opcode);
			void arm_msr(uint32_t opcode);
			void arm_swi(uint32_t opcode);
			void arm_ldrh_strh_ldrsb_ldrsh(uint32_t opcode);
			void arm_ldm_stm(uint32_t opcode);

			void thumb_bx(uint32_t opcode);
			void thumb_bcc(uint32_t opcode);
			void thumb_b(uint32_t opcode);
			void thumb_bl_blx(uint32_t opcode);
			void thumb_swi(uint32_t opcode);
			void thumb_ldr_relpc(uint32_t opcode);
			void thumb_lsl_lsr_asr(uint32_t opcode);
			void thumb_mov_cmp_add_sub(uint32_t opcode);
			void thumb_ldr_str_reg(uint32_t opcode);
			void thumb_ldr_str_imm(uint32_t opcode);
			void thumb_add_sub(uint32_t opcode);
			void thumb_push_pop(uint32_t opcode);
			void thumb_add_sub_sp(uint32_t opcode);
			void thumb_data_proc(uint32_t opcode);
			void thumb_ldm_stm(uint32_t opcode);
			void thumb_add_cmp_mov_hi(uint32_t opcode);
			void thumb_ldr_str_sp(uint32_t opcode);
			void thumb_add_sp_or_pc(uint32_t opcode);
			void thumb_ldrh_strh_ldrsh_ldrsb_reg(uint32_t opcode);
			void thumb_ldrh_strh_imm(uint32_t opcode);

			// Holds the pipelines
			uint32_t instr_data[2];
			void (Limeboy::AGB::ARM7TDMI::*instr[2])(uint32_t);

			size_t cycles = 0;
			bool pipeline_needs_flush;

			uint32_t R[16], CPSR;

			// Banked registers
			uint32_t R8_fiq, R9_fiq, R10_fiq, R11_fiq, R12_fiq, R13_fiq, R14_fiq, SPSR_fiq;
			uint32_t R13_svc, R14_svc, SPSR_svc;
			uint32_t R13_abt, R14_abt, SPSR_abt;
			uint32_t R13_irq, R14_irq, SPSR_irq;
			uint32_t R13_und, R14_und, SPSR_und;

			uint32_t *ptr_R[16] =
			{
				&R[0],
				&R[1],
				&R[2],
				&R[3],
				&R[4],
				&R[5],
				&R[6],
				&R[7],
				&R[8],
				&R[9],
				&R[10],
				&R[11],
				&R[12],
				&R[13],
				&R[14],
				&R[15]
			}, *ptr_SPSR = NULL;

			inline void update_CPSR(uint32_t value)
			{
				CPSR = value;
				switch (value & SystemMode)
				{
					default:
					case UserMode:
					case SystemMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R[13];
						ptr_R[14] = &R[14];
						ptr_SPSR = NULL;
						break;

					case FIQMode:
						ptr_R[8] = &R8_fiq;
						ptr_R[9] = &R9_fiq;
						ptr_R[10] = &R10_fiq;
						ptr_R[11] = &R11_fiq;
						ptr_R[12] = &R12_fiq;
						ptr_R[13] = &R13_fiq;
						ptr_R[14] = &R14_fiq;
						ptr_SPSR = &SPSR_fiq;
						break;

					case SupervisorMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_svc;
						ptr_R[14] = &R14_svc;
						ptr_SPSR = &SPSR_svc;
						break;

					case AbortMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_abt;
						ptr_R[14] = &R14_abt;
						ptr_SPSR = &SPSR_abt;
						break;

					case IRQMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_irq;
						ptr_R[14] = &R14_irq;
						ptr_SPSR = &SPSR_irq;
						break;

					case UndefinedMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_und;
						ptr_R[14] = &R14_und;
						ptr_SPSR = &SPSR_und;
						break;
				}
			}

			void (Limeboy::AGB::ARM7TDMI::*armLut[4096])(uint32_t);
			void (Limeboy::AGB::ARM7TDMI::*thumbLut[256])(uint32_t);

			ARM7TDMI()
			{
				R8_fiq = R9_fiq = R10_fiq = R11_fiq =
				R12_fiq = R13_fiq = R14_fiq = SPSR_fiq = 0;

				R13_svc = R14_svc = SPSR_svc = 0;
				R13_abt = R14_abt = SPSR_abt = 0;
				R13_irq = R14_irq = SPSR_irq = 0;
				R13_und = R14_und = SPSR_und = 0;

				// Build lookup table
				for (int i = 0; i < 4096; i++)
				{
					if ((i & 0b111'11100'1111) == 0b000'00000'1001) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mul_mla;
					else if ((i & 0b111'11000'1111) == 0b000'01000'1001) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mull_mlal;
					else if ((i & 0b111'11011'1111) == 0b000'10000'1001) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_swp;
					else if ((i & 0b111'00000'1111) == 0b000'00000'1011) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh; // LDRH/STRH
					else if ((i & 0b111'00001'1101) == 0b000'00001'1101) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh; // LDRSB/LDRSH
					else if ((i & 0b111'11011'1111) == 0b000'10000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mrs;
					else if ((i & 0b111'11011'1111) == 0b000'10010'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_msr; // Register
					else if ((i & 0b111'11011'0000) == 0b001'10010'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_msr; // Immediate
					else if ((i & 0b111'11111'1111) == 0b000'10010'0001) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_bx;
					else if ((i & 0b111'00000'0001) == 0b000'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Immediate Shift
					else if ((i & 0b111'00000'1001) == 0b000'00000'0001) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Register Shift
					else if ((i & 0b111'11011'0000) == 0b001'10000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Undef
					else if ((i & 0b111'00000'0000) == 0b001'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Immediate Value
					else if ((i & 0b111'00000'0000) == 0b010'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldr_str; // Immediate
					else if ((i & 0b111'00000'0001) == 0b011'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldr_str; // Register
					else if ((i & 0b111'00000'0000) == 0b100'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldm_stm;
					else if ((i & 0b111'00000'0000) == 0b101'00000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_b_bl;
					else if ((i & 0b111'10000'0000) == 0b111'10000'0000) armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_swi;
				}

				for (int i = 0; i < 256; i++)
				{
					if ((i & 0b11111000) == 0b00011000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sub;
					else if ((i & 0b11100000) == 0b00000000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_lsl_lsr_asr;
					else if ((i & 0b11100000) == 0b00100000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_mov_cmp_add_sub;
					else if ((i & 0b11111100) == 0b01000000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_data_proc;
					else if (i == 0b01000111) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bx;
					else if ((i & 0b11111100) == 0b01000100) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_cmp_mov_hi;
					else if ((i & 0b11111000) == 0b01001000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_relpc;
					else if ((i & 0b11110110) == 0b01010010) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg; // LDRH/STRH
					else if ((i & 0b11110110) == 0b01010110) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg; // LDRSH/LDRSB
					else if ((i & 0b11110110) == 0b01010000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg; // LDR/STR Register
					else if ((i & 0b11110110) == 0b01010100) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg; // LDRB/STRB Register
					else if ((i & 0b11110000) == 0b01100000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm; // LDR/STR Immediate
					else if ((i & 0b11110000) == 0b01110000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm; // LDRB/STRB Immediate
					else if ((i & 0b11110000) == 0b10000000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_imm;
					else if ((i & 0b11110000) == 0b10010000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_sp;
					else if ((i & 0b11110000) == 0b10100000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sp_or_pc;
					else if (i == 0b10110000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sub_sp;
					else if ((i & 0b11110110) == 0b10110100) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_push_pop;
					else if ((i & 0b11110000) == 0b11000000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldm_stm;
					else if (i == 0b11011111) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_swi;
					else if (i == 0b11011110) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bcc; // Undef
					else if ((i & 0b11110000) == 0b11010000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bcc; // Cond
					else if ((i & 0b11111000) == 0b11100000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_b;
					else if ((i & 0b11111000) == 0b11110000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bl_blx; // Prefixed
					else if ((i & 0b11111000) == 0b11111000) thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bl_blx; // Suffixed (BL)
				}

				reset();
			}

			void reset()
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
				CPSR = 0x00000010;

				call_exception(ExceptionReset);
			}

			inline void call_exception(enum A7TDMI_Exceptions type)
			{
				switch (type)
				{
					default:
						assert(0 && "[ARM7TDMI] Attempted to call undefined exception");
						return;

					case ExceptionReset:
						R14_svc = R[15];
						SPSR_svc = CPSR;

						CPSR |= fF;
						CPSR |= fI;
						CPSR &= ~fT;
						CPSR &= ~SystemMode;
						CPSR |= SupervisorMode;

						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_svc;
						ptr_R[14] = &R14_svc;
						ptr_SPSR = &SPSR_svc;
						break;

					case ExceptionSWI:
						R14_svc = R[15] - ((CPSR & fT) ? 2 : 4);
						SPSR_svc = CPSR;

						CPSR |= fI;
						CPSR &= ~fT;
						CPSR &= ~SystemMode;
						CPSR |= SupervisorMode;

						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_svc;
						ptr_R[14] = &R14_svc;
						ptr_SPSR = &SPSR_svc;
						break;

					case ExceptionIRQ:
						R14_irq = R[15] + ((CPSR & fT) ? 2 : 0);
						SPSR_irq = CPSR;

						CPSR |= fI;
						CPSR &= ~fT;
						CPSR &= ~SystemMode;
						CPSR |= IRQMode;

						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_irq;
						ptr_R[14] = &R14_irq;
						ptr_SPSR = &SPSR_irq;
						break;
				}

				R[15] = (uint16_t)type << 2;
				pipeline_needs_flush = true;
			}

			void step()
			{
				if (cycles && cycles--) return;

				// Execute the three stages of the pipeline
				{
					instr[0] = (CPSR & fT) ? thumbLut[instr_data[1] >> 8 & 0xFF]
										   : armLut[(instr_data[1] >> 4 & 0b1111) | (instr_data[1] >> 16 & 0b111111110000)];

					if (instr[0] != NULL)
					{
						if (CPSR & fT)
							(this->*instr[0])(instr_data[1]);
						else
						{
							bool ARM_COND = false;
							switch (instr_data[1] >> 28)
							{
								case 0b0000: ARM_COND = CPSR & fZ; break;
								case 0b0001: ARM_COND = !(CPSR & fZ); break;
								case 0b0010: ARM_COND = CPSR & fC; break;
								case 0b0011: ARM_COND = !(CPSR & fC); break;
								case 0b0100: ARM_COND = CPSR & fN; break;
								case 0b0101: ARM_COND = !(CPSR & fN); break;
								case 0b0110: ARM_COND = CPSR & fV; break;
								case 0b0111: ARM_COND = !(CPSR & fV); break;
								case 0b1000: ARM_COND = (CPSR & fC) && !(CPSR & fZ); break;
								case 0b1001: ARM_COND = !(CPSR & fC) || (CPSR & fZ); break;
								case 0b1010: ARM_COND = (((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
								case 0b1011: ARM_COND = !(((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
								case 0b1100: ARM_COND = !(CPSR & fZ) && (((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
								case 0b1101: ARM_COND = (CPSR & fZ)  || !(((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
								case 0b1110: ARM_COND = true; break;
							}

							if (ARM_COND)
								(this->*instr[0])(instr_data[1]);
							else
								cycles++;
						}
					}
					else
						cycles++;
				}

				// Service IRQ
				if ((AGB::bus.IO[0x208] & 1) && (CPSR & fI) == 0)
				{
					uint16_t IE = (AGB::bus.IO[0x201] << 8) | AGB::bus.IO[0x200];
					uint16_t IF = (AGB::bus.IO[0x203] << 8) | AGB::bus.IO[0x202];

					if ((IF & IE) & !pipeline_needs_flush && instr[0] && instr[1])
					{
						R14_irq = R[15] + ((CPSR & fT) ? 2 : 0);
						SPSR_irq = CPSR;

						CPSR |= fI;
						CPSR &= ~fT;
						CPSR &= ~SystemMode;
						CPSR |= IRQMode;
						R[15] = 0x0018;

						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_irq;
						ptr_R[14] = &R14_irq;
						ptr_SPSR = &SPSR_irq;

						pipeline_needs_flush = true;
					}
				}

				if (pipeline_needs_flush)
				{
					// Flush pipeline
					pipeline_needs_flush = false;
					instr[0] = instr[1] = NULL;
					instr_data[0] = instr_data[1] = 0;
				}
				else
				{
					instr_data[1] = instr_data[0];
					instr_data[0] = (CPSR & fT) ? AGB::bus.read16(R[15]) : AGB::bus.read32(R[15]);
					R[15] += (CPSR & fT) ? 2 : 4;

					instr[1] = instr[0];
					instr[0] = NULL;
				}
			}
		};

		struct PPU
		{
			uint32_t lcd[240*160];
			uint16_t x_current;

			static inline struct OBJ
			{
				struct ObjAttr
				{
					enum ObjType
					{
						Default = 0,
						Affine = 1,
						Hide = 2,
						AffineDouble = 3
					};
					enum ObjMode
					{
						Normal = 0,
						SemiTransparent = 1,
						OBJWindow = 2,
					};

					int x;
					int y;
					int w;
					int h;

					uint16_t tileNum;
					uint8_t matrixNum;
					uint8_t palBank;

					uint8_t type;
					uint8_t visibility;
					uint8_t priority;

					bool mosaic;
					bool h_flip;
					bool v_flip;
					bool is_8bpp;
				} attr[128];

				bool visible;

				void draw_scanline(int scanline);

				uint16_t buffer[240];
				bool win[240];
				int displayed[240];
			} OBJ;

			static inline struct BG
			{
				uint16_t buffer[240];

				struct
				{
					int32_t X;
					int32_t Y;
					int16_t PA;
					int16_t PB;
					int16_t PC;
					int16_t PD;
				} affine;

				uint16_t offset_x;
				uint16_t offset_y;

				int map_w;
				int map_h;
				uint8_t map_block;
				uint8_t tile_block;
				uint8_t priority;

				bool visible;
				bool is_8bpp:2;
				bool has_affine:2;
				bool wraparound:2;
				bool mosaic:2;

				void draw_scanline(int scanline);
			} BG[4];

			static inline struct Window
			{
				int x1;
				int x2;
				int y1;
				int y2;

				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
				bool used;
			} WIN[2];

			static inline struct
			{
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
				bool used;
			} WINOBJ;

			static inline struct
			{
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
			} WINOUT;

			PPU() { reset(); }

			void draw_composite_scanline(int scanline);
			void hBlank_start();
			void hBlank_end();

			inline void step()
			{
				if (x_current++ == 1006)
					hBlank_start();
				else if (x_current >= 1232)
					hBlank_end();
			}

			void reset()
			{
				std::fill(lcd, lcd+(240*160), 0x000000FF);
				std::fill(OBJ.buffer,OBJ.buffer+240,0x8000);

				x_current = 0;

				BG[0] = {0};
				BG[1] = {0};
				BG[2] = {0};
				BG[3] = {0};

				// Default size
				BG[0].map_w = BG[0].map_h = 256;
				BG[1].map_w = BG[1].map_h = 256;
				BG[2].map_w = BG[2].map_h = 256;
				BG[3].map_w = BG[3].map_h = 256;
			}
		};

		struct APU
		{
			size_t cycles = 0;

			int16_t samples[1024];
			int sample_count = 0;

			struct
			{
				bool doubleVolume;
				bool leftSound;
				bool rightSound;
				uint8_t timer;
				int cycles;
			} Ch_DMA[2];

			APU();
			~APU();

			void step();
			void reset();
		};

		struct MemBus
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
				uint8_t source_adj;
				uint32_t dest_addr;
				uint8_t dest_adj;

				bool enabled;
				bool repeat:2;
				bool use_irq:2;
				uint8_t timing_mode;

				uint16_t chunk_size;
				bool chunk_32bit:2;

				bool game_pak:2;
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

			static void dma_call(int num);
			static void dma_update(int num);

			static uint8_t read8(uint32_t addr);
			static uint16_t read16(uint32_t addr);
			static uint32_t read32(uint32_t addr);

			static void update_io(uint32_t addr);
			static void update_oam(uint32_t addr);
			static void write8(uint32_t addr, uint8_t value, bool update_reg = true);
			static void write16(uint32_t addr, uint16_t value, bool update_reg = true);
			static void write32(uint32_t addr, uint32_t value, bool update_reg = true);
		};

		struct Timers
		{
			struct
			{
				uint16_t counter;
				uint16_t reload;
				uint16_t divisor;
				int cycles;
				bool countup_timing:1;
				bool irq:1;
				bool active:1;
			} t[4];

			Timers() { reset(); }

			void reset()
			{
				t[0] = { 0 };
				t[1] = { 0 };
				t[2] = { 0 };
				t[3] = { 0 };
			}

			inline void increment(int i)
			{
				if (t[i].counter == 0xFFFF)
				{
					t[i].counter = t[i].reload;
					if (t[(i+1) & 3].countup_timing) increment((i+1) & 3);
					if (t[i].irq) AGB::bus.IO[0x202] |= 0x08 << i;

					// if (AGB::apu.Ch_DMA[0].timer == i && AGB::bus.DMA[1].timing_mode == 3 && AGB::bus.DMA[1].dest_addr == 0x040000A0)
						// AGB::bus.dma_call(1);
					// if (AGB::apu.Ch_DMA[1].timer == i && AGB::bus.DMA[2].timing_mode == 3 && (AGB::bus.DMA[2].dest_addr == 0x040000A0 || AGB::bus.DMA[2].dest_addr == 0x040000A4))
						// AGB::bus.dma_call(2);
				}
				else
					t[i].counter++;

				AGB::bus.IO[0x100 + (i << 2)] = t[i].counter & 0xFF;
				AGB::bus.IO[0x101 + (i << 2)] = t[i].counter >> 8;
			}

			inline void add(int cycles)
			{
				if (t[0].active)
				{
					t[0].cycles += cycles;
					while (t[0].cycles >= t[0].divisor) {
						increment(0);
						t[0].cycles -= t[0].divisor;
					}
				}

				if (t[1].active && !t[1].countup_timing)
				{
					t[1].cycles += cycles;
					while (t[1].cycles >= t[1].divisor) {
						increment(1);
						t[1].cycles -= t[1].divisor;
					}
				}

				if (t[2].active && !t[2].countup_timing)
				{
					t[2].cycles += cycles;
					while (t[2].cycles >= t[2].divisor) {
						increment(2);
						t[2].cycles -= t[2].divisor;
					}
				}

				if (t[3].active && !t[3].countup_timing)
				{
					t[3].cycles += cycles;
					while (t[3].cycles >= t[3].divisor) {
						increment(3);
						t[3].cycles -= t[3].divisor;
					}
				}
			}
		};

		/** Main **/
		static inline struct ARM7TDMI cpu;
		static inline struct PPU ppu;
		static inline struct APU apu;
		static inline struct MemBus bus;
		static inline struct Timers timers;

		struct
		{
			bool a = false;
			bool b = false;
			bool l = false;
			bool r = false;
			bool start = false;
			bool select = false;
			bool up = false;
			bool down = false;
			bool left = false;
			bool right = false;
		} pad;

		static inline bool must_log = false;
		static inline bool draw_frame = true;

		uint32_t *get_video() { return ppu.lcd; }

		AGB() { }

		void reset()
		{
			cpu.reset();

			// Clean volatile memory
			memset(bus.EWRAM, 0, sizeof(bus.EWRAM));
			memset(bus.IWRAM, 0, sizeof(bus.IWRAM));
			memset(bus.IO, 0, sizeof(bus.IO));
			memset(bus.PalRAM, 0, sizeof(bus.PalRAM));
			memset(bus.VRAM, 0, sizeof(bus.VRAM));
			memset(bus.OAM, 0, sizeof(bus.OAM));
			// memset(bus.SRAM, 0, sizeof(bus.SRAM));

			bus.IO[0x130] = bus.IO[0x131] = 0xFF; // KEYINPUT

			ppu.reset();
			apu.reset();
			timers.reset();

			#ifdef AGB_SKIP_BIOS
			int data = 0;
			for (int i = 0; i < 256; i++)
				data += bus.FlashROM[i];
			if (data > 0)
			{
			#else
			if ((bus.FlashROM[0] || bus.FlashROM[1]) && (bus.FlashROM[0x9C] & 0x7B) != 0x21 && (bus.FlashROM[0x9E] & 0xFC) != 0xF8)
			{
				printf("[Cart] Warning: Bad Nintendo logo, skipping BIOS intro\n");
			#endif
				// skip BIOS boot sequence
				cpu.R[15] = 0x08000000;
				cpu.R[13] = 0x03007F00;
				cpu.R13_irq = 0x03007FA0;
				cpu.R13_svc = 0x03007FE0;
				bus.IO[0x300] = 0x01; // POSTFLG
				bus.IO[0x089] = 0x02; // SOUNDBIAS
			}
		}

		void step()
		{
			cpu.step();
			ppu.step();
			// apu.step();
			timers.add(1);
		}

		void run_frame()
		{
			// Update button key bits
			uint16_t btns = 0xFFFF;
			if (pad.a) btns &= ~0x0001;
			if (pad.b) btns &= ~0x0002;
			if (pad.select) btns &= ~0x0004;
			if (pad.start) btns &= ~0x0008;
			if (pad.right) btns &= ~0x0010;
			if (pad.left) btns &= ~0x0020;
			if (pad.up) btns &= ~0x0040;
			if (pad.down) btns &= ~0x0080;
			if (pad.r) btns &= ~0x0100;
			if (pad.l) btns &= ~0x0200;
			bus.IO[0x130] = btns & 0xFF;
			bus.IO[0x131] = btns >> 8;
			uint16_t btn_ctrl = (bus.IO[0x133] << 8) | bus.IO[0x132];
			if (btn_ctrl & 0x8000)
			{
				if ((btn_ctrl & 0x03FF) == (~btns & 0x03FF))
					bus.IO[0x201] |= 0x10;
			}
			else
			{
				if (btn_ctrl & 0x03FF)
					bus.IO[0x201] |= 0x10;
			}

			for (int i = 0; i < 280896; i++)
				step();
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