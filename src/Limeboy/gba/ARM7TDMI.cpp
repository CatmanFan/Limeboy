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
	char szBuff[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(szBuff, sizeof(szBuff), fmt, args);
	va_end(args);
	printf("[ARMv4] %s\n", szBuff);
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
		if ((pipelines[index].word & 0b111'11100'000000000000'1111'0000) == 0b000'00000'000000000000'1001'0000) pipelines[index].type = ARM_MUL_MLA;
		else if ((pipelines[index].word & 0b111'11000'000000000000'1111'0000) == 0b000'01000'000000000000'1001'0000) pipelines[index].type = ARM_MULL_MLAL;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'1001'0000) pipelines[index].type = ARM_SWP;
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
		else if ((pipelines[index].word & 0b111'11111'000000000000'1111'0000) == 0b000'10010'000000000000'0001'0000) pipelines[index].type = ARM_BX;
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
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b101'00000'000000000000'0000'0000) pipelines[index].type = ARM_B_BL;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b110'00000'000000000000'0000'0000) pipelines[index].type = ARM_STC_LDC;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0000'0000) pipelines[index].type = ARM_CDP;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0001'0000) == 0b111'00000'000000000000'0001'0000) pipelines[index].type = ARM_MCR_MRC;
		else if ((pipelines[index].word & 0b111'10000'000000000000'0000'0000) == 0b111'10000'000000000000'0000'0000) pipelines[index].type = ARM_SWI;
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

		case ARM_LDR_STR_Imm:
			arm_ldr_str_imm(pipelines[index]);
			break;

		case ARM_LDR_STR_Reg:
			arm_ldr_str_reg(pipelines[index]);
			break;

		// Coprocessor instructions not supported by GBA, take as NOP.
		case ARM_CDP:
		case ARM_STC_LDC:
		case ARM_MCR_MRC:
			cycles++;
			break;

		case ARM_SWI:
			arm_swi(pipelines[index]);
			break;
	}
}

#define ARM_COND_NAME	(instr.word & 0xF0000000) == 0x00000000 ? "EQ" : \
						(instr.word & 0xF0000000) == 0x10000000 ? "NE" : \
						(instr.word & 0xF0000000) == 0x20000000 ? "CS" : \
						(instr.word & 0xF0000000) == 0x30000000 ? "CC" : \
						(instr.word & 0xF0000000) == 0x40000000 ? "MI" : \
						(instr.word & 0xF0000000) == 0x50000000 ? "PL" : \
						(instr.word & 0xF0000000) == 0x60000000 ? "VS" : \
						(instr.word & 0xF0000000) == 0x70000000 ? "VC" : \
						(instr.word & 0xF0000000) == 0x80000000 ? "HI" : \
						(instr.word & 0xF0000000) == 0x90000000 ? "LS" : \
						(instr.word & 0xF0000000) == 0xA0000000 ? "GE" : \
						(instr.word & 0xF0000000) == 0xB0000000 ? "LT" : \
						(instr.word & 0xF0000000) == 0xC0000000 ? "GT" : \
						(instr.word & 0xF0000000) == 0xD0000000 ? "LE" : \
						(instr.word & 0xF0000000) == 0xE0000000 ? "AL" : ""

