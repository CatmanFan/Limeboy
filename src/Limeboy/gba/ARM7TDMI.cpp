#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */

using namespace Limeboy;

void Limeboy::AGB::ARM7TDMI::flush_pipeline()
{
	pipeline_current = 0;
	pipelines[0] = { 0 };
	pipelines[1] = { 0 };
}

void Limeboy::AGB::ARM7TDMI::fetch()
{
	if (CPSR & fT) // THUMB state
		pipelines[pipeline_current].opcodeT = AGB::bus.read16(regGet(PC));

	else // ARM state
		pipelines[pipeline_current].opcode = AGB::bus.read32(regGet(PC));
}

void Limeboy::AGB::ARM7TDMI::decode()
{
	if (CPSR & fT) // THUMB state
	{
		pipelines[pipeline_current].type = THUMB_Unknown;
	}

	else // ARM state
	{
		/*if ((pipelines[pipeline_current].opcode & 0b0000'1110'0000'0000'0000'0000'0000'0000) == 0b0000'1010'0000'0000'0000'0000'0000'0000)
			pipelines[pipeline_current].type = ARM_B_BL;
		else if ((pipelines[pipeline_current].opcode & 0b0000'1111'0000'0000'0000'0000'0000'0000) == 0b0000'1111'0000'0000'0000'0000'0000'0000)
			pipelines[pipeline_current].type = ARM_SoftwareInterrupt;
		else
			pipelines[pipeline_current].type = ARM_Unknown;*/

		if ((pipelines[pipeline_current].opcode & 0b111'11100'000000000000'1111'0000) == 0b000'00000'000000000000'1001'0000)
			pipelines[pipeline_current].type = ARM_MUL_MLA;
		else if ((pipelines[pipeline_current].opcode & 0b111'11000'000000000000'1111'0000) == 0b000'01000'000000000000'1001'0000)
			pipelines[pipeline_current].type = ARM_MULL_MLAL;
		else if ((pipelines[pipeline_current].opcode & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'1001'0000)
			pipelines[pipeline_current].type = ARM_SWP;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'1111'0000) == 0b000'00000'000000000000'1011'0000)
			pipelines[pipeline_current].type = ARM_LDRH_STRH;
		else if ((pipelines[pipeline_current].opcode & 0b111'00001'000000000000'1101'0000) == 0b000'00001'000000000000'1101'0000)
			pipelines[pipeline_current].type = ARM_LDRSB_LDRSH;
		else if ((pipelines[pipeline_current].opcode & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_MRS;
		else if ((pipelines[pipeline_current].opcode & 0b111'11011'000000000000'1111'0000) == 0b000'10010'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_MSR_Reg;
		else if ((pipelines[pipeline_current].opcode & 0b111'11011'000000000000'0000'0000) == 0b001'10010'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_MSR_Imm;
		else if ((pipelines[pipeline_current].opcode & 0b111'11111'000000000000'1111'0000) == 0b000'10010'000000000000'0001'0000)
			pipelines[pipeline_current].type = ARM_BX;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0001'0000) == 0b000'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_DataProc_ImmS;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'1001'0000) == 0b000'00000'000000000000'0001'0000)
			pipelines[pipeline_current].type = ARM_DataProc_RegS;
		else if ((pipelines[pipeline_current].opcode & 0b111'11011'000000000000'0000'0000) == 0b001'10000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_DataProc_Undef;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0000'0000) == 0b001'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_DataProc_ImmV;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0000'0000) == 0b010'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_LDR_STR_Imm;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0001'0000) == 0b011'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_LDR_STR_Reg;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0000'0000) == 0b100'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_LDM_STM;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0000'0000) == 0b101'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_B_BL;
		else if ((pipelines[pipeline_current].opcode & 0b111'00000'000000000000'0000'0000) == 0b110'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_STC_LDC;
		else if ((pipelines[pipeline_current].opcode & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_CDP;
		else if ((pipelines[pipeline_current].opcode & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0001'0000)
			pipelines[pipeline_current].type = ARM_MCR_MRC;
		else if ((pipelines[pipeline_current].opcode & 0b111'10000'000000000000'0000'0000) == 0b111'10000'000000000000'0000'0000)
			pipelines[pipeline_current].type = ARM_SWI;
		else
			pipelines[pipeline_current].type = ARM_Unknown;
	}

	regSet(PC, regGet(PC) + ((CPSR & fT) ? 2 : 4));
}

void Limeboy::AGB::ARM7TDMI::execute()
{
	// CPSR condition codes are NZCV (negative or less than; zero; carry/borrow/extend; overflow) on upper bits.
	#define SET_COND(FLAG, BOOL) { if (BOOL) CPSR |= FLAG; else CPSR &= ~FLAG; }

	if (!(CPSR & fT))
	{
		bool ARM_COND = false;
		switch (pipelines[pipeline_current].opcode >> 28)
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
			case 0b1010: ARM_COND = (CPSR & fN) == (CPSR & fV) << 3; break;
			case 0b1011: ARM_COND = (CPSR & fN) != (CPSR & fV) << 3; break;
			case 0b1100: ARM_COND = !(CPSR & fZ) && ((CPSR & fN) == (CPSR & fV) << 3); break;
			case 0b1101: ARM_COND = (CPSR & fZ) || ((CPSR & fN) != (CPSR & fV) << 3); break;
			case 0b1110: ARM_COND = true; break;
		}

		if (!ARM_COND)
		{
			// Taken as a NOP
			cycles++;
			return;
		}
	}

	switch (pipelines[pipeline_current].type)
	{
		default:
			if (CPSR & fT)
				printf("Unimplemented instruction %04X (enum: %d) at $%08X, exiting.", pipelines[pipeline_current].opcodeT, (int)pipelines[pipeline_current].type, regGet(PC));
			else
				printf("Unimplemented instruction %08X (enum: %d) at $%08X, exiting.", pipelines[pipeline_current].opcode, (int)pipelines[pipeline_current].type, regGet(PC));
			exit(0);
			break;

		case ARM_MUL_MLA:
			{
				uint8_t Rm = pipelines[pipeline_current].opcode & 7;
				uint8_t Rs = pipelines[pipeline_current].opcode >> 8 & 7;
				uint8_t Rn = pipelines[pipeline_current].opcode >> 12 & 7;
				uint8_t Rd = pipelines[pipeline_current].opcode >> 16 & 7;
				bool S = pipelines[pipeline_current].opcode & 0x100000;

				if (Rn == 0)
					printf("[%08X] MUL R%d, R%d, R%d\n", regGet(PC), Rm, Rs, Rd);
				else
					printf("[%08X] MLA R%d, R%d, R%d, R%d\n", regGet(PC), Rm, Rs, Rn, Rd);

				int result = (regGet(Rm) * regGet(Rs)) + regGet(Rn);
				regSet(Rd, result & 0xFF);

				if (S) {
					SET_COND(fN, regGet(Rm) & 0xF0000000)
					SET_COND(fZ, regGet(Rm) == 0)
				}

				int N_cycles;
				if ((regGet(Rm) & 0xFFFFFF00) == 0xFFFFFF00 || (regGet(Rm) & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
				else if ((regGet(Rm) & 0xFFFF0000) == 0xFFFF0000 || (regGet(Rm) & 0xFFFF0000) == 0x00000000) N_cycles = 2;
				else if ((regGet(Rm) & 0xFF000000) == 0xFF000000 || (regGet(Rm) & 0xFF000000) == 0x00000000) N_cycles = 3;
				else N_cycles = 4;
				cycles += S_CYCLE(1) + N_CYCLE(Rn == 0 ? N_cycles : N_cycles+1);
			}
			break;

		case ARM_MULL_MLAL:
			{
				uint8_t Rm = pipelines[pipeline_current].opcode & 7;
				uint8_t Rs = pipelines[pipeline_current].opcode >> 8 & 7;
				uint8_t RdLo = pipelines[pipeline_current].opcode >> 12 & 7;
				uint8_t RdHi = pipelines[pipeline_current].opcode >> 16 & 7;
				bool S = pipelines[pipeline_current].opcode & 0x100000;

				if (pipelines[pipeline_current].opcode & 0x200000) // (Un)signed flag
				{
					int64_t result;
					if (pipelines[pipeline_current].opcode & 0x400000) // Accumulate FLAG
					{
						printf("[%08X] SMLAL R%d, R%d, R%d, R%d\n", regGet(PC), Rm, Rs, RdHi, RdLo);
						result = (signed long)regGet(Rm) * (signed long)regGet(Rs) + (((signed long)regGet(RdHi) << 32) | (signed long)regGet(RdLo));
						regSet(RdLo, result & 0xFFFFFFFF);
						regSet(RdHi, result >> 32 & 0xFFFFFFFF);
					}
					else
					{
						printf("[%08X] SMULL R%d, R%d, R%d, R%d\n", regGet(PC), Rm, Rs, RdHi, RdLo);
						result = (signed long)regGet(Rm) * (signed long)regGet(Rs);
						regSet(RdLo, result & 0xFFFFFFFF);
						regSet(RdHi, result >> 32 & 0xFFFFFFFF);
					}

					if (S) {
						SET_COND(fN, result & 0xF000000000000000)
						SET_COND(fZ, result == 0)
					}

					int N_cycles;
					if ((regGet(Rm) & 0xFFFFFF00) == 0xFFFFFF00 || (regGet(Rm) & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
					else if ((regGet(Rm) & 0xFFFF0000) == 0xFFFF0000 || (regGet(Rm) & 0xFFFF0000) == 0x00000000) N_cycles = 2;
					else if ((regGet(Rm) & 0xFF000000) == 0xFF000000 || (regGet(Rm) & 0xFF000000) == 0x00000000) N_cycles = 3;
					else N_cycles = 4;
					cycles += S_CYCLE(1) + N_CYCLE(pipelines[pipeline_current].opcode & 0x400000 ? N_cycles+2 : N_cycles+1);
				}
				else
				{
					uint64_t result;
					if (pipelines[pipeline_current].opcode & 0x400000) // Accumulate FLAG
					{
						printf("[%08X] UMLAL R%d, R%d, R%d, R%d\n", regGet(PC), Rm, Rs, RdHi, RdLo);
						result = regGet(Rm) * regGet(Rs) + ((regGet(RdHi) << 32) | regGet(RdLo));
						regSet(RdLo, result & 0xFFFFFFFF);
						regSet(RdHi, result >> 32 & 0xFFFFFFFF);
					}
					else
					{
						printf("[%08X] UMULL R%d, R%d, R%d, R%d\n", regGet(PC), Rm, Rs, RdHi, RdLo);
						result = regGet(Rm) * regGet(Rs);
						regSet(RdLo, result & 0xFFFFFFFF);
						regSet(RdHi, result >> 32 & 0xFFFFFFFF);
					}

					if (S) {
						SET_COND(fN, result & 0xF000000000000000)
						SET_COND(fZ, result == 0)
					}

					int N_cycles;
					if ((regGet(Rm) & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
					else if ((regGet(Rm) & 0xFFFF0000) == 0x00000000) N_cycles = 2;
					else if ((regGet(Rm) & 0xFF000000) == 0x00000000) N_cycles = 3;
					else N_cycles = 4;
					cycles += S_CYCLE(1) + N_CYCLE(pipelines[pipeline_current].opcode & 0x400000 ? N_cycles+2 : N_cycles+1);
				}
			}
			break;

		case ARM_SWP:
			{
				uint8_t Rm = pipelines[pipeline_current].opcode & 7;
				uint8_t Rd = pipelines[pipeline_current].opcode >> 12 & 7;
				uint8_t Rn = pipelines[pipeline_current].opcode >> 16 & 7;

				cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
			}
			break;

		case ARM_BX:
			{
				uint8_t Rm = pipelines[pipeline_current].opcode & 7;
				printf("[%08X] BX %08X\n", regGet(PC), regGet(Rm));
				SET_COND(fT, regGet(Rm) & 1)
				regSet(PC, regGet(Rm) << 1);
			}
			break;

		case ARM_B_BL:
			{
				if (pipelines[pipeline_current].opcode & 0x01000000)
				{
					printf("[%08X] BL %06X\n", regGet(PC), pipelines[pipeline_current].opcode & 0xFFFFFF);
					regSet(R14, regGet(PC));
				}
				else
				{
					printf("[%08X] B %06X\n", regGet(PC), pipelines[pipeline_current].opcode & 0xFFFFFF);
				}

				signed char offset = (signed char)(pipelines[pipeline_current].opcode & 0xFFFFFF);
				regSet(PC, regGet(PC) + (offset << 2));
				cycles += S_CYCLE(2) + N_CYCLE(1);
			}
			break;
	}
}