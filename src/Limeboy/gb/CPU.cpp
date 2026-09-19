#include "Limeboy/GB.hpp"

using namespace Limeboy;

#define write_SP_u16(value)		SP--; \
								DMG::tick_hardware(4); \
								\
								SP--; \
								DMG::mmu.write8(SP+1, value >> 8 & 0xFF); \
								DMG::mmu.write8(SP, value & 0xFF);

#define IF	DMG::mmu.memory[0xFF0F]
#define IE	DMG::mmu.memory[0xFFFF]

size_t Limeboy::DMG::CPU::handle_interrupts()
{
	for (int i = 0; i < 5; i++)
	{
		const uint8_t mask = 1 << i;
		if ((IF & IE) & mask)
		{
			fHALT = false;
			if (fIME)
			{
				IF &= ~mask;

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

				printf("[INT] %s\n", i == 4 ? "Joypad" : i == 3 ? "Serial" : i == 2 ? "Timer" : i == 1 ? "STAT" : "VBlank");
				return 20;
			}
		}
	}

	return 0;
}

size_t Limeboy::DMG::CPU::run()
{
	if (fHALT && (fIME || (IF & IE & 0x1F) == 0)) { DMG::tick_hardware(4); return 4; }

	uint8_t opcode;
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
		case 0x00: DMG::log("NOP"); return 4;
		case 0x10:
			{
				DMG::log("STOP");
				// Button not held (JOYP), speed switch not requested (KEY1)
				fSTOP = true;
				if ((IE & IF) != 0)
				{
					DMG::mmu.read8(PC++);
					DMG::tick_hardware(4);
					return 8;
				}
				mmu.memory[0xFF04] = 0; // reset DIV
				return 4;
			}
		case 0xFB: DMG::log("EI"); fIME = true; return 4;
		case 0xF3: DMG::log("DI"); fIME = false; return 4;
		case 0x37: DMG::log("SCF"); fN = false; fH = false; fC = true; return 4;
		case 0x2F: DMG::log("CPL"); A = ~A; fN = true; fH = true; return 4;
		case 0x3F: DMG::log("CCF"); fN = false; fH = false; fC = !fC; return 4;
		case 0x27:
			{
				DMG::log("DAA");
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

		case 0xC9: DMG::log("RET"); RET; return 12;
		case 0xD9: DMG::log("RETI"); fIME = true; RET; return 12;
		case 0xC0: DMG::log("RET NZ"); if (!fZ) { RET; return 12; } else { return 4; }
		case 0xD0: DMG::log("RET NC"); if (!fC) { RET; return 12; } else { return 4; }
		case 0xC8: DMG::log("RET Z"); if (fZ) { RET; return 12; } else { return 4; }
		case 0xD8: DMG::log("RET C"); if (fC) { RET; return 12; } else { return 4; }

		// RST
		// ***************************************************************************************
		case 0xC7: DMG::log("RST $00"); write_SP_u16(PC); PC = 0x00; return 16;
		case 0xD7: DMG::log("RST $10"); write_SP_u16(PC); PC = 0x10; return 16;
		case 0xE7: DMG::log("RST $20"); write_SP_u16(PC); PC = 0x20; return 16;
		case 0xF7: DMG::log("RST $30"); write_SP_u16(PC); PC = 0x30; return 16;
		case 0xCF: DMG::log("RST $08"); write_SP_u16(PC); PC = 0x08; return 16;
		case 0xDF: DMG::log("RST $18"); write_SP_u16(PC); PC = 0x18; return 16;
		case 0xEF: DMG::log("RST $28"); write_SP_u16(PC); PC = 0x28; return 16;
		case 0xFF: DMG::log("RST $38"); write_SP_u16(PC); PC = 0x38; return 16;

		// ADD HL
		// ***************************************************************************************
		#define ADD_HL_OP(r16)	uint16_t value = r16; \
								uint16_t HL = (H << 8) | L; \
								fN = false; \
								fH = ((HL & 0x0FFF) + (value & 0x0FFF)) > 0x0FFF; \
								fC = HL + value > 0xFFFF; \
								HL += value; \
								L = HL & 0xFF; \
								DMG::tick_hardware(4); \
								H = HL >> 8 & 0xFF;

		case 0x09: { DMG::log("ADD HL, BC"); ADD_HL_OP((B << 8) | C); return 8; }
		case 0x19: { DMG::log("ADD HL, DE"); ADD_HL_OP((D << 8) | E); return 8; }
		case 0x29: { DMG::log("ADD HL, HL"); ADD_HL_OP((H << 8) | L); return 8; }
		case 0x39: { DMG::log("ADD HL, SP"); ADD_HL_OP(SP); return 8; }

		// ADD SP, s8
		// ***************************************************************************************
		case 0xE8: {
					 signed char offset = (signed char) DMG::mmu.read8(PC++);
					 DMG::tick_hardware(4);
					 DMG::log("ADD SP, %02X", offset);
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
					 DMG::log("LD HL, SP+%02X", offset);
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

		case 0x80: { DMG::log("ADD A, B"); ADD_OP(B); return 4; }
		case 0x81: { DMG::log("ADD A, C"); ADD_OP(C); return 4; }
		case 0x82: { DMG::log("ADD A, D"); ADD_OP(D); return 4; }
		case 0x83: { DMG::log("ADD A, E"); ADD_OP(E); return 4; }
		case 0x84: { DMG::log("ADD A, H"); ADD_OP(H); return 4; }
		case 0x85: { DMG::log("ADD A, L"); ADD_OP(L); return 4; }
		case 0x86: { DMG::log("ADD A, (HL)"); uint16_t HL = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); ADD_OP(HL); return 8; }
		case 0x87: { DMG::log("ADD A, A"); ADD_OP(A); return 4; }

		case 0xC6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("ADD A, %02X", n8); ADD_OP(n8); return 8; }
		#undef ADD_OP

		// ADC
		// ***************************************************************************************
		#define ADC_OP(r8)	const int value = A + (r8) + fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) + fC > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x88: { DMG::log("ADC A, B"); ADC_OP(B); return 4; }
		case 0x89: { DMG::log("ADC A, C"); ADC_OP(C); return 4; }
		case 0x8A: { DMG::log("ADC A, D"); ADC_OP(D); return 4; }
		case 0x8B: { DMG::log("ADC A, E"); ADC_OP(E); return 4; }
		case 0x8C: { DMG::log("ADC A, H"); ADC_OP(H); return 4; }
		case 0x8D: { DMG::log("ADC A, L"); ADC_OP(L); return 4; }
		case 0x8E: { DMG::log("ADC A, (HL)"); uint16_t HL = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); ADC_OP(HL); return 8; }
		case 0x8F: { DMG::log("ADC A, A"); ADC_OP(A); return 4; }

		case 0xCE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("ADC A, %02X", n8); ADC_OP(n8); return 8; }
		#undef ADC_OP

		// SUB
		// ***************************************************************************************
		#define SUB_OP(r8)	const int value = A - (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
							fC = value < 0; \
							A = value;

		case 0x90: { DMG::log("SUB A, B"); SUB_OP(B); return 4; }
		case 0x91: { DMG::log("SUB A, C"); SUB_OP(C); return 4; }
		case 0x92: { DMG::log("SUB A, D"); SUB_OP(D); return 4; }
		case 0x93: { DMG::log("SUB A, E"); SUB_OP(E); return 4; }
		case 0x94: { DMG::log("SUB A, H"); SUB_OP(H); return 4; }
		case 0x95: { DMG::log("SUB A, L"); SUB_OP(L); return 4; }
		case 0x96: { DMG::log("SUB A, (HL)"); uint16_t HL = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); SUB_OP(HL); return 8; }
		case 0x97: { DMG::log("SUB A, A"); SUB_OP(A); return 4; }

		case 0xD6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("SUB A, %02X", n8); SUB_OP(n8); return 8; }
		#undef SUB_OP

		// SBC
		// ***************************************************************************************
		#define SBC_OP(r8)	const int value = A - (r8) - fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) - fC < 0x00; \
							fC = value < 0; \
							A = static_cast<uint8_t>(value);

		case 0x98: { DMG::log("SBC A, B"); SBC_OP(B); return 4; }
		case 0x99: { DMG::log("SBC A, C"); SBC_OP(C); return 4; }
		case 0x9A: { DMG::log("SBC A, D"); SBC_OP(D); return 4; }
		case 0x9B: { DMG::log("SBC A, E"); SBC_OP(E); return 4; }
		case 0x9C: { DMG::log("SBC A, H"); SBC_OP(H); return 4; }
		case 0x9D: { DMG::log("SBC A, L"); SBC_OP(L); return 4; }
		case 0x9E: { DMG::log("SBC A, (HL)"); uint16_t HL = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); SBC_OP(HL); return 8; }
		case 0x9F: { DMG::log("SBC A, A"); SBC_OP(A); return 4; }

		case 0xDE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("SBC A, %02X", n8); SBC_OP(n8); return 8; }
		#undef SBC_OP

		// INC r8
		// ***************************************************************************************
		#define INC_OP(r8)	const uint8_t value = (r8) + 1; \
							fZ = value == 0; \
							fN = false; \
							fH = (((r8) & 0x0F) + 1) > 0x0F; \
							/* carry not set ? */

		case 0x04: { DMG::log("INC B"); INC_OP(B); B = value; return 4; }
		case 0x0C: { DMG::log("INC C"); INC_OP(C); C = value; return 4; }
		case 0x14: { DMG::log("INC D"); INC_OP(D); D = value; return 4; }
		case 0x1C: { DMG::log("INC E"); INC_OP(E); E = value; return 4; }
		case 0x24: { DMG::log("INC H"); INC_OP(H); H = value; return 4; }
		case 0x2C: { DMG::log("INC L"); INC_OP(L); L = value; return 4; }
		case 0x34: {
					 DMG::log("INC (HL)");
					 uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4);
					 INC_OP(_HL_);
					 DMG::mmu.write8((H << 8) | L, value);
					 return 12;
				   }
		case 0x3C: { DMG::log("INC A"); INC_OP(A); A = value; return 4; }
		#undef INC_OP

		// DEC r8
		// ***************************************************************************************
		#define DEC_OP(r8)	const uint8_t value = (r8) - 1; \
							fZ = value == 0; \
							fN = true; \
							fH = (((r8) & 0x0F) - 1) < 0x00; \
							/* carry not set ? */

		case 0x05: { DMG::log("DEC B"); DEC_OP(B); B = value; return 4; }
		case 0x0D: { DMG::log("DEC C"); DEC_OP(C); C = value; return 4; }
		case 0x15: { DMG::log("DEC D"); DEC_OP(D); D = value; return 4; }
		case 0x1D: { DMG::log("DEC E"); DEC_OP(E); E = value; return 4; }
		case 0x25: { DMG::log("DEC H"); DEC_OP(H); H = value; return 4; }
		case 0x2D: { DMG::log("DEC L"); DEC_OP(L); L = value; return 4; }
		case 0x35: {
					 DMG::log("DEC (HL)");
					 uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4);
					 DEC_OP(_HL_);
					 DMG::mmu.write8((H << 8) | L, value);
					 return 12;
				   }
		case 0x3D: { DMG::log("DEC A"); DEC_OP(A); A = value; return 4; }
		#undef DEC_OP

		// INC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define INC_OP(A, B)	uint16_t value = (A << 8) | B; \
								value++; \
								B = value & 0xFF; \
								DMG::tick_hardware(4); \
								A = value >> 8 & 0xFF;

		case 0x03: { DMG::log("INC BC"); INC_OP(B, C); return 8; }
		case 0x13: { DMG::log("INC DE"); INC_OP(D, E); return 8; }
		case 0x23: { DMG::log("INC HL"); INC_OP(H, L); return 8; }
		case 0x33: { DMG::log("INC SP"); uint16_t value = SP+1; SP &= 0xFF00; SP |= value & 0x00FF; DMG::tick_hardware(4); SP &= 0x00FF; SP |= value & 0xFF00; return 8; }
		#undef INC_OP

		// DEC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define DEC_OP(A, B)	uint16_t value = (A << 8) | B; \
								value--; \
								B = value & 0xFF; \
								DMG::tick_hardware(4); \
								A = value >> 8 & 0xFF;

		case 0x0B: { DMG::log("DEC BC"); DEC_OP(B, C); return 8; }
		case 0x1B: { DMG::log("DEC DE"); DEC_OP(D, E); return 8; }
		case 0x2B: { DMG::log("DEC HL"); DEC_OP(H, L); return 8; }
		case 0x3B: { DMG::log("DEC SP"); uint16_t value = SP-1; SP &= 0xFF00; SP |= value & 0x00FF; DMG::tick_hardware(4); SP &= 0x00FF; SP |= value & 0xFF00; return 8; }
		#undef DEC_OP

		// AND
		// ***************************************************************************************
		#define AND_OP(r8)	A &= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = true; \
							fC = false;

		case 0xA0: { DMG::log("AND A, B"); AND_OP(B); return 4; }
		case 0xA1: { DMG::log("AND A, C"); AND_OP(C); return 4; }
		case 0xA2: { DMG::log("AND A, D"); AND_OP(D); return 4; }
		case 0xA3: { DMG::log("AND A, E"); AND_OP(E); return 4; }
		case 0xA4: { DMG::log("AND A, H"); AND_OP(H); return 4; }
		case 0xA5: { DMG::log("AND A, L"); AND_OP(L); return 4; }
		case 0xA6: { DMG::log("AND A, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); AND_OP(_HL_); return 8; }
		case 0xA7: { DMG::log("AND A, A"); AND_OP(A); return 4; }
		case 0xE6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("AND A, %02X", n8); AND_OP(n8); return 8; }
		#undef AND_OP

		// XOR
		// ***************************************************************************************
		#define XOR_OP(r8)	A ^= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xA8: { DMG::log("XOR A, B"); XOR_OP(B); return 4; }
		case 0xA9: { DMG::log("XOR A, C"); XOR_OP(C); return 4; }
		case 0xAA: { DMG::log("XOR A, D"); XOR_OP(D); return 4; }
		case 0xAB: { DMG::log("XOR A, E"); XOR_OP(E); return 4; }
		case 0xAC: { DMG::log("XOR A, H"); XOR_OP(H); return 4; }
		case 0xAD: { DMG::log("XOR A, L"); XOR_OP(L); return 4; }
		case 0xAE: { DMG::log("XOR A, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); XOR_OP(_HL_); return 8; }
		case 0xAF: { DMG::log("XOR A, A"); XOR_OP(A); return 4; }
		case 0xEE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("XOR A, %02X", n8); XOR_OP(n8); return 8; }
		#undef XOR_OP

		// OR
		// ***************************************************************************************
		#define OR_OP(r8)	A |= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xB0: { DMG::log("OR A, B"); OR_OP(B); return 4; }
		case 0xB1: { DMG::log("OR A, C"); OR_OP(C); return 4; }
		case 0xB2: { DMG::log("OR A, D"); OR_OP(D); return 4; }
		case 0xB3: { DMG::log("OR A, E"); OR_OP(E); return 4; }
		case 0xB4: { DMG::log("OR A, H"); OR_OP(H); return 4; }
		case 0xB5: { DMG::log("OR A, L"); OR_OP(L); return 4; }
		case 0xB6: { DMG::log("OR A, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); OR_OP(_HL_); return 8; }
		case 0xB7: { DMG::log("OR A, A"); OR_OP(A); return 4; }
		case 0xF6: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("OR A, %02X", n8); OR_OP(n8); return 8; }
		#undef OR_OP

		// CP
		// ***************************************************************************************
		#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
							fN = true; \
							fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
							fC = A - (r8) < 0x00; \

		case 0xB8: { DMG::log("CP A, B"); CP_OP(B); return 4; }
		case 0xB9: { DMG::log("CP A, C"); CP_OP(C); return 4; }
		case 0xBA: { DMG::log("CP A, D"); CP_OP(D); return 4; }
		case 0xBB: { DMG::log("CP A, E"); CP_OP(E); return 4; }
		case 0xBC: { DMG::log("CP A, H"); CP_OP(H); return 4; }
		case 0xBD: { DMG::log("CP A, L"); CP_OP(L); return 4; }
		case 0xBE: { DMG::log("CP A, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); CP_OP(_HL_); return 8; }
		case 0xBF: { DMG::log("CP A, A"); CP_OP(A); return 4; }
		case 0xFE: { const uint8_t n8 = DMG::mmu.read8(PC++); DMG::tick_hardware(4); DMG::log("CP A, %02X", n8); CP_OP(n8); return 8; }
		#undef CP_OP

		// LDH n8, A
		// ***************************************************************************************
		case 0xE0: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LDH $FF%02X, A", value);
					 DMG::mmu.write8(0xFF00 | value, A);
					 return 12;
					 // no flags changed
				   }

		// LDH A, n8
		// ***************************************************************************************
		// no flags changed
		case 0xF0: {
					 const uint8_t value = DMG::mmu.read8(PC); PC++; DMG::tick_hardware(4);
					 DMG::log("LDH A, $FF%02X", value);
					 A = DMG::mmu.read8(0xFF00 | value); DMG::tick_hardware(4);
					 return 12;
				   }

		// LDH (C), A
		// ***************************************************************************************
		// no flags changed
		case 0xE2: {
					 DMG::log("LDH $FF%02X, A", C);
					 DMG::mmu.write8(0xFF00 | C, A);
					 return 8;
				   }

		// LDH A, (C)
		// ***************************************************************************************
		// no flags changed
		case 0xF2: {
					 DMG::log("LDH A, $FF%02X", C);
					 A = DMG::mmu.read8(0xFF00 | C); DMG::tick_hardware(4);
					 return 8;
				   }

		// LD n16, A
		// ***************************************************************************************
		// no flags changed
		case 0xEA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("LD %04X, A", addr);
					 DMG::mmu.write8(addr, A);
					 return 16;
				   }

		// LD A, n16
		// ***************************************************************************************
		// no flags changed
		case 0xFA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("LD A, %04X", addr);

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
					 DMG::log("LD BC, %04X", (B << 8) | C);
					 return 12;
				   }
		case 0x11: {
					 E = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 D = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD DE, %04X", (D << 8) | E);
					 return 12;
				   }
		case 0x21: {
					 L = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 H = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD HL, %04X", (H << 8) | L);
					 return 12;
				   }
		case 0x31: {
					 SP &= 0xFF00; SP |= DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 SP &= 0x00FF; SP |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("LD SP, %04X", SP);
					 return 12;
				   }

		// LD SP, HL
		// ***************************************************************************************
		// no flags changed
		case 0xF9: {
					 SP &= 0xFF00; SP |= L; DMG::tick_hardware(4);
					 SP &= 0x00FF; SP |= H << 8; DMG::tick_hardware(4);
					 DMG::log("LD SP, HL");
					 return 12;
				   }

		// LD n16, SP
		// ***************************************************************************************
		// no flags changed
		case 0x08: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("LD %04X, SP", addr);
					 DMG::mmu.write8(addr++, SP & 0xFF);
					 DMG::mmu.write8(addr, SP >> 8 & 0xFF);
					 return 20;
				   }

		// LD r8, n8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x06: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD B, %02X", value);
					 B = value;
					 return 8;
				   }
		case 0x0E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD C, %02X", value);
					 C = value;
					 return 8;
				   }
		case 0x16: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD D, %02X", value);
					 D = value;
					 return 8;
				   }
		case 0x1E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD E, %02X", value);
					 E = value;
					 return 8;
				   }
		case 0x26: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD H, %02X", value);
					 H = value;
					 return 8;
				   }
		case 0x2E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD L, %02X", value);
					 L = value;
					 return 8;
				   }
		case 0x36: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD (HL), %02X", value);
					 DMG::mmu.write8((H << 8) | L, value);
					 return 12;
				   }
		case 0x3E: {
					 const uint8_t value = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 DMG::log("LD A, %02X", value);
					 A = value;
					 return 8;
				   }

		// LD A, r16mem
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x0A: {
					 DMG::log("LD A, (BC)");
					 A = DMG::mmu.read8((B << 8) | C); DMG::tick_hardware(4);
					 return 8;
				   }
		case 0x1A: {
					 DMG::log("LD A, (DE)");
					 A = DMG::mmu.read8((D << 8) | E); DMG::tick_hardware(4);
					 return 8;
				   }
		case 0x2A: {
					 DMG::log("LD A, (HL+)");
					 uint16_t HL = (H << 8) | L;
					 A = DMG::mmu.read8(HL); DMG::tick_hardware(4);
					 HL++;
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }
		case 0x3A: {
					 DMG::log("LD A, (HL-)");
					 uint16_t HL = (H << 8) | L;
					 A = DMG::mmu.read8(HL); DMG::tick_hardware(4);
					 HL--;
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }

		// LD r16mem, A
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x02: {
					 DMG::log("LD (BC), A");
					 DMG::mmu.write8((B << 8) | C, A);
					 return 8;
				   }
		case 0x12: {
					 DMG::log("LD (DE), A");
					 DMG::mmu.write8((D << 8) | E, A);
					 return 8;
				   }
		case 0x22: {
					 DMG::log("LD (HL+), A");
					 uint16_t HL = (H << 8) | L;
					 DMG::mmu.write8(HL++, A);
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }
		case 0x32: {
					 DMG::log("LD (HL-), A");
					 uint16_t HL = (H << 8) | L;
					 DMG::mmu.write8(HL--, A);
					 H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 return 8;
				   }

		// LD r8, r8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x40: { DMG::log("LD B, B"); B = B; return 4; }
		case 0x41: { DMG::log("LD B, C"); B = C; return 4; }
		case 0x42: { DMG::log("LD B, D"); B = D; return 4; }
		case 0x43: { DMG::log("LD B, E"); B = E; return 4; }
		case 0x44: { DMG::log("LD B, H"); B = H; return 4; }
		case 0x45: { DMG::log("LD B, L"); B = L; return 4; }
		case 0x46: { DMG::log("LD B, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); B = _HL_; return 8; }
		case 0x47: { DMG::log("LD B, A"); B = A; return 4; }

		case 0x48: { DMG::log("LD C, B"); C = B; return 4; }
		case 0x49: { DMG::log("LD C, C"); C = C; return 4; }
		case 0x4A: { DMG::log("LD C, D"); C = D; return 4; }
		case 0x4B: { DMG::log("LD C, E"); C = E; return 4; }
		case 0x4C: { DMG::log("LD C, H"); C = H; return 4; }
		case 0x4D: { DMG::log("LD C, L"); C = L; return 4; }
		case 0x4E: { DMG::log("LD C, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); C = _HL_; return 8; }
		case 0x4F: { DMG::log("LD C, A"); C = A; return 4; }

		case 0x50: { DMG::log("LD D, B"); D = B; return 4; }
		case 0x51: { DMG::log("LD D, C"); D = C; return 4; }
		case 0x52: { DMG::log("LD D, D"); D = D; return 4; }
		case 0x53: { DMG::log("LD D, E"); D = E; return 4; }
		case 0x54: { DMG::log("LD D, H"); D = H; return 4; }
		case 0x55: { DMG::log("LD D, L"); D = L; return 4; }
		case 0x56: { DMG::log("LD D, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); D = _HL_; return 8; }
		case 0x57: { DMG::log("LD D, A"); D = A; return 4; }

		case 0x58: { DMG::log("LD E, B"); E = B; return 4; }
		case 0x59: { DMG::log("LD E, C"); E = C; return 4; }
		case 0x5A: { DMG::log("LD E, D"); E = D; return 4; }
		case 0x5B: { DMG::log("LD E, E"); E = E; return 4; }
		case 0x5C: { DMG::log("LD E, H"); E = H; return 4; }
		case 0x5D: { DMG::log("LD E, L"); E = L; return 4; }
		case 0x5E: { DMG::log("LD E, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); E = _HL_; return 8; }
		case 0x5F: { DMG::log("LD E, A"); E = A; return 4; }

		case 0x60: { DMG::log("LD H, B"); H = B; return 4; }
		case 0x61: { DMG::log("LD H, C"); H = C; return 4; }
		case 0x62: { DMG::log("LD H, D"); H = D; return 4; }
		case 0x63: { DMG::log("LD H, E"); H = E; return 4; }
		case 0x64: { DMG::log("LD H, H"); H = H; return 4; }
		case 0x65: { DMG::log("LD H, L"); H = L; return 4; }
		case 0x66: { DMG::log("LD H, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); H = _HL_; return 8; }
		case 0x67: { DMG::log("LD H, A"); H = A; return 4; }

		case 0x68: { DMG::log("LD L, B"); L = B; return 4; }
		case 0x69: { DMG::log("LD L, C"); L = C; return 4; }
		case 0x6A: { DMG::log("LD L, D"); L = D; return 4; }
		case 0x6B: { DMG::log("LD L, E"); L = E; return 4; }
		case 0x6C: { DMG::log("LD L, H"); L = H; return 4; }
		case 0x6D: { DMG::log("LD L, L"); L = L; return 4; }
		case 0x6E: { DMG::log("LD L, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); L = _HL_; return 8; }
		case 0x6F: { DMG::log("LD L, A"); L = A; return 4; }

		case 0x70: { DMG::log("LD HL, B"); DMG::mmu.write8((H << 8) | L, B); return 8; }
		case 0x71: { DMG::log("LD HL, C"); DMG::mmu.write8((H << 8) | L, C); return 8; }
		case 0x72: { DMG::log("LD HL, D"); DMG::mmu.write8((H << 8) | L, D); return 8; }
		case 0x73: { DMG::log("LD HL, E"); DMG::mmu.write8((H << 8) | L, E); return 8; }
		case 0x74: { DMG::log("LD HL, H"); DMG::mmu.write8((H << 8) | L, H); return 8; }
		case 0x75: { DMG::log("LD HL, L"); DMG::mmu.write8((H << 8) | L, L); return 8; }
		case 0x76: { DMG::log("HALT"); fHALT = true; return 4; }
		case 0x77: { DMG::log("LD HL, A"); DMG::mmu.write8((H << 8) | L, A); return 8; }

		case 0x78: { DMG::log("LD A, B"); A = B; return 4; }
		case 0x79: { DMG::log("LD A, C"); A = C; return 4; }
		case 0x7A: { DMG::log("LD A, D"); A = D; return 4; }
		case 0x7B: { DMG::log("LD A, E"); A = E; return 4; }
		case 0x7C: { DMG::log("LD A, H"); A = H; return 4; }
		case 0x7D: { DMG::log("LD A, L"); A = L; return 4; }
		case 0x7E: { DMG::log("LD A, (HL)"); uint8_t _HL_ = DMG::mmu.read8((H << 8) | L); DMG::tick_hardware(4); A = _HL_; return 8; }
		case 0x7F: { DMG::log("LD A, A"); A = A; return 4; }

		// PUSH r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC5: { DMG::log("PUSH BC"); uint16_t reg = (B << 8) | C; write_SP_u16(reg); return 16; }
		case 0xD5: { DMG::log("PUSH DE"); uint16_t reg = (D << 8) | E; write_SP_u16(reg); return 16; }
		case 0xE5: { DMG::log("PUSH HL"); uint16_t reg = (H << 8) | L; write_SP_u16(reg); return 16; }
		case 0xF5: { DMG::log("PUSH AF"); uint16_t reg = (A << 8) | (fZ << 7) | (fN << 6) | (fH << 5) | (fC << 4); write_SP_u16(reg); return 16; }

		// POP r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC1: { DMG::log("POP BC"); C = DMG::mmu.read8(SP++); DMG::tick_hardware(4); B = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xD1: { DMG::log("POP DE"); E = DMG::mmu.read8(SP++); DMG::tick_hardware(4); D = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xE1: { DMG::log("POP HL"); L = DMG::mmu.read8(SP++); DMG::tick_hardware(4); H = DMG::mmu.read8(SP++); DMG::tick_hardware(4); return 12; }
		case 0xF1: {
					 DMG::log("POP AF");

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
		case 0xCD: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("CALL %04X", addr);
					 write_SP_u16(PC); PC = addr; return 24; // no flags changed
				   }

		#define CALL_COND(cond) if (cond) { write_SP_u16(PC); PC = addr; return 24; } else { return 12; }
		case 0xC4: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("CALL NZ, %04X", addr);
					 CALL_COND(!fZ)
				   }
		case 0xD4: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("CALL NC, %04X", addr);
					 CALL_COND(!fC)
				   }
		case 0xCC: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("CALL Z, %04X", addr);
					 CALL_COND(fZ)
				   }
		case 0xDC: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("CALL C, %04X", addr);
					 CALL_COND(fC)
				   }
		#undef CALL_COND

		// JP
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xE9: DMG::log("JP HL"); PC = (H << 8) | L; return 4;

		#define JP_COND(cond) if (cond) { PC &= 0xFF00; PC |= addr & 0xFF; DMG::tick_hardware(4); PC = addr; return 16; } else { return 12; }
		case 0xC3: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("JP %04X", addr);
					 PC &= 0xFF00; PC |= addr & 0xFF; DMG::tick_hardware(4); PC = addr; return 16;
				   }
		case 0xC2: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("JP NZ, %04X", addr);
					 JP_COND(!fZ)
				   }
		case 0xD2: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("JP NC, %04X", addr);
					 JP_COND(!fC)
				   }
		case 0xCA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("JP Z, %04X", addr);
					 JP_COND(fZ)
				   }
		case 0xDA: {
					 uint16_t addr = DMG::mmu.read8(PC++); DMG::tick_hardware(4);
					 addr |= DMG::mmu.read8(PC++) << 8; DMG::tick_hardware(4);
					 DMG::log("JP C, %04X", addr);
					 JP_COND(fC)
				   }
		#undef JP_COND

		// JR
		// ***************************************************************************************
		// no flags changed for all following operations
		#define JR_OP			signed char offset = (signed char) DMG::mmu.read8(PC++); DMG::tick_hardware(4); uint16_t value = PC + offset;
		#define JR_COND(cond)	if (cond) { PC &= 0xFF00; PC |= value & 0xFF; DMG::tick_hardware(4); PC = value; return 12; } else { return 8; }
		case 0x18: {
					 JR_OP;
					 DMG::log("JR %04X", value);
					 PC = value; return 12;
				   } 
		case 0x20: {
					 JR_OP;
					 DMG::log("JR NZ, %04X", value);
					 JR_COND(!fZ)
				   }
		case 0x30: {
					 JR_OP;
					 DMG::log("JR NC, %04X", value);
					 JR_COND(!fC)
				   }
		case 0x28: {
					 JR_OP;
					 DMG::log("JR Z, %04X", value);
					 JR_COND(fZ)
				   }
		case 0x38: {
					 JR_OP;
					 DMG::log("JR C, %04X", value);
					 JR_COND(fC)
				   }
		#undef JR_COND
		#undef JR_OP

		// RLCA
		// ***************************************************************************************
		case 0x07: {
					 DMG::log("RLCA");
					 uint8_t value = ((A << 1) & 0b11111110) | ((A >> 7) & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRCA
		// ***************************************************************************************
		case 0x0F: {
					 DMG::log("RRCA");
					 uint8_t value = ((A & 0b11111110) >> 1) | ((A & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// RLA
		// ***************************************************************************************
		case 0x17: {
					 DMG::log("RLA");
					 uint8_t value = ((A & 0b01111111) << 1) | (fC & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRA
		// ***************************************************************************************
		case 0x1F: {
					 DMG::log("RRA");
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

				case 0x00: { DMG::log("RLC B"); RLC_OP(B); B = value; return 8; }
				case 0x01: { DMG::log("RLC C"); RLC_OP(C); C = value; return 8; }
				case 0x02: { DMG::log("RLC D"); RLC_OP(D); D = value; return 8; }
				case 0x03: { DMG::log("RLC E"); RLC_OP(E); E = value; return 8; }
				case 0x04: { DMG::log("RLC H"); RLC_OP(H); H = value; return 8; }
				case 0x05: { DMG::log("RLC L"); RLC_OP(L); L = value; return 8; }
				case 0x06: {
							 DMG::log("RLC (HL)");
							 uint16_t addr = (H << 8) | L;
							 uint8_t _HL_ = DMG::mmu.read8(addr); DMG::tick_hardware(4);
							 RLC_OP(_HL_);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x07: { DMG::log("RLC A"); RLC_OP(A); A = value; return 8; }
				#undef RLC_OP

				// RRC r8
				// ***************************************************************************************
				#define RRC_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | (((r8) & 1) << 7); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x08: { DMG::log("RRC B"); RRC_OP(B); B = value; return 8; }
				case 0x09: { DMG::log("RRC C"); RRC_OP(C); C = value; return 8; }
				case 0x0A: { DMG::log("RRC D"); RRC_OP(D); D = value; return 8; }
				case 0x0B: { DMG::log("RRC E"); RRC_OP(E); E = value; return 8; }
				case 0x0C: { DMG::log("RRC H"); RRC_OP(H); H = value; return 8; }
				case 0x0D: { DMG::log("RRC L"); RRC_OP(L); L = value; return 8; }
				case 0x0E: {
							 DMG::log("RRC (HL)");
							 uint16_t addr = (H << 8) | L;
							 uint8_t _HL_ = DMG::mmu.read8(addr); DMG::tick_hardware(4);
							 RRC_OP(_HL_);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x0F: { DMG::log("RRC A"); RRC_OP(A); A = value; return 8; }
				#undef RRC_OP

				// RL r8
				// ***************************************************************************************
				#define RL_OP(r8)	uint8_t value = (((r8) & 0b01111111) << 1) | (fC & 1); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = ((r8) & 0x80) != 0;

				case 0x10: { DMG::log("RL B"); RL_OP(B); B = value; return 8; }
				case 0x11: { DMG::log("RL C"); RL_OP(C); C = value; return 8; }
				case 0x12: { DMG::log("RL D"); RL_OP(D); D = value; return 8; }
				case 0x13: { DMG::log("RL E"); RL_OP(E); E = value; return 8; }
				case 0x14: { DMG::log("RL H"); RL_OP(H); H = value; return 8; }
				case 0x15: { DMG::log("RL L"); RL_OP(L); L = value; return 8; }
				case 0x16: {
							 DMG::log("RL (HL)");
							 uint16_t addr = (H << 8) | L;
							 RL_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x17: { DMG::log("RL A"); RL_OP(A); A = value; return 8; }
				#undef RL_OP

				// RR r8
				// ***************************************************************************************
				#define RR_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | ((fC & 1) << 7); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x18: { DMG::log("RR B"); RR_OP(B); B = value; return 8; }
				case 0x19: { DMG::log("RR C"); RR_OP(C); C = value; return 8; }
				case 0x1A: { DMG::log("RR D"); RR_OP(D); D = value; return 8; }
				case 0x1B: { DMG::log("RR E"); RR_OP(E); E = value; return 8; }
				case 0x1C: { DMG::log("RR H"); RR_OP(H); H = value; return 8; }
				case 0x1D: { DMG::log("RR L"); RR_OP(L); L = value; return 8; }
				case 0x1E: {
							 DMG::log("RR (HL)");
							 uint16_t addr = (H << 8) | L;
							 RR_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x1F: { DMG::log("RR A"); RR_OP(A); A = value; return 8; }
				#undef RR_OP

				// SLA r8
				// ***************************************************************************************
				#define SLA_OP(r8)	uint8_t value = ((r8) << 1) & 0xFE; \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x80;

				case 0x20: { DMG::log("SLA B"); SLA_OP(B); B = value; return 8; }
				case 0x21: { DMG::log("SLA C"); SLA_OP(C); C = value; return 8; }
				case 0x22: { DMG::log("SLA D"); SLA_OP(D); D = value; return 8; }
				case 0x23: { DMG::log("SLA E"); SLA_OP(E); E = value; return 8; }
				case 0x24: { DMG::log("SLA H"); SLA_OP(H); H = value; return 8; }
				case 0x25: { DMG::log("SLA L"); SLA_OP(L); L = value; return 8; }
				case 0x26: {
							 DMG::log("SLA (HL)");
							 uint16_t addr = (H << 8) | L;
							 SLA_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x27: { DMG::log("SLA A"); SLA_OP(A); A = value; return 8; }
				#undef SLA_OP

				// SRA r8
				// ***************************************************************************************
				#define SRA_OP(r8)	uint8_t value = (((r8) >> 1) & 0x7F) | ((r8) & 0x80); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x28: { DMG::log("SRA B"); SRA_OP(B); B = value; return 8; }
				case 0x29: { DMG::log("SRA C"); SRA_OP(C); C = value; return 8; }
				case 0x2A: { DMG::log("SRA D"); SRA_OP(D); D = value; return 8; }
				case 0x2B: { DMG::log("SRA E"); SRA_OP(E); E = value; return 8; }
				case 0x2C: { DMG::log("SRA H"); SRA_OP(H); H = value; return 8; }
				case 0x2D: { DMG::log("SRA L"); SRA_OP(L); L = value; return 8; }
				case 0x2E: {
							 DMG::log("SRA (HL)");
							 uint16_t addr = (H << 8) | L;
							 SRA_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x2F: { DMG::log("SRA A"); SRA_OP(A); A = value; return 8; }
				#undef SRA_OP

				// SWAP r8
				// ***************************************************************************************
				#define SWAP_OP(r8)	uint8_t value = (((r8) << 4) & 0xF0) | (((r8) >> 4) & 0x0F); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = false;

				case 0x30: { DMG::log("SWAP B"); SWAP_OP(B); B = value; return 8; }
				case 0x31: { DMG::log("SWAP C"); SWAP_OP(C); C = value; return 8; }
				case 0x32: { DMG::log("SWAP D"); SWAP_OP(D); D = value; return 8; }
				case 0x33: { DMG::log("SWAP E"); SWAP_OP(E); E = value; return 8; }
				case 0x34: { DMG::log("SWAP H"); SWAP_OP(H); H = value; return 8; }
				case 0x35: { DMG::log("SWAP L"); SWAP_OP(L); L = value; return 8; }
				case 0x36: {
							 DMG::log("SWAP (HL)");
							 uint16_t addr = (H << 8) | L;
							 SWAP_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x37: { DMG::log("SWAP A"); SWAP_OP(A); A = value; return 8; }
				#undef SWAP_OP

				// SRL r8
				// ***************************************************************************************
				#define SRL_OP(r8)	uint8_t value = ((r8) >> 1) & 0x7F; \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = (r8) & 0x01;

				case 0x38: { DMG::log("SRL B"); SRL_OP(B); B = value; return 8; }
				case 0x39: { DMG::log("SRL C"); SRL_OP(C); C = value; return 8; }
				case 0x3A: { DMG::log("SRL D"); SRL_OP(D); D = value; return 8; }
				case 0x3B: { DMG::log("SRL E"); SRL_OP(E); E = value; return 8; }
				case 0x3C: { DMG::log("SRL H"); SRL_OP(H); H = value; return 8; }
				case 0x3D: { DMG::log("SRL L"); SRL_OP(L); L = value; return 8; }
				case 0x3E: {
							 DMG::log("SRL (HL)");
							 uint16_t addr = (H << 8) | L;
							 SRL_OP(DMG::mmu.read8(addr)); DMG::tick_hardware(4);
							 DMG::mmu.write8(addr, value);
							 return 16;
						   }
				case 0x3F: { DMG::log("SRL A"); SRL_OP(A); A = value; return 8; }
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
					if (operand == 0) { DMG::log("BIT %d, B", bit); fZ = (B & (1 << bit)) == 0; return 8; }
					else if (operand == 1) { DMG::log("BIT %d, C", bit); fZ = (C & (1 << bit)) == 0; return 8; }
					else if (operand == 2) { DMG::log("BIT %d, D", bit); fZ = (D & (1 << bit)) == 0; return 8; }
					else if (operand == 3) { DMG::log("BIT %d, E", bit); fZ = (E & (1 << bit)) == 0; return 8; }
					else if (operand == 4) { DMG::log("BIT %d, H", bit); fZ = (H & (1 << bit)) == 0; return 8; }
					else if (operand == 5) { DMG::log("BIT %d, L", bit); fZ = (L & (1 << bit)) == 0; return 8; }
					else if (operand == 6) { DMG::log("BIT %d, (HL)", bit); fZ = (DMG::mmu.read8((H << 8) | L) & (1 << bit)) == 0; DMG::tick_hardware(4); return 12; }
					else if (operand == 7) { DMG::log("BIT %d, A", bit); fZ = (A & (1 << bit)) == 0; return 8; }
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
					if (operand == 0) { DMG::log("RES %d, B", bit); B &= ~(1 << bit); return 8; }
					else if (operand == 1) { DMG::log("RES %d, C", bit); C &= ~(1 << bit); return 8; }
					else if (operand == 2) { DMG::log("RES %d, D", bit); D &= ~(1 << bit); return 8; }
					else if (operand == 3) { DMG::log("RES %d, E", bit); E &= ~(1 << bit); return 8; }
					else if (operand == 4) { DMG::log("RES %d, H", bit); H &= ~(1 << bit); return 8; }
					else if (operand == 5) { DMG::log("RES %d, L", bit); L &= ~(1 << bit); return 8; }
					else if (operand == 6) { DMG::log("RES %d, (HL)", bit); uint8_t result = DMG::mmu.read8((H << 8) | L) & ~(1 << bit); DMG::tick_hardware(4); DMG::mmu.write8((H << 8) | L, result); return 16; }
					else if (operand == 7) { DMG::log("RES %d, A", bit); A &= ~(1 << bit); return 8; }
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
					if (operand == 0) { DMG::log("SET %d, B", bit); B |= (1 << bit); return 8; }
					else if (operand == 1) { DMG::log("SET %d, C", bit); C |= (1 << bit); return 8; }
					else if (operand == 2) { DMG::log("SET %d, D", bit); D |= (1 << bit); return 8; }
					else if (operand == 3) { DMG::log("SET %d, E", bit); E |= (1 << bit); return 8; }
					else if (operand == 4) { DMG::log("SET %d, H", bit); H |= (1 << bit); return 8; }
					else if (operand == 5) { DMG::log("SET %d, L", bit); L |= (1 << bit); return 8; }
					else if (operand == 6) { DMG::log("SET %d, (HL)", bit); uint8_t result = DMG::mmu.read8((H << 8) | L) | (1 << bit); DMG::tick_hardware(4); DMG::mmu.write8((H << 8) | L, result); return 16; }
					else if (operand == 7) { DMG::log("SET %d, A", bit); A |= (1 << bit); return 8; }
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