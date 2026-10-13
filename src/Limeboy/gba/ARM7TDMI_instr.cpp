#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */
// Normally these should run the rest of the hardware for however many cycles each operation took, then continue with the CPU instruction(?)

using namespace Limeboy;

#include <stdarg.h>
static void CPU_LOG(const uint32_t pc, const char* fmt, ...)
{
	// Copy arguments to string and allocate buffer
	// char szBuff[512];
	// va_list args;
	// va_start(args, fmt);
	// vsnprintf(szBuff, sizeof(szBuff), fmt, args);
	// va_end(args);
	// printf("[ARMv4:%08X] %s\n", pc, szBuff);
}

uint32_t Limeboy::AGB::ARM7TDMI::register_read(int index, int pc_offset)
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
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

				case A7TDMI_Regs::SPSR:
					assert(0 && "Illegal operation.");
					return 0;
			}
			break;

		case FIQMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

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
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_svc;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_svc;
				case A7TDMI_Regs::SPSR: return SPSR_svc;
			}
			break;

		case AbortMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_abt;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_abt;
				case A7TDMI_Regs::SPSR: return SPSR_abt;
			}
			break;

		case IRQMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_irq;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_irq;
				case A7TDMI_Regs::SPSR: return SPSR_irq;
			}
			break;

		case UndefinedMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_und;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_und;
				case A7TDMI_Regs::SPSR: return SPSR_und;
			}
			break;
	}
}

void Limeboy::AGB::ARM7TDMI::register_set(int index, uint32_t value)
{
	switch (CPSR & 0b11111)
	{
		default:
		case SystemMode:
		case UserMode:
			switch (index)
			{
				default:
					R[index] = value;
					break;

				case A7TDMI_Regs::R13:
				case A7TDMI_Regs::SP:
					R[13] = value;
					break;

				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R[14] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::SPSR: return;
			}
			break;

		case FIQMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::R8: R8_fiq = value; break;
				case A7TDMI_Regs::R9: R9_fiq = value; break;
				case A7TDMI_Regs::R10: R10_fiq = value; break;
				case A7TDMI_Regs::R11: R11_fiq = value; break;
				case A7TDMI_Regs::R12: R12_fiq = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_fiq = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_fiq = value; break;
				case A7TDMI_Regs::SPSR: SPSR_fiq = value; break;
			}
			break;

		case SupervisorMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_svc = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_svc = value; break;
				case A7TDMI_Regs::SPSR: SPSR_svc = value; break;
			}
			break;

		case AbortMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_abt = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_abt = value; break;
				case A7TDMI_Regs::SPSR: SPSR_abt = value; break;
			}
			break;

		case IRQMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_irq = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_irq = value; break;
				case A7TDMI_Regs::SPSR: SPSR_irq = value; break;
			}
			break;

		case UndefinedMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value; break;

				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_und = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_und = value; break;
				case A7TDMI_Regs::SPSR: SPSR_und = value; break;
			}
			break;
	}
}

void Limeboy::AGB::ARM7TDMI::arm_shift_reg(uint8_t opcode, uint32_t &value, bool &carry_out)
{
	if (opcode != 0)
	{
		uint8_t amount;
		if ((opcode & 0b1001) == 0b0001)
		{
			amount = register_read(opcode >> 4 & 0xF) >> 24 & 0xFF; // bottom byte of Rs
			// printf("shift by %d (bottom byte of R%d)", amount, opcode >> 4 & 0xF);
		}
		else
		{
			amount = opcode >> 3 & 0x1F; // 5-bit unsigned integer
			// printf("shift by %d (unsigned integer)", amount);
		}

		switch (opcode >> 1 & 0b11)
		{
			case 0:
				// printf(" logical left\n");
				for (uint8_t i = 0; i < amount; i++) {
					carry_out = value & 0x80000000;
					value <<= 1;
				}
				break;

			case 1:
				// printf(" logical right\n");
				for (uint8_t i = 0; i < amount; i++) {
					carry_out = value & 1;
					value >>= 1;
				}
				break;

			case 2:
				// printf(" arithmetic right\n");
				for (uint8_t i = 0; i < amount; i++) {
					uint32_t msb = value & 0x80000000;
					carry_out = value & 1;
					value >>= 1;
					value |= msb;
				}
				break;

			case 3:
				// printf(" rotate right\n");
				for (uint8_t i = 0; i < amount; i++) {
					carry_out = value & 1;
					value = ((value & 0xFFFFFFFE) >> 1) | ((value & 1) << 31);
				}
				break;
		}
	}
}

