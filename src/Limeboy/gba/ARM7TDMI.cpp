#include "Limeboy/GBA.hpp"

Limeboy::AGB::ARM7TDMI::ARM7TDMI()
{
	// Build lookup table
	for (int i = 0; i < 4096; i++)
	{
		if ((i & 0b111'11100'1111) == 0b000'00000'1001)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mul_mla;
		else if ((i & 0b111'11000'1111) == 0b000'01000'1001)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mull_mlal;
		else if ((i & 0b111'11011'1111) == 0b000'10000'1001)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_swp;
		else if ((i & 0b111'00000'1111) == 0b000'00000'1011)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh; // LDRH/STRH
		else if ((i & 0b111'00001'1101) == 0b000'00001'1101)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh; // LDRSB/LDRSH
		else if ((i & 0b111'11011'1111) == 0b000'10000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_mrs;
		else if ((i & 0b111'11011'1111) == 0b000'10010'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_msr; // Register
		else if ((i & 0b111'11011'0000) == 0b001'10010'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_msr; // Immediate
		else if ((i & 0b111'11111'1111) == 0b000'10010'0001)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_bx;
		else if ((i & 0b111'00000'0001) == 0b000'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Immediate Shift
		else if ((i & 0b111'00000'1001) == 0b000'00000'0001)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Register Shift
		else if ((i & 0b111'11011'0000) == 0b001'10000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Undef
		else if ((i & 0b111'00000'0000) == 0b001'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_data_proc; // Immediate Value
		else if ((i & 0b111'00000'0000) == 0b010'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldr_str; // Immediate
		else if ((i & 0b111'00000'0001) == 0b011'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldr_str; // Register
		else if ((i & 0b111'00000'0000) == 0b100'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_ldm_stm;
		else if ((i & 0b111'00000'0000) == 0b101'00000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_b_bl;
		else if ((i & 0b111'10000'0000) == 0b111'10000'0000)
			armLut[i] = &Limeboy::AGB::ARM7TDMI::arm_swi;
	}

	for (int i = 0; i < 256; i++)
	{
		if ((i & 0b11111000) == 0b00011000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sub;
		else if ((i & 0b11100000) == 0b00000000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_lsl_lsr_asr;
		else if ((i & 0b11100000) == 0b00100000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_mov_cmp_add_sub;
		else if ((i & 0b11111100) == 0b01000000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_data_proc;
		else if (i == 0b01000111)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bx;
		else if ((i & 0b11111100) == 0b01000100)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_cmp_mov_hi;
		else if ((i & 0b11111000) == 0b01001000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_relpc;
		else if ((i & 0b11110110) == 0b01010010)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg; // LDRH/STRH
		else if ((i & 0b11110110) == 0b01010110)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg; // LDRSH/LDRSB
		else if ((i & 0b11110110) == 0b01010000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg; // LDR/STR Register
		else if ((i & 0b11110110) == 0b01010100)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg; // LDRB/STRB Register
		else if ((i & 0b11110000) == 0b01100000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm; // LDR/STR Immediate
		else if ((i & 0b11110000) == 0b01110000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm; // LDRB/STRB Immediate
		else if ((i & 0b11110000) == 0b10000000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_imm;
		else if ((i & 0b11110000) == 0b10010000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_sp;
		else if ((i & 0b11110000) == 0b10100000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sp_or_pc;
		else if (i == 0b10110000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_add_sub_sp;
		else if ((i & 0b11110110) == 0b10110100)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_push_pop;
		else if ((i & 0b11110000) == 0b11000000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_ldm_stm;
		else if (i == 0b11011111)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_swi;
		else if (i == 0b11011110)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bcc; // Undef
		else if ((i & 0b11110000) == 0b11010000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bcc; // Cond
		else if ((i & 0b11111000) == 0b11100000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_b;
		else if ((i & 0b11111000) == 0b11110000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bl_blx; // Prefixed
		else if ((i & 0b11111000) == 0b11111000)
			thumbLut[i] = &Limeboy::AGB::ARM7TDMI::thumb_bl_blx; // Suffixed (BL)
	}

	reset();
}

void Limeboy::AGB::ARM7TDMI::reset()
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
	CPSR = 0;

	R8_fiq = R9_fiq = R10_fiq = R11_fiq =
	R12_fiq = R13_fiq = R14_fiq = SPSR_fiq = 0;

	R13_svc = R14_svc = SPSR_svc = 0;
	R13_abt = R14_abt = SPSR_abt = 0;
	R13_irq = R14_irq = SPSR_irq = 0;
	R13_und = R14_und = SPSR_und = 0;

	call_exception(ExceptionReset);
}

void Limeboy::AGB::ARM7TDMI::step()
{
	// if (cycles && cycles--) return;

	// Execute the three stages of the pipeline
	{
		instr[0] = (CPSR & fT) ? thumbLut[instr_data[1] >> 8 & 0xFF]
							   : armLut[(instr_data[1] >> 4 & 0b1111) | (instr_data[1] >> 16 & 0b111111110000)];

		if (instr[0])
		{
			if (CPSR & fT)
				(this->*instr[0])(instr_data[1]);
			else
			{
				bool ARM_COND = false;
				switch (instr_data[1] >> 28)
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

				if (ARM_COND)
					(this->*instr[0])(instr_data[1]);
				// else
					// cycles++;
			}
		}
		// else
			// cycles++;
	}

	// Service IRQ
	if ((AGB::bus.IO[0x208] & 1) && (CPSR & fI) == 0)
	{
		uint16_t IE = (AGB::bus.IO[0x201] << 8) | AGB::bus.IO[0x200];
		uint16_t IF = (AGB::bus.IO[0x203] << 8) | AGB::bus.IO[0x202];

		if ((IF & IE) & !pipeline_needs_flush && instr[0] && instr[1])
		{
			R14_irq = R[15] + ((CPSR & fT) ? 2 : 0);
			SPSR_irq = CPSR;

			CPSR |= fI;
			CPSR &= ~fT;
			CPSR &= ~SystemMode;
			CPSR |= IRQMode;
			R[15] = 0x0018;

			ptr_R[8] = &R[8];
			ptr_R[9] = &R[9];
			ptr_R[10] = &R[10];
			ptr_R[11] = &R[11];
			ptr_R[12] = &R[12];
			ptr_R[13] = &R13_irq;
			ptr_R[14] = &R14_irq;
			ptr_SPSR = &SPSR_irq;

			pipeline_needs_flush = true;
		}
	}

	if (pipeline_needs_flush)
	{
		// Flush pipeline
		pipeline_needs_flush = false;
		instr[0] = instr[1] = NULL;
		instr_data[0] = instr_data[1] = 0;
	}
	else
	{
		instr_data[1] = instr_data[0];
		instr_data[0] = (CPSR & fT) ? AGB::bus.read16(R[15]) : AGB::bus.read32(R[15]);
		R[15] += (CPSR & fT) ? 2 : 4;

		instr[1] = instr[0];
		instr[0] = NULL;
	}
}

int Limeboy::AGB::ARM7TDMI::run(int cycles)
{
	int executed = 0;
	do {
		// Execute the three stages of the pipeline
		{
			instr[0] = (CPSR & fT) ? thumbLut[instr_data[1] >> 8 & 0xFF]
								   : armLut[(instr_data[1] >> 4 & 0b1111) | (instr_data[1] >> 16 & 0b111111110000)];

			if (CPSR & fT)
				executed += instr[0] ? (this->*instr[0])(instr_data[1]) : 1;
			else
			{
				bool ARM_COND = false;
				bool Z = CPSR & fZ;
				bool C = CPSR & fC;
				bool N = CPSR & fN;
				bool V = CPSR & fV;
				switch (instr_data[1] >> 28)
				{
					case 0b0000: ARM_COND = Z; break;
					case 0b0001: ARM_COND = !Z; break;
					case 0b0010: ARM_COND = C; break;
					case 0b0011: ARM_COND = !C; break;
					case 0b0100: ARM_COND = N; break;
					case 0b0101: ARM_COND = !N; break;
					case 0b0110: ARM_COND = V; break;
					case 0b0111: ARM_COND = !V; break;
					case 0b1000: ARM_COND = C && !Z; break;
					case 0b1001: ARM_COND = !C || Z; break;
					case 0b1010: ARM_COND = N == V; break;
					case 0b1011: ARM_COND = N != V; break;
					case 0b1100: ARM_COND = !Z && N == V; break;
					case 0b1101: ARM_COND = Z || N != V; break;
					case 0b1110: ARM_COND = true; break;
				}

				executed += instr[0] && ARM_COND ? (this->*instr[0])(instr_data[1]) : 1;
			}
		}

		// Service IRQ
		if ((AGB::bus.IO[0x208] & 1) && (CPSR & fI) == 0)
		{
			uint16_t IE = (AGB::bus.IO[0x201] << 8) | AGB::bus.IO[0x200];
			uint16_t IF = (AGB::bus.IO[0x203] << 8) | AGB::bus.IO[0x202];

			if ((IF & IE) & !pipeline_needs_flush && instr[0] && instr[1])
			{
				R14_irq = R[15] + ((CPSR & fT) ? 2 : 0);
				SPSR_irq = CPSR;

				CPSR |= fI;
				CPSR &= ~fT;
				CPSR &= ~SystemMode;
				CPSR |= IRQMode;
				R[15] = 0x0018;

				ptr_R[8] = &R[8];
				ptr_R[9] = &R[9];
				ptr_R[10] = &R[10];
				ptr_R[11] = &R[11];
				ptr_R[12] = &R[12];
				ptr_R[13] = &R13_irq;
				ptr_R[14] = &R14_irq;
				ptr_SPSR = &SPSR_irq;

				pipeline_needs_flush = true;
			}
		}

		if (pipeline_needs_flush)
		{
			// Flush pipeline
			pipeline_needs_flush = false;
			instr[0] = instr[1] = NULL;
			instr_data[0] = instr_data[1] = 0;
		}
		else
		{
			instr_data[1] = instr_data[0];
			instr_data[0] = (CPSR & fT) ? AGB::bus.read16(R[15]) : AGB::bus.read32(R[15]);
			R[15] += (CPSR & fT) ? 2 : 4;

			instr[1] = instr[0];
			instr[0] = NULL;
		}
	} while (executed < cycles);

	return executed;
}

void Limeboy::AGB::ARM7TDMI::call_exception(uint8_t type)
{
	switch (type)
	{
		default:
			assert(0 && "[ARM7TDMI] Attempted to call undefined exception");
			return;

		case ExceptionReset:
			R14_svc = R[15];
			SPSR_svc = CPSR;

			CPSR |= fF;
			CPSR |= fI;
			CPSR &= ~fT;
			CPSR &= ~SystemMode;
			CPSR |= SupervisorMode;

			ptr_R[8] = &R[8];
			ptr_R[9] = &R[9];
			ptr_R[10] = &R[10];
			ptr_R[11] = &R[11];
			ptr_R[12] = &R[12];
			ptr_R[13] = &R13_svc;
			ptr_R[14] = &R14_svc;
			ptr_SPSR = &SPSR_svc;
			break;

		case ExceptionSWI:
			R14_svc = R[15] - ((CPSR & fT) ? 2 : 4);
			SPSR_svc = CPSR;

			CPSR |= fI;
			CPSR &= ~fT;
			CPSR &= ~SystemMode;
			CPSR |= SupervisorMode;

			ptr_R[8] = &R[8];
			ptr_R[9] = &R[9];
			ptr_R[10] = &R[10];
			ptr_R[11] = &R[11];
			ptr_R[12] = &R[12];
			ptr_R[13] = &R13_svc;
			ptr_R[14] = &R14_svc;
			ptr_SPSR = &SPSR_svc;
			break;

		case ExceptionIRQ:
			R14_irq = R[15] + ((CPSR & fT) ? 2 : 0);
			SPSR_irq = CPSR;

			CPSR |= fI;
			CPSR &= ~fT;
			CPSR &= ~SystemMode;
			CPSR |= IRQMode;

			ptr_R[8] = &R[8];
			ptr_R[9] = &R[9];
			ptr_R[10] = &R[10];
			ptr_R[11] = &R[11];
			ptr_R[12] = &R[12];
			ptr_R[13] = &R13_irq;
			ptr_R[14] = &R14_irq;
			ptr_SPSR = &SPSR_irq;
			break;
	}

	R[15] = (uint16_t)type << 2;
	pipeline_needs_flush = true;
}