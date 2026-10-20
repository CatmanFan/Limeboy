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
			void thumb_swi(struct Pipeline &instr);
			void thumb_ldr_relpc(struct Pipeline &instr);
			void thumb_lsl_lsr_asr(struct Pipeline &instr);
			void thumb_mov_cmp_add_sub(struct Pipeline &instr);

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
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr) return cpu.transactions[i].data & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+1) return cpu.transactions[i].data >> 8 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+2) return cpu.transactions[i].data >> 16 & 0xFF;
					if (cpu.transactions[i].kind != 2 && addr == cpu.transactions[i].addr+3) return cpu.transactions[i].data >> 24 & 0xFF;
				}

				if (addr >= 0x00000000 && addr <= 0x00003FFF) return BIOS[addr-0x00000000];
				if (addr >= 0x02000000 && addr <= 0x02FFFFFF) return EWRAM[(addr-0x02000000) % 0x40000];
				if (addr >= 0x03000000 && addr <= 0x03FFFFFF) return IWRAM[(addr-0x03000000) % 0x8000];
				if (addr >= 0x04000000 && addr <= 0x040003FF) return IO[addr-0x04000000];

				if (addr >= 0x05000000 && addr <= 0x05FFFFFF) return PalRAM[(addr-0x05000000) % 0x400];
				if (addr >= 0x06000000 && addr <= 0x06FFFFFF) return VRAM[(addr-0x06000000) % 0x18000];
				if (addr >= 0x07000000 && addr <= 0x07FFFFFF) return OAM[(addr-0x07000000) % 0x400];

				if (addr >= 0x08000000 && addr <= 0x0DFFFFFF) return FlashROM[(addr-0x08000000) % 0x2000000];
				if (addr >= 0x0E000000 && addr <= 0x0E00FFFF) return SRAM[addr-0x0E000000];
				return 0;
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
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr && (value == (cpu.transactions[i].data & 0xFF) || value == (cpu.transactions[i].data >> 24 & 0xFF))) {
						cpu.transactions[i].written = true;
						printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+1 && (value == (cpu.transactions[i].data >> 8 & 0xFF) || value == (cpu.transactions[i].data >> 16 & 0xFF))) {
						cpu.transactions[i].written = true;
						printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+2 && (value == (cpu.transactions[i].data >> 16 & 0xFF) || value == (cpu.transactions[i].data >> 8 & 0xFF))) {
						cpu.transactions[i].written = true;
						printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].kind == 2 && addr == cpu.transactions[i].addr+3 && (value == (cpu.transactions[i].data >> 24 & 0xFF) || value == (cpu.transactions[i].data & 0xFF))) {
						cpu.transactions[i].written = true;
						printf("written %02X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}
				// *************************************************
				/*printf("warning: no match found, value=%01X addr=%04X\n", value, addr);
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind == 2) printf("transaction %lld: value=%01X addr=%04X\n", i, cpu.transactions[i].data, cpu.transactions[i].addr);
				}
				printf("\n");*/
				// *************************************************

				if (addr >= 0x00000000 && addr <= 0x00003FFF) BIOS[addr-0x00000000] = value;
				if (addr >= 0x02000000 && addr <= 0x02FFFFFF) EWRAM[(addr-0x02000000) % 0x40000] = value;
				if (addr >= 0x03000000 && addr <= 0x03FFFFFF) IWRAM[(addr-0x03000000) % 0x8000] = value;
				if (addr >= 0x04000000 && addr <= 0x040003FF) IO[addr-0x04000000] = value;

				if (addr >= 0x05000000 && addr <= 0x05FFFFFF) PalRAM[(addr-0x05000000) % 0x400] = value;
				if (addr >= 0x06000000 && addr <= 0x06FFFFFF) VRAM[(addr-0x06000000) % 0x18000] = value;
				if (addr >= 0x07000000 && addr <= 0x07FFFFFF) OAM[(addr-0x07000000) % 0x400] = value;

				if (addr >= 0x08000000 && addr <= 0x0DFFFFFF) FlashROM[(addr-0x08000000) % 0x2000000] = value;
				if (addr >= 0x0E000000 && addr <= 0x0E00FFFF) SRAM[addr-0x0E000000] = value;
			}
			static void write16(uint32_t addr, uint16_t value)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && (addr & ~0x01) == cpu.transactions[i].addr && value == cpu.transactions[i].data) {
						cpu.transactions[i].written = true;
						printf("written %04X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}
				// *************************************************
				/*printf("warning: no match found, value=%02X addr=%04X\n", value, addr);
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind == 2) printf("transaction %lld: value=%02X addr=%04X\n", i, cpu.transactions[i].data, cpu.transactions[i].addr);
				}
				printf("\n");*/
				// *************************************************

				write8(addr, value & 0xFF);
				write8(addr+1, value >> 8 & 0xFF);
			}
			static void write32(uint32_t addr, uint32_t value)
			{
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].written) continue;
					if (cpu.transactions[i].kind == 2 && (addr & ~0x03) == cpu.transactions[i].addr && value == cpu.transactions[i].data) {
						cpu.transactions[i].written = true;
						printf("written %08X at %08X\n", value, addr);
					}
					if (cpu.transactions[i].written) return;
				}
				// *************************************************
				/*printf("warning: no match found, value=%04X addr=%04X\n", value, addr);
				for (size_t i = 0; i < cpu.transactions.size(); i++)
				{
					if (cpu.transactions[i].kind == 2) printf("transaction %lld: value=%04X addr=%04X\n", i, cpu.transactions[i].data, cpu.transactions[i].addr);
				}
				printf("\n");*/
				// *************************************************

				write8(addr, value & 0xFF);
				write8(addr+1, value >> 8 & 0xFF);
				write8(addr+2, value >> 16 & 0xFF);
				write8(addr+3, value >> 24 & 0xFF);
			}
		} bus;

		/** Main **/
		AGB()
		{
		}

		void reset()
		{
			// cpu = ARM7TDMI();
			cpu.reset();
		}

		uint32_t lcd[240*160];
		void step()
		{
			if (cpu.cycles && cpu.cycles--) return;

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
			for (int i = 0; i < 280898; i++)
			{
				bus.write16(0x04000130, 0xFFFF);
				step();
			}

			// Update PPU, assume Mode4
			uint8_t DISPCNT = bus.read8(0x04000000);
			switch (DISPCNT & 0b111)
			{
				case 3:
					break;
				case 4:
					for (int y = 0; y < 160; y++)
					{
						for (int x = 0; x < 240; x++)
						{
							uint16_t palette_entry = bus.read16(0x05000000 + bus.read8(((DISPCNT & 0x10) ? 0x0600A000 : 0x06000000) + y*240 + x));
							uint8_t r = ((palette_entry & 0b11111) * 255) / 31;
							uint8_t g = ((palette_entry >> 5 & 0b11111) * 255) / 31;
							uint8_t b = ((palette_entry >> 10 & 0b11111) * 255) / 31;
							lcd[y*240+x] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
						}
					}
					break;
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