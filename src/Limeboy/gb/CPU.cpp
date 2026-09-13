#include "Limeboy/GB.hpp"

using namespace Limeboy;

size_t Limeboy::DMG::CPU::handle_interrupts()
{
	if (!fIME || DMG::mmu.memory[0xFF0F] == 0) return 0;

	for (int i = 0; i < 5; i++)
	{
		uint8_t mask = i == 4 ? 0x10
					 : i == 3 ? 0x08
					 : i == 2 ? 0x04
					 : i == 1 ? 0x02
					 : 0x01;

		if ((DMG::mmu.memory[0xFFFF] & mask) && (DMG::mmu.memory[0xFF0F] & mask))
		{
			printf("[INT] %s\n", i == 4 ? "Joypad"
							 : i == 3 ? "Serial"
							 : i == 2 ? "Timer"
							 : i == 1 ? "LCD"
							 : "VBlank");

			DMG::mmu.memory[0xFF0F] &= ~mask;
			fIME = false;
			fHALT = false;

			write_SP_u16(PC);
			PC = i == 4 ? 0x60 : i == 3 ? 0x58 : i == 2 ? 0x50 : i == 1 ? 0x48 : 0x40; // TO-DO

			return 20;
		}
	}
	return 0;
}

size_t Limeboy::DMG::CPU::step()
{
	if (fHALT && (fIME || (DMG::mmu.memory[0xFF0F] & DMG::mmu.memory[0xFFFF]) == 0)) return 0;
	// if (fHALT) return 0;

	uint8_t opcode = DMG::mmu.read8(PC);

	switch (opcode)
	{
		// unclassified
		// ***************************************************************************************
		case 0x00: DMG::log("NOP"); inc_PC(); return 4;
		case 0x10: DMG::log("STOP"); inc_PC(); fSTOP = true; return 4;
		case 0xFB: DMG::log("EI"); fIME = true; inc_PC(); return 4;
		case 0xF3: DMG::log("DI"); fIME = false; inc_PC(); return 4;

		case 0x27: {
					 DMG::log("DAA"); inc_PC();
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
					 return 4;
				   }
		case 0x37: DMG::log("SCF"); inc_PC(); fN = false; fH = false; fC = true; return 4;
		case 0x2F: DMG::log("CPL"); inc_PC(); A = ~A; fN = true; fH = true; return 4;
		case 0x3F: DMG::log("CCF"); inc_PC(); fN = false; fH = false; fC = !fC; return 4;

		// RET
		// ***************************************************************************************
		case 0xC9: DMG::log("RET"); PC = read_SP_u16(); return 16;
		case 0xD9: DMG::log("RETI"); fIME = true; PC = read_SP_u16(); return 16;
		case 0xC0: DMG::log("RET NZ"); if (!fZ) { PC = read_SP_u16(); return 20; } else { inc_PC(); return 8; }
		case 0xD0: DMG::log("RET NC"); if (!fC) { PC = read_SP_u16(); return 20; } else { inc_PC(); return 8; }
		case 0xC8: DMG::log("RET Z"); if (fZ) { PC = read_SP_u16(); return 20; } else { inc_PC(); return 8; }
		case 0xD8: DMG::log("RET C"); if (fC) { PC = read_SP_u16(); return 20; } else { inc_PC(); return 8; }

		// RST
		// ***************************************************************************************
		case 0xC7: DMG::log("RST $00"); write_SP_u16(get_PC(1)); PC = 0x0000; return 16;
		case 0xD7: DMG::log("RST $10"); write_SP_u16(get_PC(1)); PC = 0x0010; return 16;
		case 0xE7: DMG::log("RST $20"); write_SP_u16(get_PC(1)); PC = 0x0020; return 16;
		case 0xF7: DMG::log("RST $30"); write_SP_u16(get_PC(1)); PC = 0x0030; return 16;
		case 0xCF: DMG::log("RST $08"); write_SP_u16(get_PC(1)); PC = 0x0008; return 16;
		case 0xDF: DMG::log("RST $18"); write_SP_u16(get_PC(1)); PC = 0x0018; return 16;
		case 0xEF: DMG::log("RST $28"); write_SP_u16(get_PC(1)); PC = 0x0028; return 16;
		case 0xFF: DMG::log("RST $38"); write_SP_u16(get_PC(1)); PC = 0x0038; return 16;

		// ADD HL
		// ***************************************************************************************
		#define ADD_OP(r16)	fN = false; \
							fH = ((get_HL() & 0x0FFF) + ((r16) & 0x0FFF)) > 0x0FFF; \
							fC = get_HL() + (r16) > 0xFFFF; \
							set_HL(get_HL() + (r16));
		case 0x09: { DMG::log("ADD HL, BC"); inc_PC(); ADD_OP(get_BC()); return 8; }
		case 0x19: { DMG::log("ADD HL, DE"); inc_PC(); ADD_OP(get_DE()); return 8; }
		case 0x29: { DMG::log("ADD HL, HL"); inc_PC(); ADD_OP(get_HL()); return 8; }
		case 0x39: { DMG::log("ADD HL, SP"); inc_PC(); ADD_OP(SP); return 8; }
		#undef ADD_OP

		// ADD SP, s8
		// ***************************************************************************************
		case 0xE8: {
					 signed char offset = (signed char) DMG::mmu.read8(get_PC(1));
					 DMG::log("ADD SP, %02X", offset); inc_PC(2);
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
					 fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					 SP += offset;
					 return 16;
				   }

		// LD HL, SP+s8
		// ***************************************************************************************
		case 0xF8: {
					 signed char offset = (signed char) DMG::mmu.read8(get_PC(1));
					 DMG::log("LD HL, SP+%02X", offset); inc_PC(2);
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
					 fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					 set_HL(SP + offset);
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

		case 0x80: { DMG::log("ADD A, B"); inc_PC(); ADD_OP(B); return 4; }
		case 0x81: { DMG::log("ADD A, C"); inc_PC(); ADD_OP(C); return 4; }
		case 0x82: { DMG::log("ADD A, D"); inc_PC(); ADD_OP(D); return 4; }
		case 0x83: { DMG::log("ADD A, E"); inc_PC(); ADD_OP(E); return 4; }
		case 0x84: { DMG::log("ADD A, H"); inc_PC(); ADD_OP(H); return 4; }
		case 0x85: { DMG::log("ADD A, L"); inc_PC(); ADD_OP(L); return 4; }
		case 0x86: { DMG::log("ADD A, (HL)"); inc_PC(); ADD_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x87: { DMG::log("ADD A, A"); inc_PC(); ADD_OP(A); return 4; }

		case 0xC6: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("ADD A, %02X", n8); inc_PC(2); ADD_OP(n8); return 8; }
		#undef ADD_OP

		// ADC
		// ***************************************************************************************
		#define ADC_OP(r8)	const int value = A + (r8) + fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) + fC > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x88: { DMG::log("ADC A, B"); inc_PC(); ADC_OP(B); return 4; }
		case 0x89: { DMG::log("ADC A, C"); inc_PC(); ADC_OP(C); return 4; }
		case 0x8A: { DMG::log("ADC A, D"); inc_PC(); ADC_OP(D); return 4; }
		case 0x8B: { DMG::log("ADC A, E"); inc_PC(); ADC_OP(E); return 4; }
		case 0x8C: { DMG::log("ADC A, H"); inc_PC(); ADC_OP(H); return 4; }
		case 0x8D: { DMG::log("ADC A, L"); inc_PC(); ADC_OP(L); return 4; }
		case 0x8E: { DMG::log("ADC A, (HL)"); inc_PC(); ADC_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x8F: { DMG::log("ADC A, A"); inc_PC(); ADC_OP(A); return 4; }

		case 0xCE: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("ADC A, %02X", n8); inc_PC(2); ADC_OP(n8); return 8; }
		#undef ADC_OP

		// SUB
		// ***************************************************************************************
		#define SUB_OP(r8)	const int value = A - (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
							fC = value < 0; \
							A = value;

		case 0x90: { DMG::log("SUB A, B"); inc_PC(); SUB_OP(B); return 4; }
		case 0x91: { DMG::log("SUB A, C"); inc_PC(); SUB_OP(C); return 4; }
		case 0x92: { DMG::log("SUB A, D"); inc_PC(); SUB_OP(D); return 4; }
		case 0x93: { DMG::log("SUB A, E"); inc_PC(); SUB_OP(E); return 4; }
		case 0x94: { DMG::log("SUB A, H"); inc_PC(); SUB_OP(H); return 4; }
		case 0x95: { DMG::log("SUB A, L"); inc_PC(); SUB_OP(L); return 4; }
		case 0x96: { DMG::log("SUB A, (HL)"); inc_PC(); SUB_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x97: { DMG::log("SUB A, A"); inc_PC(); SUB_OP(A); return 4; }

		case 0xD6: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("SUB A, %02X", n8); inc_PC(2); SUB_OP(n8); return 8; }
		#undef SUB_OP

		// SBC
		// ***************************************************************************************
		#define SBC_OP(r8)	const int value = A - (r8) - fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) - fC < 0x00; \
							fC = value < 0; \
							A = static_cast<uint8_t>(value);

		case 0x98: { DMG::log("SBC A, B"); inc_PC(); SBC_OP(B); return 4; }
		case 0x99: { DMG::log("SBC A, C"); inc_PC(); SBC_OP(C); return 4; }
		case 0x9A: { DMG::log("SBC A, D"); inc_PC(); SBC_OP(D); return 4; }
		case 0x9B: { DMG::log("SBC A, E"); inc_PC(); SBC_OP(E); return 4; }
		case 0x9C: { DMG::log("SBC A, H"); inc_PC(); SBC_OP(H); return 4; }
		case 0x9D: { DMG::log("SBC A, L"); inc_PC(); SBC_OP(L); return 4; }
		case 0x9E: { DMG::log("SBC A, (HL)"); inc_PC(); SBC_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x9F: { DMG::log("SBC A, A"); inc_PC(); SBC_OP(A); return 4; }

		case 0xDE: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("SBC A, %02X", n8); inc_PC(2); SBC_OP(n8); return 8; }
		#undef SBC_OP

		// INC r8
		// ***************************************************************************************
		#define INC_OP(r8)	inc_PC(); \
							const uint8_t value = (r8) + 1; \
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
					 INC_OP(DMG::mmu.read8(get_HL()));
					 DMG::mmu.write8(get_HL(), value);
					 return 12;
				   }
		case 0x3C: { DMG::log("INC A"); INC_OP(A); A = value; return 4; }
		#undef INC_OP

		// DEC r8
		// ***************************************************************************************
		#define DEC_OP(r8)	inc_PC(); \
							const uint8_t value = (r8) - 1; \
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
					 DEC_OP(DMG::mmu.read8(get_HL()));
					 DMG::mmu.write8(get_HL(), value);
					 return 12;
				   }
		case 0x3D: { DMG::log("DEC A"); DEC_OP(A); A = value; return 4; }
		#undef DEC_OP

		// INC r16
		// ***************************************************************************************
		case 0x03: { DMG::log("INC BC"); inc_PC(); set_BC(get_BC()+1); return 8; } // no flags changed
		case 0x13: { DMG::log("INC DE"); inc_PC(); set_DE(get_DE()+1); return 8; } // no flags changed
		case 0x23: { DMG::log("INC HL"); inc_PC(); set_HL(get_HL()+1); return 8; } // no flags changed
		case 0x33: { DMG::log("INC SP"); inc_PC(); SP++; return 8; } // no flags changed

		// DEC r16
		// ***************************************************************************************
		case 0x0B: { DMG::log("DEC BC"); inc_PC(); set_BC(get_BC()-1); return 8; } // no flags changed
		case 0x1B: { DMG::log("DEC DE"); inc_PC(); set_DE(get_DE()-1); return 8; } // no flags changed
		case 0x2B: { DMG::log("DEC HL"); inc_PC(); set_HL(get_HL()-1); return 8; } // no flags changed
		case 0x3B: { DMG::log("DEC SP"); inc_PC(); SP--; return 8; } // no flags changed

		// AND
		// ***************************************************************************************
		#define AND_OP(r8)	\
							A &= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = true; \
							fC = false;

		case 0xA0: { DMG::log("AND A, B"); inc_PC(); AND_OP(B); return 4; }
		case 0xA1: { DMG::log("AND A, C"); inc_PC(); AND_OP(C); return 4; }
		case 0xA2: { DMG::log("AND A, D"); inc_PC(); AND_OP(D); return 4; }
		case 0xA3: { DMG::log("AND A, E"); inc_PC(); AND_OP(E); return 4; }
		case 0xA4: { DMG::log("AND A, H"); inc_PC(); AND_OP(H); return 4; }
		case 0xA5: { DMG::log("AND A, L"); inc_PC(); AND_OP(L); return 4; }
		case 0xA6: { DMG::log("AND A, (HL)"); inc_PC(); AND_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xA7: { DMG::log("AND A, A"); inc_PC(); AND_OP(A); return 4; }
		case 0xE6: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("AND A, %02X", n8); inc_PC(2); AND_OP(n8); return 8; }
		#undef AND_OP

		// XOR
		// ***************************************************************************************
		#define XOR_OP(r8)	A ^= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xA8: { DMG::log("XOR A, B"); inc_PC(); XOR_OP(B); return 4; }
		case 0xA9: { DMG::log("XOR A, C"); inc_PC(); XOR_OP(C); return 4; }
		case 0xAA: { DMG::log("XOR A, D"); inc_PC(); XOR_OP(D); return 4; }
		case 0xAB: { DMG::log("XOR A, E"); inc_PC(); XOR_OP(E); return 4; }
		case 0xAC: { DMG::log("XOR A, H"); inc_PC(); XOR_OP(H); return 4; }
		case 0xAD: { DMG::log("XOR A, L"); inc_PC(); XOR_OP(L); return 4; }
		case 0xAE: { DMG::log("XOR A, (HL)"); inc_PC(); XOR_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xAF: { DMG::log("XOR A, A"); inc_PC(); XOR_OP(A); return 4; }
		case 0xEE: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("XOR A, %02X", n8); inc_PC(2); XOR_OP(n8); return 8; }
		#undef XOR_OP

		// OR
		// ***************************************************************************************
		#define OR_OP(r8)	A |= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xB0: { DMG::log("OR A, B"); inc_PC(); OR_OP(B); return 4; }
		case 0xB1: { DMG::log("OR A, C"); inc_PC(); OR_OP(C); return 4; }
		case 0xB2: { DMG::log("OR A, D"); inc_PC(); OR_OP(D); return 4; }
		case 0xB3: { DMG::log("OR A, E"); inc_PC(); OR_OP(E); return 4; }
		case 0xB4: { DMG::log("OR A, H"); inc_PC(); OR_OP(H); return 4; }
		case 0xB5: { DMG::log("OR A, L"); inc_PC(); OR_OP(L); return 4; }
		case 0xB6: { DMG::log("OR A, (HL)"); inc_PC(); OR_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xB7: { DMG::log("OR A, A"); inc_PC(); OR_OP(A); return 4; }
		case 0xF6: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("OR A, %02X", n8); inc_PC(2); OR_OP(n8); return 8; }
		#undef OR_OP

		// CP
		// ***************************************************************************************
		#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
							fN = true; \
							fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
							fC = A - (r8) < 0x00; \

		case 0xB8: { DMG::log("CP A, B"); inc_PC(); CP_OP(B); return 4; }
		case 0xB9: { DMG::log("CP A, C"); inc_PC(); CP_OP(C); return 4; }
		case 0xBA: { DMG::log("CP A, D"); inc_PC(); CP_OP(D); return 4; }
		case 0xBB: { DMG::log("CP A, E"); inc_PC(); CP_OP(E); return 4; }
		case 0xBC: { DMG::log("CP A, H"); inc_PC(); CP_OP(H); return 4; }
		case 0xBD: { DMG::log("CP A, L"); inc_PC(); CP_OP(L); return 4; }
		case 0xBE: { DMG::log("CP A, (HL)"); inc_PC(); CP_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xBF: { DMG::log("CP A, A"); inc_PC(); CP_OP(A); return 4; }
		case 0xFE: { const uint8_t n8 = DMG::mmu.read8(get_PC(1)); DMG::log("CP A, %02X", n8); inc_PC(2); CP_OP(n8); return 8; }
		#undef CP_OP

		// LDH n8, A
		// ***************************************************************************************
		case 0xE0: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LDH $FF%02X, A", value); inc_PC(2);
					 DMG::mmu.write8(0xFF00 | value, A); return 12;
					 // no flags changed
				   }

		// LDH A, n8
		// ***************************************************************************************
		case 0xF0: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LDH A, $FF%02X", value); inc_PC(2);
					 A = DMG::mmu.read8(0xFF00 | value); return 12;
					 // no flags changed
				   }

		// LDH (C), A
		// ***************************************************************************************
		case 0xE2: {
					 DMG::log("LDH $FF%02X, A", C); inc_PC();
					 DMG::mmu.write8(0xFF00 | C, A); return 8;
					 // no flags changed
				   }

		// LDH A, (C)
		// ***************************************************************************************
		case 0xF2: {
					 DMG::log("LDH A, $FF%02X", C); inc_PC();
					 A = DMG::mmu.read8(0xFF00 | C); return 8;
					 // no flags changed
				   }

		// LD n16, A
		// ***************************************************************************************
		case 0xEA: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD %04X, A", value); inc_PC(3);
					 DMG::mmu.write8(value, A); return 16;
					 // no flags changed
				   }

		// LD A, n16
		// ***************************************************************************************
		case 0xFA: {
					 const uint8_t value = DMG::mmu.read8(DMG::mmu.read16(get_PC(1)));
					 DMG::log("LD A, %04X", value); inc_PC(3);
					 A = value; return 16;
					 // no flags changed
				   }

		// LD r16, n16
		// ***************************************************************************************
		case 0x01: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD BC, %04X", value); inc_PC(3);
					 set_BC(value); return 12;
					 // no flags changed
				   }
		case 0x11: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD DE, %04X", value); inc_PC(3);
					 set_DE(value); return 12;
					 // no flags changed
				   }
		case 0x21: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD HL, %04X", value); inc_PC(3);
					 set_HL(value); return 12;
					 // no flags changed
				   }
		case 0x31: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD SP, %04X", value); inc_PC(3);
					 SP = value; return 12;
					 // no flags changed
				   }

		// LD SP, HL
		// ***************************************************************************************
		case 0xF9: DMG::log("LD SP, HL"); inc_PC(); SP = get_HL(); return 8; // no flags changed

		// LD n16, SP
		// ***************************************************************************************
		case 0x08: {
					 const uint16_t value = DMG::mmu.read16(get_PC(1));
					 DMG::log("LD %04X, SP", value); inc_PC(3);
					 DMG::mmu.write16(value, SP); return 20;
					 // no flags changed
				   }

		// LD r8, n8
		// ***************************************************************************************
		case 0x06: {
					const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD B, %02X", value); inc_PC(2);
					 B = value; return 8;
					 // no flags changed
				   }
		case 0x0E: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD C, %02X", value); inc_PC(2);
					 C = value; return 8;
					 // no flags changed
				   }
		case 0x16: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD D, %02X", value); inc_PC(2);
					 D = value; return 8;
					 // no flags changed
				   }
		case 0x1E: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD E, %02X", value); inc_PC(2);
					 E = value; return 8;
					 // no flags changed
				   }
		case 0x26: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD H, %02X", value); inc_PC(2);
					 H = value; return 8;
					 // no flags changed
				   }
		case 0x2E: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD L, %02X", value); inc_PC(2);
					 L = value; return 8;
					 // no flags changed
				   }
		case 0x36: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD (HL), %02X", value); inc_PC(2);
					 DMG::mmu.write8(get_HL(), value); return 12;
					 // no flags changed
				   }
		case 0x3E: {
					 const uint8_t value = DMG::mmu.read8(get_PC(1));
					 DMG::log("LD A, %02X", value); inc_PC(2);
					 A = value; return 8;
					 // no flags changed
				   }

		// LD A, r16mem
		// ***************************************************************************************
		case 0x0A: {
					 DMG::log("LD A, (BC)"); inc_PC();
					 A = DMG::mmu.read8(get_BC());
					 return 8;
					 // no flags changed
				   }
		case 0x1A: {
					 DMG::log("LD A, (DE)"); inc_PC();
					 A = DMG::mmu.read8(get_DE());
					 return 8;
					 // no flags changed
				   }
		case 0x2A: {
					 DMG::log("LD A, (HL+)"); inc_PC();
					 A = DMG::mmu.read8(get_HL());
					 set_HL(get_HL() + 1);
					 return 8;
					 // no flags changed
				   }
		case 0x3A: {
					 DMG::log("LD A, (HL-)"); inc_PC();
					 A = DMG::mmu.read8(get_HL());
					 set_HL(get_HL() - 1);
					 return 8;
					 // no flags changed
				   }

		// LD r16mem, A
		// ***************************************************************************************
		case 0x02: {
					 DMG::log("LD (BC), A"); inc_PC();
					 DMG::mmu.write8(get_BC(), A);
					 return 8;
					 // no flags changed
				   }
		case 0x12: {
					 DMG::log("LD (DE), A"); inc_PC();
					 DMG::mmu.write8(get_DE(), A);
					 return 8;
					 // no flags changed
				   }
		case 0x22: {
					 DMG::log("LD (HL+), A"); inc_PC();
					 DMG::mmu.write8(get_HL(), A);
					 set_HL(get_HL() + 1);
					 return 8;
					 // no flags changed
				   }
		case 0x32: {
					 DMG::log("LD (HL-), A"); inc_PC();
					 DMG::mmu.write8(get_HL(), A);
					 set_HL(get_HL() - 1);
					 return 8;
					 // no flags changed
				   }

		// LD r8, r8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x40: DMG::log("LD B, B"); inc_PC(); B = B; return 4;
		case 0x41: DMG::log("LD B, C"); inc_PC(); B = C; return 4;
		case 0x42: DMG::log("LD B, D"); inc_PC(); B = D; return 4;
		case 0x43: DMG::log("LD B, E"); inc_PC(); B = E; return 4;
		case 0x44: DMG::log("LD B, H"); inc_PC(); B = H; return 4;
		case 0x45: DMG::log("LD B, L"); inc_PC(); B = L; return 4;
		case 0x46: DMG::log("LD B, (HL)"); inc_PC(); B = DMG::mmu.read8(get_HL()); return 8;
		case 0x47: DMG::log("LD B, A"); inc_PC(); B = A; return 4;

		case 0x48: DMG::log("LD C, B"); inc_PC(); C = B; return 4;
		case 0x49: DMG::log("LD C, C"); inc_PC(); C = C; return 4;
		case 0x4A: DMG::log("LD C, D"); inc_PC(); C = D; return 4;
		case 0x4B: DMG::log("LD C, E"); inc_PC(); C = E; return 4;
		case 0x4C: DMG::log("LD C, H"); inc_PC(); C = H; return 4;
		case 0x4D: DMG::log("LD C, L"); inc_PC(); C = L; return 4;
		case 0x4E: DMG::log("LD C, (HL)"); inc_PC(); C = DMG::mmu.read8(get_HL()); return 8;
		case 0x4F: DMG::log("LD C, A"); inc_PC(); C = A; return 4;

		case 0x50: DMG::log("LD D, B"); inc_PC(); D = B; return 4;
		case 0x51: DMG::log("LD D, C"); inc_PC(); D = C; return 4;
		case 0x52: DMG::log("LD D, D"); inc_PC(); D = D; return 4;
		case 0x53: DMG::log("LD D, E"); inc_PC(); D = E; return 4;
		case 0x54: DMG::log("LD D, H"); inc_PC(); D = H; return 4;
		case 0x55: DMG::log("LD D, L"); inc_PC(); D = L; return 4;
		case 0x56: DMG::log("LD D, (HL)"); inc_PC(); D = DMG::mmu.read8(get_HL()); return 8;
		case 0x57: DMG::log("LD D, A"); inc_PC(); D = A; return 4;

		case 0x58: DMG::log("LD E, B"); inc_PC(); E = B; return 4;
		case 0x59: DMG::log("LD E, C"); inc_PC(); E = C; return 4;
		case 0x5A: DMG::log("LD E, D"); inc_PC(); E = D; return 4;
		case 0x5B: DMG::log("LD E, E"); inc_PC(); E = E; return 4;
		case 0x5C: DMG::log("LD E, H"); inc_PC(); E = H; return 4;
		case 0x5D: DMG::log("LD E, L"); inc_PC(); E = L; return 4;
		case 0x5E: DMG::log("LD E, (HL)"); inc_PC(); E = DMG::mmu.read8(get_HL()); return 8;
		case 0x5F: DMG::log("LD E, A"); inc_PC(); E = A; return 4;

		case 0x60: DMG::log("LD H, B"); inc_PC(); H = B; return 4;
		case 0x61: DMG::log("LD H, C"); inc_PC(); H = C; return 4;
		case 0x62: DMG::log("LD H, D"); inc_PC(); H = D; return 4;
		case 0x63: DMG::log("LD H, E"); inc_PC(); H = E; return 4;
		case 0x64: DMG::log("LD H, H"); inc_PC(); H = H; return 4;
		case 0x65: DMG::log("LD H, L"); inc_PC(); H = L; return 4;
		case 0x66: DMG::log("LD H, (HL)"); inc_PC(); H = DMG::mmu.read8(get_HL()); return 8;
		case 0x67: DMG::log("LD H, A"); inc_PC(); H = A; return 4;

		case 0x68: DMG::log("LD L, B"); inc_PC(); L = B; return 4;
		case 0x69: DMG::log("LD L, C"); inc_PC(); L = C; return 4;
		case 0x6A: DMG::log("LD L, D"); inc_PC(); L = D; return 4;
		case 0x6B: DMG::log("LD L, E"); inc_PC(); L = E; return 4;
		case 0x6C: DMG::log("LD L, H"); inc_PC(); L = H; return 4;
		case 0x6D: DMG::log("LD L, L"); inc_PC(); L = L; return 4;
		case 0x6E: DMG::log("LD L, (HL)"); inc_PC(); L = DMG::mmu.read8(get_HL()); return 8;
		case 0x6F: DMG::log("LD L, A"); inc_PC(); L = A; return 4;

		case 0x70: DMG::log("LD HL, B"); inc_PC(); DMG::mmu.write8(get_HL(), B); return 8;
		case 0x71: DMG::log("LD HL, C"); inc_PC(); DMG::mmu.write8(get_HL(), C); return 8;
		case 0x72: DMG::log("LD HL, D"); inc_PC(); DMG::mmu.write8(get_HL(), D); return 8;
		case 0x73: DMG::log("LD HL, E"); inc_PC(); DMG::mmu.write8(get_HL(), E); return 8;
		case 0x74: DMG::log("LD HL, H"); inc_PC(); DMG::mmu.write8(get_HL(), H); return 8;
		case 0x75: DMG::log("LD HL, L"); inc_PC(); DMG::mmu.write8(get_HL(), L); return 8;
		case 0x76: DMG::log("HALT"); inc_PC(); fHALT = true; return 4;
		case 0x77: DMG::log("LD HL, A"); inc_PC(); DMG::mmu.write8(get_HL(), A); return 8;

		case 0x78: DMG::log("LD A, B"); inc_PC(); A = B; return 4;
		case 0x79: DMG::log("LD A, C"); inc_PC(); A = C; return 4;
		case 0x7A: DMG::log("LD A, D"); inc_PC(); A = D; return 4;
		case 0x7B: DMG::log("LD A, E"); inc_PC(); A = E; return 4;
		case 0x7C: DMG::log("LD A, H"); inc_PC(); A = H; return 4;
		case 0x7D: DMG::log("LD A, L"); inc_PC(); A = L; return 4;
		case 0x7E: DMG::log("LD A, (HL)"); inc_PC(); A = DMG::mmu.read8(get_HL()); return 8;
		case 0x7F: DMG::log("LD A, A"); inc_PC(); A = A; return 4;

		// PUSH r16
		// ***************************************************************************************
		case 0xC5: { DMG::log("PUSH BC"); inc_PC(); write_SP_u16(get_BC()); return 16; } // no flags changed
		case 0xD5: { DMG::log("PUSH DE"); inc_PC(); write_SP_u16(get_DE()); return 16; } // no flags changed
		case 0xE5: { DMG::log("PUSH HL"); inc_PC(); write_SP_u16(get_HL()); return 16; } // no flags changed
		case 0xF5: { DMG::log("PUSH AF"); inc_PC(); write_SP_u16(get_AF()); return 16; } // no flags changed

		// POP r16
		// ***************************************************************************************
		case 0xC1: { DMG::log("POP BC"); inc_PC(); set_BC(read_SP_u16()); return 12; } // no flags changed
		case 0xD1: { DMG::log("POP DE"); inc_PC(); set_DE(read_SP_u16()); return 12; } // no flags changed
		case 0xE1: { DMG::log("POP HL"); inc_PC(); set_HL(read_SP_u16()); return 12; } // no flags changed
		case 0xF1: { DMG::log("POP AF"); inc_PC(); set_AF(read_SP_u16()); return 12; }

		// CALL
		// ***************************************************************************************
		case 0xCD: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("CALL %04X", value);
					 write_SP_u16(get_PC(3)); PC = value; return 24; // no flags changed
				   }

		#define CALL_COND(cond) if (cond) { write_SP_u16(get_PC(3)); PC = value; return 24; } else { inc_PC(3); return 12; } // no flags changed
		case 0xC4: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("CALL NZ, %04X", value);
					 CALL_COND(!fZ)
				   }
		case 0xD4: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("CALL NC, %04X", value);
					 CALL_COND(!fC)
				   }
		case 0xCC: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("CALL Z, %04X", value);
					 CALL_COND(fZ)
				   }
		case 0xDC: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("CALL C, %04X", value);
					 CALL_COND(fC)
				   }
		#undef CALL_COND

		// JP
		// ***************************************************************************************
		case 0xE9: DMG::log("JP HL"); PC = get_HL(); return 4; // no flags changed

		#define JP_COND(cond) if (cond) { PC = value; return 16; } else { inc_PC(3); return 12; } // no flags changed
		case 0xC3: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("JP %04X", value);
					 PC = value; return 16; // no flags changed
				   }
		case 0xC2: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("JP NZ, %04X", value);
					 JP_COND(!fZ)
				   }
		case 0xD2: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("JP NC, %04X", value);
					 JP_COND(!fC)
				   }
		case 0xCA: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("JP Z, %04X", value);
					 JP_COND(fZ)
				   }
		case 0xDA: {
					 uint16_t value = DMG::mmu.read16(get_PC(1)); DMG::log("JP C, %04X", value);
					 JP_COND(fC)
				   }
		#undef JP_COND

		// JR
		// ***************************************************************************************
		#define JR_OP			signed char offset = (signed char) DMG::mmu.read8(get_PC(1)); uint16_t value = get_PC(2) + offset;
		#define JR_COND(cond)	if (cond) { PC = value; return 12; } else { inc_PC(2); return 8; } // no flags changed
		case 0x18: {
					 JR_OP;
					 DMG::log("JR %04X", value);
					 PC = value; return 12; // no flags changed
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
					 DMG::log("RLCA"); inc_PC();
					 uint8_t value = ((A << 1) & 0b11111110) | ((A >> 7) & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRCA
		// ***************************************************************************************
		case 0x0F: {
					 DMG::log("RRCA"); inc_PC();
					 uint8_t value = ((A & 0b11111110) >> 1) | ((A & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// RLA
		// ***************************************************************************************
		case 0x17: {
					 DMG::log("RLA"); inc_PC();
					 uint8_t value = ((A & 0b01111111) << 1) | (fC & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRA
		// ***************************************************************************************
		case 0x1F: {
					 DMG::log("RRA"); inc_PC();
					 uint8_t value = ((A & 0b11111110) >> 1) | ((fC & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// ***************************************************************************************
		case 0xCB:
			opcode = DMG::mmu.read8(get_PC(1));
			switch (opcode)
			{
				// RLC r8
				// ***************************************************************************************
				#define RLC_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) << 1) & 0b11111110) | (((r8) >> 7) & 1); \
									fZ = value == 0; \
									fN = false; \
									fH = false; \
									fC = ((r8) & 0x80) != 0;

				case 0x00: { DMG::log("RLC B"); RLC_OP(B); B = value; return 8; }
				case 0x01: { DMG::log("RLC C"); RLC_OP(C); C = value; return 8; }
				case 0x02: { DMG::log("RLC D"); RLC_OP(D); D = value; return 8; }
				case 0x03: { DMG::log("RLC E"); RLC_OP(E); E = value; return 8; }
				case 0x04: { DMG::log("RLC H"); RLC_OP(H); H = value; return 8; }
				case 0x05: { DMG::log("RLC L"); RLC_OP(L); L = value; return 8; }
				case 0x06: {
							 DMG::log("RLC (HL)");
							 RLC_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x07: { DMG::log("RLC A"); RLC_OP(A); A = value; return 8; }
				#undef RLC_OP

				// RRC r8
				// ***************************************************************************************
				#define RRC_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) & 0b11111110) >> 1) | (((r8) & 1) << 7); \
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
							 RRC_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x0F: { DMG::log("RRC A"); RRC_OP(A); A = value; return 8; }
				#undef RRC_OP

				// RL r8
				// ***************************************************************************************
				#define RL_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) & 0b01111111) << 1) | (fC & 1); \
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
							 RL_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x17: { DMG::log("RL A"); RL_OP(A); A = value; return 8; }
				#undef RL_OP

				// RR r8
				// ***************************************************************************************
				#define RR_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) & 0b11111110) >> 1) | ((fC & 1) << 7); \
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
							 RR_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x1F: { DMG::log("RR A"); RR_OP(A); A = value; return 8; }
				#undef RR_OP

				// SLA r8
				// ***************************************************************************************
				#define SLA_OP(r8)	inc_PC(2); \
									uint8_t value = ((r8) << 1) & 0xFE; \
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
							 SLA_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x27: { DMG::log("SLA A"); SLA_OP(A); A = value; return 8; }
				#undef SLA_OP

				// SRA r8
				// ***************************************************************************************
				#define SRA_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) >> 1) & 0x7F) | ((r8) & 0x80); \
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
							 SRA_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x2F: { DMG::log("SRA A"); SRA_OP(A); A = value; return 8; }
				#undef SRA_OP

				// SWAP r8
				// ***************************************************************************************
				#define SWAP_OP(r8)	inc_PC(2); \
									uint8_t value = (((r8) << 4) & 0xF0) | (((r8) >> 4) & 0x0F); \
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
							 SWAP_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
							 return 16;
						   }
				case 0x37: { DMG::log("SWAP A"); SWAP_OP(A); A = value; return 8; }
				#undef SWAP_OP

				// SRL r8
				// ***************************************************************************************
				#define SRL_OP(r8)	inc_PC(2); \
									uint8_t value = ((r8) >> 1) & 0x7F; \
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
							 SRL_OP(DMG::mmu.read8(get_HL()));
							 DMG::mmu.write8(get_HL(), value);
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
					if (operand == 0) { DMG::log("BIT %d, B", bit); inc_PC(2); fZ = (B & (1 << bit)) == 0; return 8; }
					else if (operand == 1) { DMG::log("BIT %d, C", bit); inc_PC(2); fZ = (C & (1 << bit)) == 0; return 8; }
					else if (operand == 2) { DMG::log("BIT %d, D", bit); inc_PC(2); fZ = (D & (1 << bit)) == 0; return 8; }
					else if (operand == 3) { DMG::log("BIT %d, E", bit); inc_PC(2); fZ = (E & (1 << bit)) == 0; return 8; }
					else if (operand == 4) { DMG::log("BIT %d, H", bit); inc_PC(2); fZ = (H & (1 << bit)) == 0; return 8; }
					else if (operand == 5) { DMG::log("BIT %d, L", bit); inc_PC(2); fZ = (L & (1 << bit)) == 0; return 8; }
					else if (operand == 6) { DMG::log("BIT %d, (HL)", bit); inc_PC(2); fZ = (DMG::mmu.read8(get_HL()) & (1 << bit)) == 0; return 12; }
					else if (operand == 7) { DMG::log("BIT %d, A", bit); inc_PC(2); fZ = (A & (1 << bit)) == 0; return 8; }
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
					if (operand == 0) { DMG::log("RES %d, B", bit); inc_PC(2); B &= ~(1 << bit); return 8; }
					else if (operand == 1) { DMG::log("RES %d, C", bit); inc_PC(2); C &= ~(1 << bit); return 8; }
					else if (operand == 2) { DMG::log("RES %d, D", bit); inc_PC(2); D &= ~(1 << bit); return 8; }
					else if (operand == 3) { DMG::log("RES %d, E", bit); inc_PC(2); E &= ~(1 << bit); return 8; }
					else if (operand == 4) { DMG::log("RES %d, H", bit); inc_PC(2); H &= ~(1 << bit); return 8; }
					else if (operand == 5) { DMG::log("RES %d, L", bit); inc_PC(2); L &= ~(1 << bit); return 8; }
					else if (operand == 6) { DMG::log("RES %d, (HL)", bit); inc_PC(2); DMG::mmu.write8(get_HL(), DMG::mmu.read8(get_HL()) & ~(1 << bit)); return 16; }
					else if (operand == 7) { DMG::log("RES %d, A", bit); inc_PC(2); A &= ~(1 << bit); return 8; }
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
					if (operand == 0) { DMG::log("SET %d, B", bit); inc_PC(2); B |= (1 << bit); return 8; }
					else if (operand == 1) { DMG::log("SET %d, C", bit); inc_PC(2); C |= (1 << bit); return 8; }
					else if (operand == 2) { DMG::log("SET %d, D", bit); inc_PC(2); D |= (1 << bit); return 8; }
					else if (operand == 3) { DMG::log("SET %d, E", bit); inc_PC(2); E |= (1 << bit); return 8; }
					else if (operand == 4) { DMG::log("SET %d, H", bit); inc_PC(2); H |= (1 << bit); return 8; }
					else if (operand == 5) { DMG::log("SET %d, L", bit); inc_PC(2); L |= (1 << bit); return 8; }
					else if (operand == 6) { DMG::log("SET %d, (HL)", bit); inc_PC(2); DMG::mmu.write8(get_HL(), DMG::mmu.read8(get_HL()) | (1 << bit)); return 16; }
					else if (operand == 7) { DMG::log("SET %d, A", bit); inc_PC(2); A |= (1 << bit); return 8; }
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
			printf("Illegal opcode %02X at $%04X.\n", opcode, PC);
			assert(0);
			return 4;
	}
}