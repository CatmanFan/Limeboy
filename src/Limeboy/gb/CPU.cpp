#include "Limeboy/GB.hpp"

// Function macros
#define STACK_WRITE(value)		SP--; \
								DMG::tick_hardware(4); \
								\
								SP--; \
								DMG::mmu.write8(SP+1, value >> 8 & 0xFF); \
								DMG::mmu.write8(SP, value & 0xFF);

// Hardware Registers
#define REG_IF					DMG::mmu.memory[0xFF0F]
#define REG_IE					DMG::mmu.memory[0xFFFF]
#define STAT					DMG::mmu.memory[0xFF41]

// 16-bit CPU registers
#define REG_BC					((B << 8) | C)
#define REG_DE					((D << 8) | E)
#define REG_HL					((H << 8) | L)
#define REG_AF					((A << 8) | (fZ << 7) | (fN << 6) | (fH << 5) | (fC << 4))

#include <stdarg.h>
using namespace Limeboy;

static void CPU_LOG(bool must_log, uint8_t opcode, const uint16_t pc, const char* fmt, ...)
{
	if (must_log)
	{
		// Copy arguments to string and allocate buffer
		char szBuff[512];
		va_list args;
		va_start(args, fmt);
		vsnprintf(szBuff, sizeof(szBuff), fmt, args);
		va_end(args);
		printf("[CPU:%04X][%02X] %s\n", pc, opcode, szBuff);
	}
}

static void INT_LOG(bool must_log, const uint16_t pc, const char* fmt)
{
	if (must_log)
	{
		printf("[CPU:%04X][INT] %s\n", pc, fmt);
	}
}

size_t Limeboy::DMG::CPU::handle_interrupts()
{
	for (int i = 0; i < 5; i++)
	{
		const uint8_t mask = 1 << i;
		if ((REG_IF & REG_IE) & mask)
		{
			fHALT = false;
			if (fIME)
			{
				fIME = false;
				REG_IF &= ~mask;

				switch (i)
				{
					default: INT_LOG(DMG::must_log, PC, "Unknown interrupt"); break;
					case 0: INT_LOG(DMG::must_log, PC, "VBlank"); break;
					case 1: if (STAT & 0x08) INT_LOG(DMG::must_log, PC, "STAT:Mode0");
							if (STAT & 0x10) INT_LOG(DMG::must_log, PC, "STAT:Mode1");
							if (STAT & 0x20) INT_LOG(DMG::must_log, PC, "STAT:Mode2");
							if (STAT & 0x40) INT_LOG(DMG::must_log, PC, "STAT:LYC==LY");
							break;
					case 2: INT_LOG(DMG::must_log, PC, "Timer"); break;
					case 3: INT_LOG(DMG::must_log, PC, "Serial"); break;
					case 4: INT_LOG(DMG::must_log, PC, "Joypad"); break;
				}

				// Wait for 2 M-cycles
				DMG::tick_hardware(8);

				// Push PC to stack (consumes 2 M-cycles)
				SP--;
				DMG::mmu.write8(SP, PC >> 8 & 0xFF);
				SP--;
				DMG::mmu.write8(SP, PC & 0xFF);

				// Set PC to interrupt handler (consumes another M-cycle)
				PC = 0x40 + (i * 0x08);
				DMG::tick_hardware(4);

				return 20;
			}
		}
	}

	return 0;
}

