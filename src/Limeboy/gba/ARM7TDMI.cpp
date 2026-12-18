#include "Limeboy/GBA.hpp"

void Limeboy::AGB::ARM7TDMI::execute()
{
	const int index = pipeline_next_fetch == 2 ? 0 : pipeline_next_fetch+1;
	if (!pipelines[index].filled) return;

	if (CPSR & fT) // THUMB state
	{
		uint8_t id = pipelines[index].halfword >> 8;
		(this->*thumbLut[id])(pipelines[index]);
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

		if (!ARM_COND)
		{
			cycles++;
			return;
		}

		uint16_t id = (pipelines[index].word >> 4 & 0b1111) | (pipelines[index].word >> 16 & 0b111111110000);
		(this->*armLut[id])(pipelines[index]);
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