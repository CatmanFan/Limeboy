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
	struct AGB
	{
		static inline struct ARM7TDMI
		{
			uint32_t R[16];
			uint32_t R_fiq[8];
			uint32_t R_svc[3];
			uint32_t R_abt[3];
			uint32_t R_irq[3];
			uint32_t R_und[3];
			uint32_t CPSR;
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

			inline uint32_t regGet(int index)
			{
				switch (CPSR & 0b11111)
				{
					default:
					case SystemMode:
					case UserMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::SPSR:
								assert(0 && "Illegal operation.");
								return 0;
						}
						break;

					case FIQMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::R8: return R_fiq[0];
							case A7TDMI_Regs::R9: return R_fiq[1];
							case A7TDMI_Regs::R10: return R_fiq[2];
							case A7TDMI_Regs::R11: return R_fiq[3];
							case A7TDMI_Regs::R12: return R_fiq[4];
							case A7TDMI_Regs::R13: return R_fiq[5];
							case A7TDMI_Regs::R14: return R_fiq[6];
							case A7TDMI_Regs::SPSR: return R_fiq[7];
						}
						break;

					case SupervisorMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::R13: return R_svc[0];
							case A7TDMI_Regs::R14: return R_svc[1];
							case A7TDMI_Regs::SPSR: return R_svc[2];
						}
						break;

					case AbortMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::R13: return R_abt[0];
							case A7TDMI_Regs::R14: return R_abt[1];
							case A7TDMI_Regs::SPSR: return R_abt[2];
						}
						break;

					case IRQMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::R13: return R_irq[0];
							case A7TDMI_Regs::R14: return R_irq[1];
							case A7TDMI_Regs::SPSR: return R_irq[2];
						}
						break;

					case UndefinedMode:
						switch (index)
						{
							default: return R[index];
							case A7TDMI_Regs::PC: return R[15];

							case A7TDMI_Regs::R13: return R_und[0];
							case A7TDMI_Regs::R14: return R_und[1];
							case A7TDMI_Regs::SPSR: return R_und[2];
						}
						break;
				}
			}

			inline void regSet(int index, uint32_t value)
			{
				switch (CPSR & 0b11111)
				{
					default:
					case SystemMode:
					case UserMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::SPSR: assert(0 && "Illegal operation."); return;
						}
						return;

					case FIQMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::R8: R_fiq[0] = value; break;
							case A7TDMI_Regs::R9: R_fiq[1] = value; break;
							case A7TDMI_Regs::R10: R_fiq[2] = value; break;
							case A7TDMI_Regs::R11: R_fiq[3] = value; break;
							case A7TDMI_Regs::R12: R_fiq[4] = value; break;
							case A7TDMI_Regs::R13: R_fiq[5] = value; break;
							case A7TDMI_Regs::R14: R_fiq[6] = value; break;
							case A7TDMI_Regs::SPSR: R_fiq[7] = value; break;
						}
						return;

					case SupervisorMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::R13: R_svc[0] = value; break;
							case A7TDMI_Regs::R14: R_svc[1] = value; break;
							case A7TDMI_Regs::SPSR: R_svc[2] = value; break;
						}
						return;

					case AbortMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::R13: R_abt[0] = value; break;
							case A7TDMI_Regs::R14: R_abt[1] = value; break;
							case A7TDMI_Regs::SPSR: R_abt[2] = value; break;
						}
						return;

					case IRQMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::R13: R_irq[0] = value; break;
							case A7TDMI_Regs::R14: R_irq[1] = value; break;
							case A7TDMI_Regs::SPSR: R_irq[2] = value; break;
						}
						return;

					case UndefinedMode:
						switch (index)
						{
							default: R[index] = value; break;
							case A7TDMI_Regs::PC: R[15] = value; break;

							case A7TDMI_Regs::R13: R_und[0] = value; break;
							case A7TDMI_Regs::R14: R_und[1] = value; break;
							case A7TDMI_Regs::SPSR: R_und[2] = value; break;
						}
						return;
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

				R_fiq[0] = R_fiq[1] = R_fiq[2] = R_fiq[3] =
				R_fiq[4] = R_fiq[5] = R_fiq[6] = R_fiq[7] = 0;

				R_svc[0] = R_svc[1] = R_svc[2] = 0;
				R_abt[0] = R_abt[1] = R_abt[2] = 0;
				R_irq[0] = R_irq[1] = R_irq[2] = 0;
				R_und[0] = R_und[1] = R_und[2] = 0;

				CPSR = 0;

				flush_pipeline();

				// Imitates reset behaviour
				// Copy PC and CPSR to R14_svc and SPSR_svc, then sets them to values prescribed in ARM Architecture Reference Manual.
				R_svc[2] = CPSR;
				CPSR = 0b1'1'010011;
				R_svc[1] = R[15];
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

				THUMB_Unknown,
				THUMB_MoveShiftedReg,
				THUMB_AddSub,
				THUMB_MoveCompareAddSub_Imm,
				THUMB_ALU,
				THUMB_HiRegOperation_BranchExchange,
				THUMB_Load_PCRelative,
				THUMB_LoadStore_RegOffset,
				THUMB_LoadStore_SignExByteHalfword,
				THUMB_LoadStore_ImmOffset,
				THUMB_LoadStore_Halfword,
				THUMB_LoadStore_SPRelative,
				THUMB_LoadAddress,
				THUMB_AddOffsetSP,
				THUMB_PushPopReg,
				THUMB_LoadStore_Multiple,
				THUMB_Branch_Cond,
				THUMB_SoftwareInterrupt,
				THUMB_Branch_Uncond,
				THUMB_Branch_LongWithLink
			};

			size_t pipeline_current;
			struct
			{
				union
				{
					uint16_t opcodeT;
					uint32_t opcode;
				};
				enum ARM7TDMI_Instr type;
			} pipelines[2];

			void fetch();
			void decode();
			void execute();
			void flush_pipeline();
			size_t cycles;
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
				return (read8(addr+1) << 8) | read8(addr);
			}
			static uint32_t read32(uint32_t addr)
			{
				return (read8(addr+3) << 24) | (read8(addr+2) << 16) | (read8(addr+1) << 8) | read8(addr);
			}

			static void write8(uint32_t addr, uint8_t value)
			{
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
				write8(addr, value & 0xFF);
				write8(addr+1, value >> 8 & 0xFF);
			}
			static void write32(uint32_t addr, uint32_t value)
			{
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
			{
				cpu.fetch();
				cpu.decode();
				cpu.execute();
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