#include "Limeboy/GBA.hpp"

#define S_CYCLE(V) (V) /* Sequential memory location access */
#define N_CYCLE(V) (V) /* Non-sequential memory location access */
#define I_CYCLE(V) (V) /* Complex operation (e.g. multiplication) occurred */
#define C_CYCLE(V) (V) /* Co-processor interaction (on GBA this returns an error) */
// Normally these should run the rest of the hardware for however many cycles each operation took, then continue with the CPU instruction(?)

#define CPSR_FLAG(FLAG, BOOL) { if (BOOL) CPSR |= (FLAG); else CPSR &= ~(FLAG); }

using namespace Limeboy;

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

void Limeboy::AGB::ARM7TDMI::thumb_bx(struct Pipeline &instr)
{
	uint8_t Rm = instr.halfword >> 3 & 0xF;
	uint32_t addr = register_read(Rm);

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "BX %08X", addr);
	#endif

	if (addr & 1) {
		R[15] = addr & ~1;
	}
	else {
		CPSR &= ~fT;
		R[15] = addr & ~3;
	}
	pipeline_needs_flush = true;

	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_bcc(struct Pipeline &instr)
{
	bool cond = false;
	switch (instr.halfword >> 8 & 0xF)
	{
		case 0b0000: cond = CPSR & fZ; break;
		case 0b0001: cond = !(CPSR & fZ); break;
		case 0b0010: cond = CPSR & fC; break;
		case 0b0011: cond = !(CPSR & fC); break;
		case 0b0100: cond = CPSR & fN; break;
		case 0b0101: cond = !(CPSR & fN); break;
		case 0b0110: cond = CPSR & fV; break;
		case 0b0111: cond = !(CPSR & fV); break;
		case 0b1000: cond = (CPSR & fC) && !(CPSR & fZ); break;
		case 0b1001: cond = !(CPSR & fC) || (CPSR & fZ); break;
		case 0b1010: cond = (((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
		case 0b1011: cond = !(((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
		case 0b1100: cond = !(CPSR & fZ) && (((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
		case 0b1101: cond = (CPSR & fZ)  || !(((CPSR & fN) && (CPSR & fV)) || (!(CPSR & fN) && !(CPSR & fV))); break;
		case 0b1110: cond = true; break;
	}

	if (!cond)
	{
		// Taken as a NOP
		cycles += S_CYCLE(1);
		return;
	}

	// Mask and sign-extend
	uint32_t offset = (instr.halfword & 0xFF) << 1;
	if (offset & 0x100) offset |= 0xFFFFFE00;

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "B%s %08X", (instr.halfword & 0xF00) == 0x000 ? "EQ" :
									(instr.halfword & 0xF00) == 0x100 ? "NE" :
									(instr.halfword & 0xF00) == 0x200 ? "CS" :
									(instr.halfword & 0xF00) == 0x300 ? "CC" :
									(instr.halfword & 0xF00) == 0x400 ? "MI" :
									(instr.halfword & 0xF00) == 0x500 ? "PL" :
									(instr.halfword & 0xF00) == 0x600 ? "VS" :
									(instr.halfword & 0xF00) == 0x700 ? "VC" :
									(instr.halfword & 0xF00) == 0x800 ? "HI" :
									(instr.halfword & 0xF00) == 0x900 ? "LS" :
									(instr.halfword & 0xF00) == 0xA00 ? "GE" :
									(instr.halfword & 0xF00) == 0xB00 ? "LT" :
									(instr.halfword & 0xF00) == 0xC00 ? "GT" :
									(instr.halfword & 0xF00) == 0xD00 ? "LE" :
									(instr.halfword & 0xF00) == 0xE00 ? "AL" : "", offset);
	#endif

	R[15] += static_cast<int32_t>(offset);
	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::thumb_b(struct Pipeline &instr)
{
	// Mask and sign-extend
	uint32_t offset = (instr.halfword & 0x7FF) << 1;
	if (offset & 0x800) offset |= 0xFFFFF000;

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "B %08X", offset);
	#endif

	R[15] += static_cast<int32_t>(offset);
	cycles += S_CYCLE(2) + N_CYCLE(1);
	pipeline_needs_flush = true;
}

void Limeboy::AGB::ARM7TDMI::thumb_bl_blx(struct Pipeline &instr)
{
	// Mask and sign-extend
	bool H = instr.halfword >> 11 & 1;
	uint32_t offset = (instr.halfword & 0x7FF);

	// BLX (H == 0b01) is present only in ARMv5T+

	if (H) // suffix (lower 11 bits)
	{
		uint32_t address = register_read(LR) + (offset << 1);
		register_set(LR, (instr.addr + 2) | 1);
		R[15] = address & ~1;
		pipeline_needs_flush = true;

		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "BL %03X", offset);
		#endif
	}
	else // prefix (upper 11 bits)
	{
		if (offset & 0x400) offset |= 0xFFFFF800;
		offset <<= 12;
		register_set(LR, R[15] + (int)offset);

		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "BL %08X", offset);
		#endif
	}

	cycles += S_CYCLE(3) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_swi(struct Pipeline &instr)
{
	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "SWI %02X", instr.halfword & 0xFF);
	#endif

	call_exception(ExceptionSWI);
	cycles += S_CYCLE(2) + N_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_ldr_relpc(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword >> 8 & 7;
	uint32_t address = (R[15] & ~3) + ((instr.halfword & 0xFF) << 2);

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "LDR R%d,[PC,%02X]", Rd, instr.halfword & 0xFF);
	#endif

	uint32_t value = AGB::bus.read32(address & ~3); // force-align
	// ... and rotate if misaligned
	const uint8_t amount = (address & 3) << 3;
	R[Rd] = (value >> amount) | (value << (32 - amount));

	cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_lsl_lsr_asr(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rs = instr.halfword >> 3 & 7;
	uint8_t Offset5 = instr.halfword >> 6 & 0b11111;
	uint8_t op = instr.halfword >> 11 & 3;
	uint32_t result = R[Rs];

	switch (op)
	{
		case 0:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LSL R%d,R%d,#%d", Rd, Rs, Offset5);
			#endif

			if (Offset5 > 0) {
				CPSR_FLAG(fC, result & (1 << (32 - Offset5)));
				result <<= Offset5;
			}
			break;

		case 1:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LSR R%d,R%d,#%d", Rd, Rs, Offset5);
			#endif

			if (Offset5 > 0) {
				CPSR_FLAG(fC, result & (1 << (Offset5 - 1)));
				result >>= Offset5;
			} else {
				CPSR_FLAG(fC, result & 0x80000000);
				result = 0;
			}
			break;

		case 2:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ASR R%d,R%d,#%d", Rd, Rs, Offset5);
			#endif

			if (Offset5 > 0) {
				CPSR_FLAG(fC, result & (1 << (Offset5 - 1)));
				result = (result >> Offset5) | -((result & 0x80000000) >> Offset5);
			} else {
				CPSR_FLAG(fC, result & 0x80000000);
				result = (result & 0x80000000) ? 0xFFFFFFFF : 0;
			}
			break;
	}

	CPSR_FLAG(fN, result & 0x80000000)
	CPSR_FLAG(fZ, result == 0)
	R[Rd] = result;
	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_mov_cmp_add_sub(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword >> 8 & 7;
	uint8_t op = instr.halfword >> 11 & 3;
	uint8_t value = instr.halfword & 0xFF;

	switch (op)
	{
		case 0:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MOV R%d,#%d", Rd, value);
			#endif

			R[Rd] = value;
			CPSR_FLAG(fN, R[Rd] & 0x80000000)
			CPSR_FLAG(fZ, R[Rd] == 0)
			break;

		case 1:
		case 3:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s R%d,#%d", op == 3 ? "SUB" : "CMP", Rd, value);
			#endif
			{
				uint32_t result = R[Rd] - value;
				CPSR_FLAG(fN, result & 0x80000000)
				CPSR_FLAG(fZ, result == 0)
				CPSR_FLAG(fC, R[Rd] >= value)
				CPSR_FLAG(fV, (R[Rd] & 0x80000000) != (value & 0x80000000) && (R[Rd] & 0x80000000) != (result & 0x80000000))
				if (op == 3)
					R[Rd] = result;
			}
			break;

		case 2:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ADD R%d,#%d", Rd, value);
			#endif
			{
				uint32_t result = R[Rd] + value;
				CPSR_FLAG(fN, result & 0x80000000)
				CPSR_FLAG(fZ, result == 0)
				CPSR_FLAG(fC, result < value)
				CPSR_FLAG(fV, (R[Rd] & 0x80000000) == (value & 0x80000000) && (value & 0x80000000) != (result & 0x80000000))
				R[Rd] = result;
			}
			break;
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rb = instr.halfword >> 3 & 7;
	uint8_t Ro = instr.halfword >> 6 & 7;
	uint32_t address = R[Rb] + R[Ro];
	bool B = instr.halfword >> 10 & 1;
	bool L = instr.halfword >> 11 & 1;

	if (L)
	{
		if (B)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LDRB R%d,[R%d,R%d]", Rd, Rb, Ro);
			#endif

			R[Rd] = AGB::bus.read8(address);
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LDR R%d,[R%d,R%d]", Rd, Rb, Ro);
			#endif

			uint32_t value = AGB::bus.read32(address & ~3); // force-align
			// ... and rotate if misaligned
			const uint8_t amount = (address & 3) << 3;
			R[Rd] = (value >> amount) | (value << (32 - amount));
		}

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}
	else
	{
		if (B)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "STRB R%d,[R%d,R%d]", Rd, Rb, Ro);
			#endif

			AGB::bus.write8(address, R[Rd] & 0xFF);
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "STR R%d,[R%d,R%d]", Rd, Rb, Ro);
			#endif

			AGB::bus.write32(address & ~3, R[Rd]); // force-align
		}

		cycles += N_CYCLE(2);
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rb = instr.halfword >> 3 & 7;
	uint8_t Offset5 = instr.halfword >> 6 & 0b11111;
	uint32_t address;
	bool L = instr.halfword >> 11 & 1;
	bool B = instr.halfword >> 12 & 1;

	if (L)
	{
		if (B)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LDRB R%d,[R%d,#%d]", Rd, Rb, Offset5);
			#endif

			address = R[Rb] + Offset5;
			R[Rd] = AGB::bus.read8(address);
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LDR R%d,[R%d,#%d]", Rd, Rb, Offset5);
			#endif

			address = R[Rb] + (Offset5 << 2);
			uint32_t value = AGB::bus.read32(address & ~3); // force-align
			uint16_t amount = ((address & 3) << 3) & 31;
			R[Rd] = (value >> amount) | (value << (32 - amount));
		}

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}
	else
	{
		if (B)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "STRB R%d,[R%d,#%d]", Rd, Rb, Offset5);
			#endif

			address = R[Rb] + Offset5;
			AGB::bus.write8(address, R[Rd] & 0xFF);
		}
		else
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "STR R%d,[R%d,#%d]", Rd, Rb, Offset5);
			#endif

			address = R[Rb] + (Offset5 << 2);
			AGB::bus.write32(address & ~3, R[Rd]); // force-align
		}

		cycles += N_CYCLE(2);
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_add_sub(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rs = instr.halfword >> 3 & 7;
	uint32_t operand = instr.halfword >> 6 & 7;
	bool S = instr.halfword >> 9 & 1;
	bool I = instr.halfword >> 10 & 1;

	#ifdef GBA_DEBUG
	char operand_log[16];
	if (I)
	{
		sprintf(operand_log, "#%d", (unsigned int)operand);
	}
	else
	{
		sprintf(operand_log, "R%d", (unsigned int)operand);
		operand = R[operand];
	}
	#else
	if (!I) operand = R[operand];
	#endif

	if (S)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "SUB R%d,R%d,%s", Rd, Rs, operand_log);
		#endif

		uint32_t result = R[Rs] - operand;
		CPSR_FLAG(fC, R[Rs] >= operand)
		CPSR_FLAG(fV, (R[Rs] & 0x80000000) != (operand & 0x80000000) && (R[Rs] & 0x80000000) != (result & 0x80000000))
		R[Rd] = result;
	}
	else
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "ADD R%d,R%d,%s", Rd, Rs, operand_log);
		#endif

		uint32_t result = R[Rs] + operand;
		CPSR_FLAG(fC, result < operand)
		CPSR_FLAG(fV, (R[Rs] & 0x80000000) == (operand & 0x80000000) && (operand & 0x80000000) != (result & 0x80000000))
		R[Rd] = result;
	}

	CPSR_FLAG(fN, R[Rd] & 0x80000000)
	CPSR_FLAG(fZ, R[Rd] == 0)
	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_push_pop(struct Pipeline &instr)
{
	bool Rlist[8] =
	{
		(instr.halfword & 0x01) != 0,
		(instr.halfword & 0x02) != 0,
		(instr.halfword & 0x04) != 0,
		(instr.halfword & 0x08) != 0,
		(instr.halfword & 0x10) != 0,
		(instr.halfword & 0x20) != 0,
		(instr.halfword & 0x40) != 0,
		(instr.halfword & 0x80) != 0
	};
	bool R_bit = instr.halfword >> 8 & 1;
	bool L = instr.halfword >> 11 & 1;

	int set_bits = 0;

	#ifdef GBA_DEBUG
		char Rlist_log[64];
		{
			bool Rlist_log_first = true;
			bool Rlist_log_comma = false;
			memset(Rlist_log, 0, sizeof(Rlist_log));
			for (int i = 0; i < 8; i++)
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
	#else
		if (Rlist[0]) set_bits++;
		if (Rlist[1]) set_bits++;
		if (Rlist[2]) set_bits++;
		if (Rlist[3]) set_bits++;
		if (Rlist[4]) set_bits++;
		if (Rlist[5]) set_bits++;
		if (Rlist[6]) set_bits++;
		if (Rlist[7]) set_bits++;
	#endif

	uint32_t address = 0;
	uint32_t address_end = 0;

	if (L)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "POP {%s%s}", Rlist_log, R_bit ? ",PC" : "");
		#endif

		int s_cycles = 0;
		address = register_read(SP);
		address_end = register_read(SP) + 4 * (set_bits + R_bit);

		#define RLIST_R(N)	if (Rlist[N]) { \
								R[N] = AGB::bus.read32(address & ~3); /*// force-align*/\
								address += 4; \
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
		#undef RLIST_R

		if (R_bit)
		{
			// same ARMv5 behaviour applies as in LDM
			R[15] = AGB::bus.read32(address & ~3) & 0xFFFFFFFE; // force-align
			pipeline_needs_flush = true;
			address += 4;
			s_cycles++;
		}

		if (address_end != address)
		{
			printf("[ARMv4:%08X] POP address mismatch\n", (unsigned int)instr.addr);
			assert(0);
		}
		register_set(SP, address_end);

		cycles += S_CYCLE(R_bit ? s_cycles + 1 : s_cycles) + N_CYCLE(R_bit ? 2 : 1) + I_CYCLE(1);
	}
	else
	{
		int s_cycles = 0;

		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "PUSH {%s%s}", Rlist_log, R_bit ? ",LR" : "");
		#endif
		address = register_read(SP) - 4 * (set_bits + R_bit);
		address_end = register_read(SP) - 4;

		#define RLIST_R(N)	if (Rlist[N]) { \
								AGB::bus.write32(address & ~3, R[N]); /*// force-align*/\
								address += 4; \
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
		#undef RLIST_R

		if (R_bit)
		{
			AGB::bus.write32(address & ~3, register_read(LR)); // force-align
			address += 4;
			s_cycles++;
		}

		if (address_end != address - 4)
		{
			printf("[ARMv4:%08X] PUSH address mismatch\n", (unsigned int)instr.addr);
			assert(0);
		}
		register_set(SP, register_read(SP) - 4 * (set_bits + R_bit));

		s_cycles = std::max(s_cycles-1, 0);
		cycles += S_CYCLE(s_cycles) + N_CYCLE(2);
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_add_sub_sp(struct Pipeline &instr)
{
	uint16_t value = (instr.halfword & 0b1111111) << 2;
	bool S = instr.halfword >> 7 & 1;

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "ADD SP,#%s%d", S ? "-" : "", value);
	#endif

	if (S)
		register_set(SP, register_read(SP) - value);
	else
		register_set(SP, register_read(SP) + value);

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_data_proc(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rs = instr.halfword >> 3 & 7;
	uint8_t op = instr.halfword >> 6 & 0xF;
	uint32_t result;

	switch (op)
	{
		default:
			printf("Unimplemented data process opcode %d, exiting.\n", op);
			exit(0);
			break;

		case 0b0000: // AND
		case 0b1000: // TST (AND w/o write)
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s R%d,R%d", op == 0b1000 ? "TST" : "AND", Rd, Rs);
			#endif

			result = R[Rd] & R[Rs];

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			if (op != 0b1000) R[Rd] = result;
			break;

		case 0b0001: // EOR
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "EOR R%d,R%d", Rd, Rs);
			#endif

			result = R[Rd] ^ R[Rs];

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			R[Rd] = result;
			break;

		case 0b0010: // LSL
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LSL R%d,R%d", Rd, Rs);
			#endif

			uint8_t shift = R[Rs] & 0xFF;

			if (shift > 32)
			{
				CPSR &= ~fC;
				R[Rd] = 0;
			}
			else if (shift == 32)
			{
				CPSR_FLAG(fC, R[Rd] & 1)
				R[Rd] = 0;
			}
			else if (shift > 0)
			{
				CPSR_FLAG(fC, R[Rd] & (1 << (32 - shift)))
				R[Rd] = R[Rd] << shift;
			}

			CPSR_FLAG(fN, R[Rd] & 0x80000000)
			CPSR_FLAG(fZ, R[Rd] == 0)
			cycles += I_CYCLE(1);
			break;
		}

		case 0b0011: // LSR
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "LSR R%d,R%d", Rd, Rs);
			#endif

			uint8_t shift = R[Rs] & 0xFF;

			if (shift > 32)
			{
				CPSR &= ~fC;
				R[Rd] = 0;
			}
			else if (shift == 32)
			{
				CPSR_FLAG(fC, R[Rd] & 0x80000000)
				R[Rd] = 0;
			}
			else if (shift > 0)
			{
				CPSR_FLAG(fC, R[Rd] & (1 << (shift - 1)))
				R[Rd] = R[Rd] >> shift;
			}

			CPSR_FLAG(fN, R[Rd] & 0x80000000)
			CPSR_FLAG(fZ, R[Rd] == 0)
			cycles += I_CYCLE(1);
			break;
		}

		case 0b0100: // ASR
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ASR R%d,R%d", Rd, Rs);
			#endif

			uint8_t shift = R[Rs] & 0xFF;

			if (shift >= 32)
			{
				R[Rd] = (R[Rd] & 0x80000000) ? 0xFFFFFFFF : 0;
				CPSR_FLAG(fC, R[Rd] & 0x80000000)
			}
			else if (shift > 0)
			{
				CPSR_FLAG(fC, R[Rd] & (1 << (shift - 1)))
				R[Rd] = (R[Rd] >> shift) | -((R[Rd] & 0x80000000) >> shift);
			}

			CPSR_FLAG(fN, R[Rd] & 0x80000000)
			CPSR_FLAG(fZ, R[Rd] == 0)
			cycles += I_CYCLE(1);
			break;
		}

		case 0b0111: // ROR
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ROR R%d,R%d", Rd, Rs);
			#endif

			uint8_t shift = R[Rs] & 0x1F;

			if ((R[Rs] & 0xFF) == 0)
			{
				// do nothing
			}
			else if (shift == 0)
			{
				CPSR_FLAG(fC, R[Rd] & 0x80000000)
			}
			else
			{
				for (uint8_t i = 0; i < shift; i++) {
					CPSR_FLAG(fC, R[Rd] & 1)
					R[Rd] = (R[Rd] >> 1) | ((R[Rd] & 1) << 31);
				}
			}

			CPSR_FLAG(fN, R[Rd] & 0x80000000)
			CPSR_FLAG(fZ, R[Rd] == 0)
			cycles += I_CYCLE(1);
			break;
		}

		case 0b0101: // ADC
		case 0b1011: // CMN (ADD w/o write)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s R%d,R%d", op == 0b0101 ? "ADC" : "CMN", Rd, Rs);
			#endif

			size_t operand = R[Rs];
			if (op == 0b0101)
			{
				bool carry = (CPSR & fC) == fC;
				operand += carry;
			}
			result = R[Rd] + operand;

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			CPSR_FLAG(fC, result < operand)
			CPSR_FLAG(fV, (R[Rd] & 0x80000000) == (operand & 0x80000000) && (operand & 0x80000000) != (result & 0x80000000))
			if (op != 0b1011) R[Rd] = result;
			break;
		}

		case 0b0110: // SBC
		case 0b1010: // CMP (SUB w/o write)
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "%s R%d,R%d", op == 0b0110 ? "SBC" : "CMP", Rd, Rs);
			#endif

			uint32_t operand = R[Rs];
			result = R[Rd] - operand;
			if (op == 0b0110)
			{
				bool carry = (CPSR & fC) != fC;
				result -= carry;
			}

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			CPSR_FLAG(fC, R[Rd] >= operand)
			CPSR_FLAG(fV, (R[Rd] & 0x80000000) != (operand & 0x80000000) && (R[Rd] & 0x80000000) != (result & 0x80000000))
			if (op != 0b1010) R[Rd] = result;
			break;
		}

		case 0b1001: // NEG
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "NEG R%d,R%d", Rd, Rs);
			#endif

			result = 0 - R[Rs];
			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			CPSR_FLAG(fC, R[Rd] >= R[Rs])
			CPSR_FLAG(fV, (R[Rd] & 0x80000000) != (R[Rs] & 0x80000000) && (R[Rd] & 0x80000000) != (result & 0x80000000))
			R[Rd] = result;
			break;

		case 0b1100: // ORR
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ORR R%d,R%d", Rd, Rs);
			#endif

			result = R[Rd] | R[Rs];

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			R[Rd] = result;
			break;

		case 0b1101: // MUL
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MUL R%d,R%d", Rd, Rs);
			#endif

			result = R[Rd] * R[Rs];

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			R[Rd] = result;

			cycles += I_CYCLE(1);
			if (result & 0xFF000000) cycles += I_CYCLE(1);
			if (result & 0x00FF0000) cycles += I_CYCLE(1);
			if (result & 0x0000FF00) cycles += I_CYCLE(1);

			// "In earlier versions of the architecture, the value of the C flag was UNPREDICTABLE after a MUL instruction." (ARM Architecture Reference Manual)
			// unchanged in ARMv5T+
			break;

		case 0b1110: // BIC
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "BIC R%d,R%d", Rd, Rs);
			#endif

			result = R[Rd] & (~R[Rs]);

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			R[Rd] = result;
			break;

		case 0b1111: // MVN
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MVN R%d,R%d", Rd, Rs);
			#endif

			result = ~R[Rs];

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			R[Rd] = result;
			break;
	}

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_ldm_stm(struct Pipeline &instr)
{
	bool Rlist[8] =
	{
		(instr.halfword & 0x01) != 0,
		(instr.halfword & 0x02) != 0,
		(instr.halfword & 0x04) != 0,
		(instr.halfword & 0x08) != 0,
		(instr.halfword & 0x10) != 0,
		(instr.halfword & 0x20) != 0,
		(instr.halfword & 0x40) != 0,
		(instr.halfword & 0x80) != 0
	};
	uint8_t Rb = instr.halfword >> 8 & 7;
	bool L = instr.halfword >> 11 & 1;

	int set_bits = 0;

	#ifdef GBA_DEBUG
		// Print to Rlist_log and calculate set_bits
		char Rlist_log[64];
		{
			bool Rlist_log_first = true;
			bool Rlist_log_comma = false;
			memset(Rlist_log, 0, sizeof(Rlist_log));
			for (int i = 0; i < 8; i++)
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
	#else
		if (Rlist[0]) set_bits++;
		if (Rlist[1]) set_bits++;
		if (Rlist[2]) set_bits++;
		if (Rlist[3]) set_bits++;
		if (Rlist[4]) set_bits++;
		if (Rlist[5]) set_bits++;
		if (Rlist[6]) set_bits++;
		if (Rlist[7]) set_bits++;
	#endif

	uint32_t address = R[Rb];

	if (L)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDMIA R%d!, {%s}", Rb, Rlist_log);
		#endif

		int s_cycles = 0;

		if (set_bits > 0)
		{
			#define RLIST_R(N)	if (Rlist[N]) { \
									R[N] = AGB::bus.read32(address & ~3); /*// force-align*/\
									address += 4; \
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
			#undef RLIST_R

			if ((R[Rb] + (set_bits * 4) - 4) != address - 4)
			{
				printf("[ARMv4:%08X] LDMIA address mismatch\n", (unsigned int)instr.addr);
				assert(0);
			}

			R[Rb] += set_bits * 4;
			cycles += S_CYCLE(s_cycles) + N_CYCLE(1) + I_CYCLE(1);
		}
		else
		{
			R[15] = AGB::bus.read32(address & ~3); // force-align
			R[Rb] += 0x40;
			cycles += S_CYCLE(2) + N_CYCLE(2) + I_CYCLE(1);
		}
	}
	else
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "STMIA R%d!, {%s}", Rb, Rlist_log);
		#endif

		int s_cycles = 0;
		bool Rlist_first = true;
		if (set_bits > 0)
		{
			#define RLIST_R(N)	if (Rlist[N]) { \
									uint32_t reg_data; \
									if (N == Rb) \
										reg_data = Rlist_first ? R[Rb] : R[Rb] + (set_bits * 4); \
									else \
										reg_data = R[N]; \
									\
									AGB::bus.write32(address & ~3, reg_data); /*// force-align*/ \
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
			#undef RLIST_R

			if ((R[Rb] + (set_bits * 4) - 4) != address - 4)
			{
				printf("[ARMv4:%08X] STMIA address mismatch\n", (unsigned int)instr.addr);
				assert(0);
			}

			R[Rb] += set_bits * 4;
			s_cycles = std::max(s_cycles-1, 0);
			cycles += S_CYCLE(s_cycles) + N_CYCLE(2);
		}
		else
		{
			AGB::bus.write32(address & ~3, R[15]); // force-align
			R[Rb] += 0x40;
			cycles += N_CYCLE(2);
		}
	}

}

