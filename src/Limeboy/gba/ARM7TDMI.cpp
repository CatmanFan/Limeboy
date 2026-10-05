#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */

using namespace Limeboy;

#include <stdarg.h>
static void CPU_LOG(const uint32_t pc, const char* fmt, ...)
{
	// Copy arguments to string and allocate buffer
	/*char szBuff[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(szBuff, sizeof(szBuff), fmt, args);
	va_end(args);
	printf("[ARMv4] %s\n", szBuff);*/
}

void Limeboy::AGB::ARM7TDMI::fetch()
{
	pipelines[pipeline_next_fetch].addr = R[15];
	pipelines[pipeline_next_fetch].filled = true;

	if (CPSR & fT) // THUMB state
	{
		pipelines[pipeline_next_fetch].halfword = AGB::bus.read16(pipelines[pipeline_next_fetch].addr);
	}
	else // ARM state
	{
		pipelines[pipeline_next_fetch].word = AGB::bus.read32(pipelines[pipeline_next_fetch].addr);
	}
}

void Limeboy::AGB::ARM7TDMI::decode()
{
	const int index = (pipeline_next_fetch + 2) % 3;
	if (!pipelines[index].filled) return;

	if (CPSR & fT) // THUMB state
	{
		if ((pipelines[index].word & 0b11111000'00000000) == 0b00011000'00000000)
			pipelines[index].type = THUMB_ADD_SUB;
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00000000'00000000)
			pipelines[index].type = THUMB_LSL_LSR_ASR_ROR;
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00100000'00000000)
			pipelines[index].type = THUMB_MOV_CMP_ADD_SUB;
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000000'00000000)
			pipelines[index].type = THUMB_DataProc;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b01000111'00000000)
			pipelines[index].type = THUMB_BX;
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000100'00000000)
			pipelines[index].type = THUMB_ADD_CMP_MOV_HighReg;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b01001000'00000000)
			pipelines[index].type = THUMB_LDR_RelPC;
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010010'00000000)
			pipelines[index].type = THUMB_LDRH_STRH_Reg;
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010110'00000000)
			pipelines[index].type = THUMB_LDRSH_LDRSB_Reg;
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010000'00000000)
			pipelines[index].type = THUMB_LDR_STR_Reg;
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010100'00000000)
			pipelines[index].type = THUMB_LDRB_STRB_Reg;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b01100000'00000000)
			pipelines[index].type = THUMB_LDR_STR_Imm;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b01110000'00000000)
			pipelines[index].type = THUMB_LDRB_STRB_Imm;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10000000'00000000)
			pipelines[index].type = THUMB_LDRH_STRH_Imm;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10010000'00000000)
			pipelines[index].type = THUMB_LDR_STR_RelSP;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10100000'00000000)
			pipelines[index].type = THUMB_ADD_sp_pc;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b10110000'00000000)
			pipelines[index].type = THUMB_ADD_SUB_sp;
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b10110100'00000000)
			pipelines[index].type = THUMB_PUSH_POP;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b11000000'00000000)
			pipelines[index].type = THUMB_LDM_STM;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011111'00000000)
			pipelines[index].type = THUMB_SWI;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011110'00000000)
			pipelines[index].type = THUMB_Bcc_Undef;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b11010000'00000000)
			pipelines[index].type = THUMB_Bcc_Cond;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11100000'00000000)
			pipelines[index].type = THUMB_B_Uncond;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11110000'00000000)
			pipelines[index].type = THUMB_BL_BLX_Prefix;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11111000'00000000)
			pipelines[index].type = THUMB_BL_Suffix;
		else
			pipelines[index].type = THUMB_Unknown;
	}

	else // ARM state
	{
		if ((pipelines[index].word & 0b111'11100'000000000000'1111'0000) == 0b000'00000'000000000000'1001'0000)
			pipelines[index].type = ARM_MUL_MLA;
		else if ((pipelines[index].word & 0b111'11000'000000000000'1111'0000) == 0b000'01000'000000000000'1001'0000)
			pipelines[index].type = ARM_MULL_MLAL;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'1001'0000)
			pipelines[index].type = ARM_SWP;
		else if ((pipelines[index].word & 0b111'00000'000000000000'1111'0000) == 0b000'00000'000000000000'1011'0000)
			pipelines[index].type = ARM_LDRH_STRH;
		else if ((pipelines[index].word & 0b111'00001'000000000000'1101'0000) == 0b000'00001'000000000000'1101'0000)
			pipelines[index].type = ARM_LDRSB_LDRSH;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'0000'0000)
			pipelines[index].type = ARM_MRS;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10010'000000000000'0000'0000)
			pipelines[index].type = ARM_MSR_Reg;
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10010'000000000000'0000'0000)
			pipelines[index].type = ARM_MSR_Imm;
		else if ((pipelines[index].word & 0b111'11111'000000000000'1111'0000) == 0b000'10010'000000000000'0001'0000)
			pipelines[index].type = ARM_BX;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b000'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_DataProc_ImmS;
		else if ((pipelines[index].word & 0b111'00000'000000000000'1001'0000) == 0b000'00000'000000000000'0001'0000)
			pipelines[index].type = ARM_DataProc_RegS;
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10000'000000000000'0000'0000)
			pipelines[index].type = ARM_DataProc_Undef;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b001'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_DataProc_ImmV;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b010'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_LDR_STR_Imm;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b011'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_LDR_STR_Reg;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b100'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_LDM_STM;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b101'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_B_BL;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b110'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_STC_LDC;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0000'0000)
			pipelines[index].type = ARM_CDP;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0001'0000)
			pipelines[index].type = ARM_MCR_MRC;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0000'0000) == 0b111'10000'000000000000'0000'0000)
			pipelines[index].type = ARM_SWI;
		else
			pipelines[index].type = ARM_Unknown;
	}
}

