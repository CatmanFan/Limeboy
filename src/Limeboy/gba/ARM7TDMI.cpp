#include "Limeboy/GBA.hpp"
using namespace Limeboy;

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
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00000000'00000000) pipelines[index].type = THUMB_LSL_LSR_ASR;
		else if ((pipelines[index].word & 0b11100000'00000000) == 0b00100000'00000000) pipelines[index].type = THUMB_MOV_CMP_ADD_SUB;
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000000'00000000)
			pipelines[index].type = THUMB_DataProc;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b01000111'00000000) pipelines[index].type = THUMB_BX;
		else if ((pipelines[index].word & 0b11111100'00000000) == 0b01000100'00000000)
			pipelines[index].type = THUMB_ADD_CMP_MOV_HighReg;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b01001000'00000000) pipelines[index].type = THUMB_LDR_RelPC;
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
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011111'00000000) pipelines[index].type = THUMB_SWI;
		else if ((pipelines[index].word & 0b11111111'00000000) == 0b11011110'00000000) pipelines[index].type = THUMB_Bcc_Undef;
		else if ((pipelines[index].word & 0b11110000'00000000) == 0b11010000'00000000) pipelines[index].type = THUMB_Bcc_Cond;
		else if ((pipelines[index].word & 0b11111000'00000000) == 0b11100000'00000000) pipelines[index].type = THUMB_B_Uncond;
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
		else if ((pipelines[index].word & 0b111'00000'000000000000'1111'0000) == 0b000'00000'000000000000'1011'0000) pipelines[index].type = ARM_LDRH_STRH;
		else if ((pipelines[index].word & 0b111'00001'000000000000'1101'0000) == 0b000'00001'000000000000'1101'0000) pipelines[index].type = ARM_LDRSB_LDRSH;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10000'000000000000'0000'0000) pipelines[index].type = ARM_MRS;
		else if ((pipelines[index].word & 0b111'11011'000000000000'1111'0000) == 0b000'10010'000000000000'0000'0000) pipelines[index].type = ARM_MSR_Reg;
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10010'000000000000'0000'0000) pipelines[index].type = ARM_MSR_Imm;
		else if ((pipelines[index].word & 0b111'11111'000000000000'1111'0000) == 0b000'10010'000000000000'0001'0000) pipelines[index].type = ARM_BX;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b000'00000'000000000000'0000'0000) pipelines[index].type = ARM_DataProc_ImmS;
		else if ((pipelines[index].word & 0b111'00000'000000000000'1001'0000) == 0b000'00000'000000000000'0001'0000) pipelines[index].type = ARM_DataProc_RegS;
		else if ((pipelines[index].word & 0b111'11011'000000000000'0000'0000) == 0b001'10000'000000000000'0000'0000) pipelines[index].type = ARM_DataProc_Undef;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b001'00000'000000000000'0000'0000) pipelines[index].type = ARM_DataProc_ImmV;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b010'00000'000000000000'0000'0000) pipelines[index].type = ARM_LDR_STR_Imm;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0001'0000) == 0b011'00000'000000000000'0000'0000) pipelines[index].type = ARM_LDR_STR_Reg;
		else if ((pipelines[index].word & 0b111'00000'000000000000'0000'0000) == 0b100'00000'000000000000'0000'0000) pipelines[index].type = ARM_LDM_STM;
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
				printf("Unimplemented instruction %04X (enum: %d) at $%08X, exiting.\n", pipelines[index].halfword, (int)pipelines[index].type, pipelines[index].addr);
			else
				printf("Unimplemented instruction %08X (enum: %d) at $%08X, exiting.\n", pipelines[index].word, (int)pipelines[index].type, pipelines[index].addr);
			exit(0);
			break;

		case ARM_BX: arm_bx(pipelines[index]); break;
		case ARM_B_BL: arm_b_bl(pipelines[index]); break;
		case ARM_MUL_MLA: arm_mul_mla(pipelines[index]); break;
		case ARM_MULL_MLAL: arm_mull_mlal(pipelines[index]); break;
		case ARM_SWP: arm_swp(pipelines[index]); break;
		case ARM_LDR_STR_Imm:
		case ARM_LDR_STR_Reg: arm_ldr_str(pipelines[index]); break;
		case ARM_LDRH_STRH:
		case ARM_LDRSB_LDRSH: arm_ldrh_strh_ldrsb_ldrsh(pipelines[index]); break;
		case ARM_DataProc_ImmS:
		case ARM_DataProc_ImmV:
		case ARM_DataProc_RegS:
		case ARM_DataProc_Undef: arm_data_proc(pipelines[index]); break;
		case ARM_MRS: arm_mrs(pipelines[index]); break;
		case ARM_MSR_Imm:
		case ARM_MSR_Reg: arm_msr(pipelines[index]); break;
		case ARM_LDM_STM: arm_ldm_stm(pipelines[index]); break;
		case ARM_SWI: arm_swi(pipelines[index]); break;

		case THUMB_BX: thumb_bx(pipelines[index]); break;
		case THUMB_SWI: thumb_swi(pipelines[index]); break;
		case THUMB_LDR_RelPC: thumb_ldr_relpc(pipelines[index]); break;
		case THUMB_LSL_LSR_ASR: thumb_lsl_lsr_asr(pipelines[index]); break;
		case THUMB_Bcc_Cond:
		case THUMB_Bcc_Undef: thumb_bcc(pipelines[index]); break;
		case THUMB_B_Uncond: thumb_b(pipelines[index]); break;
		case THUMB_MOV_CMP_ADD_SUB: thumb_mov_cmp_add_sub(pipelines[index]); break;

		// Coprocessor instructions not supported by GBA, take as NOP.
		case ARM_CDP:
		case ARM_STC_LDC:
		case ARM_MCR_MRC: cycles++; break;
	}
}