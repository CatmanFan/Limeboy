#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */
// Normally these should run the rest of the hardware for however many cycles each operation took, then continue with the CPU instruction(?)

#define CPSR_FLAG(FLAG, BOOL) { if (BOOL) CPSR = CPSR | (FLAG); else CPSR = CPSR & ~(FLAG); }
#define PC_REG_READ(N, A)	(N == 15 ? *ptr_R[N] + (A) : *ptr_R[N])
#define PC_REG_SET(N, V)	if (N == 15) { \
								*ptr_R[N] = (V) & 0xFFFFFFFE; \
								pipeline_needs_flush = true; \
							} else { \
								*ptr_R[N] = (V); \
							}

#define ARM_COND_NAME	(opcode & 0xF0000000) == 0x00000000 ? "EQ" : \
						(opcode & 0xF0000000) == 0x10000000 ? "NE" : \
						(opcode & 0xF0000000) == 0x20000000 ? "CS" : \
						(opcode & 0xF0000000) == 0x30000000 ? "CC" : \
						(opcode & 0xF0000000) == 0x40000000 ? "MI" : \
						(opcode & 0xF0000000) == 0x50000000 ? "PL" : \
						(opcode & 0xF0000000) == 0x60000000 ? "VS" : \
						(opcode & 0xF0000000) == 0x70000000 ? "VC" : \
						(opcode & 0xF0000000) == 0x80000000 ? "HI" : \
						(opcode & 0xF0000000) == 0x90000000 ? "LS" : \
						(opcode & 0xF0000000) == 0xA0000000 ? "GE" : \
						(opcode & 0xF0000000) == 0xB0000000 ? "LT" : \
						(opcode & 0xF0000000) == 0xC0000000 ? "GT" : \
						(opcode & 0xF0000000) == 0xD0000000 ? "LE" : \
						(opcode & 0xF0000000) == 0xE0000000 ? "" /* AL */ : "cc"

#ifdef GBA_DEBUG
#include <stdarg.h>
static inline void CPU_LOG(const bool must_log, const uint32_t pc, const char* fmt, ...)
{
	if (must_log)
	{
		// Copy arguments to string and allocate buffer
		char szBuff[512];
		va_list args;
		va_start(args, fmt);
		vsnprintf(szBuff, sizeof(szBuff), fmt, args);
		va_end(args);
		printf("[ARMv4:%08X] %s\n", (unsigned int)pc, szBuff);
	}
}
#endif

void Limeboy::AGB::ARM7TDMI::arm_bx(uint32_t opcode)
{
	uint8_t Rm = opcode & 0xF;
	uint32_t addr = *ptr_R[Rm];

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "BX%s %08X", ARM_COND_NAME, addr);
	#endif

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

void Limeboy::AGB::ARM7TDMI::arm_b_bl(uint32_t opcode)
{
	bool L = opcode >> 24 & 1;

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "B%s%s %06X", L ? "L" : "", ARM_COND_NAME, opcode & 0xFFFFFF);
	#endif

	if (L) {
		PC_REG_SET(R14, R[15] - 4);
	}

	// Mask and sign-extend
	uint32_t offset = opcode & 0xFFFFFF;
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

