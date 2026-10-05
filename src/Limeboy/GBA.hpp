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

			uint32_t regGet(int index)
			{
				switch (CPSR & 0b11111)
				{
					default:
					case SystemMode:
					case UserMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R[13];
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R[14];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::SPSR:
								assert(0 && "Illegal operation.");
								return 0;
						}
						break;

					case FIQMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::R8: return R8_fiq;
							case A7TDMI_Regs::R9: return R9_fiq;
							case A7TDMI_Regs::R10: return R10_fiq;
							case A7TDMI_Regs::R11: return R11_fiq;
							case A7TDMI_Regs::R12: return R12_fiq;
							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_fiq;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_fiq;
							case A7TDMI_Regs::SPSR: return SPSR_fiq;
						}
						break;

					case SupervisorMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_svc;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_svc;
							case A7TDMI_Regs::SPSR: return SPSR_svc;
						}
						break;

					case AbortMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_abt;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_abt;
							case A7TDMI_Regs::SPSR: return SPSR_abt;
						}
						break;

					case IRQMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_irq;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_irq;
							case A7TDMI_Regs::SPSR: return SPSR_irq;
						}
						break;

					case UndefinedMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + ((CPSR & fT) ? 4 : 8);

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_und;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_und;
							case A7TDMI_Regs::SPSR: return SPSR_und;
						}
						break;
				}
			}

			void regSet(int index, uint32_t value)
			{
				switch (CPSR & 0b11111)
				{
					default:
					case SystemMode:
					case UserMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R[13] != value) {R[13] = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R[14] != value) {R[14] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::SPSR: assert(0 && "Illegal operation."); return;
						}
						break;

					case FIQMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::R8: while (R8_fiq != value) {R8_fiq = value;} break;
							case A7TDMI_Regs::R9: while (R9_fiq != value) {R9_fiq = value;} break;
							case A7TDMI_Regs::R10: while (R10_fiq != value) {R10_fiq = value;} break;
							case A7TDMI_Regs::R11: while (R11_fiq != value) {R11_fiq = value;} break;
							case A7TDMI_Regs::R12: while (R12_fiq != value) {R12_fiq = value;} break;
							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R13_fiq != value) {R13_fiq = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R14_fiq != value) {R14_fiq = value;} break;
							case A7TDMI_Regs::SPSR: SPSR_fiq = value; break;
						}
						break;

					case SupervisorMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R13_svc != value) {R13_svc = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R14_svc != value) {R14_svc = value;} break;
							case A7TDMI_Regs::SPSR: SPSR_svc = value; break;
						}
						break;

					case AbortMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R13_abt != value) {R13_abt = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R14_abt != value) {R14_abt = value;} break;
							case A7TDMI_Regs::SPSR: SPSR_abt = value; break;
						}
						break;

					case IRQMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R13_irq != value) {R13_irq = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R14_irq != value) {R14_irq = value;} break;
							case A7TDMI_Regs::SPSR: SPSR_irq = value; break;
						}
						break;

					case UndefinedMode:
						switch (index)
						{
							default: while (R[index] != value) {R[index] = value;} break;
							case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: while (R[15] != value) {R[15] = value;} break;

							case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: while (R13_und != value) {R13_und = value;} break;
							case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: while (R14_und != value) {R14_und = value;} break;
							case A7TDMI_Regs::SPSR: SPSR_und = value; break;
						}
						break;
				}
			}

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
				// ARM_DataProcessing_PSR,
				// ARM_Multiply,
				// ARM_MultiplyLong,
				// ARM_SingleDataSwap,
				// ARM_BranchExchange,
				// ARM_HalfwordDataTransfer_RegOffset,
				// ARM_HalfwordDataTransfer_ImmOffset,
				// ARM_SingleDataTransfer,
				// ARM_Undefined,
				// ARM_BlockDataTransfer,
				// ARM_Branch,
				// ARM_Coproc_DataTransfer,
				// ARM_Coproc_DataOperation,
				// ARM_Coproc_RegTransfer,
				// ARM_SoftwareInterrupt,
				THUMB_Unknown,
				// THUMB_MoveShiftedReg,
				// THUMB_AddSub,
				// THUMB_MoveCompareAddSub_Imm,
				// THUMB_ALU,
				// THUMB_HiRegOperation_BranchExchange,
				// THUMB_Load_PCRelative,
				// THUMB_LoadStore_RegOffset,
				// THUMB_LoadStore_SignExByteHalfword,
				// THUMB_LoadStore_ImmOffset,
				// THUMB_LoadStore_Halfword,
				// THUMB_LoadStore_SPRelative,
				// THUMB_LoadAddress,
				// THUMB_AddOffsetSP,
				// THUMB_PushPopReg,
				// THUMB_LoadStore_Multiple,
				// THUMB_Branch_Cond,
				// THUMB_SoftwareInterrupt,
				// THUMB_Branch_Uncond,
				// THUMB_Branch_LongWithLink

				ARM_MUL_MLA,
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

				THUMB_ADD_SUB,
				THUMB_LSL_LSR_ASR_ROR,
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

			static uint8_t read8(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data >> 24 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+1) return cpu.transactions[i].data >> 16 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+2) return cpu.transactions[i].data >> 8 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+3) return cpu.transactions[i].data & 0xFF;

					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr) return cpu.transactions[i].opcode >> 24 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr+1) return cpu.transactions[i].opcode >> 16 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr+2) return cpu.transactions[i].opcode >> 8 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr+3) return cpu.transactions[i].opcode & 0xFF;
				}

				/*if (addr >= 0x00000000 && addr <= 0x00003FFF) return BIOS[addr-0x00000000];
				if (addr >= 0x02000000 && addr <= 0x02FFFFFF) return EWRAM[(addr-0x02000000) % 0x40000];
				if (addr >= 0x03000000 && addr <= 0x03FFFFFF) return IWRAM[(addr-0x03000000) % 0x8000];
				if (addr >= 0x04000000 && addr <= 0x040003FF) return IO[addr-0x04000000];

				if (addr >= 0x05000000 && addr <= 0x05FFFFFF) return PalRAM[(addr-0x05000000) % 0x400];
				if (addr >= 0x06000000 && addr <= 0x06FFFFFF) return VRAM[(addr-0x06000000) % 0x18000];
				if (addr >= 0x07000000 && addr <= 0x07FFFFFF) return OAM[(addr-0x07000000) % 0x400];

				if (addr >= 0x08000000 && addr <= 0x0DFFFFFF) return FlashROM[(addr-0x08000000) % 0x2000000];
				if (addr >= 0x0E000000 && addr <= 0x0E00FFFF) return SRAM[addr-0x0E000000];*/
				return 0;
			}
			static uint16_t read16(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data >> 16 & 0xFFFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+2) return cpu.transactions[i].data & 0xFFFF;

					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr) return cpu.transactions[i].opcode >> 16 & 0xFFFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr+2) return cpu.transactions[i].opcode & 0xFFFF;
				}

				return 0;
				/*return (read8(addr+1) << 8) | read8(addr);*/
			}
			static uint32_t read32(uint32_t addr)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].base_addr) return cpu.transactions[i].opcode;
				}

				return 0;
				/*return (read8(addr+3) << 24) | (read8(addr+2) << 16) | (read8(addr+1) << 8) | read8(addr);*/
			}

			static void write8(uint32_t addr, uint8_t value)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr) { cpu.transactions[i].written = true; printf("written %02X at %08X\n", value, addr); }
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+1) { cpu.transactions[i].written = true; printf("written %02X at %08X\n", value, addr); }
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+2) { cpu.transactions[i].written = true; printf("written %02X at %08X\n", value, addr); }
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+3) { cpu.transactions[i].written = true; printf("written %02X at %08X\n", value, addr); }
					if (cpu.transactions[i].written) return;
				}

				/*if (addr >= 0x00000000 && addr <= 0x00003FFF) BIOS[addr-0x00000000] = value;
				if (addr >= 0x02000000 && addr <= 0x02FFFFFF) EWRAM[(addr-0x02000000) % 0x40000] = value;
				if (addr >= 0x03000000 && addr <= 0x03FFFFFF) IWRAM[(addr-0x03000000) % 0x8000] = value;
				if (addr >= 0x04000000 && addr <= 0x040003FF) IO[addr-0x04000000] = value;

				if (addr >= 0x05000000 && addr <= 0x05FFFFFF) PalRAM[(addr-0x05000000) % 0x400] = value;
				if (addr >= 0x06000000 && addr <= 0x06FFFFFF) VRAM[(addr-0x06000000) % 0x18000] = value;
				if (addr >= 0x07000000 && addr <= 0x07FFFFFF) OAM[(addr-0x07000000) % 0x400] = value;

				if (addr >= 0x08000000 && addr <= 0x0DFFFFFF) FlashROM[(addr-0x08000000) % 0x2000000] = value;
				if (addr >= 0x0E000000 && addr <= 0x0E00FFFF) SRAM[addr-0x0E000000] = value;*/
			}
			static void write16(uint32_t addr, uint16_t value)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr) { cpu.transactions[i].written = true; printf("written %04X at %08X\n", value, addr); }
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+2) { cpu.transactions[i].written = true; printf("written %04X at %08X\n", value, addr); }
					if (cpu.transactions[i].written) return;
				}

				/*write8(addr, value & 0xFF);
				write8(addr+1, value >> 8 & 0xFF);*/
			}
			static void write32(uint32_t addr, uint32_t value)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr) { cpu.transactions[i].written = true; printf("written %08X at %08X\n", value, addr); }
					if (cpu.transactions[i].written) return;
				}

				/*write8(addr, value & 0xFF);
				write8(addr+1, value >> 8 & 0xFF);
				write8(addr+2, value >> 16 & 0xFF);
				write8(addr+3, value >> 24 & 0xFF);*/
			}
		} bus;

		/** Main **/
		AGB()
		{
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
				printf("[%08X] %s\n", cpu.regGet(ARM7TDMI::PC), szBuff);
			}
		}

		void reset()
		{
			cpu = ARM7TDMI();
		}

		void step()
		{
			// if (cpu.cycles != 0) cpu.cycles--;
			// if (cpu.cycles == 0)
			cpu.fetch();
			cpu.decode();
			cpu.execute();

			if (cpu.pipeline_needs_flush)
				cpu.flush_pipeline();
			else
			{
				cpu.pipeline_next_fetch = (cpu.pipeline_next_fetch + 1) % 3;
				cpu.R[15] += (cpu.CPSR & ARM7TDMI::fT) ? 2 : 4;
			}
		}
		void run_frame()
		{
			for (int i = 0; i < 280896; i++)
			{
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
				{
					rom.read((char*)&bus.FlashROM[0], size);
					// cpu.regSet(ARM7TDMI::PC, 0x08000000);
				}

				rom.close();
			}
		}
	};
}