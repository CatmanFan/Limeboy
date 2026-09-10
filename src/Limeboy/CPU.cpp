#include "Limeboy/GB.hpp"

using namespace Limeboy;

size_t Limeboy::DMG::CPU::handle_interrupts()
{
	if (!fIME) return 0;

	size_t cycles_taken = 0;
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

			cycles_taken += 20;
		}
	}
	return cycles_taken;
}

size_t Limeboy::DMG::CPU::step()
{
	// if (fHALT) return 0;
	if (fIME_next) { fIME = true; fIME_next = false; }

	uint8_t opcode = DMG::mmu.read8(PC);

	switch (opcode)
	{
		// unclassified
		// ***************************************************************************************
		case 0x00: DMG::log("NOP"); PC++; return 4;
		case 0x10: DMG::log("STOP"); PC++; fSTOP = true; return 4;
		case 0xFB: DMG::log("EI"); fIME_next = true; PC++; return 4;
		case 0xF3: DMG::log("DI"); fIME_next = fIME = false; PC++; return 4;

		case 0x27: {
					 DMG::log("DAA"); PC++;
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
		case 0x37: DMG::log("SCF"); PC++; fN = false; fH = false; fC = true; return 4;
		case 0x2F: DMG::log("CPL"); PC++; A = ~A; fN = true; fH = true; return 4;
		case 0x3F: DMG::log("CCF"); PC++; fN = false; fH = false; fC = !fC; return 4;

		// RET
		// ***************************************************************************************
		case 0xC9: DMG::log("RET"); PC = read_SP_u16(); return 16;
		case 0xD9: DMG::log("RETI"); fIME = true; PC = read_SP_u16(); return 16;
		case 0xC0: DMG::log("RET NZ"); if (!fZ) { PC = read_SP_u16(); return 20; } else { PC++; return 8; }
		case 0xD0: DMG::log("RET NC"); if (!fC) { PC = read_SP_u16(); return 20; } else { PC++; return 8; }
		case 0xC8: DMG::log("RET Z"); if (fZ) { PC = read_SP_u16(); return 20; } else { PC++; return 8; }
		case 0xD8: DMG::log("RET C"); if (fC) { PC = read_SP_u16(); return 20; } else { PC++; return 8; }

		// RST
		// ***************************************************************************************
		case 0xC7:
		case 0xD7:
		case 0xE7:
		case 0xF7:
		case 0xCF:
		case 0xDF:
		case 0xEF:
		case 0xFF: { uint8_t vec = opcode & 0b111000; DMG::log("RST $%02X", vec); PC = vec; write_SP_u16(PC); return 16; }

		// ADD HL
		// ***************************************************************************************
		#define ADD_OP(r16)	fN = false; \
							fH = ((get_HL() & 0x0FFF) + ((r16) & 0x0FFF)) > 0x0FFF; \
							fC = get_HL() + (r16) > 0xFFFF; \
							set_HL(get_HL() + (r16));
		case 0x09: { DMG::log("ADD HL, BC"); PC++; ADD_OP(get_BC()); return 8; }
		case 0x19: { DMG::log("ADD HL, DE"); PC++; ADD_OP(get_DE()); return 8; }
		case 0x29: { DMG::log("ADD HL, HL"); PC++; ADD_OP(get_HL()); return 8; }
		case 0x39: { DMG::log("ADD HL, SP"); PC++; ADD_OP(SP); return 8; }
		#undef ADD_OP

		// ADD SP, s8
		// ***************************************************************************************
		case 0xE8: {
					 auto offset = (signed char) DMG::mmu.read8(PC+1);
					 DMG::log("ADD SP, %02X", offset); PC+=2;
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F || ((SP & 0x0F) + (offset & 0x0F)) < 0;
					 fC = SP + offset > 0xFF || SP + offset < 0;
					 SP += offset;
					 return 16;
				   }

		// LD HL, SP+s8
		// ***************************************************************************************
		case 0xF8: {
					 auto offset = (signed char) DMG::mmu.read8(PC+1);
					 DMG::log("LD HL, SP+%02X", offset); PC+=2;
					 fZ = false;
					 fN = false;
					 fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F || ((SP & 0x0F) + (offset & 0x0F)) < 0;
					 fC = SP + offset > 0xFF || SP + offset < 0;
					 set_HL(SP + offset);
					 return 12;
				   }

		// ADD r8
		// ***************************************************************************************
		#define ADD_OP(r8)	const int value = A + (r8); \
							fZ = value == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x80: { DMG::log("ADD A, B"); PC++; ADD_OP(B); return 4; }
		case 0x81: { DMG::log("ADD A, C"); PC++; ADD_OP(C); return 4; }
		case 0x82: { DMG::log("ADD A, D"); PC++; ADD_OP(D); return 4; }
		case 0x83: { DMG::log("ADD A, E"); PC++; ADD_OP(E); return 4; }
		case 0x84: { DMG::log("ADD A, H"); PC++; ADD_OP(H); return 4; }
		case 0x85: { DMG::log("ADD A, L"); PC++; ADD_OP(L); return 4; }
		case 0x86: { DMG::log("ADD A, (HL)"); PC++; ADD_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x87: { DMG::log("ADD A, A"); PC++; ADD_OP(A); return 4; }

		case 0xC6: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("ADD A, %02X", n8); PC+=2; ADD_OP(n8); return 8; }

		// ADC
		// ***************************************************************************************
		case 0x88: { DMG::log("ADC A, B"); PC++; A+=fC; ADD_OP(B); return 4; }
		case 0x89: { DMG::log("ADC A, C"); PC++; A+=fC; ADD_OP(C); return 4; }
		case 0x8A: { DMG::log("ADC A, D"); PC++; A+=fC; ADD_OP(D); return 4; }
		case 0x8B: { DMG::log("ADC A, E"); PC++; A+=fC; ADD_OP(E); return 4; }
		case 0x8C: { DMG::log("ADC A, H"); PC++; A+=fC; ADD_OP(H); return 4; }
		case 0x8D: { DMG::log("ADC A, L"); PC++; A+=fC; ADD_OP(L); return 4; }
		case 0x8E: { DMG::log("ADC A, (HL)"); PC++; A+=fC; ADD_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x8F: { DMG::log("ADC A, A"); PC++; ADD_OP(A+fC); return 4; }

		case 0xCE: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("ADC A, %02X", n8); PC+=2; A+=fC; ADD_OP(n8); return 8; }
		#undef ADD_OP

		// SUB
		// ***************************************************************************************
		#define SUB_OP(r8)	const int value = A - (r8); \
							fZ = value == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
							fC = value < 0; \
							A = value;

		case 0x90: { DMG::log("SUB A, B"); PC++; SUB_OP(B); return 4; }
		case 0x91: { DMG::log("SUB A, C"); PC++; SUB_OP(C); return 4; }
		case 0x92: { DMG::log("SUB A, D"); PC++; SUB_OP(D); return 4; }
		case 0x93: { DMG::log("SUB A, E"); PC++; SUB_OP(E); return 4; }
		case 0x94: { DMG::log("SUB A, H"); PC++; SUB_OP(H); return 4; }
		case 0x95: { DMG::log("SUB A, L"); PC++; SUB_OP(L); return 4; }
		case 0x96: { DMG::log("SUB A, (HL)"); PC++; SUB_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x97: { DMG::log("SUB A, A"); PC++; SUB_OP(A); return 4; }

		case 0xD6: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("SUB A, %02X", n8); PC+=2; SUB_OP(n8); return 8; }

		// SBC
		// ***************************************************************************************
		case 0x98: { DMG::log("SBC A, B"); PC++; A-=fC; SUB_OP(B); return 4; }
		case 0x99: { DMG::log("SBC A, C"); PC++; A-=fC; SUB_OP(C); return 4; }
		case 0x9A: { DMG::log("SBC A, D"); PC++; A-=fC; SUB_OP(D); return 4; }
		case 0x9B: { DMG::log("SBC A, E"); PC++; A-=fC; SUB_OP(E); return 4; }
		case 0x9C: { DMG::log("SBC A, H"); PC++; A-=fC; SUB_OP(H); return 4; }
		case 0x9D: { DMG::log("SBC A, L"); PC++; A-=fC; SUB_OP(L); return 4; }
		case 0x9E: { DMG::log("SBC A, (HL)"); PC++; A-=fC; SUB_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0x9F: { DMG::log("SBC A, A"); PC++; SUB_OP(A+fC); return 4; }

		case 0xDE: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("SBC A, %02X", n8); PC+=2; A-=fC; SUB_OP(n8); return 8; }
		#undef SUB_OP

		// INC r8
		// ***************************************************************************************
		#define INC_OP(r8)	PC++; \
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
		#define DEC_OP(r8)	PC++; \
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
		case 0x03: { DMG::log("INC BC"); PC++; set_BC(get_BC()+1); return 8; } // no flags changed
		case 0x13: { DMG::log("INC DE"); PC++; set_DE(get_DE()+1); return 8; } // no flags changed
		case 0x23: { DMG::log("INC HL"); PC++; set_HL(get_HL()+1); return 8; } // no flags changed
		case 0x33: { DMG::log("INC SP"); PC++; SP++; return 8; } // no flags changed

		// DEC r16
		// ***************************************************************************************
		case 0x0B: { DMG::log("DEC BC"); PC++; set_BC(get_BC()-1); return 8; } // no flags changed
		case 0x1B: { DMG::log("DEC DE"); PC++; set_DE(get_DE()-1); return 8; } // no flags changed
		case 0x2B: { DMG::log("DEC HL"); PC++; set_HL(get_HL()-1); return 8; } // no flags changed
		case 0x3B: { DMG::log("DEC SP"); PC++; SP--; return 8; } // no flags changed

		// AND
		// ***************************************************************************************
		#define AND_OP(r8)	\
							A &= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = true; \
							fC = false;

		case 0xA0: { DMG::log("AND A, B"); PC++; AND_OP(B); return 4; }
		case 0xA1: { DMG::log("AND A, C"); PC++; AND_OP(C); return 4; }
		case 0xA2: { DMG::log("AND A, D"); PC++; AND_OP(D); return 4; }
		case 0xA3: { DMG::log("AND A, E"); PC++; AND_OP(E); return 4; }
		case 0xA4: { DMG::log("AND A, H"); PC++; AND_OP(H); return 4; }
		case 0xA5: { DMG::log("AND A, L"); PC++; AND_OP(L); return 4; }
		case 0xA6: { DMG::log("AND A, (HL)"); PC++; AND_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xA7: { DMG::log("AND A, A"); PC++; AND_OP(A); return 4; }
		case 0xE6: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("AND A, %02X", n8); PC+=2; AND_OP(n8); return 8; }
		#undef AND_OP

		// XOR
		// ***************************************************************************************
		#define XOR_OP(r8)	A ^= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xA8: { DMG::log("XOR A, B"); PC++; XOR_OP(B); return 4; }
		case 0xA9: { DMG::log("XOR A, C"); PC++; XOR_OP(C); return 4; }
		case 0xAA: { DMG::log("XOR A, D"); PC++; XOR_OP(D); return 4; }
		case 0xAB: { DMG::log("XOR A, E"); PC++; XOR_OP(E); return 4; }
		case 0xAC: { DMG::log("XOR A, H"); PC++; XOR_OP(H); return 4; }
		case 0xAD: { DMG::log("XOR A, L"); PC++; XOR_OP(L); return 4; }
		case 0xAE: { DMG::log("XOR A, (HL)"); PC++; XOR_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xAF: { DMG::log("XOR A, A"); PC++; XOR_OP(A); return 4; }
		case 0xEE: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("XOR A, %02X", n8); PC+=2; XOR_OP(n8); return 8; }
		#undef XOR_OP

		// OR
		// ***************************************************************************************
		#define OR_OP(r8)	A |= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xB0: { DMG::log("OR A, B"); PC++; OR_OP(B); return 4; }
		case 0xB1: { DMG::log("OR A, C"); PC++; OR_OP(C); return 4; }
		case 0xB2: { DMG::log("OR A, D"); PC++; OR_OP(D); return 4; }
		case 0xB3: { DMG::log("OR A, E"); PC++; OR_OP(E); return 4; }
		case 0xB4: { DMG::log("OR A, H"); PC++; OR_OP(H); return 4; }
		case 0xB5: { DMG::log("OR A, L"); PC++; OR_OP(L); return 4; }
		case 0xB6: { DMG::log("OR A, (HL)"); PC++; OR_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xB7: { DMG::log("OR A, A"); PC++; OR_OP(A); return 4; }
		case 0xF6: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("OR A, %02X", n8); PC+=2; OR_OP(n8); return 8; }
		#undef OR_OP

		// CP
		// ***************************************************************************************
		#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
							fN = true; \
							fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
							fC = A - (r8) < 0x00; \

		case 0xB8: { DMG::log("CP A, B"); PC++; CP_OP(B); return 4; }
		case 0xB9: { DMG::log("CP A, C"); PC++; CP_OP(C); return 4; }
		case 0xBA: { DMG::log("CP A, D"); PC++; CP_OP(D); return 4; }
		case 0xBB: { DMG::log("CP A, E"); PC++; CP_OP(E); return 4; }
		case 0xBC: { DMG::log("CP A, H"); PC++; CP_OP(H); return 4; }
		case 0xBD: { DMG::log("CP A, L"); PC++; CP_OP(L); return 4; }
		case 0xBE: { DMG::log("CP A, (HL)"); PC++; CP_OP(DMG::mmu.read8(get_HL())); return 8; }
		case 0xBF: { DMG::log("CP A, A"); PC++; CP_OP(A); return 4; }
		case 0xFE: { const uint8_t n8 = DMG::mmu.read8(PC+1); DMG::log("CP A, %02X", n8); PC+=2; CP_OP(n8); return 8; }
		#undef CP_OP

		// LDH n8, A
		// ***************************************************************************************
		case 0xE0: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LDH $FF%02X, A", value); PC+=2;
					 DMG::mmu.write8(0xFF00 | value, A); return 12;
					 // no flags changed
				   }

		// LDH A, n8
		// ***************************************************************************************
		case 0xF0: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LDH A, $FF%02X", value); PC+=2;
					 A = DMG::mmu.read8(0xFF00 | value); return 12;
					 // no flags changed
				   }

		// LDH (C), A
		// ***************************************************************************************
		case 0xE2: {
					 DMG::log("LDH $FF%02X, A", C); PC++;
					 DMG::mmu.write8(0xFF00 | C, A); return 8;
					 // no flags changed
				   }

		// LDH A, (C)
		// ***************************************************************************************
		case 0xF2: {
					 DMG::log("LDH A, $FF%02X", C); PC++;
					 A = DMG::mmu.read8(0xFF00 | C); return 8;
					 // no flags changed
				   }

		// LD n16, A
		// ***************************************************************************************
		case 0xEA: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD %04X, A", value); PC+=3;
					 DMG::mmu.write8(value, A); return 16;
					 // no flags changed
				   }

		// LD A, n16
		// ***************************************************************************************
		case 0xFA: {
					 const uint8_t value = DMG::mmu.read8(DMG::mmu.read16(PC+1));
					 DMG::log("LD A, %04X", value); PC+=3;
					 A = value; return 16;
					 // no flags changed
				   }

		// LD r16, n16
		// ***************************************************************************************
		case 0x01: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD BC, %04X", value); PC+=3;
					 set_BC(value); return 12;
					 // no flags changed
				   }
		case 0x11: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD DE, %04X", value); PC+=3;
					 set_DE(value); return 12;
					 // no flags changed
				   }
		case 0x21: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD HL, %04X", value); PC+=3;
					 set_HL(value); return 12;
					 // no flags changed
				   }
		case 0x31: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD SP, %04X", value); PC+=3;
					 SP = value; return 12;
					 // no flags changed
				   }

		// LD SP, HL
		// ***************************************************************************************
		case 0xF9: DMG::log("LD SP, HL"); PC++; SP = get_HL(); return 8; // no flags changed

		// LD n16, SP
		// ***************************************************************************************
		case 0x08: {
					 const uint16_t value = DMG::mmu.read16(PC+1);
					 DMG::log("LD %04X, SP", value); PC+=3;
					 DMG::mmu.write16(value, SP); return 20;
					 // no flags changed
				   }

		// LD r8, n8
		// ***************************************************************************************
		case 0x06: {
					const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD B, %02X", value); PC+=2;
					 B = value; return 8;
					 // no flags changed
				   }
		case 0x0E: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD C, %02X", value); PC+=2;
					 C = value; return 8;
					 // no flags changed
				   }
		case 0x16: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD D, %02X", value); PC+=2;
					 D = value; return 8;
					 // no flags changed
				   }
		case 0x1E: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD E, %02X", value); PC+=2;
					 E = value; return 8;
					 // no flags changed
				   }
		case 0x26: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD H, %02X", value); PC+=2;
					 H = value; return 8;
					 // no flags changed
				   }
		case 0x2E: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD L, %02X", value); PC+=2;
					 L = value; return 8;
					 // no flags changed
				   }
		case 0x36: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD (HL), %02X", value); PC+=2;
					 DMG::mmu.write8(get_HL(), value); return 12;
					 // no flags changed
				   }
		case 0x3E: {
					 const uint8_t value = DMG::mmu.read8(PC+1);
					 DMG::log("LD A, %02X", value); PC+=2;
					 A = value; return 8;
					 // no flags changed
				   }

		// LD A, r16mem
		// ***************************************************************************************
		case 0x0A: {
					 DMG::log("LD A, (BC)"); PC++;
					 A = DMG::mmu.read8(get_BC());
					 return 8;
					 // no flags changed
				   }
		case 0x1A: {
					 DMG::log("LD A, (DE)"); PC++;
					 A = DMG::mmu.read8(get_DE());
					 return 8;
					 // no flags changed
				   }
		case 0x2A: {
					 DMG::log("LD A, (HL+)"); PC++;
					 A = DMG::mmu.read8(get_HL());
					 set_HL(get_HL() + 1);
					 return 8;
					 // no flags changed
				   }
		case 0x3A: {
					 DMG::log("LD A, (HL-)"); PC++;
					 A = DMG::mmu.read8(get_HL());
					 set_HL(get_HL() - 1);
					 return 8;
					 // no flags changed
				   }

		// LD r16mem, A
		// ***************************************************************************************
		case 0x02: {
					 DMG::log("LD (BC), A"); PC++;
					 DMG::mmu.write8(get_BC(), A);
					 return 8;
					 // no flags changed
				   }
		case 0x12: {
					 DMG::log("LD (DE), A"); PC++;
					 DMG::mmu.write8(get_DE(), A);
					 return 8;
					 // no flags changed
				   }
		case 0x22: {
					 DMG::log("LD (HL+), A"); PC++;
					 DMG::mmu.write8(get_HL(), A);
					 set_HL(get_HL() + 1);
					 return 8;
					 // no flags changed
				   }
		case 0x32: {
					 DMG::log("LD (HL-), A"); PC++;
					 DMG::mmu.write8(get_HL(), A);
					 set_HL(get_HL() - 1);
					 return 8;
					 // no flags changed
				   }

		// LD r8, r8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x40: DMG::log("LD B, B"); PC++; B = B; return 4;
		case 0x41: DMG::log("LD B, C"); PC++; B = C; return 4;
		case 0x42: DMG::log("LD B, D"); PC++; B = D; return 4;
		case 0x43: DMG::log("LD B, E"); PC++; B = E; return 4;
		case 0x44: DMG::log("LD B, H"); PC++; B = H; return 4;
		case 0x45: DMG::log("LD B, L"); PC++; B = L; return 4;
		case 0x46: DMG::log("LD B, (HL)"); PC++; B = DMG::mmu.read8(get_HL()); return 8;
		case 0x47: DMG::log("LD B, A"); PC++; B = A; return 4;

		case 0x48: DMG::log("LD C, B"); PC++; C = B; return 4;
		case 0x49: DMG::log("LD C, C"); PC++; C = C; return 4;
		case 0x4A: DMG::log("LD C, D"); PC++; C = D; return 4;
		case 0x4B: DMG::log("LD C, E"); PC++; C = E; return 4;
		case 0x4C: DMG::log("LD C, H"); PC++; C = H; return 4;
		case 0x4D: DMG::log("LD C, L"); PC++; C = L; return 4;
		case 0x4E: DMG::log("LD C, (HL)"); PC++; C = DMG::mmu.read8(get_HL()); return 8;
		case 0x4F: DMG::log("LD C, A"); PC++; C = A; return 4;

		case 0x50: DMG::log("LD D, B"); PC++; D = B; return 4;
		case 0x51: DMG::log("LD D, C"); PC++; D = C; return 4;
		case 0x52: DMG::log("LD D, D"); PC++; D = D; return 4;
		case 0x53: DMG::log("LD D, E"); PC++; D = E; return 4;
		case 0x54: DMG::log("LD D, H"); PC++; D = H; return 4;
		case 0x55: DMG::log("LD D, L"); PC++; D = L; return 4;
		case 0x56: DMG::log("LD D, (HL)"); PC++; D = DMG::mmu.read8(get_HL()); return 8;
		case 0x57: DMG::log("LD D, A"); PC++; D = A; return 4;

		case 0x58: DMG::log("LD E, B"); PC++; E = B; return 4;
		case 0x59: DMG::log("LD E, C"); PC++; E = C; return 4;
		case 0x5A: DMG::log("LD E, D"); PC++; E = D; return 4;
		case 0x5B: DMG::log("LD E, E"); PC++; E = E; return 4;
		case 0x5C: DMG::log("LD E, H"); PC++; E = H; return 4;
		case 0x5D: DMG::log("LD E, L"); PC++; E = L; return 4;
		case 0x5E: DMG::log("LD E, (HL)"); PC++; E = DMG::mmu.read8(get_HL()); return 8;
		case 0x5F: DMG::log("LD E, A"); PC++; E = A; return 4;

		case 0x60: DMG::log("LD H, B"); PC++; H = B; return 4;
		case 0x61: DMG::log("LD H, C"); PC++; H = C; return 4;
		case 0x62: DMG::log("LD H, D"); PC++; H = D; return 4;
		case 0x63: DMG::log("LD H, E"); PC++; H = E; return 4;
		case 0x64: DMG::log("LD H, H"); PC++; H = H; return 4;
		case 0x65: DMG::log("LD H, L"); PC++; H = L; return 4;
		case 0x66: DMG::log("LD H, (HL)"); PC++; H = DMG::mmu.read8(get_HL()); return 8;
		case 0x67: DMG::log("LD H, A"); PC++; H = A; return 4;

		case 0x68: DMG::log("LD L, B"); PC++; L = B; return 4;
		case 0x69: DMG::log("LD L, C"); PC++; L = C; return 4;
		case 0x6A: DMG::log("LD L, D"); PC++; L = D; return 4;
		case 0x6B: DMG::log("LD L, E"); PC++; L = E; return 4;
		case 0x6C: DMG::log("LD L, H"); PC++; L = H; return 4;
		case 0x6D: DMG::log("LD L, L"); PC++; L = L; return 4;
		case 0x6E: DMG::log("LD L, (HL)"); PC++; L = DMG::mmu.read8(get_HL()); return 8;
		case 0x6F: DMG::log("LD L, A"); PC++; L = A; return 4;

		case 0x70: DMG::log("LD HL, B"); PC++; DMG::mmu.write8(get_HL(), B); return 8;
		case 0x71: DMG::log("LD HL, C"); PC++; DMG::mmu.write8(get_HL(), C); return 8;
		case 0x72: DMG::log("LD HL, D"); PC++; DMG::mmu.write8(get_HL(), D); return 8;
		case 0x73: DMG::log("LD HL, E"); PC++; DMG::mmu.write8(get_HL(), E); return 8;
		case 0x74: DMG::log("LD HL, H"); PC++; DMG::mmu.write8(get_HL(), H); return 8;
		case 0x75: DMG::log("LD HL, L"); PC++; DMG::mmu.write8(get_HL(), L); return 8;
		case 0x76: DMG::log("HALT"); PC++; fHALT = true; return 4;
		case 0x77: DMG::log("LD HL, A"); PC++; DMG::mmu.write8(get_HL(), A); return 8;

		case 0x78: DMG::log("LD A, B"); PC++; A = B; return 4;
		case 0x79: DMG::log("LD A, C"); PC++; A = C; return 4;
		case 0x7A: DMG::log("LD A, D"); PC++; A = D; return 4;
		case 0x7B: DMG::log("LD A, E"); PC++; A = E; return 4;
		case 0x7C: DMG::log("LD A, H"); PC++; A = H; return 4;
		case 0x7D: DMG::log("LD A, L"); PC++; A = L; return 4;
		case 0x7E: DMG::log("LD A, (HL)"); PC++; A = DMG::mmu.read8(get_HL()); return 8;
		case 0x7F: DMG::log("LD A, A"); PC++; A = A; return 4;

		// PUSH r16
		// ***************************************************************************************
		case 0xC5: { DMG::log("PUSH BC"); PC++; write_SP_u16(get_BC()); return 16; } // no flags changed
		case 0xD5: { DMG::log("PUSH DE"); PC++; write_SP_u16(get_DE()); return 16; } // no flags changed
		case 0xE5: { DMG::log("PUSH HL"); PC++; write_SP_u16(get_HL()); return 16; } // no flags changed
		case 0xF5: { DMG::log("PUSH AF"); PC++; write_SP_u16(get_AF()); return 16; } // no flags changed

		// POP r16
		// ***************************************************************************************
		case 0xC1: { DMG::log("POP BC"); PC++; set_BC(read_SP_u16()); return 12; } // no flags changed
		case 0xD1: { DMG::log("POP DE"); PC++; set_DE(read_SP_u16()); return 12; } // no flags changed
		case 0xE1: { DMG::log("POP HL"); PC++; set_HL(read_SP_u16()); return 12; } // no flags changed
		case 0xF1: { DMG::log("POP AF"); PC++; set_AF(read_SP_u16()); return 12; }

		// CALL
		// ***************************************************************************************
		case 0xCD: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("CALL %04X", value);
					 write_SP_u16(PC+3); PC = value; return 24; // no flags changed
				   }

		#define CALL_COND(cond) if (cond) { write_SP_u16(PC+3); PC = value; return 24; } else { PC+=3; return 12; } // no flags changed
		case 0xC4: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("CALL NZ, %04X", value);
					 CALL_COND(!fZ)
				   }
		case 0xD4: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("CALL NC, %04X", value);
					 CALL_COND(!fC)
				   }
		case 0xCC: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("CALL Z, %04X", value);
					 CALL_COND(fZ)
				   }
		case 0xDC: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("CALL C, %04X", value);
					 CALL_COND(fC)
				   }
		#undef CALL_COND

		// JP
		// ***************************************************************************************
		case 0xE9: DMG::log("JP HL"); PC = get_HL(); return 4; // no flags changed

		#define JP_COND(cond) if (cond) { PC = value; return 16; } else { PC+=3; return 12; } // no flags changed
		case 0xC3: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("JP %04X", value);
					 PC = value; return 16; // no flags changed
				   }
		case 0xC2: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("JP NZ, %04X", value);
					 JP_COND(!fZ)
				   }
		case 0xD2: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("JP NC, %04X", value);
					 JP_COND(!fC)
				   }
		case 0xCA: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("JP Z, %04X", value);
					 JP_COND(fZ)
				   }
		case 0xDA: {
					 uint16_t value = DMG::mmu.read16(PC+1); DMG::log("JP C, %04X", value);
					 JP_COND(fC)
				   }
		#undef JP_COND

		// JR
		// ***************************************************************************************
		#define JR_OP			int offset = (signed char) DMG::mmu.read8(PC+1); uint16_t value = (PC+2) + offset;
		#define JR_COND(cond)	if (cond) { PC = value; return 12; } else { PC+=2; return 8; } // no flags changed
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
					 DMG::log("RLCA"); PC++;
					 uint8_t value = ((A << 1) & 0b11111110) | ((A >> 7) & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRCA
		// ***************************************************************************************
		case 0x0F: {
					 DMG::log("RRCA"); PC++;
					 uint8_t value = ((A & 0b11111110) >> 1) | ((A & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// RLA
		// ***************************************************************************************
		case 0x17: {
					 DMG::log("RLA"); PC++;
					 uint8_t value = ((A & 0b01111111) << 1) | (fC & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 return 4;
				   }

		// RRA
		// ***************************************************************************************
		case 0x1F: {
					 DMG::log("RRA"); PC++;
					 uint8_t value = ((A & 0b11111110) >> 1) | ((fC & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 return 4;
				   }

		// ***************************************************************************************
		case 0xCB:
			opcode = DMG::mmu.read8(PC+1);
			switch (opcode)
			{
				// RLC r8
				// ***************************************************************************************
				#define RLC_OP(r8)	PC+=2; \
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
				#define RRC_OP(r8)	PC+=2; \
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
				#define RL_OP(r8)	PC+=2; \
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
				#define RR_OP(r8)	PC+=2; \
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
				#define SLA_OP(r8)	PC+=2; \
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
				#define SRA_OP(r8)	PC+=2; \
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
				#define SWAP_OP(r8)	PC+=2; \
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
				#define SRL_OP(r8)	PC+=2; \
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
					if (operand == 0) { DMG::log("BIT %d, B", bit); PC+=2; fZ = (B & (1 << bit)) == 0; return 8; }
					else if (operand == 1) { DMG::log("BIT %d, C", bit); PC+=2; fZ = (C & (1 << bit)) == 0; return 8; }
					else if (operand == 2) { DMG::log("BIT %d, D", bit); PC+=2; fZ = (D & (1 << bit)) == 0; return 8; }
					else if (operand == 3) { DMG::log("BIT %d, E", bit); PC+=2; fZ = (E & (1 << bit)) == 0; return 8; }
					else if (operand == 4) { DMG::log("BIT %d, H", bit); PC+=2; fZ = (H & (1 << bit)) == 0; return 8; }
					else if (operand == 5) { DMG::log("BIT %d, L", bit); PC+=2; fZ = (L & (1 << bit)) == 0; return 8; }
					else if (operand == 6) { DMG::log("BIT %d, (HL)", bit); PC+=2; fZ = (DMG::mmu.read8(get_HL()) & (1 << bit)) == 0; return 12; }
					else if (operand == 7) { DMG::log("BIT %d, A", bit); PC+=2; fZ = (A & (1 << bit)) == 0; return 8; }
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
					if (operand == 0) { DMG::log("RES %d, B", bit); PC+=2; B &= ~(1 << bit); return 8; }
					else if (operand == 1) { DMG::log("RES %d, C", bit); PC+=2; C &= ~(1 << bit); return 8; }
					else if (operand == 2) { DMG::log("RES %d, D", bit); PC+=2; D &= ~(1 << bit); return 8; }
					else if (operand == 3) { DMG::log("RES %d, E", bit); PC+=2; E &= ~(1 << bit); return 8; }
					else if (operand == 4) { DMG::log("RES %d, H", bit); PC+=2; H &= ~(1 << bit); return 8; }
					else if (operand == 5) { DMG::log("RES %d, L", bit); PC+=2; L &= ~(1 << bit); return 8; }
					else if (operand == 6) { DMG::log("RES %d, (HL)", bit); PC+=2; DMG::mmu.write8(get_HL(), DMG::mmu.read8(get_HL()) & ~(1 << bit)); return 16; }
					else if (operand == 7) { DMG::log("RES %d, A", bit); PC+=2; A &= ~(1 << bit); return 8; }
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
					if (operand == 0) { DMG::log("SET %d, B", bit); PC+=2; B |= (1 << bit); return 8; }
					else if (operand == 1) { DMG::log("SET %d, C", bit); PC+=2; C |= (1 << bit); return 8; }
					else if (operand == 2) { DMG::log("SET %d, D", bit); PC+=2; D |= (1 << bit); return 8; }
					else if (operand == 3) { DMG::log("SET %d, E", bit); PC+=2; E |= (1 << bit); return 8; }
					else if (operand == 4) { DMG::log("SET %d, H", bit); PC+=2; H |= (1 << bit); return 8; }
					else if (operand == 5) { DMG::log("SET %d, L", bit); PC+=2; L |= (1 << bit); return 8; }
					else if (operand == 6) { DMG::log("SET %d, (HL)", bit); PC+=2; DMG::mmu.write8(get_HL(), DMG::mmu.read8(get_HL()) | (1 << bit)); return 16; }
					else if (operand == 7) { DMG::log("SET %d, A", bit); PC+=2; A |= (1 << bit); return 8; }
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
			printf("Illegal opcode %02X at $%04X, exiting.", opcode, PC);
			exit(0);
			return 0;
	}
}