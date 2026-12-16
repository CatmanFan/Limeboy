#include "Limeboy/GBA.hpp"
using namespace Limeboy;

void Limeboy::AGB::ARM7TDMI::fetch()
{
	pipelines[pipeline_next_fetch].filled = true;
	pipelines[pipeline_next_fetch].addr = R[15];
	if (CPSR & fT) // THUMB state
		pipelines[pipeline_next_fetch].halfword = AGB::bus.read16(pipelines[pipeline_next_fetch].addr);
	else // ARM state
		pipelines[pipeline_next_fetch].word = AGB::bus.read32(pipelines[pipeline_next_fetch].addr);
}

void Limeboy::AGB::ARM7TDMI::execute()
{
	const int index = pipeline_next_fetch == 2 ? 0 : pipeline_next_fetch+1;
	if (!pipelines[index].filled) return;

	if (CPSR & fT) // THUMB state
	{
		if ((pipelines[index].word & 0b11111000'00000000) == 0b00011000'00000000) thumb_add_sub(pipelines[index]);
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00000000'00000000) thumb_lsl_lsr_asr(pipelines[index]);
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00100000'00000000) thumb_mov_cmp_add_sub(pipelines[index]);
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000000'00000000) thumb_data_proc(pipelines[index]);
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b01000111'00000000) thumb_bx(pipelines[index]);
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000100'00000000) thumb_add_cmp_mov_hi(pipelines[index]);
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b01001000'00000000) thumb_ldr_relpc(pipelines[index]);
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010010'00000000) thumb_ldrh_strh_ldrsh_ldrsb_reg(pipelines[index]); // LDRH/STRH
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010110'00000000) thumb_ldrh_strh_ldrsh_ldrsb_reg(pipelines[index]); // LDRSH/LDRSB
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010000'00000000) thumb_ldr_str_reg(pipelines[index]); // LDR/STR Register
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b01010100'00000000) thumb_ldr_str_reg(pipelines[index]); // LDRB/STRB Register
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b01100000'00000000) thumb_ldr_str_imm(pipelines[index]); // LDR/STR Immediate
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b01110000'00000000) thumb_ldr_str_imm(pipelines[index]); // LDRB/STRB Immediate
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10000000'00000000) thumb_ldrh_strh_imm(pipelines[index]);
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10010000'00000000) thumb_ldr_str_sp(pipelines[index]);
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b10100000'00000000) thumb_add_sp_or_pc(pipelines[index]);
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b10110000'00000000) thumb_add_sub_sp(pipelines[index]);
		else if ((pipelines[index].word & 0b11110110'00000000) == 0b10110100'00000000) thumb_push_pop(pipelines[index]);
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b11000000'00000000) thumb_ldm_stm(pipelines[index]);
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011111'00000000) thumb_swi(pipelines[index]);
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011110'00000000) thumb_bcc(pipelines[index]); // Undef
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b11010000'00000000) thumb_bcc(pipelines[index]); // Cond
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11100000'00000000) thumb_b(pipelines[index]);
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11110000'00000000) thumb_bl_blx(pipelines[index]); // Prefixed
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11111000'00000000) thumb_bl_blx(pipelines[index]); // Suffixed (BL)
	}

	else // ARM state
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

		if (!ARM_COND) cycles++; // Taken as a NOP
		else if ((pipelines[index].word & 0b111'11100'000000000000'1111'0000) == 0b000'00000'000000000000'1001'0000) arm_mul_mla(pipelines[index]);
		else if ((pipelines[index].word & 0b111'11000'000000000000'1111'0000) == 0b000'01000'000000000000'1001'0000) arm_mull_mlal(pipelines[index]);
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'1001'0000) arm_swp(pipelines[index]);
		else if ((pipelines[index].word & 0b111'00000'000000000000'1111'0000) == 0b000'00000'000000000000'1011'0000) arm_ldrh_strh_ldrsb_ldrsh(pipelines[index]); // LDRH/STRH
		else if ((pipelines[index].word & 0b111'00001'000000000000'1101'0000) == 0b000'00001'000000000000'1101'0000) arm_ldrh_strh_ldrsb_ldrsh(pipelines[index]); // LDRSB/LDRSH
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'0000'0000) arm_mrs(pipelines[index]);
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10010'000000000000'0000'0000) arm_msr(pipelines[index]); // Register
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10010'000000000000'0000'0000) arm_msr(pipelines[index]); // Immediate
		else if ((pipelines[index].word & 0b111'11111'000000000000'1111'0000) == 0b000'10010'000000000000'0001'0000) arm_bx(pipelines[index]);
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b000'00000'000000000000'0000'0000) arm_data_proc(pipelines[index]); // Immediate Shift
		else if ((pipelines[index].word & 0b111'00000'000000000000'1001'0000) == 0b000'00000'000000000000'0001'0000) arm_data_proc(pipelines[index]); // Register Shift
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10000'000000000000'0000'0000) arm_data_proc(pipelines[index]); // Undef
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b001'00000'000000000000'0000'0000) arm_data_proc(pipelines[index]); // Immediate Value
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b010'00000'000000000000'0000'0000) arm_ldr_str(pipelines[index]); // Immediate
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b011'00000'000000000000'0000'0000) arm_ldr_str(pipelines[index]); // Register
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b100'00000'000000000000'0000'0000) arm_ldm_stm(pipelines[index]);
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b101'00000'000000000000'0000'0000) arm_b_bl(pipelines[index]);
		else if ((pipelines[index].word & 0b111'10000'000000000000'0000'0000) == 0b111'10000'000000000000'0000'0000) arm_swi(pipelines[index]);
	}
}