void Limeboy::AGB::ARM7TDMI::arm_mul_mla(uint32_t opcode)
{
	uint8_t Rm = opcode & 0xF;
	uint8_t Rs = opcode >> 8 & 0xF;
	uint8_t Rn = opcode >> 12 & 0xF;
	uint8_t Rd = opcode >> 16 & 0xF;
	bool S = opcode >> 20 & 1;
	bool A = opcode >> 21 & 1;

	// Rd/Rm/Rs == R15 (MUL) set to unpredictable, ignored
	// Rd/Rm/Rs/Rn == R15 (MLA) set to unpredictable, ignored
	// Rd == Rm set to unpredictable, ignored

	#ifdef GBA_DEBUG
	if (A) CPU_LOG(AGB::must_log, instr.addr, "MLA%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rn, Rd);
	else CPU_LOG(AGB::must_log, instr.addr, "MUL%s%s R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rd);
	#endif

	uint32_t result = A ? (*ptr_R[Rm] * *ptr_R[Rs]) + *ptr_R[Rn] : *ptr_R[Rm] * *ptr_R[Rs];
	PC_REG_SET(Rd, result & 0xFFFFFFFF);

	if (S) {
		CPSR_FLAG(fN, result & 0x80000000)
		CPSR_FLAG(fZ, result == 0)
		// fC (0x20000000) is set to unpredictable, ignored
	}

	int I_cycles;
	if ((*ptr_R[Rm] & 0xFFFFFF00) == 0xFFFFFF00 || (*ptr_R[Rm] & 0xFFFFFF00) == 0x00000000) I_cycles = 1;
	else if ((*ptr_R[Rm] & 0xFFFF0000) == 0xFFFF0000 || (*ptr_R[Rm] & 0xFFFF0000) == 0x00000000) I_cycles = 2;
	else if ((*ptr_R[Rm] & 0xFF000000) == 0xFF000000 || (*ptr_R[Rm] & 0xFF000000) == 0x00000000) I_cycles = 3;
	else I_cycles = 4;
	cycles += S_CYCLE(1) + I_CYCLE(A ? I_cycles+1 : I_cycles);
}

void Limeboy::AGB::ARM7TDMI::arm_mull_mlal(uint32_t opcode)
{
	uint8_t Rm = opcode & 0xF;
	uint8_t Rs = opcode >> 8 & 0xF;
	uint8_t RdLo = opcode >> 12 & 0xF;
	uint8_t RdHi = opcode >> 16 & 0xF;
	bool S = opcode >> 20 & 1;
	bool A = opcode >> 21 & 1;
	bool U = opcode >> 22 & 1;

	// RdHi/RdLo/Rm/Rs == R15 set to unpredictable, ignored
	// !(RdHi != RdLo != Rm) set to unpredictable, ignored

	if (U) // Signed
	{
		int64_t result;
		int64_t operand1 = static_cast<int32_t>(*ptr_R[Rm]);
		int64_t operand2 = static_cast<int32_t>(*ptr_R[Rs]);

		if (A) // Accumulate FLAG
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "SMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			#endif

			int64_t operand3 = *ptr_R[RdHi];
			operand3 = static_cast<int64_t>((operand3 << 32) | *ptr_R[RdLo]);
			result = operand1 * operand2 + operand3;
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "SMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			#endif

			result = operand1 * operand2;
		}

		PC_REG_SET(RdLo, result & 0xFFFFFFFF);
		PC_REG_SET(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, result == 0)
			// fC and fV set to unpredictable, ignored
		}
	}
	else // Unsigned (completed)
	{
		uint64_t result;
		uint64_t operand1 = *ptr_R[Rm];
		uint64_t operand2 = *ptr_R[Rs];

		if (A) // Accumulate FLAG
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "UMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			#endif

			uint64_t operand3 = *ptr_R[RdHi];
			operand3 = (operand3 << 32) | *ptr_R[RdLo];
			result = operand1 * operand2 + operand3;
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "UMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			#endif

			result = operand1 * operand2;
		}

		PC_REG_SET(RdLo, result & 0xFFFFFFFF);
		PC_REG_SET(RdHi, result >> 32);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, result == 0)
			// fC and fV set to unpredictable, ignored
		}
	}

	int I_cycles = ((*ptr_R[Rm] & 0xFFFFFF00) == 0xFFFFFF00 && U) || (*ptr_R[Rm] & 0xFFFFFF00) == 0x00000000 ? 1
			 : ((*ptr_R[Rm] & 0xFFFF0000) == 0xFFFF0000 && U) || (*ptr_R[Rm] & 0xFFFF0000) == 0x00000000 ? 2
			 : ((*ptr_R[Rm] & 0xFF000000) == 0xFF000000 && U) || (*ptr_R[Rm] & 0xFF000000) == 0x00000000 ? 3
			 : 4;
	cycles += S_CYCLE(1) + I_CYCLE(I_cycles + (A ? 2 : 1));
}

