#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */
// Normally these should run the rest of the hardware for however many cycles each operation took, then continue with the CPU instruction(?)

// CPSR condition codes are NZCV (negative or less than; zero; carry/borrow/extend; overflow) on upper bits.
#define CPSR_FLAG(FLAG, BOOL) { CPSR &= ~(FLAG); if (BOOL) CPSR |= (FLAG); }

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
						(instr.word & 0xF0000000) == 0xE0000000 ? "AL" /*  */ : "cc"

using namespace Limeboy;

#include <stdarg.h>
static void CPU_LOG(const bool must_log, const uint32_t pc, const char* fmt, ...)
{
	if (!must_log) return;

	// Copy arguments to string and allocate buffer
	char szBuff[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(szBuff, sizeof(szBuff), fmt, args);
	va_end(args);
	printf("[ARMv4:%08X] %s\n", pc, szBuff);
}

void Limeboy::AGB::ARM7TDMI::arm_bx(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;

	CPU_LOG(AGB::must_log, instr.addr, "BX%s %08X", ARM_COND_NAME, register_read(Rm));
	R[15] = register_read(Rm, 8);
	CPSR_FLAG(fT, R[15] & 1)
	R[15] &= 0xFFFFFFFE;

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_b_bl(struct Pipeline &instr)
{
	bool L = instr.word >> 24 & 1;
	CPU_LOG(AGB::must_log, instr.addr, "B%s%s %06X", L ? "L" : "", ARM_COND_NAME, instr.word & 0xFFFFFF);

	if (L) register_set(R14, instr.addr + 4);

	// Mask and sign-extend 
	uint32_t offset = (instr.word & 0xFFFFFF) << 2;
	if (offset & 0b00000010'00000000'00000000'00000000) offset |= 0b11111100'00000000'00000000'00000000;
	R[15] = instr.addr + 8 + static_cast<int32_t>(offset);
	pipeline_needs_flush = true;

	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_mul_mla(struct Pipeline &instr)
{
	uint32_t Rm = instr.word & 0xF;
	uint32_t Rs = instr.word >> 8 & 0xF;
	uint32_t Rn = instr.word >> 12 & 0xF;
	uint8_t Rd = instr.word >> 16 & 0xF;
	bool S = instr.word >> 20 & 1;
	bool A = instr.word >> 21 & 1;

	// Rd/Rm/Rs == R15 (MUL) set to unpredictable, ignored
	// Rd/Rm/Rs/Rn == R15 (MLA) set to unpredictable, ignored
	// Rd == Rm set to unpredictable, ignored
	if (Rd == R15 || Rn == R15 || Rs == R15 || Rm == R15) register_unpredictable(15);
	if (Rd == Rm) register_unpredictable(Rd);

	if (A) CPU_LOG(AGB::must_log, instr.addr, "MLA%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rn, Rd);
	else CPU_LOG(AGB::must_log, instr.addr, "MUL%s%s R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rd);

	Rm = register_read(Rm, 4);
	Rs = register_read(Rs, 4);
	Rn = register_read(Rn, 4);
	uint32_t result = A ? (Rm * Rs) + Rn : Rm * Rs;
	register_set(Rd, result & 0xFFFFFFFF);

	if (S) {
		CPSR_FLAG(fN, result & 0x80000000)
		CPSR_FLAG(fZ, result == 0)
		// fC (0x20000000) is set to unpredictable, ignored
		unpredictable.CPSR = true;
	}

	int N_cycles;
	if ((Rm & 0xFFFFFF00) == 0xFFFFFF00 || (Rm & 0xFFFFFF00) == 0x00000000) N_cycles = 1;
	else if ((Rm & 0xFFFF0000) == 0xFFFF0000 || (Rm & 0xFFFF0000) == 0x00000000) N_cycles = 2;
	else if ((Rm & 0xFF000000) == 0xFF000000 || (Rm & 0xFF000000) == 0x00000000) N_cycles = 3;
	else N_cycles = 4;
	cycles += S_CYCLE(1) + N_CYCLE(Rn == 0 ? N_cycles : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_mull_mlal(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rs = instr.word >> 8 & 0xF;
	uint8_t RdLo = instr.word >> 12 & 0xF;
	uint8_t RdHi = instr.word >> 16 & 0xF;
	bool S = instr.word >> 20 & 1;
	bool A = instr.word >> 21 & 1;
	bool U = instr.word >> 22 & 1;

	// RdHi/RdLo/Rm/Rs == R15 set to unpredictable, ignored
	// !(RdHi != RdLo != Rm) set to unpredictable, ignored
	if (RdHi == R15 || RdLo == R15 || Rm == R15 || Rs == R15) register_unpredictable(15);
	if (RdHi == RdLo) register_unpredictable(RdHi);
	if (RdHi == Rm) register_unpredictable(RdHi);
	if (RdLo == Rm) register_unpredictable(RdLo);

	if (U) // Signed
	{
		int64_t result;
		int64_t operand1 = static_cast<int32_t>(register_read(Rm, 4));
		int64_t operand2 = static_cast<int32_t>(register_read(Rs, 4));

		if (A) // Accumulate FLAG
		{
			CPU_LOG(AGB::must_log, instr.addr, "SMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			int64_t operand3 = register_read(RdHi, 4);
			operand3 = static_cast<int64_t>((operand3 << 32) | (register_read(RdLo, 4)));
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(AGB::must_log, instr.addr, "SMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		register_set(RdLo, result & 0xFFFFFFFF);
		register_set(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, result == 0)
			// fC and fV set to unpredictable, ignored
			unpredictable.CPSR = true;
		}
	}
	else // Unsigned (completed)
	{
		uint64_t result;
		uint64_t operand1 = register_read(Rm, 4);
		uint64_t operand2 = register_read(Rs, 4);

		if (A) // Accumulate FLAG
		{
			CPU_LOG(AGB::must_log, instr.addr, "UMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			uint64_t operand3 = register_read(RdHi, 4);
			operand3 = (operand3 << 32) | (register_read(RdLo, 4));
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(AGB::must_log, instr.addr, "UMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		register_set(RdLo, result & 0xFFFFFFFF);
		register_set(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, result == 0)
			// fC and fV set to unpredictable, ignored
			unpredictable.CPSR = true;
		}
	}

	int N_cycles = ((register_read(Rm, 4) & 0xFFFFFF00) == 0xFFFFFF00 && U) || (register_read(Rm, 4) & 0xFFFFFF00) == 0x00000000 ? 1
			 : ((register_read(Rm, 4) & 0xFFFF0000) == 0xFFFF0000 && U) || (register_read(Rm, 4) & 0xFFFF0000) == 0x00000000 ? 2
			 : ((register_read(Rm, 4) & 0xFF000000) == 0xFF000000 && U) || (register_read(Rm, 4) & 0xFF000000) == 0x00000000 ? 3
			 : 4;
	cycles += S_CYCLE(1) + N_CYCLE(instr.word & 0x400000 ? N_cycles+2 : N_cycles+1);
}

void Limeboy::AGB::ARM7TDMI::arm_swp(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool B = instr.word >> 22 & 1;

	// Rd/Rn/Rm == R15 set to unpredictable, ignored
	// Rn == Rm or Rn == Rd set to unpredictable, ignored
	if (Rd == R15 || Rn == R15 || Rm == R15) register_unpredictable(15);
	if (Rn == Rm || Rn == Rd) register_unpredictable(Rn);

	uint32_t address = register_read(Rn, 4);
	if (B)
	{
		CPU_LOG(AGB::must_log, instr.addr, "SWP%sB R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint8_t prev = AGB::bus.read8(address);
		AGB::bus.write8(address, register_read(Rm, 4));

		register_set(Rd, prev);
	}
	else
	{
		CPU_LOG(AGB::must_log, instr.addr, "SWP%s R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint32_t prev = AGB::bus.read32(address);
		AGB::bus.write32(address, register_read(Rm, 4));

		if (address % 4 != 0) {
			for (uint8_t i = 0; i < (address & 0b11); i++)
				prev = ((prev & 0xFFFFFF00) >> 8) | ((prev & 0xFF) << 24);
		}

		register_set(Rd, prev);
	}

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_swi(struct Pipeline &instr)
{
	CPU_LOG(AGB::must_log, instr.addr, "SWI%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);

	// ARM Architecture Manual procedure, GBA hardware might be different?
	// Switch to supervisor mode in CPSR, bank-swap R14 and SPSR with address of following instruction and current CPSR
	R14_svc = instr.addr + 4;
	SPSR_svc = CPSR;
	CPSR &= ~SystemMode;
	CPSR |= SupervisorMode;
	CPSR |= fI;
	R[15] = 0x08; // switch PC to SWI vector

	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldr_str(struct Pipeline &instr)
{
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool L = instr.word >> 20 & 1;
	bool W = instr.word >> 21 & 1;
	bool B = instr.word >> 22 & 1;
	bool U = instr.word >> 23 & 1;
	bool P = instr.word >> 24 & 1;
	bool I = instr.word >> 25 & 1;
	uint32_t address = register_read(Rn, 0);
	uint32_t offset;
	char offset_log[32];

	// Read offset value and print disassembly
	if (I)
	{
		// I = Uses register offset
		uint8_t Rm = instr.word & 0xF;
		bool carry_out;
		arm_shift_reg(instr.word >> 4 & 0xFF, Rm, offset, carry_out);
		if (Rd == R15 || Rm == R15 || Rn == R15) register_unpredictable(15);

		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
	}
	else
	{
		// !I = Uses immediate value offset
		offset = instr.word & 0xFFF;
		if (Rd == R15 || Rn == R15) register_unpredictable(15);

		if (P) sprintf(offset_log, "[R%d,#%d]%s", Rn, offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],#%d", Rn, offset);
	}
	if (Rn == R15) register_unpredictable(Rd);

	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, offset_log);

	#define LDR_STR_INDEX 	{ \
								if (U) address += offset; else address -= offset; \
								if (!P || W) \
								{ \
									/* Rd == Rn is unpredictable, ignored */ \
									if (Rn == Rd) register_unpredictable(Rn); \
									register_set(Rn, address); \
								} \
							}

	// P = Pre-indexing of offset
	if (P) LDR_STR_INDEX

	// L = LDR: Load register from memory
	if (L)
	{
		// R15 as Rd and non-word-aligned is unpredictable, ignored
		if (Rd == R15 || (address % 4 != 0)) register_unpredictable(15);

		if (B)
		{
			register_set(Rd, AGB::bus.read8(address));
		}
		else
		{
			uint32_t value = AGB::bus.read32(address);
			for (uint8_t i = 0; i < (address & 0b11); i++) { value = ((value & 0xFFFFFF00) >> 8) | ((value & 0xFF) << 24); }
			register_set(Rd, value);
			if (Rd == R15) R[15] &= 0xFFFFFFFC; // ARMv4 behaviour, v5 and above use 0xFFFFFFFE mask and remaining bit is written to T flag
		}
	}

	// !L = STR: Write register value to memory
	else
	{
		if (B)
			AGB::bus.write8(address, register_read(Rd, 4) & 0xFF);
		else
			AGB::bus.write32(address & 0xFFFFFFFC, register_read(Rd, 4));
	}

	// !P = Post-indexing of offset. This always writes back the modified base to Rn and W is treated as "force non-privileged memory access" bit T
	if (!P) LDR_STR_INDEX
	#undef LDR_STR_INDEX

	cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_data_proc(struct Pipeline &instr)
{
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF; // first operand
	bool S = instr.word >> 20 & 1;
	bool I = instr.word >> 25 & 1;
	uint8_t op = instr.word >> 21 & 0xF;
	uint32_t operand2;
	char operand_log[12];
	bool carry_out = false;
	uint8_t pc_relative = 0;

	if (I)
	{
		operand2 = instr.word & 0xFF;
		uint8_t amount = instr.word >> 8 & 0xF;
		if (amount == 32) amount = 0;
		for (uint8_t i = 0; i < amount; i++) operand2 = ((operand2 & 0b11111111111111111111111111111100) >> 2) | ((operand2 & 0b11) << 30);
		carry_out = amount == 0 ? (CPSR & fC) : (operand2 & 0x80000000);
		sprintf(operand_log, "#%u", operand2);
	}
	else
	{
		pc_relative = 4;
		uint8_t Rm = instr.word & 0xF;
		arm_shift_reg(instr.word >> 4 & 0xFF, Rm, operand2, carry_out);
		sprintf(operand_log, "R%d", Rm);
		if (Rd == R15 || Rm == R15 || Rn == R15) register_unpredictable(15);

		cycles += I_CYCLE(1);
	}
	if (Rd == R15) unpredictable.CPSR = true;

	// Perform the actual operation
	switch (op)
	{
		default:
			printf("Unimplemented data process opcode %d, exiting.\n", op);
			exit(0);
			break;

		case 0b0000: // AND
		case 0b1000: // TST (AND w/o write)
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1000 ? "TST" : "AND", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_relative) & operand2;

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S || op == 0b1000)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}

				if (op != 0b1000) {
					register_set(Rd, result);
					if (Rd == R15)
					{
						register_unpredictable(15);
						cycles += S_CYCLE(1) + N_CYCLE(1);
						// pipeline_needs_flush = true;
					}
				}
			}
			break;

		case 0b0001: // EOR
		case 0b1001: // TEQ (EOR w/o write)
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1001 ? "TEQ" : "EOR", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_relative) ^ operand2;

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S || op == 0b1001)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}

				if (op != 0b1001) {
					register_set(Rd, result);
					if (Rd == R15)
					{
						register_unpredictable(15);
						cycles += S_CYCLE(1) + N_CYCLE(1);
						// pipeline_needs_flush = true;
					}
				}
			}
			break;

		case 0b0100: // ADD
		case 0b1011: // CMN (ADD w/o write)
		case 0b0101: // ADC
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1011 ? "CMN" : op == 0b0101 ? "ADC" : "ADD", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t operand1 = register_read(Rn, pc_relative);
				uint32_t operand2_combined;
				if (op == 0b0101)
					operand2_combined = operand2 + ((CPSR & fC) == fC);
				else
					operand2_combined = operand2;
				uint32_t result = operand1 + operand2_combined;

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S || op == 0b1011)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, ((uint64_t)operand1 + (uint64_t)operand2_combined) > 0xFFFFFFFF)
					CPSR_FLAG(fV, (operand1 & 0x80000000) == (operand2_combined & 0x80000000) && (operand2_combined & 0x80000000) != (result & 0x80000000))
				}

				if (op != 0b1011) {
					register_set(Rd, (uint32_t)result);
					if (Rd == R15)
					{
						register_unpredictable(15);
						cycles += S_CYCLE(1) + N_CYCLE(1);
						// pipeline_needs_flush = true;
					}
				}
			}
			break;

		case 0b0010: // SUB
		case 0b0011: // RSB
		case 0b0110: // SBC
		case 0b0111: // RSC
		case 0b1010: // CMP (SUB w/o write)
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1010 ? "CMP" : op == 0b0111 ? "RSC" : op == 0b0110 ? "SBC" : op == 0b0011 ? "RSB" : "SUB",
													 ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t operand1;
				uint32_t operand2_combined;
				uint32_t result;
				if (op == 0b0110)
				{
					operand1 = register_read(Rn, pc_relative);
					operand2_combined = operand2 + ((CPSR & fC) != fC);
				}
				else if (op == 0b0111)
				{
					operand1 = operand2;
					operand2_combined = register_read(Rn, pc_relative) + ((CPSR & fC) != fC);
				}
				else if (op == 0b0011)
				{
					operand1 = operand2;
					operand2_combined = register_read(Rn, pc_relative);
				}
				else
				{
					operand1 = register_read(Rn, pc_relative);
					operand2_combined = operand2;
				}
				result = operand1 - operand2_combined;

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S || op == 0b1010)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, ((int64_t)operand1 - (int64_t)operand2_combined) >= 0)
					CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2_combined & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))
				}

				if (op != 0b1010) {
					register_set(Rd, result);
					if (Rd == R15)
					{
						register_unpredictable(15);
						cycles += S_CYCLE(1) + N_CYCLE(1);
						// pipeline_needs_flush = true;
					}
				}
			}
			break;

		case 0b1100: // ORR
			CPU_LOG(AGB::must_log, instr.addr, "ORR%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_relative) | operand2;

				register_set(Rd, result);
				if (Rd == R15)
				{
					register_unpredictable(15);
					cycles += S_CYCLE(1) + N_CYCLE(1);
					// pipeline_needs_flush = true;
				}

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1101: // MOV
			CPU_LOG(AGB::must_log, instr.addr, "MOV%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			{
				register_set(Rd, operand2);
				if (Rd == R15)
				{
					register_unpredictable(15);
					cycles += S_CYCLE(1) + N_CYCLE(1);
					// pipeline_needs_flush = true;
				}

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S)
				{
					CPSR_FLAG(fN, operand2 & 0x80000000)
					CPSR_FLAG(fZ, operand2 == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1110: // BIC
			CPU_LOG(AGB::must_log, instr.addr, "BIC%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_relative) & (~operand2);

				register_set(Rd, result);
				if (Rd == R15)
				{
					register_unpredictable(15);
					cycles += S_CYCLE(1) + N_CYCLE(1);
					// pipeline_needs_flush = true;
				}

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1111: // MVN
			CPU_LOG(AGB::must_log, instr.addr, "MVN%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			{
				uint32_t result = ~operand2;

				register_set(Rd, result);
				if (Rd == R15)
				{
					register_unpredictable(15);
					cycles += S_CYCLE(1) + N_CYCLE(1);
					// pipeline_needs_flush = true;
				}

				if (S && Rd == R15)
				{
					if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
					else unpredictable.CPSR = true;
				}
				else if (S)
				{
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_mrs(struct Pipeline &instr)
{
	bool R_bit = instr.word >> 22 & 1;
	uint8_t Rd = instr.word >> 12 & 0xF;
	CPU_LOG(AGB::must_log, instr.addr, "MRS%s R%d,%s", ARM_COND_NAME, Rd, R_bit ? "SPSR" : "CPSR");

	if (Rd == R15 || (instr.word & 0xFFF) != 0x000 || (instr.word & 0xF0000) != 0xF0000) register_unpredictable(Rd);
	if ((CPSR & SystemMode) == SystemMode || (CPSR & SystemMode) == UserMode) register_unpredictable(Rd);

	register_set(Rd, R_bit && (CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode ? register_read(SPSR) : CPSR);

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_msr(struct Pipeline &instr)
{
	bool c = instr.word >> 16 & 1;
	bool x = instr.word >> 17 & 1;
	bool s = instr.word >> 18 & 1;
	bool f = instr.word >> 19 & 1;
	bool R_bit = instr.word >> 22 & 1;
	bool I = instr.word >> 25 & 1;

	uint32_t value;
	if (I)
	{
		value = instr.word & 0xFF;
		uint8_t amount = instr.word >> 8 & 0xF;
		for (uint8_t i = 0; i < amount; i++) value = ((value & 0b11111111111111111111111111111100) >> 2) | ((value & 0b11) << 30);
		CPU_LOG(AGB::must_log, instr.addr, "MSR%s %s_%s%s%s%s,#%u", ARM_COND_NAME, R_bit ? "SPSR" : "CPSR", c ? "c" : "", x ? "x" : "", s ? "s" : "", f ? "f" : "", value);
	}
	else
	{
		uint8_t Rm = instr.word & 0xF;
		value = register_read(Rm, 0);
		CPU_LOG(AGB::must_log, instr.addr, "MSR%s %s_%s%s%s%s,R%d", ARM_COND_NAME, R_bit ? "SPSR" : "CPSR", c ? "c" : "", x ? "x" : "", s ? "s" : "", f ? "f" : "", Rm);
	}

	if (R_bit)
	{
		if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) {
			if (f) register_set(SPSR, (register_read(SPSR) & ~0xFF000000) | (value & 0xFF000000));
			if (s) register_set(SPSR, (register_read(SPSR) & ~0x00FF0000) | (value & 0x00FF0000));
			if (x) register_set(SPSR, (register_read(SPSR) & ~0x0000FF00) | (value & 0x0000FF00));
			if (c) register_set(SPSR, (register_read(SPSR) & ~0x000000FF) | (value & 0x000000FF));
		}
	}
	else
	{
		if ((value & fT) != (CPSR & fT)) { unpredictable.CPSR = true; register_unpredictable(15); }

		if (f) { CPSR &= ~0xFF000000; CPSR |= (value & 0xFF000000); }
		if (s && (CPSR & SystemMode) != UserMode) { CPSR &= ~0x00FF0000; CPSR |= (value & 0x00FF0000); } // i.e. non-privileged
		if (x && (CPSR & SystemMode) != UserMode) { CPSR &= ~0x0000FF00; CPSR |= (value & 0x0000FF00); }
		if (c && (CPSR & SystemMode) != UserMode) { CPSR &= ~0x000000FF; CPSR |= (value & 0x000000FF) | 0x10; }
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh(struct Pipeline &instr)
{
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool H = instr.word >> 5 & 1;
	bool S = instr.word >> 6 & 1;
	bool L = instr.word >> 20 & 1;
	bool W = instr.word >> 21 & 1;
	bool I = instr.word >> 22 & 1;
	bool U = instr.word >> 23 & 1;
	bool P = instr.word >> 24 & 1;
	uint32_t address = register_read(Rn, 8);
	uint32_t offset;
	char offset_log[32];

	// Read offset value and print disassembly
	if (!I)
	{
		// !I = Uses register offset
		uint8_t Rm = instr.word & 0xF;
		offset = register_read(Rm, 0);
		if (Rm == R15) { register_unpredictable(15); register_unpredictable(Rn); }

		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
	}
	else
	{
		// I = Uses immediate value offset
		offset = ((instr.word >> 4) & 0xF0) | (instr.word & 0x0F);
		if (Rd == R15 || Rn == R15) register_unpredictable(15);

		if (P) sprintf(offset_log, "[R%d,#%d]%s", Rn, offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],#%d", Rn, offset);
	}
	if (Rn == R15) register_unpredictable(Rd);

	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, S && H ? "SH" : S && !H ? "SB" : !S && H ? "H" : "??", !P && W ? "T" : "", Rd, offset_log);

	#define LDRH_STRH_LDRSB_LDRSH_INDEX { \
											if (U) address += offset; else address -= offset; \
											if (!P || W) \
											{ \
												/* Rd == Rn is unpredictable, ignored */ \
												if (Rn == Rd) register_unpredictable(Rn); \
												register_set(Rn, address); \
											} \
										}

	// P = Pre-indexing of offset
	if (P) LDRH_STRH_LDRSB_LDRSH_INDEX

	// L = LDR: Load register from memory
	if (L)
	{
		// R15 as Rd is unpredictable, ignored
		if (Rd == R15) register_unpredictable(Rd);
		uint32_t value;

		if (H) // LDRH, LDRSH
		{
			// non-halfword-aligned is unpredictable, ignored
			if (address % 2 != 0) register_unpredictable(Rd);

			value = AGB::bus.read16(address);
			if (S && (value & 0x8000)) value |= 0xFFFF0000;
			register_set(Rd, value);
		}

		else // LDRSB
		{
			value = AGB::bus.read8(address);
			if (S && (value & 0x80)) value |= 0xFFFFFF00;
			register_set(Rd, value);
		}
	}

	// !L = STRH: Halfword store
	else
	{
		// R15 as Rd is unpredictable, ignored
		// (!L && S) is unpredictable, ignored
		// (address & 1) is unpredictable, ignored
		if (Rd == R15) register_unpredictable(Rd);
		if (!L && S) register_unpredictable(Rd);

		uint32_t halfword_value = register_read(Rd, 12) & 0xFFFF;
		AGB::bus.write16(address, halfword_value);

		// if (H && (address & 1)) CPU_LOG(AGB::must_log, instr.addr, "Warning: address is not halfword aligned");
	}

	// !P = Post-indexing of offset
	if (!P) LDRH_STRH_LDRSB_LDRSH_INDEX
	#undef LDRH_STRH_LDRSB_LDRSH_INDEX
}

void Limeboy::AGB::ARM7TDMI::arm_ldm_stm(struct Pipeline &instr)
{
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool L = instr.word >> 20 & 1;
	bool W = instr.word >> 21 & 1;
	bool S = instr.word >> 22 & 1;
	bool U = instr.word >> 23 & 1;
	bool P = instr.word >> 24 & 1;
	bool Rlist[16] =
	{
		(instr.word & 0x0001) != 0,
		(instr.word & 0x0002) != 0,
		(instr.word & 0x0004) != 0,
		(instr.word & 0x0008) != 0,
		(instr.word & 0x0010) != 0,
		(instr.word & 0x0020) != 0,
		(instr.word & 0x0040) != 0,
		(instr.word & 0x0080) != 0,
		(instr.word & 0x0100) != 0,
		(instr.word & 0x0200) != 0,
		(instr.word & 0x0400) != 0,
		(instr.word & 0x0800) != 0,
		(instr.word & 0x1000) != 0,
		(instr.word & 0x2000) != 0,
		(instr.word & 0x4000) != 0,
		(instr.word & 0x8000) != 0
	};
	char Rlist_log[64];
	if (Rn == R15) register_unpredictable(15);

	uint32_t Rn_data = register_read(Rn, 8);
	uint32_t address = 0;
	uint32_t address_end = 0;
	
	int set_bits = 0;
	{
		bool Rlist_log_first = true;
		bool Rlist_log_comma = false;
		for (int i = 0; i < 16; i++)
		{
			if (Rlist[i])
			{
				if (Rlist_log_comma) {
					sprintf(Rlist_log + strlen(Rlist_log), ",");
					Rlist_log_comma = false;
				}

				sprintf(Rlist_log_first ? Rlist_log : Rlist_log + strlen(Rlist_log), "R%d", i);
				set_bits++;
				Rlist_log_comma = true;
				Rlist_log_first = false;
			}
		}
	}

	if (P && U)
	{
		address = Rn_data + 4;
		address_end = Rn_data + (set_bits << 2);
	}
	else if (!P && U)
	{
		address = Rn_data;
		address_end = Rn_data + (set_bits << 2) - 4;
	}
	else if (P && !U)
	{
		address = Rn_data - (set_bits << 2);
		address_end = Rn_data - 4;
	}
	else
	{
		address = Rn_data - (set_bits << 2) + 4;
		address_end = Rn_data;
	}

	if (W)
	{
		if (U)
		{
			uint32_t adjusted = Rn_data + (set_bits << 2);
			if (S) R[Rn] = adjusted;
			else register_set(Rn, adjusted);
		}
		else
		{
			uint32_t adjusted = Rn_data - (set_bits << 2);
			if (S) R[Rn] = adjusted;
			else register_set(Rn, adjusted);
		}
	}

	CPU_LOG(AGB::must_log, instr.addr, "%sM%s%s%s R%d%s,{%s}%s", L ? "LD" : "ST", ARM_COND_NAME, P ? "P" : "", U ? "U" : "", Rn, W ? "!" : "", Rlist_log, S ? "^" : "");

	if (L)
	{
		if (S)
		{
			for (int i = 0; i < 16; i++)
			{
				if (Rlist[i])
				{
					uint32_t reg_data = AGB::bus.read32(address);
					address += 4;
					// printf("R%i = %08X\n", i, reg_data);

					if (i == 15)
					{
						if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode)
							CPSR = register_read(SPSR);

						register_unpredictable(15);
						reg_data &= (CPSR & fT) ? 0xFFFFFFFE : 0xFFFFFFFC; // ARMv4T and above set to 0xFFFFFFFE if T bit is 1, otherwise 0xFFFFFFFC
					}

					R[i] = reg_data;

					// if (Rn == R15) unpredictable.R[i] = true;
					// if ((CPSR & SystemMode) == SystemMode || (CPSR & SystemMode) == UserMode) register_unpredictable(i);
					// if ((CPSR & SystemMode) == SystemMode || (CPSR & SystemMode) == UserMode) unpredictable.R[i] = true;
				}
			}
		}
		else
		{
			for (int i = 0; i < 16; i++)
			{
				if (Rlist[i])
				{
					uint32_t reg_data = AGB::bus.read32(address);
					address += 4;

					if (i == 15)
					{
						register_unpredictable(15);
						reg_data &= 0xFFFFFFFC; // ARMv5 and above sets to 0xFFFFFFFE, T bit to (reg_data & 1)
					}

					register_set(i, reg_data);

					// if (Rn == R15) register_unpredictable(i);
				}
			}
		}
	}
	else
	{
		for (int i = 0; i < 16; i++)
		{
			if (Rlist[i])
			{
				if (S && W) register_unpredictable(Rn);
				uint32_t reg_data = S ? R[i] : register_read(i, 12);
				AGB::bus.write32(address, reg_data);
				address += 4;
			}
		}
	}

	if (address_end != address - 4)
	{
		// assert false or warn?
	}
}
