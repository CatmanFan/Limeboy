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
						(instr.word & 0xF0000000) == 0xE0000000 ? "" /* AL */ : "cc"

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
	printf("[ARMv4:%08X] %s\n", (unsigned int)pc, szBuff);
}

void Limeboy::AGB::ARM7TDMI::arm_bx(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	CPU_LOG(AGB::must_log, instr.addr, "BX%s %08X", ARM_COND_NAME, register_read(Rm));

	uint32_t addr = register_read(Rm);
	if (addr & 1) {
		CPSR |= fT;
		R[15] = addr & ~1;
	}
	else {
		R[15] = addr & ~3;
	}
	pipeline_needs_flush = true;

	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_b_bl(struct Pipeline &instr)
{
	bool L = instr.word >> 24 & 1;
	CPU_LOG(AGB::must_log, instr.addr, "B%s%s %06X", L ? "L" : "", ARM_COND_NAME, instr.word & 0xFFFFFF);

	if (L)
		register_set(R14, instr.addr + 4);

	// Mask and sign-extend
	uint32_t offset = instr.word & 0xFFFFFF;
	if (offset & 0x00800000)
		offset |= 0xFF000000;
	R[15] += static_cast<int32_t>(offset * 4);
	if (CPSR & fT)
		R[15] &= ~1;
	else
		R[15] &= ~3;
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

	if (A) CPU_LOG(AGB::must_log, instr.addr, "MLA%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rn, Rd);
	else CPU_LOG(AGB::must_log, instr.addr, "MUL%s%s R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rd);

	Rm = register_read(Rm);
	Rs = register_read(Rs);
	Rn = register_read(Rn);
	uint32_t result = A ? (Rm * Rs) + Rn : Rm * Rs;
	register_set(Rd, result & 0xFFFFFFFF);

	if (S) {
		CPSR_FLAG(fN, result & 0x80000000)
		CPSR_FLAG(fZ, result == 0)
		// fC (0x20000000) is set to unpredictable, ignored
	}

	int I_cycles;
	if ((Rm & 0xFFFFFF00) == 0xFFFFFF00 || (Rm & 0xFFFFFF00) == 0x00000000) I_cycles = 1;
	else if ((Rm & 0xFFFF0000) == 0xFFFF0000 || (Rm & 0xFFFF0000) == 0x00000000) I_cycles = 2;
	else if ((Rm & 0xFF000000) == 0xFF000000 || (Rm & 0xFF000000) == 0x00000000) I_cycles = 3;
	else I_cycles = 4;
	cycles += S_CYCLE(1) + I_CYCLE(A ? I_cycles+1 : I_cycles);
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

	if (U) // Signed
	{
		int64_t result;
		int64_t operand1 = static_cast<int32_t>(register_read(Rm));
		int64_t operand2 = static_cast<int32_t>(register_read(Rs));

		if (A) // Accumulate FLAG
		{
			CPU_LOG(AGB::must_log, instr.addr, "SMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			int64_t operand3 = register_read(RdHi);
			operand3 = static_cast<int64_t>((operand3 << 32) | (register_read(RdLo)));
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
		}
	}
	else // Unsigned (completed)
	{
		uint64_t result;
		uint64_t operand1 = register_read(Rm);
		uint64_t operand2 = register_read(Rs);

		if (A) // Accumulate FLAG
		{
			CPU_LOG(AGB::must_log, instr.addr, "UMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			uint64_t operand3 = register_read(RdHi);
			operand3 = (operand3 << 32) | (register_read(RdLo));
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
		}
	}

	int I_cycles = ((register_read(Rm) & 0xFFFFFF00) == 0xFFFFFF00 && U) || (register_read(Rm) & 0xFFFFFF00) == 0x00000000 ? 1
			 : ((register_read(Rm) & 0xFFFF0000) == 0xFFFF0000 && U) || (register_read(Rm) & 0xFFFF0000) == 0x00000000 ? 2
			 : ((register_read(Rm) & 0xFF000000) == 0xFF000000 && U) || (register_read(Rm) & 0xFF000000) == 0x00000000 ? 3
			 : 4;
	cycles += S_CYCLE(1) + I_CYCLE(I_cycles + (A ? 2 : 1));
}

void Limeboy::AGB::ARM7TDMI::arm_swp(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF;
	bool B = instr.word >> 22 & 1;

	// Rd/Rn/Rm == R15 set to unpredictable, ignored
	// Rn == Rm or Rn == Rd set to unpredictable, ignored

	CPU_LOG(AGB::must_log, instr.addr, "SWP%s%s R%d,R%d,[R%d]", ARM_COND_NAME, B ? "B" : "", Rd, Rm, Rn);
	uint32_t address = register_read(Rn);
	if (B)
	{
		uint8_t prev = AGB::bus.read8(address);
		AGB::bus.write8(address, register_read(Rm));
		register_set(Rd, prev);
	}
	else
	{
		uint32_t prev = AGB::bus.read32(address & ~3); // force-align
		// ... and rotate if misaligned
		for (uint8_t i = 0; i < ((address & 3) * 8); i++)
			prev = ((prev & 1) << 31) | (prev >> 1);

		AGB::bus.write32(address & ~3, register_read(Rm)); // force-align
		register_set(Rd, prev);
	}

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_swi(struct Pipeline &instr)
{
	CPU_LOG(AGB::must_log, instr.addr, "SWI%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);

	call_exception(ExceptionSWI);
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
	uint32_t address = register_read(Rn), offset = 0;
	char offset_log[32];

	// Read offset value and print disassembly
	if (I)
	{
		// I = Uses register offset
		uint8_t Rm = instr.word & 0xF;
		uint8_t amount = (instr.word & 0b10000) ? register_read(instr.word >> 8 & 0xF, 0) & 0xFF // bottom byte of Rs
												: instr.word >> 7 & 0x1F; // 5-bit unsigned integer

		switch (instr.word & 0b110'0000)
		{
			// Logical shift left
			case 0b000'0000:
				offset = register_read(Rm, 0);
				offset <<= amount;
				break;

			// Logical shift right
			case 0b010'0000:
				if (amount == 0)
					offset = 0;
				else
				{
					offset = register_read(Rm, 0);
					offset >>= amount;
				}
				break;

			// Arithmetic shift right
			case 0b100'0000:
				offset = register_read(Rm, 0);
				if (amount == 0)
					offset = (offset & 0x80000000) ? 0xFFFFFFFF : 0;
				else {
					for (uint8_t i = 0; i < amount; i++)
						offset = (offset >> 1) | (offset & 0x80000000);
				}
				break;

			// Rotate right
			case 0b110'0000:
				offset = register_read(Rm, 0);
				amount &= 31;
				if (amount == 0) // Rotate right by extend (RRX)
					offset = (offset >> 1) | ((CPSR & fC) ? 0x80000000 : 0);
				else
					offset = (offset >> amount) | (offset << (32 - amount));
				break;
		}

		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
	}
	else
	{
		// !I = Uses immediate value offset
		offset = instr.word & 0xFFF;

		if (P) sprintf(offset_log, "[R%d,%s#%d]%s", Rn, U ? "+" : "-", (unsigned int)offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%s#%d", Rn, U ? "+" : "-", (unsigned int)offset);
	}

	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, offset_log);

	// P = Pre-indexing of offset
	if (P)
		address = U ? address + offset : address - offset;

	// L = LDR: Load register from memory
	if (L)
	{
		if (B)
			register_set(Rd, AGB::bus.read8(address));
		else
		{
			uint32_t value = AGB::bus.read32(address & ~3); // force-align
			// ... and rotate if misaligned
			for (uint8_t i = 0; i < ((address & 3) * 8); i++)
				value = ((value & 1) << 31) | (value >> 1);

			if (Rd == R15) {
				R[15] = value & 0xFFFFFFFC;
				pipeline_needs_flush = true;
			} else
				register_set(Rd, value);
		}

		cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
	}

	// !L = STR: Write register value to memory
	else
	{
		if (B)
			AGB::bus.write8(address, register_read(Rd, 4) & 0xFF);
		else
			AGB::bus.write32(address & ~3, register_read(Rd, 4)); // force-align

		cycles += N_CYCLE(2);
	}

	// !P = Post-indexing of offset. This always writes back the modified base to Rn and W is treated as "force non-privileged memory access" bit T
	if (!P)
		address = U ? address + offset : address - offset;

	if ((!P || W) && !(L && Rd == Rn))
		register_set(Rn, address);
}

void Limeboy::AGB::ARM7TDMI::arm_data_proc(struct Pipeline &instr)
{
	uint8_t Rd = instr.word >> 12 & 0xF;
	uint8_t Rn = instr.word >> 16 & 0xF; // first operand
	bool S = instr.word >> 20 & 1;
	bool I = instr.word >> 25 & 1;
	bool R = instr.word >> 4 & 1;
	uint8_t op = instr.word >> 21 & 0xF;
	uint32_t operand2;
	char operand_log[12];
	bool carry_out = CPSR & fC;
	uint8_t pc_increment = 0;

	if (I)
	{
		operand2 = instr.word & 0xFF;
		uint8_t amount = instr.word >> 8 & 0xF;
		for (uint8_t i = 0; i < amount; i++)
		{
			carry_out = operand2 & 0b10;
			operand2 = (operand2 >> 2) | ((operand2 & 0b11) << 30);
		}
		sprintf(operand_log, "#%u", (unsigned int)operand2);
	}
	else
	{
		uint8_t Rm = instr.word & 0xF;
		uint8_t Rs = 0;
		uint8_t amount;
		if (R) {
			Rs = instr.word >> 8 & 0xF;
			amount = register_read(Rs) & 0xFF; // bottom byte of Rs
			pc_increment += 4;
		}
		else
			amount = instr.word >> 7 & 0b11111; // 5-bit unsigned integer (max: 31)

		operand2 = register_read(Rm, pc_increment);

		switch (instr.word & 0b11'0'0000)
		{
			// Logical shift left (by imm)
			case 0b00'0'0000:
				if (R && amount > 32)
				{
					carry_out = false;
					operand2 = 0;
				}
				else if (R && amount == 32)
				{
					carry_out = operand2 & 1;
					operand2 = 0;
				}
				else if (amount > 0)
				{
					carry_out = operand2 & (1 << (32 - amount));
					operand2 <<= amount;
				}
				if (R)
					sprintf(operand_log, "R%d LSL R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d LSL %d", Rm, amount);
				break;

			// Logical shift right
			case 0b01'0'0000:
				if (R && amount > 32)
				{
					carry_out = false;
					operand2 = 0;
				}
				else if ((R && amount == 32) || (!R && amount == 0))
				{
					carry_out = operand2 & 0x80000000;
					operand2 = 0;
				}
				else if (amount > 0)
				{
					carry_out = operand2 & (1 << (amount - 1));
					operand2 >>= amount;
				}
				if (R)
					sprintf(operand_log, "R%d LSR R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d LSR %d", Rm, amount);
				break;

			// Arithmetic shift right
			case 0b10'0'0000:
				if ((R && amount >= 32) || (!R && amount == 0))
				{
					carry_out = operand2 & 0x80000000;
					operand2 = carry_out ? 0xFFFFFFFF : 0;
				}
				else
				{
					for (uint8_t i = 0; i < amount; i++) {
						carry_out = operand2 & 1;
						operand2 = (operand2 >> 1) | (operand2 & 0x80000000);
					}
				}
				if (R)
					sprintf(operand_log, "R%d ASR R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d ASR %d", Rm, amount);
				break;

			// Rotate right (by imm)
			case 0b11'0'0000:
				if (R)
				{
					sprintf(operand_log, "R%d ROR R%d", Rm, Rs);
					Rs = register_read(instr.word >> 8 & 0xF) & 0xFFFF; // bottom half-word of Rs
					if (Rs != 0)
					{
						if (amount == 0) {
							carry_out = operand2 & 0x80000000;
						} else {
							carry_out = operand2 & (1 << (amount - 1));
							operand2 = (operand2 >> amount) | (operand2 << (32 - amount));
						}
					}
				}
				else
				{
					if (amount == 0)  {
						// Rotate right by extend (RRX)
						carry_out = operand2 & 1;
						operand2 = (operand2 >> 1) | ((CPSR & fC) ? 0x80000000 : 0);
						sprintf(operand_log, "R%d RRX 1", Rm);
					} else {
						carry_out = operand2 & (1 << (amount - 1));
						operand2 = (operand2 >> amount) | (operand2 << (32 - amount));
						sprintf(operand_log, "R%d ROR %d", Rm, amount);
					}
				}
				break;
		}

		cycles += I_CYCLE(1);
	}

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
				uint32_t result = register_read(Rn, pc_increment) & operand2;

				if (op == 0b1000)
				{
					if (Rd == R15)
						CPSR = register_read(SPSR);
					else {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
				else
				{
					register_set(Rd, result);

					if (S && Rd == R15)
						CPSR = register_read(SPSR);
					else if (S) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
			}
			break;

		case 0b0001: // EOR
		case 0b1001: // TEQ (EOR w/o write)
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1001 ? "TEQ" : "EOR", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_increment) ^ operand2;

				if (op == 0b1001)
				{
					if (Rd == R15)
						CPSR = register_read(SPSR);
					else {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
				else
				{
					register_set(Rd, result);

					if (S && Rd == R15)
						CPSR = register_read(SPSR);
					else if (S) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
			}
			break;

		case 0b0100: // ADD
		case 0b1011: // CMN (ADD w/o write)
		case 0b0101: // ADC
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1011 ? "CMN" : op == 0b0101 ? "ADC" : "ADD", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t operand1 = register_read(Rn, pc_increment);
				uint32_t result = operand1;
				uint64_t result_64 = operand1;

				result += operand2;
				result_64 += (uint64_t)operand2;
				if (op == 0b0101)
				{
					bool carry = (CPSR & fC) == fC;
					result += carry;
					result_64 += carry;
				}

				if (op == 0b1011)
				{
					if (Rd == R15)
						CPSR = register_read(SPSR);
					else {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, result_64 & 0xFFFFFFFF00000000)
						CPSR_FLAG(fV, (operand1 & 0x80000000) == (operand2 & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
					}
				}
				else
				{
					register_set(Rd, result);

					if (S)
					{
						if (Rd == R15)
							CPSR = register_read(SPSR);
						else {
							CPSR_FLAG(fN, result & 0x80000000)
							CPSR_FLAG(fZ, result == 0)
							CPSR_FLAG(fC, result_64 & 0xFFFFFFFF00000000)
							CPSR_FLAG(fV, (operand1 & 0x80000000) == (operand2 & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
						}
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
				if (op == 0b0011 || op == 0b0111) {
					operand1 = operand2;
					operand2 = register_read(Rn, pc_increment);
				}
				else
					operand1 = register_read(Rn, pc_increment);

				uint32_t result = operand1;
				uint64_t result_64 = operand1;

				result -= operand2;
				result_64 -= (uint64_t)operand2;
				if (op == 0b0110 || op == 0b0111)
				{
					bool carry = (CPSR & fC) == 0;
					result -= carry;
					result_64 -= carry;
				}

				if (op == 0b1010)
				{
					if (Rd == R15)
						CPSR = register_read(SPSR);
					else {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, !(result_64 & 0xFFFFFFFF00000000))
						CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2 & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))
					}
				}
				else
				{
					register_set(Rd, result);

					if (S)
					{
						if (Rd == R15)
							CPSR = register_read(SPSR);
						else {
							CPSR_FLAG(fN, result & 0x80000000)
							CPSR_FLAG(fZ, result == 0)
							CPSR_FLAG(fC, !(result_64 & 0xFFFFFFFF00000000))
							CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2 & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))
						}
					}
				}
			}
			break;

		case 0b1100: // ORR
			CPU_LOG(AGB::must_log, instr.addr, "ORR%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_increment) | operand2;
				register_set(Rd, result);

				if (S && Rd == R15)
					CPSR = register_read(SPSR);
				else if (S) {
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

				if (S && Rd == R15)
					CPSR = register_read(SPSR);
				else if (S) {
					CPSR_FLAG(fN, operand2 & 0x80000000)
					CPSR_FLAG(fZ, operand2 == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1110: // BIC
			CPU_LOG(AGB::must_log, instr.addr, "BIC%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, pc_increment) & (~operand2);
				register_set(Rd, result);

				if (S && Rd == R15)
					CPSR = register_read(SPSR);
				else if (S) {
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

				if (S && Rd == R15)
					CPSR = register_read(SPSR);
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;
	}

	cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 1 : 0);
}

void Limeboy::AGB::ARM7TDMI::arm_mrs(struct Pipeline &instr)
{
	bool R_bit = instr.word >> 22 & 1;
	uint8_t Rd = instr.word >> 12 & 0xF;
	CPU_LOG(AGB::must_log, instr.addr, "MRS%s R%d,%s", ARM_COND_NAME, Rd, R_bit ? "SPSR" : "CPSR");

	// Rd == R15 is unpredictable, ignored
	// Executing in system or user mode (i.e. banked SPSR not present) is unpredictable, ignored
	if (R_bit)
		register_set(Rd, register_read(SPSR));
	else
		register_set(Rd, CPSR);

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
		for (uint8_t i = 0; i < amount; i++)
			value = (value >> 2) | ((value & 0b11) << 30);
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
		if (f) register_set(SPSR, (register_read(SPSR) & 0x00FFFFFF) | (value & 0xFF000000));
		if (s) register_set(SPSR, (register_read(SPSR) & 0xFF00FFFF) | (value & 0x00FF0000));
		if (x) register_set(SPSR, (register_read(SPSR) & 0xFFFF00FF) | (value & 0x0000FF00));
		if (c) register_set(SPSR, (register_read(SPSR) & 0xFFFFFF00) | (value & 0x000000FF));
	}
	else if (!R_bit)
	{
		if (f) { CPSR &= 0x00FFFFFF; CPSR |= (value & 0xFF000000); }
		if (s && (CPSR & SystemMode) != UserMode) { CPSR &= 0xFF00FFFF; CPSR |= (value & 0x00FF0000); }
		if (x && (CPSR & SystemMode) != UserMode) { CPSR &= 0xFFFF00FF; CPSR |= (value & 0x0000FF00); }
		if (c && (CPSR & SystemMode) != UserMode) { CPSR &= 0xFFFFFF00; CPSR |= (value & 0x000000FF); }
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
	uint32_t address = register_read(Rn, 0);
	uint32_t offset;
	char offset_log[32];

	// Read offset value and print disassembly
	if (!I)
	{
		// !I = Uses register offset
		uint8_t Rm = instr.word & 0xF;
		offset = register_read(Rm, 0);

		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
	}
	else
	{
		// I = Uses immediate value offset
		offset = ((instr.word >> 4) & 0xF0) | (instr.word & 0x0F);

		if (P) sprintf(offset_log, "[R%d,#%d]%s", Rn, (unsigned int)offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],#%d", Rn, (unsigned int)offset);
	}

	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, S && H ? "SH" : S && !H ? "SB" : !S && H ? "H" : "??", !P && W ? "T" : "", Rd, offset_log);

	// P = Pre-indexing of offset
	if (P)
		address = U ? address + offset : address - offset;

	// L = LDR: Load register from memory
	if (L)
	{
		// R15 as Rd is unpredictable, ignored
		uint32_t value;

		if (H) // LDRH, LDRSH
		{
			// Misaligned address case
			if (address & 1)
			{
				if (S)
				{
					// treat as LDRSB (ARMv4 only, ARMv5 only force-aligns)
					value = AGB::bus.read8(address);
					if (value & 0x80) value |= 0xFFFFFF00;
				}
				else
				{
					value = AGB::bus.read16(address & ~1); // force-align
					// ... and rotate (ARMv4 only, ARMv5 does not do this step)
					value = (value >> 8) | ((value & 0xFF) << 24);
					if (S && (value & 0x8000)) value |= 0xFFFF0000;
				}
			}
			else
			{
				value = AGB::bus.read16(address);
				if (S && (value & 0x8000)) value |= 0xFFFF0000;
			}

			register_set(Rd, value);
		}

		else // LDRSB
		{
			value = AGB::bus.read8(address);
			if (S && (value & 0x80)) value |= 0xFFFFFF00;
			register_set(Rd, value);
		}

		cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
	}

	// !L = STRH: Halfword store
	else
	{
		// R15 as Rd is unpredictable, ignored
		// (!L && S) is unpredictable, ignored

		uint32_t halfword_value = register_read(Rd, 4) & 0xFFFF;
		AGB::bus.write16(address & ~1, halfword_value); // force-align

		cycles += N_CYCLE(2);
	}

	// !P = Post-indexing of offset
	if (!P)
		address = U ? address + offset : address - offset;

	if ((!P || W) && !(L && Rd == Rn))
		register_set(Rn, address);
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

	uint32_t Rn_data = register_read(Rn);
	uint32_t address = 0;
	uint32_t address_end = 0;

	// Print to Rlist_log and calculate set_bits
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
	CPU_LOG(AGB::must_log, instr.addr, "%sM%s%s%s R%d%s,{%s}%s", L ? "LD" : "ST", U ? "I" : "D", P ? "B" : "A", ARM_COND_NAME, Rn, W ? "!" : "", Rlist_log, S ? "^" : "");

	if (set_bits == 0)
		Rlist[15] = true;

	if (P && U) {
		address = Rn_data + 4;
		address_end = Rn_data + (set_bits << 2);
	}
	else if (!P && U) {
		address = Rn_data;
		address_end = Rn_data + (set_bits << 2) - 4;
	}
	else if (P && !U) {
		address = Rn_data - (set_bits << 2);
		address_end = Rn_data - 4;
	}
	else {
		address = Rn_data - (set_bits << 2) + 4;
		address_end = Rn_data;
	}

	// L = LDM
	if (L)
	{
		int s_cycles = 0;
		int n_cycles = 1;
		uint32_t reg_data;

		for (int i = 0; i < 16; i++)
		{
			if (Rlist[i])
			{
				reg_data = AGB::bus.read32(address & ~3); // force-align
				if (i == 15) {
					R[15] = reg_data & 0xFFFFFFFC;
					pipeline_needs_flush = true;
				}
				else if (S && !Rlist[15])
					R[i] = reg_data;
				else
					register_set(i, reg_data);

				if (set_bits > 0)
					address += 4;

				if (i == 15) {
					n_cycles++;
					s_cycles+=2;
				}
				else
					s_cycles++;

			}
		}

		cycles += S_CYCLE(s_cycles) + N_CYCLE(n_cycles) + I_CYCLE(1);
	}

	// !L = STM
	else
	{
		int s_cycles = 0;
		bool Rlist_first = true;

		for (int i = 0; i < 16; i++)
		{
			if (Rlist[i])
			{
				uint32_t reg_data;
				if (i == Rn)
					reg_data = Rlist_first ? Rn_data : (U ? Rn_data + (set_bits * 4) : Rn_data - (set_bits * 4));
				else
					reg_data = i == 15 ? R[15] + 4 : S ? R[i] : register_read(i, 4);
				AGB::bus.write32(address & ~3, reg_data); // force-align

				if (set_bits > 0)
					address += 4;

				Rlist_first = false;
				s_cycles++;
			}
		}

		s_cycles = std::max(s_cycles-1, 0);
		cycles += S_CYCLE(s_cycles) + N_CYCLE(2);
	}

	if (address_end != address - 4)
	{
		printf("[ARMv4:%08X] LDM/STM address mismatch\n", instr.addr);
		assert(0);
	}

	if (W && !(L && Rlist[Rn])) // ARMv4 only
	{
		if (set_bits == 0)
			register_set(Rn, U ? Rn_data + 0x40 : Rn_data - 0x40);
		else
			register_set(Rn, U ? Rn_data + (set_bits * 4) : Rn_data - (set_bits * 4));
	}

	if (L && S && Rlist[15])
		CPSR = register_read(SPSR);
}