void Limeboy::AGB::ARM7TDMI::thumb_add_cmp_mov_hi(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rs = instr.halfword >> 3 & 7;
	bool H2 = instr.halfword >> 6 & 1;
	bool H1 = instr.halfword >> 7 & 1;
	uint8_t op = instr.halfword >> 8 & 3;
	if (H1) Rd |= 0b1000;
	if (H2) Rs |= 0b1000;

	switch (op)
	{
		case 0b00:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "ADD R%d,R%d", Rd, Rs);
			#endif

			register_set(Rd, register_read(Rd) + register_read(Rs));

			cycles += S_CYCLE(1);
			break;

		case 0b01:
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "CMP R%d,R%d", Rd, Rs);
			#endif

			uint32_t operand1 = register_read(Rd);
			uint32_t operand2 = register_read(Rs);
			uint32_t result = operand1 - operand2;

			CPSR_FLAG(fN, result & 0x80000000)
			CPSR_FLAG(fZ, result == 0)
			CPSR_FLAG(fC, operand1 >= operand2)
			CPSR_FLAG(fV, (operand1 & 0x80000000) != (operand2 & 0x80000000) && (operand1 & 0x80000000) != (result & 0x80000000))

			cycles += S_CYCLE(1);
			break;
		}

		case 0b10:
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "MOV R%d,R%d", Rd, Rs);
			#endif

			register_set(Rd, register_read(Rs));

			cycles += S_CYCLE(1);
			break;

		case 0b11:
		{
			#ifdef GBA_DEBUG
			CPU_LOG(AGB::must_log, instr.addr, "BX R%d", Rs);
			#endif

			uint32_t value = register_read(Rs);
			if (!(value & 1))
				CPSR &= ~fT;
			R[15] = value & 0xFFFFFFFE;
			pipeline_needs_flush = true;

			cycles += S_CYCLE(2) + N_CYCLE(1);
			break;
		}
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_ldr_str_sp(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword >> 8 & 7;
	uint32_t Word8 = (instr.halfword & 0xFF) << 2;
	uint32_t address = register_read(SP) + Word8;
	bool L = instr.halfword >> 11 & 1;

	if (L)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDR R%d,[SP,#%d]", Rd, Word8);
		#endif

		uint32_t value = AGB::bus.read32(address & ~3); // force-align
		// ... and rotate if misaligned
		uint16_t amount = ((address & 3) << 3) & 31;
		R[Rd] = (value >> amount) | (value << (32 - amount));

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}
	else
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "STR R%d,[SP,#%d]", Rd, Word8);
		#endif

		AGB::bus.write32(address & ~3, R[Rd]); // force-align

		cycles += N_CYCLE(2);
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_add_sp_or_pc(struct Pipeline &instr)
{
	uint32_t Word8 = (instr.halfword & 0xFF) << 2;
	uint8_t Rd = instr.halfword >> 8 & 7;
	bool is_SP = instr.halfword >> 11 & 1;

	#ifdef GBA_DEBUG
	CPU_LOG(AGB::must_log, instr.addr, "ADD R%d,%s,#%d", Rd, is_SP ? "SP" : "PC", Word8);
	#endif

	R[Rd] = (is_SP ? register_read(SP) : (register_read(PC) & 0xFFFFFFFC)) + Word8;

	cycles += S_CYCLE(1);
}

void Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rb = instr.halfword >> 3 & 7;
	uint8_t Ro = instr.halfword >> 6 & 7;
	bool S = instr.halfword >> 10 & 1;
	bool H = instr.halfword >> 11 & 1;
	uint32_t address = R[Rb] + R[Ro];

	if (!S && !H)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "STRH R%d,[R%d,R%d]", Rd, Rb, Ro);
		#endif

		AGB::bus.write16(address & ~1, R[Rd] & 0xFFFF); // force-align

		cycles += N_CYCLE(2);
	}

	else if (!S && H)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDRH R%d,[R%d,R%d]", Rd, Rb, Ro);
		#endif

		// if ODD address, then do LDRH Rd,[odd-1] ROR 8 (per GBA/NDS7 behaviour)
		R[Rd] = AGB::bus.read16(address & ~1); // force-align
		if (address & 1)
			R[Rd] = (R[Rd] >> 8) | ((R[Rd] & 0xFF) << 24);

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}

	else if (S && !H)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDSB R%d,[R%d,R%d]", Rd, Rb, Ro);
		#endif

		R[Rd] = AGB::bus.read8(address);
		if (R[Rd] & 0x80) R[Rd] |= 0xFFFFFF00;

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}

	else
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDSH R%d,[R%d,R%d]", Rd, Rb, Ro);
		#endif

		// if ODD address, then do LDRSB instead of LDRSH (per GBA/NDS7 behaviour)
		if (address & 1)
		{
			R[Rd] = AGB::bus.read8(address);
			if (R[Rd] & 0x80) R[Rd] |= 0xFFFFFF00;
		}
		else
		{
			R[Rd] = AGB::bus.read16(address & ~1); // force-align
			if (R[Rd] & 0x8000) R[Rd] |= 0xFFFF0000;
		}

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}
}

void Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_imm(struct Pipeline &instr)
{
	uint8_t Rd = instr.halfword & 7;
	uint8_t Rb = instr.halfword >> 3 & 7;
	uint32_t Offset5 = instr.halfword >> 6 & 0x1F;
	bool L = instr.halfword >> 11 & 1;
	Offset5 *= 2;
	uint32_t address = R[Rb] + Offset5;

	if (L)
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "LDRH R%d,[R%d,#%d]", Rd, Rb, Offset5);
		#endif

		// if ODD address, then do LDRH Rd,[odd-1] ROR 8 (per GBA/NDS7 behaviour)
		R[Rd] = AGB::bus.read16(address & ~1); // force-align
		if (address & 1)
			R[Rd] = (R[Rd] >> 8) | ((R[Rd] & 0xFF) << 24);

		cycles += S_CYCLE(1) + N_CYCLE(1) + I_CYCLE(1);
	}

	else
	{
		#ifdef GBA_DEBUG
		CPU_LOG(AGB::must_log, instr.addr, "STRH R%d,[R%d,#%d]", Rd, Rb, Offset5);
		#endif

		AGB::bus.write16(address & ~1, R[Rd] & 0xFFFF); // force-align

		cycles += N_CYCLE(2);
	}
}