void Limeboy::AGB::ARM7TDMI::arm_swp(uint32_t opcode)
{
	uint8_t Rm = opcode & 0xF;
	uint8_t Rd = opcode >> 12 & 0xF;
	uint8_t Rn = opcode >> 16 & 0xF;
	bool B = opcode >> 22 & 1;

	// Rd/Rn/Rm == R15 set to unpredictable, ignored
	// Rn == Rm or Rn == Rd set to unpredictable, ignored

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "SWP%s%s R%d,R%d,[R%d]", ARM_COND_NAME, B ? "B" : "", Rd, Rm, Rn);
	#endif

	if (B)
	{
		uint8_t prev = AGB::bus.read8(*ptr_R[Rn]);
		AGB::bus.write8(*ptr_R[Rn], *ptr_R[Rm]);
		PC_REG_SET(Rd, prev);
	}
	else
	{
		uint32_t prev = AGB::bus.read32(*ptr_R[Rn] & ~3); // force-align
		// ... and rotate if misaligned
		const uint8_t amount = (*ptr_R[Rn] & 3) << 3;
		prev = (prev >> amount) | (prev << (32 - amount));

		AGB::bus.write32(*ptr_R[Rn] & ~3, *ptr_R[Rm]); // force-align
		PC_REG_SET(Rd, prev);
	}

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_swi(uint32_t opcode)
{
	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "SWI%s %06X", ARM_COND_NAME, opcode & 0xFFFFFF);
	#endif

	call_exception(ExceptionSWI);
	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldr_str(uint32_t opcode)
{
	uint8_t Rd = opcode >> 12 & 0xF;
	uint8_t Rn = opcode >> 16 & 0xF;
	bool L = opcode >> 20 & 1;
	bool W = opcode >> 21 & 1;
	bool B = opcode >> 22 & 1;
	bool U = opcode >> 23 & 1;
	bool P = opcode >> 24 & 1;
	bool I = opcode >> 25 & 1;
	uint32_t address = *ptr_R[Rn], offset = 0;

	#ifdef GBA_DEBUG
	char offset_log[32];
	#endif

	// Read offset value and print disassembly
	if (I)
	{
		// I = Uses register offset
		uint8_t Rm = opcode & 0xF;
		uint8_t amount = (opcode & 0b10000) ? *ptr_R[opcode >> 8 & 0xF] & 0xFF // bottom byte of Rs
												: opcode >> 7 & 0x1F; // 5-bit unsigned integer

		switch (opcode & 0b110'0000)
		{
			// Logical shift left
			case 0b000'0000:
				offset = *ptr_R[Rm] << amount;
				break;

			// Logical shift right
			case 0b010'0000:
				if (amount == 0)
					offset = 0;
				else
					offset = *ptr_R[Rm] >> amount;
				break;

			// Arithmetic shift right
			case 0b100'0000:
				offset = *ptr_R[Rm];
				if (amount == 0)
					offset = (offset & 0x80000000) ? 0xFFFFFFFF : 0;
				else
					offset = (offset >> amount) | ~((offset & 0x80000000) >> amount);
				break;

			// Rotate right
			case 0b110'0000:
				offset = *ptr_R[Rm];
				amount &= 31;
				if (amount == 0) // Rotate right by extend (RRX)
					offset = (offset >> 1) | (CPSR & fC ? 0x80000000 : 0);
				else
					offset = (offset >> amount) | (offset << (32 - amount));
				break;
		}

		#ifdef GBA_DEBUG
		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
		#endif
	}
	else
	{
		// !I = Uses immediate value offset
		offset = opcode & 0xFFF;

		#ifdef GBA_DEBUG
		if (P) sprintf(offset_log, "[R%d,%s#%d]%s", Rn, U ? "+" : "-", (unsigned int)offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%s#%d", Rn, U ? "+" : "-", (unsigned int)offset);
		#endif
	}

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, offset_log);
	#endif

	// P = Pre-indexing of offset
	if (P)
		address = U ? address + offset : address - offset;

	// L = LDR: Load register from memory
	if (L)
	{
		if (B) {
			PC_REG_SET(Rd, AGB::bus.read8(address));
		} else {
			uint32_t value = AGB::bus.read32(address & ~3); // force-align
			// ... and rotate if misaligned
			const uint8_t amount = (address & 3) << 3;
			value = (value >> amount) | (value << (32 - amount));

			if (Rd == R15) {
				R[15] = value & 0xFFFFFFFC;
				pipeline_needs_flush = true;
			} else
				*ptr_R[Rd] = value;
		}

		cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
	}

	// !L = STR: Write register value to memory
	else
	{
		if (B)
			AGB::bus.write8(address, PC_REG_READ(Rd, 4) & 0xFF);
		else
			AGB::bus.write32(address & ~3, PC_REG_READ(Rd, 4)); // force-align

		cycles += N_CYCLE(2);
	}

	// !P = Post-indexing of offset. This always writes back the modified base to Rn and W is treated as "force non-privileged memory access" bit T
	if (!P)
		address = U ? address + offset : address - offset;

	if ((!P || W) && !(L && Rd == Rn)) {
		PC_REG_SET(Rn, address);
	}
}

void Limeboy::AGB::ARM7TDMI::arm_data_proc(uint32_t opcode)
{
	uint8_t Rd = opcode >> 12 & 0xF;
	uint8_t Rn = opcode >> 16 & 0xF; // first operand
	bool S = opcode >> 20 & 1;
	bool I = opcode >> 25 & 1;
	bool R = opcode >> 4 & 1;
	uint8_t op = opcode >> 21 & 0xF;
	uint32_t operand2;
	bool carry_out = CPSR & fC;
	uint8_t pc_increment = 0;

	#ifdef GBA_DEBUG
	char operand_log[12];
	#endif

	if (I)
	{
		operand2 = opcode & 0xFF;
		uint8_t amount = opcode >> 8 & 0xF;
		for (uint8_t i = 0; i < amount; i++)
		{
			carry_out = operand2 & 0b10;
			operand2 = (operand2 >> 2) | ((operand2 & 0b11) << 30);
		}

		#ifdef GBA_DEBUG
		sprintf(operand_log, "#%u", (unsigned int)operand2);
		#endif
	}
	else
	{
		uint8_t Rm = opcode & 0xF;
		uint8_t Rs = 0;
		uint8_t amount;
		if (R) {
			Rs = opcode >> 8 & 0xF;
			amount = *ptr_R[Rs] & 0xFF; // bottom byte of Rs
			pc_increment += 4;
		}
		else
			amount = opcode >> 7 & 0b11111; // 5-bit unsigned integer (max: 31)

		operand2 = PC_REG_READ(Rm, pc_increment);

		switch (opcode & 0b11'0'0000)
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

				#ifdef GBA_DEBUG
				if (R)
					sprintf(operand_log, "R%d LSL R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d LSL %d", Rm, amount);
				#endif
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

				#ifdef GBA_DEBUG
				if (R)
					sprintf(operand_log, "R%d LSR R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d LSR %d", Rm, amount);
				#endif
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

				#ifdef GBA_DEBUG
				if (R)
					sprintf(operand_log, "R%d ASR R%d", Rm, Rs);
				else
					sprintf(operand_log, "R%d ASR %d", Rm, amount);
				#endif
				break;

			// Rotate right (by imm)
			case 0b11'0'0000:
				if (R)
				{
					Rs = *ptr_R[opcode >> 8 & 0xF] & 0xFFFF; // bottom half-word of Rs
					if (Rs != 0)
					{
						if (amount == 0) {
							carry_out = operand2 & 0x80000000;
						} else {
							carry_out = operand2 & (1 << (amount - 1));
							operand2 = (operand2 >> amount) | (operand2 << (32 - amount));
						}
					}

					#ifdef GBA_DEBUG
					sprintf(operand_log, "R%d ROR R%d", Rm, Rs);
					#endif
				}
				else
				{
					if (amount == 0)
					{
						// Rotate right by extend (RRX)
						carry_out = operand2 & 1;
						operand2 = (operand2 >> 1) | (CPSR & fC ? 0x80000000 : 0);

						#ifdef GBA_DEBUG
						sprintf(operand_log, "R%d RRX 1", Rm);
						#endif
					} else
					{
						carry_out = operand2 & (1 << (amount - 1));
						operand2 = (operand2 >> amount) | (operand2 << (32 - amount));

						#ifdef GBA_DEBUG
						sprintf(operand_log, "R%d ROR %d", Rm, amount);
						#endif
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
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1000 ? "TST" : "AND", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t result = PC_REG_READ(Rn, pc_increment) & operand2;

				if (op == 0b1000)
				{
					if (Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (Rd != R15) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
				else
				{
					PC_REG_SET(Rd, result);

					if (S && Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (S && Rd != R15) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
			}
			break;

		case 0b0001: // EOR
		case 0b1001: // TEQ (EOR w/o write)
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1001 ? "TEQ" : "EOR", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t result = PC_REG_READ(Rn, pc_increment) ^ operand2;

				if (op == 0b1001)
				{
					if (Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (Rd != R15) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, carry_out)
					}
				}
				else
				{
					PC_REG_SET(Rd, result);

					if (S && Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (S && Rd != R15) {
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
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1011 ? "CMN" : op == 0b0101 ? "ADC" : "ADD", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t operand1 = PC_REG_READ(Rn, pc_increment);
				uint32_t result = operand1 + operand2;
				if (op == 0b0101)
					result += (bool)(CPSR & fC);

				if (op == 0b1011)
				{
					if (Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (Rd != R15) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, result == 0)
						CPSR_FLAG(fC, result < operand2)
						CPSR_FLAG(fV, (operand1 & 0x80000000) == (operand2 & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
					}
				}
				else
				{
					PC_REG_SET(Rd, result);

					if (S)
					{
						if (Rd == R15 && ptr_SPSR)
							update_CPSR(*ptr_SPSR);
						else if (Rd != R15) {
							CPSR_FLAG(fN, result & 0x80000000)
							CPSR_FLAG(fZ, result == 0)
							CPSR_FLAG(fC, result < (op == 0b0101 ? operand2 + (bool)(CPSR & fC) : operand2))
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
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1010 ? "CMP" : op == 0b0111 ? "RSC" : op == 0b0110 ? "SBC" : op == 0b0011 ? "RSB" : "SUB",
													 ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t operand1;
				if (op == 0b0011 || op == 0b0111) {
					operand1 = operand2;
					operand2 = PC_REG_READ(Rn, pc_increment);
				}
				else
					operand1 = PC_REG_READ(Rn, pc_increment);

				uint64_t result = operand1;
				result -= operand2;
				if (op == 0b0110 || op == 0b0111)
					result -= !(CPSR & fC);

				if (op == 0b1010)
				{
					if (Rd == R15 && ptr_SPSR)
						update_CPSR(*ptr_SPSR);
					else if (Rd != R15) {
						CPSR_FLAG(fN, result & 0x80000000)
						CPSR_FLAG(fZ, static_cast<uint32_t>(result) == 0)
						CPSR_FLAG(fC, result <= 0xFFFFFFFF)
						CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2 & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))
					}
				}
				else
				{
					PC_REG_SET(Rd, static_cast<uint32_t>(result));

					if (S)
					{
						if (Rd == R15 && ptr_SPSR)
							update_CPSR(*ptr_SPSR);
						else if (Rd != R15) {
							CPSR_FLAG(fN, result & 0x80000000)
							CPSR_FLAG(fZ, static_cast<uint32_t>(result) == 0)
							CPSR_FLAG(fC, result <= 0xFFFFFFFF)
							CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2 & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))
						}
					}
				}
			}
			break;

		case 0b1100: // ORR
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ORR%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t result = PC_REG_READ(Rn, pc_increment) | operand2;
				PC_REG_SET(Rd, result);

				if (S && Rd == R15 && ptr_SPSR)
					update_CPSR(*ptr_SPSR);
				else if (S && Rd != R15) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1101: // MOV
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MOV%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			#endif
			{
				PC_REG_SET(Rd, operand2);

				if (S && Rd == R15 && ptr_SPSR)
					update_CPSR(*ptr_SPSR);
				else if (S && Rd != R15) {
					CPSR_FLAG(fN, operand2 & 0x80000000)
					CPSR_FLAG(fZ, operand2 == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1110: // BIC
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "BIC%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			#endif
			{
				uint32_t result = PC_REG_READ(Rn, pc_increment) & (~operand2);
				PC_REG_SET(Rd, result);

				if (S && Rd == R15 && ptr_SPSR)
					update_CPSR(*ptr_SPSR);
				else if (S && Rd != R15) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1111: // MVN
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MVN%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			#endif
			{
				uint32_t result = ~operand2;
				PC_REG_SET(Rd, result);

				if (S && Rd == R15 && ptr_SPSR)
					update_CPSR(*ptr_SPSR);
				else if (S && Rd != R15) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;
	}

	cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 1 : 0);
}

void Limeboy::AGB::ARM7TDMI::arm_mrs(uint32_t opcode)
{
	bool R_bit = opcode >> 22 & 1;
	uint8_t Rd = opcode >> 12 & 0xF;
	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "MRS%s R%d,%s", ARM_COND_NAME, Rd, R_bit ? "SPSR" : "CPSR");
	#endif

	// Rd == R15 is unpredictable, ignored
	// Executing in system or user mode (i.e. banked SPSR not present) is unpredictable, ignored
	if (R_bit) {
		PC_REG_SET(Rd, *ptr_SPSR);
	} else {
		PC_REG_SET(Rd, CPSR);
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_msr(uint32_t opcode)
{
	bool c = opcode >> 16 & 1;
	bool x = opcode >> 17 & 1;
	bool s = opcode >> 18 & 1;
	bool f = opcode >> 19 & 1;
	bool R_bit = opcode >> 22 & 1;
	bool I = opcode >> 25 & 1;

	uint32_t value;
	if (I)
	{
		value = opcode & 0xFF;
		uint8_t amount = opcode >> 8 & 0xF;
		amount *= 2;
		value = (value >> amount) | (value << (32 - amount));
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "MSR%s %s_%s%s%s%s,#%u", ARM_COND_NAME, R_bit ? "SPSR" : "CPSR", c ? "c" : "", x ? "x" : "", s ? "s" : "", f ? "f" : "", value);
		#endif
	}
	else
	{
		uint8_t Rm = opcode & 0xF;
		value = *ptr_R[Rm];
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "MSR%s %s_%s%s%s%s,R%d", ARM_COND_NAME, R_bit ? "SPSR" : "CPSR", c ? "c" : "", x ? "x" : "", s ? "s" : "", f ? "f" : "", Rm);
		#endif
	}

	if (R_bit && ptr_SPSR)
	{
		if (f) *ptr_SPSR = (*ptr_SPSR & 0x00FFFFFF) | (value & 0xFF000000);
		if (s) *ptr_SPSR = (*ptr_SPSR & 0xFF00FFFF) | (value & 0x00FF0000);
		if (x) *ptr_SPSR = (*ptr_SPSR & 0xFFFF00FF) | (value & 0x0000FF00);
		if (c) *ptr_SPSR = (*ptr_SPSR & 0xFFFFFF00) | (value & 0x000000FF);
	}
	else if (!R_bit)
	{
		if (f) { CPSR &= 0x00FFFFFF; CPSR |= (value & 0xFF000000); }
		if (s && (CPSR & SystemMode) != UserMode) { CPSR &= 0xFF00FFFF; CPSR |= (value & 0x00FF0000); }
		if (x && (CPSR & SystemMode) != UserMode) { CPSR &= 0xFFFF00FF; CPSR |= (value & 0x0000FF00); }
		if (c && (CPSR & SystemMode) != UserMode) { update_CPSR((CPSR & 0xFFFFFF00) | (value & 0x000000FF)); }
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh(uint32_t opcode)
{
	uint8_t Rd = opcode >> 12 & 0xF;
	uint8_t Rn = opcode >> 16 & 0xF;
	bool H = opcode >> 5 & 1;
	bool S = opcode >> 6 & 1;
	bool L = opcode >> 20 & 1;
	bool W = opcode >> 21 & 1;
	bool I = opcode >> 22 & 1;
	bool U = opcode >> 23 & 1;
	bool P = opcode >> 24 & 1;
	uint32_t address = *ptr_R[Rn];
	uint32_t offset;

	#ifdef GBA_DEBUG
	char offset_log[32];
	#endif

	// Read offset value and print disassembly
	if (!I)
	{
		// !I = Uses register offset
		uint8_t Rm = opcode & 0xF;
		offset = *ptr_R[Rm];

		#ifdef GBA_DEBUG
		if (P) sprintf(offset_log, "[R%d,%sR%d]%s", Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],%sR%d", Rn, U ? "+" : "-", Rm);
		#endif
	}
	else
	{
		// I = Uses immediate value offset
		offset = ((opcode >> 4) & 0xF0) | (opcode & 0x0F);

		#ifdef GBA_DEBUG
		if (P) sprintf(offset_log, "[R%d,#%d]%s", Rn, (unsigned int)offset, W ? "!" : "");
		else   sprintf(offset_log, "[R%d],#%d", Rn, (unsigned int)offset);
		#endif
	}

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "%s%s%s%s R%d,%s", L ? "LDR" : "STR", ARM_COND_NAME, S && H ? "SH" : S && !H ? "SB" : !S && H ? "H" : "??", !P && W ? "T" : "", Rd, offset_log);
	#endif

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

			PC_REG_SET(Rd, value);
		}

		else // LDRSB
		{
			value = AGB::bus.read8(address);
			if (S && (value & 0x80)) value |= 0xFFFFFF00;
			PC_REG_SET(Rd, value);
		}

		cycles += S_CYCLE(Rd == R15 ? 2 : 1) + N_CYCLE(Rd == R15 ? 2 : 1) + I_CYCLE(1);
	}

	// !L = STRH: Halfword store
	else
	{
		// R15 as Rd is unpredictable, ignored
		// (!L && S) is unpredictable, ignored

		uint32_t halfword_value = PC_REG_READ(Rd, 4) & 0xFFFF;
		AGB::bus.write16(address & ~1, halfword_value); // force-align

		cycles += N_CYCLE(2);
	}

	// !P = Post-indexing of offset
	if (!P)
		address = U ? address + offset : address - offset;

	if ((!P || W) && !(L && Rd == Rn)) {
		PC_REG_SET(Rn, address);
	}
}

void Limeboy::AGB::ARM7TDMI::arm_ldm_stm(uint32_t opcode)
{
	uint8_t Rn = opcode >> 16 & 0xF;
	bool L = opcode >> 20 & 1;
	bool W = opcode >> 21 & 1;
	bool S = opcode >> 22 & 1;
	bool U = opcode >> 23 & 1;
	bool P = opcode >> 24 & 1;
	bool Rlist[16] =
	{
		(opcode & 0x0001) != 0,
		(opcode & 0x0002) != 0,
		(opcode & 0x0004) != 0,
		(opcode & 0x0008) != 0,
		(opcode & 0x0010) != 0,
		(opcode & 0x0020) != 0,
		(opcode & 0x0040) != 0,
		(opcode & 0x0080) != 0,
		(opcode & 0x0100) != 0,
		(opcode & 0x0200) != 0,
		(opcode & 0x0400) != 0,
		(opcode & 0x0800) != 0,
		(opcode & 0x1000) != 0,
		(opcode & 0x2000) != 0,
		(opcode & 0x4000) != 0,
		(opcode & 0x8000) != 0
	};

	uint32_t Rn_data = *ptr_R[Rn];
	uint32_t address = 0;
	uint32_t address_end = 0;

	// Print to Rlist_log and calculate set_bits
	int set_bits = 0;
	#ifdef GBA_DEBUG
		char Rlist_log[64];
		{
			bool Rlist_log_first = true;
			bool Rlist_log_comma = false;
			for (int i = 0; i < 16; i++)
			{
				if (!Rlist[i]) continue;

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
		CPU_LOG(AGB::must_log, instr.addr, "%sM%s%s%s R%d%s,{%s}%s", L ? "LD" : "ST", U ? "I" : "D", P ? "B" : "A", ARM_COND_NAME, Rn, W ? "!" : "", Rlist_log, S ? "^" : "");
	#else
		if (Rlist[0]) set_bits++;
		if (Rlist[1]) set_bits++;
		if (Rlist[2]) set_bits++;
		if (Rlist[3]) set_bits++;
		if (Rlist[4]) set_bits++;
		if (Rlist[5]) set_bits++;
		if (Rlist[6]) set_bits++;
		if (Rlist[7]) set_bits++;
		if (Rlist[8]) set_bits++;
		if (Rlist[9]) set_bits++;
		if (Rlist[10]) set_bits++;
		if (Rlist[11]) set_bits++;
		if (Rlist[12]) set_bits++;
		if (Rlist[13]) set_bits++;
		if (Rlist[14]) set_bits++;
		if (Rlist[15]) set_bits++;
	#endif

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

		#define RLIST_R(N)	if (Rlist[N]) { \
								reg_data = AGB::bus.read32(address & ~3); /*// force-align*/ \
								if (S && !Rlist[15]) \
									R[N] = reg_data; \
								else \
									PC_REG_SET(N, reg_data); \
								\
								if (set_bits > 0) \
									address += 4; \
								\
								s_cycles++; \
							}
		RLIST_R(0)
		RLIST_R(1)
		RLIST_R(2)
		RLIST_R(3)
		RLIST_R(4)
		RLIST_R(5)
		RLIST_R(6)
		RLIST_R(7)
		RLIST_R(8)
		RLIST_R(9)
		RLIST_R(10)
		RLIST_R(11)
		RLIST_R(12)
		RLIST_R(13)
		RLIST_R(14)
		#undef RLIST_R

		if (Rlist[15])
		{
			reg_data = AGB::bus.read32(address & ~3); // force-align
			R[15] = reg_data & 0xFFFFFFFC;
			pipeline_needs_flush = true;

			if (set_bits > 0)
				address += 4;

			n_cycles++;
			s_cycles+=2;
		}

		cycles += S_CYCLE(s_cycles) + N_CYCLE(n_cycles) + I_CYCLE(1);
	}

	// !L = STM
	else
	{
		int s_cycles = 0;
		uint32_t reg_data;
		bool Rlist_first = true;

		#define RLIST_R(N)	if (Rlist[N]) { \
								if (N == Rn) \
									reg_data = Rlist_first ? Rn_data : (U ? Rn_data + (set_bits * 4) : Rn_data - (set_bits * 4)); \
								else \
									reg_data = S ? R[N] : PC_REG_READ(N, 4); \
								AGB::bus.write32(address & ~3, reg_data); /*// force-align*/ \
								\
								if (set_bits > 0) \
									address += 4; \
								\
								Rlist_first = false; \
								s_cycles++; \
							}
		RLIST_R(0)
		RLIST_R(1)
		RLIST_R(2)
		RLIST_R(3)
		RLIST_R(4)
		RLIST_R(5)
		RLIST_R(6)
		RLIST_R(7)
		RLIST_R(8)
		RLIST_R(9)
		RLIST_R(10)
		RLIST_R(11)
		RLIST_R(12)
		RLIST_R(13)
		RLIST_R(14)
		#undef RLIST_R

		if (Rlist[15])
		{
			if (Rn == 15)
				reg_data = Rlist_first ? Rn_data : (U ? Rn_data + (set_bits * 4) : Rn_data - (set_bits * 4));
			else
				reg_data = R[15] + 4;
			AGB::bus.write32(address & ~3, reg_data); // force-align

			if (set_bits > 0)
				address += 4;

			Rlist_first = false;
			s_cycles++;
		}

		s_cycles = std::max(s_cycles-1, 0);
		cycles += S_CYCLE(s_cycles) + N_CYCLE(2);
	}

	if (address_end != address - 4)
	{
		printf("[ARMv4:%08X] LDM/STM address mismatch\n", R[15] - 8);
		assert(0);
	}

	if (W && !(L && Rlist[Rn])) // ARMv4 only
	{
		if (set_bits == 0) {
			PC_REG_SET(Rn, U ? Rn_data + 0x40 : Rn_data - 0x40);
		} else {
			PC_REG_SET(Rn, U ? Rn_data + (set_bits * 4) : Rn_data - (set_bits * 4));
		}
	}

	if (L && S && Rlist[15] && ptr_SPSR)
		update_CPSR(*ptr_SPSR);
}