void Limeboy::AGB::ARM7TDMI::execute()
{
	const int index = (pipeline_next_fetch + 1) % 3;
	if (!pipelines[index].filled) return;

	// CPSR condition codes are NZCV (negative or less than; zero; carry/borrow/extend; overflow) on upper bits.
	#define CPSR_FLAG(FLAG, BOOL) { if (BOOL) CPSR |= FLAG; else CPSR &= ~FLAG; }
	#define ARM_COND_NAME	(pipelines[index].word & 0xF0000000) == 0x00000000 ? "EQ" : \
							(pipelines[index].word & 0xF0000000) == 0x10000000 ? "NE" : \
							(pipelines[index].word & 0xF0000000) == 0x20000000 ? "CS" : \
							(pipelines[index].word & 0xF0000000) == 0x30000000 ? "CC" : \
							(pipelines[index].word & 0xF0000000) == 0x40000000 ? "MI" : \
							(pipelines[index].word & 0xF0000000) == 0x50000000 ? "PL" : \
							(pipelines[index].word & 0xF0000000) == 0x60000000 ? "VS" : \
							(pipelines[index].word & 0xF0000000) == 0x70000000 ? "VC" : \
							(pipelines[index].word & 0xF0000000) == 0x80000000 ? "HI" : \
							(pipelines[index].word & 0xF0000000) == 0x90000000 ? "LS" : \
							(pipelines[index].word & 0xF0000000) == 0xA0000000 ? "GE" : \
							(pipelines[index].word & 0xF0000000) == 0xB0000000 ? "LT" : \
							(pipelines[index].word & 0xF0000000) == 0xC0000000 ? "GT" : \
							(pipelines[index].word & 0xF0000000) == 0xD0000000 ? "LE" : \
							(pipelines[index].word & 0xF0000000) == 0xE0000000 ? "AL" : "undef"

	if (!(CPSR & fT))
	{
		bool ARM_COND = false;
		switch (pipelines[index].word >> 28)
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

		if (!ARM_COND)
		{
			// Taken as a NOP
			cycles++;
			return;
		}
	}

	switch (pipelines[index].type)
	{
		default:
			if (CPSR & fT)
				printf("Unimplemented instruction %04X (enum: %d) at $%08X, exiting.", pipelines[index].halfword, (int)pipelines[index].type, pipelines[index].addr);
			else
				printf("Unimplemented instruction %08X (enum: %d) at $%08X, exiting.", pipelines[index].word, (int)pipelines[index].type, pipelines[index].addr);
			exit(0);
			break;

		case ARM_BX:
			arm_bx(pipelines[index]);
			break;

		case ARM_B_BL:
			arm_b_bl(pipelines[index]);
			break;

		case ARM_MUL_MLA:
			arm_mul_mla(pipelines[index]);
			break;

		case ARM_MULL_MLAL:
			arm_mull_mlal(pipelines[index]);
			break;

		case ARM_SWP:
			arm_swp(pipelines[index]);
			break;
	}
}