size_t Limeboy::DMG::CPU::run()
{
	if (fHALT && (fIME || (REG_IF & REG_IE) == 0))
	{
		DMG::tick_hardware(4);
		return 4;
	}

	uint8_t opcode;
	const uint16_t opcode_pc = PC;
	if (fHALT)
	{
		opcode = DMG::mmu.read8(PC);
		fHALT = false;
		printf("HALT bug\n");
	} else
	{
		opcode = DMG::mmu.read8(PC++);
	}
	DMG::tick_hardware(4);

	switch (opcode)
	{
		// unclassified
		// ***************************************************************************************
		case 0x00: CPU_LOG(DMG::must_log, opcode, opcode_pc, "NOP"); return 4;
		case 0x10:
			{
				CPU_LOG(DMG::must_log, opcode, opcode_pc, "STOP");
				// Button not held (JOYP), speed switch not requested (KEY1)
				fSTOP = true;
				if ((REG_IE & REG_IF) != 0)
				{
					DMG::mmu.read8(PC++);
					DMG::tick_hardware(4);
					return 8;
				}
				mmu.memory[0xFF04] = 0; // reset DIV
				return 4;
			}
		case 0xFB: CPU_LOG(DMG::must_log, opcode, opcode_pc, "EI"); fIME = true; return 4;
		case 0xF3: CPU_LOG(DMG::must_log, opcode, opcode_pc, "DI"); fIME = false; return 4;
		case 0x37: CPU_LOG(DMG::must_log, opcode, opcode_pc, "SCF"); fN = false; fH = false; fC = true; return 4;
		case 0x2F: CPU_LOG(DMG::must_log, opcode, opcode_pc, "CPL"); A = ~A; fN = true; fH = true; return 4;
		case 0x3F: CPU_LOG(DMG::must_log, opcode, opcode_pc, "CCF"); fN = false; fH = false; fC = !fC; return 4;
		case 0x27:
			{
				CPU_LOG(DMG::must_log, opcode, opcode_pc, "DAA");
				int adjustment = 0;
				if (fN)
				{
					if (fH) adjustment += 0x06;
					if (fC) adjustment += 0x60;
					A -= adjustment;
				}
				else
				{
					if (((A & 0x0F) > 0x09) || fH) adjustment += 0x06;
					if (A > 0x99 || fC) { adjustment += 0x60; fC = true; }
					A += adjustment;
				}
				fZ = A == 0;
				fH = 0;
			}
			return 4;

		// RET
		// ***************************************************************************************
		#define RET		PC &= 0xFF00; \
						PC |= DMG::mmu.read8(SP++); \
						DMG::tick_hardware(4); \
						\
						PC &= 0x00FF; \
						PC |= (DMG::mmu.read8(SP++) << 8); \
						DMG::tick_hardware(4);

		case 0xC9: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RET"); RET; return 12;
		case 0xD9: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RETI"); fIME = true; RET; return 12;
		case 0xC0: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RET NZ"); if (!fZ) { RET; return 12; } else { return 4; }
		case 0xD0: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RET NC"); if (!fC) { RET; return 12; } else { return 4; }
		case 0xC8: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RET Z"); if (fZ) { RET; return 12; } else { return 4; }
		case 0xD8: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RET C"); if (fC) { RET; return 12; } else { return 4; }

		// RST
		// ***************************************************************************************
		case 0xC7: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $00"); STACK_WRITE(PC); PC = 0x00; return 16;
		case 0xD7: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $10"); STACK_WRITE(PC); PC = 0x10; return 16;
		case 0xE7: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $20"); STACK_WRITE(PC); PC = 0x20; return 16;
		case 0xF7: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $30"); STACK_WRITE(PC); PC = 0x30; return 16;
		case 0xCF: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $08"); STACK_WRITE(PC); PC = 0x08; return 16;
		case 0xDF: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $18"); STACK_WRITE(PC); PC = 0x18; return 16;
		case 0xEF: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $28"); STACK_WRITE(PC); PC = 0x28; return 16;
		case 0xFF: CPU_LOG(DMG::must_log, opcode, opcode_pc, "RST $38"); STACK_WRITE(PC); PC = 0x38; return 16;

		// ADD HL
		// ***************************************************************************************
		#define ADD_HL_OP(r16)	uint16_t value = r16; \
								uint16_t HL = REG_HL; \
								fN = false; \
								fH = ((HL & 0x0FFF) + (value & 0x0FFF)) > 0x0FFF; \
								fC = HL + value > 0xFFFF; \
								HL += value; \
								L = HL & 0xFF; \
								DMG::tick_hardware(4); \
								H = HL >> 8 & 0xFF;

		case 0x09: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD HL, BC"); ADD_HL_OP(REG_BC); return 8; }
		case 0x19: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD HL, DE"); ADD_HL_OP(REG_DE); return 8; }
		case 0x29: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD HL, HL"); ADD_HL_OP(REG_HL); return 8; }
		case 0x39: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD HL, SP"); ADD_HL_OP(SP); return 8; }

		// ADD SP, s8
		// ***************************************************************************************
		case 0xE8: {
					 signed char offset = (signed char) DMG::mmu.read8(PC++);
					 DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD SP, %02X", offset);
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
					 fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					 DMG::tick_hardware(4);
					 SP += offset;
					 return 12;
				   }

		// LD HL, SP+s8
		// ***************************************************************************************
		case 0xF8: {
					 signed char offset = (signed char) DMG::mmu.read8(PC++);
					 DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, SP+%02X", offset);
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
					 fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					 uint16_t result = SP + offset;
					 L = result & 0xFF;
					 DMG::tick_hardware(4);
					 H = result >> 8 & 0xFF;
					 return 12;
				   }

		// ADD r8
		// ***************************************************************************************
		#define ADD_OP(r8)	const int value = A + (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x80: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, B"); ADD_OP(B); return 4; }
		case 0x81: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, C"); ADD_OP(C); return 4; }
		case 0x82: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, D"); ADD_OP(D); return 4; }
		case 0x83: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, E"); ADD_OP(E); return 4; }
		case 0x84: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, H"); ADD_OP(H); return 4; }
		case 0x85: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, L"); ADD_OP(L); return 4; }
		case 0x86: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, (HL)"); uint16_t HL = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); ADD_OP(HL); return 8; }
		case 0x87: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, A"); ADD_OP(A); return 4; }

		case 0xC6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADD A, %02X", n8); ADD_OP(n8); return 8; }
		#undef ADD_OP

		// ADC
		// ***************************************************************************************
		#define ADC_OP(r8)	const int value = A + (r8) + fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) + fC > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x88: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, B"); ADC_OP(B); return 4; }
		case 0x89: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, C"); ADC_OP(C); return 4; }
		case 0x8A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, D"); ADC_OP(D); return 4; }
		case 0x8B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, E"); ADC_OP(E); return 4; }
		case 0x8C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, H"); ADC_OP(H); return 4; }
		case 0x8D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, L"); ADC_OP(L); return 4; }
		case 0x8E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, (HL)"); uint16_t HL = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); ADC_OP(HL); return 8; }
		case 0x8F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, A"); ADC_OP(A); return 4; }

		case 0xCE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "ADC A, %02X", n8); ADC_OP(n8); return 8; }
		#undef ADC_OP

		// SUB
		// ***************************************************************************************
		#define SUB_OP(r8)	const int value = A - (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
							fC = value < 0; \
							A = value;

		case 0x90: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, B"); SUB_OP(B); return 4; }
		case 0x91: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, C"); SUB_OP(C); return 4; }
		case 0x92: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, D"); SUB_OP(D); return 4; }
		case 0x93: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, E"); SUB_OP(E); return 4; }
		case 0x94: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, H"); SUB_OP(H); return 4; }
		case 0x95: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, L"); SUB_OP(L); return 4; }
		case 0x96: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, (HL)"); uint16_t HL = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); SUB_OP(HL); return 8; }
		case 0x97: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, A"); SUB_OP(A); return 4; }

		case 0xD6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "SUB A, %02X", n8); SUB_OP(n8); return 8; }
		#undef SUB_OP

		// SBC
		// ***************************************************************************************
		#define SBC_OP(r8)	const int value = A - (r8) - fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) - fC < 0x00; \
							fC = value < 0; \
							A = static_cast<uint8_t>(value);

		case 0x98: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, B"); SBC_OP(B); return 4; }
		case 0x99: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, C"); SBC_OP(C); return 4; }
		case 0x9A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, D"); SBC_OP(D); return 4; }
		case 0x9B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, E"); SBC_OP(E); return 4; }
		case 0x9C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, H"); SBC_OP(H); return 4; }
		case 0x9D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, L"); SBC_OP(L); return 4; }
		case 0x9E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, (HL)"); uint16_t HL = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); SBC_OP(HL); return 8; }
		case 0x9F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, A"); SBC_OP(A); return 4; }

		case 0xDE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "SBC A, %02X", n8); SBC_OP(n8); return 8; }
		#undef SBC_OP

		// INC r8
		// ***************************************************************************************
		#define INC_OP(r8)	const uint8_t value = (r8) + 1; \
							fZ = value == 0; \
							fN = false; \
							fH = (((r8) & 0x0F) + 1) > 0x0F; \
							/* carry not set ? */

		case 0x04: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC B"); INC_OP(B); B = value; return 4; }
		case 0x0C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC C"); INC_OP(C); C = value; return 4; }
		case 0x14: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC D"); INC_OP(D); D = value; return 4; }
		case 0x1C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC E"); INC_OP(E); E = value; return 4; }
		case 0x24: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC H"); INC_OP(H); H = value; return 4; }
		case 0x2C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC L"); INC_OP(L); L = value; return 4; }
		case 0x34: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC (HL)");
					 uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4);
					 INC_OP(_HL_);
					 DMG::mmu.write8(REG_HL, value);
					 return 12;
				   }
		case 0x3C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC A"); INC_OP(A); A = value; return 4; }
		#undef INC_OP

		// DEC r8
		// ***************************************************************************************
		#define DEC_OP(r8)	const uint8_t value = (r8) - 1; \
							fZ = value == 0; \
							fN = true; \
							fH = (((r8) & 0x0F) - 1) < 0x00; \
							/* carry not set ? */

		case 0x05: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC B"); DEC_OP(B); B = value; return 4; }
		case 0x0D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC C"); DEC_OP(C); C = value; return 4; }
		case 0x15: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC D"); DEC_OP(D); D = value; return 4; }
		case 0x1D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC E"); DEC_OP(E); E = value; return 4; }
		case 0x25: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC H"); DEC_OP(H); H = value; return 4; }
		case 0x2D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC L"); DEC_OP(L); L = value; return 4; }
		case 0x35: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC (HL)");
					 uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4);
					 DEC_OP(_HL_);
					 DMG::mmu.write8(REG_HL, value);
					 return 12;
				   }
		case 0x3D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC A"); DEC_OP(A); A = value; return 4; }
		#undef DEC_OP

		// INC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define INC_OP(A, B)	uint16_t value = (A << 8) | B; \
								value++; \
								B = value & 0xFF; \
								DMG::tick_hardware(4); \
								A = value >> 8 & 0xFF;

		case 0x03: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC BC"); INC_OP(B, C); return 8; }
		case 0x13: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC DE"); INC_OP(D, E); return 8; }
		case 0x23: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC HL"); INC_OP(H, L); return 8; }
		case 0x33: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "INC SP"); uint16_t value = SP+1; SP &= 0xFF00; SP |= value & 0x00FF; DMG::tick_hardware(4); SP &= 0x00FF; SP |= value & 0xFF00; return 8; }
		#undef INC_OP

		// DEC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define DEC_OP(A, B)	uint16_t value = (A << 8) | B; \
								value--; \
								B = value & 0xFF; \
								DMG::tick_hardware(4); \
								A = value >> 8 & 0xFF;

		case 0x0B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC BC"); DEC_OP(B, C); return 8; }
		case 0x1B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC DE"); DEC_OP(D, E); return 8; }
		case 0x2B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC HL"); DEC_OP(H, L); return 8; }
		case 0x3B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "DEC SP"); uint16_t value = SP-1; SP &= 0xFF00; SP |= value & 0x00FF; DMG::tick_hardware(4); SP &= 0x00FF; SP |= value & 0xFF00; return 8; }
		#undef DEC_OP

		// AND
		// ***************************************************************************************
		#define AND_OP(r8)	A &= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = true; \
							fC = false;

		case 0xA0: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, B"); AND_OP(B); return 4; }
		case 0xA1: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, C"); AND_OP(C); return 4; }
		case 0xA2: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, D"); AND_OP(D); return 4; }
		case 0xA3: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, E"); AND_OP(E); return 4; }
		case 0xA4: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, H"); AND_OP(H); return 4; }
		case 0xA5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, L"); AND_OP(L); return 4; }
		case 0xA6: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); AND_OP(_HL_); return 8; }
		case 0xA7: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, A"); AND_OP(A); return 4; }
		case 0xE6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "AND A, %02X", n8); AND_OP(n8); return 8; }
		#undef AND_OP

		// XOR
		// ***************************************************************************************
		#define XOR_OP(r8)	A ^= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xA8: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, B"); XOR_OP(B); return 4; }
		case 0xA9: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, C"); XOR_OP(C); return 4; }
		case 0xAA: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, D"); XOR_OP(D); return 4; }
		case 0xAB: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, E"); XOR_OP(E); return 4; }
		case 0xAC: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, H"); XOR_OP(H); return 4; }
		case 0xAD: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, L"); XOR_OP(L); return 4; }
		case 0xAE: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); XOR_OP(_HL_); return 8; }
		case 0xAF: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, A"); XOR_OP(A); return 4; }
		case 0xEE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "XOR A, %02X", n8); XOR_OP(n8); return 8; }
		#undef XOR_OP

		// OR
		// ***************************************************************************************
		#define OR_OP(r8)	A |= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xB0: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, B"); OR_OP(B); return 4; }
		case 0xB1: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, C"); OR_OP(C); return 4; }
		case 0xB2: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, D"); OR_OP(D); return 4; }
		case 0xB3: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, E"); OR_OP(E); return 4; }
		case 0xB4: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, H"); OR_OP(H); return 4; }
		case 0xB5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, L"); OR_OP(L); return 4; }
		case 0xB6: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); OR_OP(_HL_); return 8; }
		case 0xB7: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, A"); OR_OP(A); return 4; }
		case 0xF6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "OR A, %02X", n8); OR_OP(n8); return 8; }
		#undef OR_OP

		// CP
		// ***************************************************************************************
		#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
							fN = true; \
							fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
							fC = A - (r8) < 0x00; \

		case 0xB8: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, B"); CP_OP(B); return 4; }
		case 0xB9: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, C"); CP_OP(C); return 4; }
		case 0xBA: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, D"); CP_OP(D); return 4; }
		case 0xBB: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, E"); CP_OP(E); return 4; }
		case 0xBC: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, H"); CP_OP(H); return 4; }
		case 0xBD: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, L"); CP_OP(L); return 4; }
		case 0xBE: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); CP_OP(_HL_); return 8; }
		case 0xBF: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, A"); CP_OP(A); return 4; }
		case 0xFE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); CPU_LOG(DMG::must_log, opcode, opcode_pc, "CP A, %02X", n8); CP_OP(n8); return 8; }
		#undef CP_OP

		// LDH n8, A
		// ***************************************************************************************
		case 0xE0: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LDH $FF%02X, A", value);
					 DMG::mmu.write8(0xFF00 | value, A);
					 return 12;
					 // no flags changed
				   }

		// LDH A, n8
		// ***************************************************************************************
		// no flags changed
		case 0xF0: {
					 const uint8_t value = DMG::mmu.read8(PC); PC++; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LDH A, $FF%02X", value);
					 A = DMG::mmu.read8(0xFF00 | value); DMG::tick_hardware(4);
					 return 12;
				   }

		// LDH (C), A
		// ***************************************************************************************
		// no flags changed
		case 0xE2: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LDH $FF%02X, A", C);
					 DMG::mmu.write8(0xFF00 | C, A);
					 return 8;
				   }

		// LDH A, (C)
		// ***************************************************************************************
		// no flags changed
		case 0xF2: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LDH A, $FF%02X", C);
					 A = DMG::mmu.read8(0xFF00 | C); DMG::tick_hardware(4);
					 return 8;
				   }

		// LD n16, A
		// ***************************************************************************************
		// no flags changed
		case 0xEA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD %04X, A", addr);
					 DMG::mmu.write8(addr, A);
					 return 16;
				   }

		// LD A, n16
		// ***************************************************************************************
		// no flags changed
		case 0xFA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, %04X", addr);

					 uint8_t value = DMG::mmu.read8(addr); DMG::tick_hardware(4);
					 A = value;
					 return 16;
				   }

		// LD r16, n16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x01: {
					 C = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 B = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD BC, %04X", REG_BC);
					 return 12;
				   }
		case 0x11: {
					 E = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 D = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD DE, %04X", REG_DE);
					 return 12;
				   }
		case 0x21: {
					 L = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 H = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, %04X", REG_HL);
					 return 12;
				   }
		case 0x31: {
					 SP &= 0xFF00; SP |= DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 SP &= 0x00FF; SP |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD SP, %04X", SP);
					 return 12;
				   }

		// LD SP, HL
		// ***************************************************************************************
		// no flags changed
		case 0xF9: {
					 SP &= 0xFF00; SP |= L; DMG::tick_hardware(4);
					 SP &= 0x00FF; SP |= H << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD SP, HL");
					 return 12;
				   }

		// LD n16, SP
		// ***************************************************************************************
		// no flags changed
		case 0x08: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD %04X, SP", addr);
					 DMG::mmu.write8(addr++, SP & 0xFF);
					 DMG::mmu.write8(addr, SP >> 8 & 0xFF);
					 return 20;
				   }

		// LD r8, n8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x06: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, %02X", value);
					 B = value;
					 return 8;
				   }
		case 0x0E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, %02X", value);
					 C = value;
					 return 8;
				   }
		case 0x16: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, %02X", value);
					 D = value;
					 return 8;
				   }
		case 0x1E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, %02X", value);
					 E = value;
					 return 8;
				   }
		case 0x26: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, %02X", value);
					 H = value;
					 return 8;
				   }
		case 0x2E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, %02X", value);
					 L = value;
					 return 8;
				   }
		case 0x36: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD (HL), %02X", value);
					 DMG::mmu.write8(REG_HL, value);
					 return 12;
				   }
		case 0x3E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, %02X", value);
					 A = value;
					 return 8;
				   }

		// LD A, r16mem
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x0A: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, (BC)");
					 A = DMG::mmu.read8(REG_BC); DMG::tick_hardware(4);
					 return 8;
				   }
		case 0x1A: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, (DE)");
					 A = DMG::mmu.read8(REG_DE); DMG::tick_hardware(4);
					 return 8;
				   }
		case 0x2A: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, (HL+)");
					 uint16_t HL = REG_HL;
					 A = DMG::mmu.read8(HL); DMG::tick_hardware(4);
					 HL++;
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }
		case 0x3A: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, (HL-)");
					 uint16_t HL = REG_HL;
					 A = DMG::mmu.read8(HL); DMG::tick_hardware(4);
					 HL--;
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }

		// LD r16mem, A
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x02: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD (BC), A");
					 DMG::mmu.write8(REG_BC, A);
					 return 8;
				   }
		case 0x12: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD (DE), A");
					 DMG::mmu.write8(REG_DE, A);
					 return 8;
				   }
		case 0x22: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD (HL+), A");
					 uint16_t HL = REG_HL;
					 DMG::mmu.write8(HL++, A);
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }
		case 0x32: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD (HL-), A");
					 uint16_t HL = REG_HL;
					 DMG::mmu.write8(HL--, A);
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }

		// LD r8, r8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x40: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, B"); B = B; return 4; }
		case 0x41: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, C"); B = C; return 4; }
		case 0x42: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, D"); B = D; return 4; }
		case 0x43: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, E"); B = E; return 4; }
		case 0x44: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, H"); B = H; return 4; }
		case 0x45: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, L"); B = L; return 4; }
		case 0x46: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); B = _HL_; return 8; }
		case 0x47: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD B, A"); B = A; return 4; }

		case 0x48: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, B"); C = B; return 4; }
		case 0x49: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, C"); C = C; return 4; }
		case 0x4A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, D"); C = D; return 4; }
		case 0x4B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, E"); C = E; return 4; }
		case 0x4C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, H"); C = H; return 4; }
		case 0x4D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, L"); C = L; return 4; }
		case 0x4E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); C = _HL_; return 8; }
		case 0x4F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD C, A"); C = A; return 4; }

		case 0x50: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, B"); D = B; return 4; }
		case 0x51: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, C"); D = C; return 4; }
		case 0x52: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, D"); D = D; return 4; }
		case 0x53: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, E"); D = E; return 4; }
		case 0x54: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, H"); D = H; return 4; }
		case 0x55: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, L"); D = L; return 4; }
		case 0x56: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); D = _HL_; return 8; }
		case 0x57: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD D, A"); D = A; return 4; }

		case 0x58: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, B"); E = B; return 4; }
		case 0x59: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, C"); E = C; return 4; }
		case 0x5A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, D"); E = D; return 4; }
		case 0x5B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, E"); E = E; return 4; }
		case 0x5C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, H"); E = H; return 4; }
		case 0x5D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, L"); E = L; return 4; }
		case 0x5E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); E = _HL_; return 8; }
		case 0x5F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD E, A"); E = A; return 4; }

		case 0x60: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, B"); H = B; return 4; }
		case 0x61: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, C"); H = C; return 4; }
		case 0x62: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, D"); H = D; return 4; }
		case 0x63: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, E"); H = E; return 4; }
		case 0x64: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, H"); H = H; return 4; }
		case 0x65: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, L"); H = L; return 4; }
		case 0x66: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); H = _HL_; return 8; }
		case 0x67: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD H, A"); H = A; return 4; }

		case 0x68: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, B"); L = B; return 4; }
		case 0x69: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, C"); L = C; return 4; }
		case 0x6A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, D"); L = D; return 4; }
		case 0x6B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, E"); L = E; return 4; }
		case 0x6C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, H"); L = H; return 4; }
		case 0x6D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, L"); L = L; return 4; }
		case 0x6E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); L = _HL_; return 8; }
		case 0x6F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD L, A"); L = A; return 4; }

		case 0x70: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, B"); DMG::mmu.write8(REG_HL, B); return 8; }
		case 0x71: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, C"); DMG::mmu.write8(REG_HL, C); return 8; }
		case 0x72: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, D"); DMG::mmu.write8(REG_HL, D); return 8; }
		case 0x73: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, E"); DMG::mmu.write8(REG_HL, E); return 8; }
		case 0x74: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, H"); DMG::mmu.write8(REG_HL, H); return 8; }
		case 0x75: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, L"); DMG::mmu.write8(REG_HL, L); return 8; }
		case 0x76: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "HALT"); fHALT = true; return 4; }
		case 0x77: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD HL, A"); DMG::mmu.write8(REG_HL, A); return 8; }

		case 0x78: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, B"); A = B; return 4; }
		case 0x79: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, C"); A = C; return 4; }
		case 0x7A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, D"); A = D; return 4; }
		case 0x7B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, E"); A = E; return 4; }
		case 0x7C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, H"); A = H; return 4; }
		case 0x7D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, L"); A = L; return 4; }
		case 0x7E: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, (HL)"); uint8_t _HL_ = DMG::mmu.read8(REG_HL); DMG::tick_hardware(4); A = _HL_; return 8; }
		case 0x7F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "LD A, A"); A = A; return 4; }

		// PUSH r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "PUSH BC"); uint16_t reg = REG_BC; STACK_WRITE(reg); return 16; }
		case 0xD5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "PUSH DE"); uint16_t reg = REG_DE; STACK_WRITE(reg); return 16; }
		case 0xE5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "PUSH HL"); uint16_t reg = REG_HL; STACK_WRITE(reg); return 16; }
		case 0xF5: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "PUSH AF"); uint16_t reg = REG_AF; STACK_WRITE(reg); return 16; }

		// POP r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC1: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "POP BC"); C = DMG::mmu.read8(SP++); DMG::tick_hardware(4); B = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xD1: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "POP DE"); E = DMG::mmu.read8(SP++); DMG::tick_hardware(4); D = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xE1: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "POP HL"); L = DMG::mmu.read8(SP++); DMG::tick_hardware(4); H = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xF1: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "POP AF");

					 fZ = DMG::mmu.memory[SP] & 0x80;
					 fN = DMG::mmu.memory[SP] & 0x40;
					 fH = DMG::mmu.memory[SP] & 0x20;
					 fC = DMG::mmu.memory[SP] & 0x10;
					 SP++;
					 DMG::tick_hardware(4);

					 A = DMG::mmu.read8(SP++);
					 DMG::tick_hardware(4);

					 return 12;
					}

		// CALL
		// ***************************************************************************************
		// no flags changed for all following operations
		#define CALL_OP			STACK_WRITE(PC); PC = addr; return 24;
		#define CALL_COND(cond) if (cond) { CALL_OP; } else { return 12; }
		case 0xCD: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "CALL %04X", addr);
					 CALL_OP
				   }
		case 0xC4: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "CALL NZ, %04X", addr);
					 CALL_COND(!fZ)
				   }
		case 0xD4: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "CALL NC, %04X", addr);
					 CALL_COND(!fC)
				   }
		case 0xCC: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "CALL Z, %04X", addr);
					 CALL_COND(fZ)
				   }
		case 0xDC: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "CALL C, %04X", addr);
					 CALL_COND(fC)
				   }
		#undef CALL_COND
		#undef CALL_OP

		// JP
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xE9: CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP HL"); PC = REG_HL; return 4;

		#define JP_OP		  PC &= 0xFF00; PC |= addr & 0xFF; DMG::tick_hardware(4); PC = addr; return 16;
		#define JP_COND(cond) if (cond) { JP_OP } else { return 12; }
		case 0xC3: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP %04X", addr);
					 JP_OP
				   }
		case 0xC2: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP NZ, %04X", addr);
					 JP_COND(!fZ)
				   }
		case 0xD2: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP NC, %04X", addr);
					 JP_COND(!fC)
				   }
		case 0xCA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP Z, %04X", addr);
					 JP_COND(fZ)
				   }
		case 0xDA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JP C, %04X", addr);
					 JP_COND(fC)
				   }
		#undef JP_COND
		#undef JP_OP

		// JR
		// ***************************************************************************************
		// no flags changed for all following operations
		#define JR_OP			signed char offset = (signed char) DMG::mmu.read8(PC++); DMG::tick_hardware(4); uint16_t value = PC + offset;
		#define JR_COND(cond)	if (cond) { PC &= 0xFF00; PC |= value & 0xFF; DMG::tick_hardware(4); PC = value; return 12; } else { return 8; }
		case 0x18: {
					 JR_OP;
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JR %04X", value);
					 PC = value; return 12;
				   } 
		case 0x20: {
					 JR_OP;
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JR NZ, %04X", value);
					 JR_COND(!fZ)
				   }
		case 0x30: {
					 JR_OP;
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JR NC, %04X", value);
					 JR_COND(!fC)
				   }
		case 0x28: {
					 JR_OP;
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JR Z, %04X", value);
					 JR_COND(fZ)
				   }
		case 0x38: {
					 JR_OP;
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "JR C, %04X", value);
					 JR_COND(fC)
				   }
		#undef JR_COND
		#undef JR_OP

		// RLCA
		// ***************************************************************************************
		case 0x07: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLCA");
					 uint8_t value = ((A << 1) & 0b11111110) | ((A >> 7) & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRCA
		// ***************************************************************************************
		case 0x0F: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRCA");
					 uint8_t value = ((A & 0b11111110) >> 1) | ((A & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// RLA
		// ***************************************************************************************
		case 0x17: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLA");
					 uint8_t value = ((A & 0b01111111) << 1) | (fC & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRA
		// ***************************************************************************************
		case 0x1F: {
					 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRA");
					 uint8_t value = ((A & 0b11111110) >> 1) | ((fC & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// ***************************************************************************************
		case 0xCB:
			opcode = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
			switch (opcode)
			{
				// RLC r8
				// ***************************************************************************************
				#define RLC_OP(r8)	uint8_t value = (((r8) << 1) & 0b11111110) | (((r8) >> 7) & 1); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x80;

				case 0x00: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC B"); RLC_OP(B); B = value; return 8; }
				case 0x01: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC C"); RLC_OP(C); C = value; return 8; }
				case 0x02: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC D"); RLC_OP(D); D = value; return 8; }
				case 0x03: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC E"); RLC_OP(E); E = value; return 8; }
				case 0x04: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC H"); RLC_OP(H); H = value; return 8; }
				case 0x05: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC L"); RLC_OP(L); L = value; return 8; }
				case 0x06: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC (HL)");
							 uint16_t addr = REG_HL;
							 uint8_t _HL_ = DMG::mmu.read8(addr); DMG::tick_hardware(4);
							 RLC_OP(_HL_);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x07: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RLC A"); RLC_OP(A); A = value; return 8; }
				#undef RLC_OP

				// RRC r8
				// ***************************************************************************************
				#define RRC_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | (((r8) & 1) << 7); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x08: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC B"); RRC_OP(B); B = value; return 8; }
				case 0x09: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC C"); RRC_OP(C); C = value; return 8; }
				case 0x0A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC D"); RRC_OP(D); D = value; return 8; }
				case 0x0B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC E"); RRC_OP(E); E = value; return 8; }
				case 0x0C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC H"); RRC_OP(H); H = value; return 8; }
				case 0x0D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC L"); RRC_OP(L); L = value; return 8; }
				case 0x0E: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC (HL)");
							 uint16_t addr = REG_HL;
							 uint8_t _HL_ = DMG::mmu.read8(addr); DMG::tick_hardware(4);
							 RRC_OP(_HL_);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x0F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RRC A"); RRC_OP(A); A = value; return 8; }
				#undef RRC_OP

				// RL r8
				// ***************************************************************************************
				#define RL_OP(r8)	uint8_t value = (((r8) & 0b01111111) << 1) | (fC & 1); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = ((r8) & 0x80) != 0;

				case 0x10: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL B"); RL_OP(B); B = value; return 8; }
				case 0x11: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL C"); RL_OP(C); C = value; return 8; }
				case 0x12: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL D"); RL_OP(D); D = value; return 8; }
				case 0x13: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL E"); RL_OP(E); E = value; return 8; }
				case 0x14: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL H"); RL_OP(H); H = value; return 8; }
				case 0x15: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL L"); RL_OP(L); L = value; return 8; }
				case 0x16: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL (HL)");
							 uint16_t addr = REG_HL;
							 RL_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x17: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RL A"); RL_OP(A); A = value; return 8; }
				#undef RL_OP

				// RR r8
				// ***************************************************************************************
				#define RR_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | ((fC & 1) << 7); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x18: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR B"); RR_OP(B); B = value; return 8; }
				case 0x19: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR C"); RR_OP(C); C = value; return 8; }
				case 0x1A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR D"); RR_OP(D); D = value; return 8; }
				case 0x1B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR E"); RR_OP(E); E = value; return 8; }
				case 0x1C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR H"); RR_OP(H); H = value; return 8; }
				case 0x1D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR L"); RR_OP(L); L = value; return 8; }
				case 0x1E: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR (HL)");
							 uint16_t addr = REG_HL;
							 RR_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x1F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RR A"); RR_OP(A); A = value; return 8; }
				#undef RR_OP

				// SLA r8
				// ***************************************************************************************
				#define SLA_OP(r8)	uint8_t value = ((r8) << 1) & 0xFE; \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x80;

				case 0x20: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA B"); SLA_OP(B); B = value; return 8; }
				case 0x21: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA C"); SLA_OP(C); C = value; return 8; }
				case 0x22: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA D"); SLA_OP(D); D = value; return 8; }
				case 0x23: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA E"); SLA_OP(E); E = value; return 8; }
				case 0x24: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA H"); SLA_OP(H); H = value; return 8; }
				case 0x25: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA L"); SLA_OP(L); L = value; return 8; }
				case 0x26: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA (HL)");
							 uint16_t addr = REG_HL;
							 SLA_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x27: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SLA A"); SLA_OP(A); A = value; return 8; }
				#undef SLA_OP

				// SRA r8
				// ***************************************************************************************
				#define SRA_OP(r8)	uint8_t value = (((r8) >> 1) & 0x7F) | ((r8) & 0x80); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x28: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA B"); SRA_OP(B); B = value; return 8; }
				case 0x29: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA C"); SRA_OP(C); C = value; return 8; }
				case 0x2A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA D"); SRA_OP(D); D = value; return 8; }
				case 0x2B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA E"); SRA_OP(E); E = value; return 8; }
				case 0x2C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA H"); SRA_OP(H); H = value; return 8; }
				case 0x2D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA L"); SRA_OP(L); L = value; return 8; }
				case 0x2E: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA (HL)");
							 uint16_t addr = REG_HL;
							 SRA_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x2F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRA A"); SRA_OP(A); A = value; return 8; }
				#undef SRA_OP

				// SWAP r8
				// ***************************************************************************************
				#define SWAP_OP(r8)	uint8_t value = (((r8) << 4) & 0xF0) | (((r8) >> 4) & 0x0F); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = false;

				case 0x30: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP B"); SWAP_OP(B); B = value; return 8; }
				case 0x31: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP C"); SWAP_OP(C); C = value; return 8; }
				case 0x32: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP D"); SWAP_OP(D); D = value; return 8; }
				case 0x33: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP E"); SWAP_OP(E); E = value; return 8; }
				case 0x34: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP H"); SWAP_OP(H); H = value; return 8; }
				case 0x35: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP L"); SWAP_OP(L); L = value; return 8; }
				case 0x36: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP (HL)");
							 uint16_t addr = REG_HL;
							 SWAP_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x37: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SWAP A"); SWAP_OP(A); A = value; return 8; }
				#undef SWAP_OP

				// SRL r8
				// ***************************************************************************************
				#define SRL_OP(r8)	uint8_t value = ((r8) >> 1) & 0x7F; \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x38: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL B"); SRL_OP(B); B = value; return 8; }
				case 0x39: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL C"); SRL_OP(C); C = value; return 8; }
				case 0x3A: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL D"); SRL_OP(D); D = value; return 8; }
				case 0x3B: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL E"); SRL_OP(E); E = value; return 8; }
				case 0x3C: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL H"); SRL_OP(H); H = value; return 8; }
				case 0x3D: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL L"); SRL_OP(L); L = value; return 8; }
				case 0x3E: {
							 CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL (HL)");
							 uint16_t addr = REG_HL;
							 SRL_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x3F: { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SRL A"); SRL_OP(A); A = value; return 8; }
				#undef SRL_OP

				// BIT b3, r8
				// ***************************************************************************************
				case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
				case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
				case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
				case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
				case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67:
				case 0x68: case 0x69: case 0x6A: case 0x6B: case 0x6C: case 0x6D: case 0x6E: case 0x6F:
				case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
				case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
				{
					uint8_t operand = opcode & 0b111;
					uint8_t bit = opcode >> 3 & 0b111;
					fN = false; fH = true;
					if (operand == 0) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, B", bit); fZ = (B & (1 << bit)) == 0; return 8; }
					else if (operand == 1) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, C", bit); fZ = (C & (1 << bit)) == 0; return 8; }
					else if (operand == 2) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, D", bit); fZ = (D & (1 << bit)) == 0; return 8; }
					else if (operand == 3) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, E", bit); fZ = (E & (1 << bit)) == 0; return 8; }
					else if (operand == 4) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, H", bit); fZ = (H & (1 << bit)) == 0; return 8; }
					else if (operand == 5) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, L", bit); fZ = (L & (1 << bit)) == 0; return 8; }
					else if (operand == 6) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, (HL)", bit); fZ = (DMG::mmu.read8(REG_HL) & (1 << bit)) == 0; DMG::tick_hardware(4); return 12; }
					else if (operand == 7) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "BIT %d, A", bit); fZ = (A & (1 << bit)) == 0; return 8; }
					return 8;
				}

				// RES b3, r8
				// ***************************************************************************************
				case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87:
				case 0x88: case 0x89: case 0x8A: case 0x8B: case 0x8C: case 0x8D: case 0x8E: case 0x8F:
				case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
				case 0x98: case 0x99: case 0x9A: case 0x9B: case 0x9C: case 0x9D: case 0x9E: case 0x9F:
				case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5: case 0xA6: case 0xA7:
				case 0xA8: case 0xA9: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
				case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
				case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
				{
					uint8_t operand = opcode & 0b111;
					uint8_t bit = opcode >> 3 & 0b111;
					if (operand == 0) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, B", bit); B &= ~(1 << bit); return 8; }
					else if (operand == 1) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, C", bit); C &= ~(1 << bit); return 8; }
					else if (operand == 2) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, D", bit); D &= ~(1 << bit); return 8; }
					else if (operand == 3) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, E", bit); E &= ~(1 << bit); return 8; }
					else if (operand == 4) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, H", bit); H &= ~(1 << bit); return 8; }
					else if (operand == 5) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, L", bit); L &= ~(1 << bit); return 8; }
					else if (operand == 6) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, (HL)", bit); uint8_t result = DMG::mmu.read8(REG_HL) & ~(1 << bit); DMG::tick_hardware(4); DMG::mmu.write8(REG_HL, result); return 16; }
					else if (operand == 7) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "RES %d, A", bit); A &= ~(1 << bit); return 8; }
					else { return 8; }
				}

				// SET b3, r8
				// ***************************************************************************************
				case 0xC0: case 0xC1: case 0xC2: case 0xC3: case 0xC4: case 0xC5: case 0xC6: case 0xC7:
				case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xCC: case 0xCD: case 0xCE: case 0xCF:
				case 0xD0: case 0xD1: case 0xD2: case 0xD3: case 0xD4: case 0xD5: case 0xD6: case 0xD7:
				case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF:
				case 0xE0: case 0xE1: case 0xE2: case 0xE3: case 0xE4: case 0xE5: case 0xE6: case 0xE7:
				case 0xE8: case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0xED: case 0xEE: case 0xEF:
				case 0xF0: case 0xF1: case 0xF2: case 0xF3: case 0xF4: case 0xF5: case 0xF6: case 0xF7:
				case 0xF8: case 0xF9: case 0xFA: case 0xFB: case 0xFC: case 0xFD: case 0xFE: case 0xFF:
				{
					uint8_t operand = opcode & 0b111;
					uint8_t bit = opcode >> 3 & 0b111;
					if (operand == 0) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, B", bit); B |= (1 << bit); return 8; }
					else if (operand == 1) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, C", bit); C |= (1 << bit); return 8; }
					else if (operand == 2) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, D", bit); D |= (1 << bit); return 8; }
					else if (operand == 3) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, E", bit); E |= (1 << bit); return 8; }
					else if (operand == 4) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, H", bit); H |= (1 << bit); return 8; }
					else if (operand == 5) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, L", bit); L |= (1 << bit); return 8; }
					else if (operand == 6) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, (HL)", bit); uint8_t result = DMG::mmu.read8(REG_HL) | (1 << bit); DMG::tick_hardware(4); DMG::mmu.write8(REG_HL, result); return 16; }
					else if (operand == 7) { CPU_LOG(DMG::must_log, opcode, opcode_pc, "SET %d, A", bit); A |= (1 << bit); return 8; }
					else { return 8; }
				}

				// ***************************************************************************************
				default:
					printf("Unimplemented instruction 1%02X at $%04X, exiting.", opcode, PC);
					exit(0);
					return 0;
			}
			break;

		// ***************************************************************************************
		default:
			printf("Unimplemented instruction %02X at $%04X, exiting.", opcode, PC);
			exit(0);
			return 0;

		case 0xD3:
		case 0xDB:
		case 0xDD:
		case 0xE3:
		case 0xE4:
		case 0xEB:
		case 0xEC:
		case 0xED:
		case 0xF4:
		case 0xFC:
		case 0xFD:
			printf("Illegal opcode %02X at $%04X, exiting.\n", opcode, PC);
			exit(0);
			return 4;
	}
}