uint32_t Limeboy::AGB::ARM7TDMI::register_read(int index, int pc_offset)
{
	// if (index == A7TDMI_Regs::SPSR && ((CPSR & SystemMode) != UserMode && (CPSR & SystemMode) != SystemMode))
		// assert(0 && "Attempted to read SPSR in unbanked mode");

	switch (CPSR & SystemMode)
	{
		default:
			assert(0 && "[ARM7TDMI] Invalid control mode in CPSR");
			return 0;

		case UserMode:
		case SystemMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R[13];
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R[14];
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return CPSR;
			}
			break;

		case FIQMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R8: return R8_fiq;
				case A7TDMI_Regs::R9: return R9_fiq;
				case A7TDMI_Regs::R10: return R10_fiq;
				case A7TDMI_Regs::R11: return R11_fiq;
				case A7TDMI_Regs::R12: return R12_fiq;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_fiq;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_fiq;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return SPSR_fiq;
			}
			break;

		case SupervisorMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_svc;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_svc;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return SPSR_svc;
			}
			break;

		case AbortMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_abt;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_abt;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return SPSR_abt;
			}
			break;

		case IRQMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_irq;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_irq;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return SPSR_irq;
			}
			break;

		case UndefinedMode:
			switch (index)
			{
				default: return R[index];
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: return R13_und;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: return R14_und;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: return R[15] + pc_offset;
				case A7TDMI_Regs::SPSR: return SPSR_und;
			}
			break;
	}
}

void Limeboy::AGB::ARM7TDMI::register_set(int index, uint32_t value)
{
	// if (index == A7TDMI_Regs::SPSR && ((CPSR & SystemMode) != UserMode && (CPSR & SystemMode) != SystemMode))
		// assert(0 && "Attempted to write SPSR in unbanked mode");

	switch (CPSR & SystemMode)
	{
		default:
			assert(0 && "[ARM7TDMI] Invalid control mode in CPSR");
			break;

		case UserMode:
		case SystemMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R[13] = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R[14] = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: break;
			}
			break;

		case FIQMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R8: R8_fiq = value; break;
				case A7TDMI_Regs::R9: R9_fiq = value; break;
				case A7TDMI_Regs::R10: R10_fiq = value; break;
				case A7TDMI_Regs::R11: R11_fiq = value; break;
				case A7TDMI_Regs::R12: R12_fiq = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_fiq = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_fiq = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: SPSR_fiq = value; break;
			}
			break;

		case SupervisorMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_svc = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_svc = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: SPSR_svc = value; break;
			}
			break;

		case AbortMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_abt = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_abt = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: SPSR_abt = value; break;
			}
			break;

		case IRQMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_irq = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_irq = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: SPSR_irq = value; break;
			}
			break;

		case UndefinedMode:
			switch (index)
			{
				default: R[index] = value; break;
				case A7TDMI_Regs::R13: case A7TDMI_Regs::SP: R13_und = value; break;
				case A7TDMI_Regs::R14: case A7TDMI_Regs::LR: R14_und = value; break;
				case A7TDMI_Regs::R15: case A7TDMI_Regs::PC: R[15] = value & 0xFFFFFFFE; pipeline_needs_flush = true; break;
				case A7TDMI_Regs::SPSR: SPSR_und = value; break;
			}
			break;
	}
}