// CPSR condition codes are NZCV (negative or less than; zero; carry/borrow/extend; overflow) on upper bits.
#define CPSR_FLAG(FLAG, BOOL) { CPSR &= ~(FLAG); if (BOOL) CPSR |= (FLAG); }

/*#define ARM_COND_NAME	(instr.word & 0xF0000000) == 0x00000000 ? "EQ" : \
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
						(instr.word & 0xF0000000) == 0xE0000000 ? "AL" : ""*/
#define ARM_COND_NAME	""

void Limeboy::AGB::ARM7TDMI::arm_bx(struct Pipeline &instr)
{
	uint8_t Rm = instr.word & 0xF;

	CPU_LOG(instr.addr, "BX%s %08X", ARM_COND_NAME, register_read(Rm));
	R[15] = register_read(Rm, 8);
	CPSR_FLAG(fT, R[15] & 1)
	R[15] &= 0xFFFFFFFE;
	R[15] += Rm == R15 ? 0 : ((CPSR & fT) ? 4 : 8); /// SST hotfix

	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::arm_b_bl(struct Pipeline &instr)
{
	bool L = instr.word >> 24 & 1;
	CPU_LOG(instr.addr, "B%s%s %06X", L ? "L" : "", ARM_COND_NAME, instr.word & 0xFFFFFF);

	if (L) register_set(R14, R[15]-4);

	// Mask and sign-extend 
	uint32_t offset = (instr.word & 0xFFFFFF) << 2;
	if (offset & 0b00000010'00000000'00000000'00000000) offset |= 0b11111100'00000000'00000000'00000000;
	R[15] += static_cast<int32_t>(offset);
	R[15] += 8; /// SST hotfix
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

	if (A) CPU_LOG(instr.addr, "MLA%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rn, Rd);
	else CPU_LOG(instr.addr, "MUL%s%s R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", Rm, Rs, Rd);

	Rm = register_read(Rm, 4);
	Rs = register_read(Rs, 4);
	Rn = register_read(Rn, 4);
	uint32_t result = A ? (Rm * Rs) + Rn : Rm * Rs;

	register_set(Rd, result & 0xFFFFFFFF);
	if (Rd == R15) R[15] += 4; /// SST hotfix

	if (S) {
		CPSR_FLAG(fN, result & 0x80000000)
		CPSR_FLAG(fZ, result == 0)
		// fC (0x20000000) is set to unpredictable, ignored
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

	if (U) // Signed
	{
		int64_t result;
		int64_t operand1 = static_cast<int32_t>(register_read(Rm, 4));
		int64_t operand2 = static_cast<int32_t>(register_read(Rs, 4));

		if (A) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "SMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			int64_t operand3 = register_read(RdHi, 4);
			operand3 = static_cast<int64_t>((operand3 << 32) | (register_read(RdLo, 4)));
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(instr.addr, "SMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		register_set(RdLo, result & 0xFFFFFFFF);
		register_set(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, !(result & 0xFFFFFFFFFFFFFFFF))
			// fC and fV set to unpredictable, ignored
		}
	}
	else // Unsigned (completed)
	{
		uint64_t result;
		uint64_t operand1 = register_read(Rm, 4);
		uint64_t operand2 = register_read(Rs, 4);

		if (A) // Accumulate FLAG
		{
			CPU_LOG(instr.addr, "UMLAL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			uint64_t operand3 = register_read(RdHi, 4);
			operand3 = (operand3 << 32) | (register_read(RdLo, 4));
			result = operand1 * operand2 + operand3;
		}
		else
		{
			CPU_LOG(instr.addr, "UMULL%s%s R%d,R%d,R%d,R%d", ARM_COND_NAME, S ? "S" : "", RdLo, RdHi, Rm, Rs);
			result = operand1 * operand2;
		}

		register_set(RdLo, result & 0xFFFFFFFF);
		register_set(RdHi, result >> 32 & 0xFFFFFFFF);

		if (S) {
			CPSR_FLAG(fN, result & 0x8000000000000000)
			CPSR_FLAG(fZ, !(result & 0xFFFFFFFFFFFFFFFF))
			// fC and fV set to unpredictable, ignored
		}
	}
	if (RdLo == R15 || RdHi == R15) R[15] += 4; /// SST hotfix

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

	uint32_t address = register_read(Rn, 4);
	if (B)
	{
		CPU_LOG(instr.addr, "SWP%sB R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint8_t prev = AGB::bus.read8(address);
		AGB::bus.write8(address, register_read(Rm, 4));

		register_set(Rd, prev);
	}
	else
	{
		CPU_LOG(instr.addr, "SWP%s R%d,R%d,[R%d]", ARM_COND_NAME, Rd, Rm, Rn);
		uint32_t prev = AGB::bus.read32(address);
		AGB::bus.write32(address, register_read(Rm, 4));

		if (address % 4 != 0) {
			for (uint8_t i = 0; i < (address & 0b11); i++)
				prev = ((prev & 0xFFFFFF00) >> 8) | ((prev & 0xFF) << 24);
		}

		register_set(Rd, prev);
	}
	if (Rd == R15) R[15] += 4; /// SST hotfix

	cycles += S_CYCLE(1) + N_CYCLE(2) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::arm_swi(struct Pipeline &instr)
{
	CPU_LOG(instr.addr, "SWI%s %06X", ARM_COND_NAME, instr.word & 0xFFFFFF);

	// ARM Architecture Manual procedure, GBA hardware might be different?
	// Switch to supervisor mode in CPSR, bank-swap R14 and SPSR with address of following instruction and current CPSR
	R14_svc = instr.addr + 4;
	SPSR_svc = CPSR;
	CPSR &= ~SystemMode;
	CPSR |= SupervisorMode;
	CPSR |= fI;
	R[15] = 0x08; // switch PC to SWI vector
	R[15] += 4; /// SST hotfix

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

	// I = Uses register offset
	if (I)
	{
		uint8_t Rm = instr.word & 0xF;
		bool carry_out;
		offset = register_read(Rm, 8);
		arm_shift_reg(instr.word >> 4 & 0xFF, offset, carry_out);

		if (P) CPU_LOG(instr.addr, "%s%s%s%s R%d,[R%d,%sR%d]%s", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, Rn, U ? "+" : "-", Rm, W ? "!" : "");
		else   CPU_LOG(instr.addr, "%s%s%s%s R%d,[R%d],%sR%d", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, Rn, U ? "+" : "-", Rm);
	}

	// !I = Uses immediate value offset
	else
	{
		offset = instr.word & 0xFFF;

		if (P) CPU_LOG(instr.addr, "%s%s%s%s R%d,[R%d,#%d]%s", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, Rn, offset, W ? "!" : "");
		else   CPU_LOG(instr.addr, "%s%s%s%s R%d,[R%d],#%d", L ? "LDR" : "STR", ARM_COND_NAME, B ? "B" : "", !P && W ? "T" : "", Rd, Rn, offset);
	}

	// P = Pre-indexing of offset
	if (P) { if (U) address += offset; else address -= offset; }

	// L = LDR: Load register from memory
	if (L)
	{
		if (B)
		{
			register_set(Rd, AGB::bus.read8(address));
		}
		else
		{
			uint32_t value = AGB::bus.read32(address);
			for (uint8_t i = 0; i < (address & 0b11); i++) { value = ((value & 0xFFFFFF00) >> 8) | ((value & 0xFF) << 24); }
			register_set(Rd, value);
		}
		if (Rd == R15) R[15] += 4; /// SST hotfix
	}

	// !L = STR: Write register value to memory
	else
	{
		if (B)
			AGB::bus.write8(address, register_read(Rd, 4) & 0xFF);
		else
			AGB::bus.write32(address, register_read(Rd, 4));
	}

	// !P = Post-indexing of offset. This always writes back the modified base to Rn and W is treated as "force non-privileged memory access" bit T
	if (!P) { if (U) address += offset; else address -= offset; }
	if (!P || (P && W))
	{
		if (!(Rn == Rd && L)) register_set(Rn, address);
		if (Rn == R15) R[15] += 4; /// SST hotfix
	}

	// R15 as Rd is unpredictable, ignored
	// Rd == Rn is unpredictable, ignored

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

	if (I)
	{
		operand2 = instr.word & 0xFF;
		uint8_t amount = instr.word >> 8 & 0xFF;
		if (amount != 0)
		{
			for (uint8_t i = 0; i < amount; i++) {
				carry_out = operand2 & 0b10;
				operand2 = ((operand2 & 0b11111111111111111111111111111100) >> 2) | ((operand2 & 0b11) << 30);
			}
		}
		sprintf(operand_log, "#%u", operand2);
	}
	else
	{
		uint8_t Rm = instr.word & 0xF;
		operand2 = register_read(Rm, 0);
		arm_shift_reg(instr.word >> 4 & 0xFF, operand2, carry_out);
		sprintf(operand_log, "R%d", Rm);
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
			CPU_LOG(instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1000 ? "TST" : "AND", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, 0) & operand2;

				if (op != 0b1000) {
					register_set(Rd, result);
					if (Rd == R15) R[15] += 4; /// SST hotfix

					if (S && Rd == R15) {
						if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
						return;
					}
				}

				if (S || op == 0b1000) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b0001: // EOR
		case 0b1001: // TEQ (EOR w/o write)
			CPU_LOG(instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1001 ? "TEQ" : "EOR", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, 0) ^ operand2;

				if (op != 0b1001) {
					register_set(Rd, result);
					if (Rd == R15) R[15] += 4; /// SST hotfix

					if (S && Rd == R15) {
						if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
						return;
					}
				}

				if (S || op == 0b1001) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b0010: // SUB
		case 0b1010: // CMP (SUB w/o write)
		case 0b0110: // SBC
			CPU_LOG(instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1010 ? "CMP" : op == 0b0110 ? "SBC" : "SUB", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = op == 0b0110 ? register_read(Rn, 0) - operand2 + ((CPSR & fC) ? 1 : 0) - 1
											   : register_read(Rn, 0) - operand2;

				if (op != 0b1010) {
					register_set(Rd, result);
					if (Rd == R15) R[15] += 4; /// SST hotfix

					if (S && Rd == R15) {
						if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
						return;
					}
				}

				if (S || op == 0b1010) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, register_read(Rn, 0) - operand2 >= 0)
					CPSR_FLAG(fV, (register_read(Rn, 0) & 0x80000000) != (operand2 & 0x80000000) && (register_read(Rn, 0) & 0x80000000) != (result & 0x80000000))
				}
			}
			break;

		case 0b0100: // ADD
		case 0b1011: // CMN (ADD w/o write)
		case 0b0101: // ADC
			CPU_LOG(instr.addr, "%s%s%s R%d,R%d,%s", op == 0b1011 ? "CMN" : op == 0b0101 ? "ADC" : "ADD", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				if (op == 0b0101) operand2 += (CPSR & fC) ? 1 : 0;
				uint32_t result = register_read(Rn, 0) + operand2;

				if (op != 0b1011) {
					register_set(Rd, result);
					if (Rd == R15) R[15] += 4; /// SST hotfix

					if (S && Rd == R15) {
						if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR);
						return;
					}
				}

				if (S || op == 0b1011) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, static_cast<int>(result) >= 0)
					CPSR_FLAG(fV, (register_read(Rn, 0) & 0x80000000) == (operand2 & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
				}
			}
			break;

		case 0b0011: // RSB
			CPU_LOG(instr.addr, "RSB%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = operand2 - register_read(Rn, 0);

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, (operand2 - register_read(Rn, 0)) >= 0)
					CPSR_FLAG(fV, (operand2 & 0x80000000) != (register_read(Rn, 0) & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
				}
			}
			break;

		case 0b0111: // RSC
			CPU_LOG(instr.addr, "RSC%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = operand2 - register_read(Rn, 0) + ((CPSR & fC) ? 1 : 0) - 1;

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, (operand2 - register_read(Rn, 0) + ((CPSR & fC) ? 1 : 0) - 1) >= 0)
					CPSR_FLAG(fV, (operand2 & 0x80000000) != ((register_read(Rn, 0) - ((CPSR & fC) == 0)) & 0x80000000) && (operand2 & 0x80000000) != (result & 0x80000000))
				}
			}
			break;

		case 0b1100: // ORR
			CPU_LOG(instr.addr, "ORR%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, 0) | operand2;

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1101: // MOV
			CPU_LOG(instr.addr, "MOV%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			{
				uint32_t result = operand2;

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1110: // BIC
			CPU_LOG(instr.addr, "BIC%s%s R%d,R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, Rn, operand_log);
			{
				uint32_t result = register_read(Rn, 0) & (~operand2);

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;

		case 0b1111: // MVN
			CPU_LOG(instr.addr, "MVN%s%s R%d,%s", ARM_COND_NAME, S ? "S" : "", Rd, operand_log);
			{
				uint32_t result = ~operand2;

				register_set(Rd, result);
				if (Rd == R15) R[15] += 4; /// SST hotfix

				if (S && Rd == R15) { if ((CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode) CPSR = register_read(SPSR); }
				else if (S) {
					CPSR_FLAG(fN, result & 0x80000000)
					CPSR_FLAG(fZ, result == 0)
					CPSR_FLAG(fC, carry_out)
				}
			}
			break;
	}
}

void Limeboy::AGB::ARM7TDMI::arm_mrs(struct Pipeline &instr)
{
	bool R_bit = instr.word >> 22 & 1;
	uint8_t Rd = instr.word >> 12 & 0xF;
	CPU_LOG(instr.addr, "MRS%s R%d,%s", ARM_COND_NAME, Rd, R_bit ? "SPSR" : "CPSR");

	register_set(Rd, R_bit && (CPSR & SystemMode) != SystemMode && (CPSR & SystemMode) != UserMode ? register_read(SPSR) : CPSR);

	cycles += S_CYCLE(1);
}