void Limeboy::AGB::ARM7TDMI::arm_bx(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;

	CPU_LOG(instr.addr, "BX %08X\n", regGet(Rm));
	CPSR_FLAG(fT, regGet(Rm) & 1)
	regSet(PC, (regGet(Rm) & ~1) + (Rm == 15 ? 0 : (regGet(Rm) & 1) ? 4 : 8)); // If Rm != PC, automatically increment it by prefetch addresses

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_b_bl(struct Pipeline &instr)
{
	if (instr.word & (1 << 24)) // L bit
	{
		regSet(R14, regGet(PC) - 12);
		CPU_LOG(instr.addr, "BL %06X\n", instr.word & 0xFFFFFF);
	}
	else
		CPU_LOG(instr.addr, "B %06X\n", instr.word & 0xFFFFFF);

	// Mask and sign-extend 
	uint32_t offset = (instr.word & 0xFFFFFF) << 2;
	if (offset & 0b00000010'00000000'00000000'00000000) offset |= 0b11111100'00000000'00000000'00000000;
	regSet(PC, regGet(PC) + offset);

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_mul_mla(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rs = instr.word >> 8 & 0xF;
	uint8_t Rn = instr.word >> 12 & 0xF;
	uint8_t Rd = instr.word >> 16 & 0xF;
	bool S = instr.word & 0x100000;

	if (Rn == 0)
		CPU_LOG(instr.addr, "MUL R%d, R%d, R%d\n", Rm, Rs, Rd);
	else
		CPU_LOG(instr.addr, "MLA R%d, R%d, R%d, R%d\n", Rm, Rs, Rn, Rd);

	int result = (regGet(Rm) * regGet(Rs)) + regGet(Rn);
	regSet(Rd, result & 0xFF);

	if (S) {
		CPSR_FLAG(fN, regGet(Rm) & 0xF0000000)
		CPSR_FLAG(fZ, regGet(Rm) == 0)
	}

	int N_cycles;
	if ((regGet(Rm) & 0xFFFFFF00) == 0xFFFFFF00 || (regGet(Rm) & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
	else if ((regGet(Rm) & 0xFFFF0000) == 0xFFFF0000 || (regGet(Rm) & 0xFFFF0000) == 0x00000000) N_cycles = 2;
	else if ((regGet(Rm) & 0xFF000000) == 0xFF000000 || (regGet(Rm) & 0xFF000000) == 0x00000000) N_cycles = 3;
	else N_cycles = 4;
	cycles += S_CYCLE(1) + N_CYCLE(Rn == 0 ? N_cycles : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_mull_mlal(struct Pipeline &instr)
{
	uint64_t result;
	int N_cycles;

	uint8_t Rm = instr.word & 0xF;
	uint8_t Rs = instr.word >> 8 & 0xF;
	uint8_t RdLo = instr.word >> 12 & 0xF;
	uint8_t RdHi = instr.word >> 16 & 0xF;
	bool S = instr.word & 0x100000;

	if (instr.word & 0x200000) // (Un)signed flag
	{
		N_cycles = (regGet(Rm) & 0xFFFFFF00) == 0xFFFFFF00 || (regGet(Rm) & 0xFFFFFF00) == 0x00000000 ? 1
				 : (regGet(Rm) & 0xFFFF0000) == 0xFFFF0000 || (regGet(Rm) & 0xFFFF0000) == 0x00000000 ? 2
				 : (regGet(Rm) & 0xFF000000) == 0xFF000000 || (regGet(Rm) & 0xFF000000) == 0x00000000 ? 3
				 : 4;

		if (instr.word & 0x400000) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "SMLAL R%d,R%d,R%d,R%d\n", RdLo, RdHi, Rm, Rs);
			result = (signed long)regGet(Rm) * (signed long)regGet(Rs) + (((signed long)regGet(RdHi) << 31) | (signed long)regGet(RdLo));
			regSet(RdHi, result >> 32 & 0xFFFFFFFF);
			regSet(RdLo, result & 0xFFFFFFFF);
		}
		else
		{
			CPU_LOG(instr.addr, "SMULL R%d,R%d,R%d,R%d\n", RdLo, RdHi, Rm, Rs);
			result = (signed long)regGet(Rm) * (signed long)regGet(Rs);
			regSet(RdHi, result >> 32 & 0xFFFFFFFF);
			regSet(RdLo, result & 0xFFFFFFFF);
		}
	}
	else
	{
		N_cycles = (regGet(Rm) & 0xFFFFFF00) == 0x00000000 ? 1
				 : (regGet(Rm) & 0xFFFF0000) == 0x00000000 ? 2
				 : (regGet(Rm) & 0xFF000000) == 0x00000000 ? 3
				 : 4;

		if (instr.word & 0x400000) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "UMLAL R%d,R%d,R%d,R%d\n", RdLo, RdHi, Rm, Rs);
			result = regGet(Rm) * regGet(Rs) + ((regGet(RdHi) << 31) | regGet(RdLo));
			regSet(RdHi, result >> 32 & 0xFFFFFFFF);
			regSet(RdLo, result & 0xFFFFFFFF);
		}
		else
		{
			CPU_LOG(instr.addr, "UMULL R%d,R%d,R%d,R%d\n", RdLo, RdHi, Rm, Rs);
			result = regGet(Rm) * regGet(Rs);
			regSet(RdHi, result >> 32 & 0xFFFFFFFF);
			regSet(RdLo, result & 0xFFFFFFFF);
		}

	}

	if (S) {
		CPSR_FLAG(fN, result & 0xF000000000000000)
		CPSR_FLAG(fZ, result == 0)
	}

	cycles += S_CYCLE(1) + N_CYCLE(instr.word & 0x400000 ? N_cycles+2 : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_swp(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool B = instr.word >> 22 & 1;

	CPU_LOG(instr.addr, "SWP R%d,R%d,[R%d]\n", Rd, Rm, Rn);
	uint32_t address = regGet(Rn);
	uint32_t data;
	if (B)
	{
		data = AGB::bus.read32(address);
		AGB::bus.write32(address, regGet(Rm));
	}
	else
	{
		data = AGB::bus.read8(address);
		AGB::bus.write8(address, regGet(Rm));
	}
	regSet(Rd, data);

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}