void Limeboy::AGB::ARM7TDMI::arm_bx(struct Pipeline &instr) // completed
{
	uint8_t Rm = instr.word & 0xF;

	CPU_LOG(instr.addr, "BX%s %08X", ARM_COND_NAME, regGet(Rm,8));
	CPSR_FLAG(fT, regGet(Rm,8) & 1)
	regSet(R15, (regGet(Rm,8) & ~1) + (Rm == R15 ? 0 : (regGet(Rm,8) & 1) ? 4 : 8) - 4); // If Rm != R15, automatically increment it by prefetch addresses

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_b_bl(struct Pipeline &instr) // completed
{
	if (instr.word & (1 << 24)) // L bit
	{
		regSet(R14, regGet(R15,0) - 4);
		CPU_LOG(instr.addr, "BL%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);
	}
	else
		CPU_LOG(instr.addr, "B%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);

	// Mask and sign-extend 
	uint32_t offset = (instr.word & 0xFFFFFF) << 2;
	if (offset & 0b00000010'00000000'00000000'00000000) offset |= 0b11111100'00000000'00000000'00000000;
	regSet(R15, regGet(R15,4) + offset);

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_mul_mla(struct Pipeline &instr) // completed
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rs = instr.word >> 8 & 0xF;
	uint8_t Rn = instr.word >> 12 & 0xF;
	uint8_t Rd = instr.word >> 16 & 0xF;
	bool S = instr.word >> 20 & 1;
	bool A = instr.word >> 21 & 1;

	if (A) CPU_LOG(instr.addr, "MLA%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rn, Rd);
	else CPU_LOG(instr.addr, "MUL%s%s R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rd);

	int result = A ? (regGet(Rm,4) * regGet(Rs,4)) + regGet(Rn,4) : regGet(Rm,4) * regGet(Rs,4);
	regSet(Rd, result & 0xFFFFFFFF);

	if (S) {
		CPSR_FLAG(fN, regGet(Rm,4) & 0xF0000000)
		CPSR_FLAG(fZ, regGet(Rm,4) == 0)
		// fC (0x20000000) is set to a dummy value, ignore
	}

	int N_cycles;
	if ((regGet(Rm,4) & 0xFFFFFF00) == 0xFFFFFF00 || (regGet(Rm,4) & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
	else if ((regGet(Rm,4) & 0xFFFF0000) == 0xFFFF0000 || (regGet(Rm,4) & 0xFFFF0000) == 0x00000000) N_cycles = 2;
	else if ((regGet(Rm,4) & 0xFF000000) == 0xFF000000 || (regGet(Rm,4) & 0xFF000000) == 0x00000000) N_cycles = 3;
	else N_cycles = 4;
	cycles += S_CYCLE(1) + N_CYCLE(Rn == 0 ? N_cycles : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_mull_mlal(struct Pipeline &instr) // completed
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rs = instr.word >> 8 & 0xF;
	uint8_t RdLo = instr.word >> 12 & 0xF;
	uint8_t RdHi = instr.word >> 16 & 0xF;
	bool S = instr.word >> 20 & 1;
	bool A = instr.word >> 21 & 1;
	bool U = instr.word >> 22 & 1;

	if (U) // Signed
	{
		int64_t result;
		int64_t operand1 = static_cast<int32_t>(regGet(Rm,4));
		int64_t operand2 = static_cast<int32_t>(regGet(Rs,4));

		if (A) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "SMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			int64_t operand3 = regGet(RdHi,4);
			operand3 = static_cast<int64_t>((operand3 << 32) | regGet(RdLo,4));
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(instr.addr, "SMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		regSet(RdLo, result & 0xFFFFFFFF);
		regSet(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, !(result & 0xFFFFFFFFFFFFFFFF))
			// fC and fV set to unpredictable, ignored
		}
	}
	else // Unsigned (completed)
	{
		uint64_t result;
		uint64_t operand1 = regGet(Rm,4);
		uint64_t operand2 = regGet(Rs,4);

		if (A) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "UMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			uint64_t operand3 = regGet(RdHi,4);
			operand3 = (operand3 << 32) | regGet(RdLo,4);
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(instr.addr, "UMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		regSet(RdLo, result & 0xFFFFFFFF);
		regSet(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, !(result & 0xFFFFFFFFFFFFFFFF))
			// fC and fV set to unpredictable, ignored
		}
	}

	int N_cycles = ((regGet(Rm,8) & 0xFFFFFF00) == 0xFFFFFF00 && U) || (regGet(Rm,8) & 0xFFFFFF00) == 0x00000000 ? 1
			 : ((regGet(Rm,8) & 0xFFFF0000) == 0xFFFF0000 && U) || (regGet(Rm,8) & 0xFFFF0000) == 0x00000000 ? 2
			 : ((regGet(Rm,8) & 0xFF000000) == 0xFF000000 && U) || (regGet(Rm,8) & 0xFF000000) == 0x00000000 ? 3
			 : 4;
	cycles += S_CYCLE(1) + N_CYCLE(instr.word & 0x400000 ? N_cycles+2 : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_swp(struct Pipeline &instr) // completed
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool B = instr.word >> 22 & 1;

	uint32_t address = regGet(Rn,4);
	if (B)
	{
		CPU_LOG(instr.addr, "SWP%sB R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint8_t prev = AGB::bus.read8(address);
		AGB::bus.write8(address, regGet(Rm,4));
		regSet(Rd, prev);
	}
	else
	{
		CPU_LOG(instr.addr, "SWP%s R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint32_t prev = AGB::bus.read32(address);
		AGB::bus.write32(address, regGet(Rm,4));
		if (address % 4 != 0)
		{
			for (uint8_t i = 0; i < (address & 0b11); i++)
				prev = ((prev & 0xFFFFFF00) >> 8) | ((prev & 0xFF) << 24);
		}
		regSet(Rd, prev);
	}

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldr_str_imm(struct Pipeline &instr)
{
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool L = instr.word >> 20 & 1;
	bool W = instr.word >> 21 & 1;
	bool B = instr.word >> 22 & 1;
	bool U = instr.word >> 23 & 1;
	bool P = instr.word >> 24 & 1;
	bool T = P == 0 && W;
	uint32_t address = regGet(Rn,8);

	CPU_LOG(instr.addr, "%s%s%s%s R%d,[R%d]", ARM_COND_NAME, L ? "LDR" : "STR", B ? "B" : "", T ? "T" : "", Rd, Rn);

	if (P)
	{
		if (U) address += instr.word & 0xFFF;
		else address -= instr.word & 0xFFF;
	}

	if (L)
	{
		if (B)
		{
			uint8_t value = AGB::bus.read8(address);
			regSet(Rd, value);
		}
		else
		{
			uint32_t value = AGB::bus.read32(address);

			for (uint8_t i = 0; i < (address & 0b11); i++)
				value = ((value & 0xFFFFFF00) >> 8) | ((value & 0xFF) << 24);

			regSet(Rd, value);
		}
	}
	else
	{
		if (B)
		{
			AGB::bus.write8(address, regGet(Rd,8) & 0xFF);
		}
		else
		{
			AGB::bus.write32(address, regGet(Rd,8));
		}
	}

	if (!P)
	{
		if (U) address += instr.word & 0xFFF;
		else address -= instr.word & 0xFFF;
	}
	// if (W) regSet(Rn, );

	cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldr_str_reg(struct Pipeline &instr)
{
}

void Limeboy::AGB::ARM7TDMI::arm_swi(struct Pipeline &instr) // completed
{
	CPU_LOG(instr.addr, "SWI%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);

	// ARM Architecture Manual procedure, GBA hardware might be different?
	// Switch to supervisor mode in CPSR, bank-swap R14 and SPSR with address of following instruction and current CPSR
	R14_svc = instr.addr + 4;
	SPSR_svc = CPSR;
	CPSR &= ~SystemMode;
	CPSR |= SupervisorMode;
	CPSR |= fI;
	R[15] = 0x0C;

	cycles += S_CYCLE(2) + N_CYCLE(1);
}
