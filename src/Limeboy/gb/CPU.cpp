#include "Limeboy/GB.hpp"

// Function macros
#define EXTRAOP					ops.push_back([this]
#define EXTRAOP_END				);

#define STACK_WRITE(value)		EXTRAOP { SP--; } EXTRAOP_END \
								EXTRAOP { DMG::mmu.write8(SP, value >> 8 & 0xFF); SP--; } EXTRAOP_END \
								EXTRAOP { DMG::mmu.write8(SP, value & 0xFF); } EXTRAOP_END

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

static void CPU_LOG(bool must_log, const uint16_t pc, const char* fmt, ...)
{
	if (must_log)
	{
		// Copy arguments to string and allocate buffer
		char szBuff[512];
		va_list args;
		va_start(args, fmt);
		vsnprintf(szBuff, sizeof(szBuff), fmt, args);
		va_end(args);
		printf("[CPU:%04X] %s\n", pc, szBuff);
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
				ops.push_back([this] { });
				ops.push_back([this] { });

				// Push PC to stack (consumes 2 M-cycles)
				ops.push_back([this] {
					SP--;
					DMG::mmu.write8(SP, PC >> 8 & 0xFF);
				} );
				ops.push_back([this] {
					SP--;
					DMG::mmu.write8(SP, PC & 0xFF);
				} );

				// Set PC to interrupt handler (consumes another M-cycle)
				switch (i)
				{
					case 0: ops.push_back([this] { PC = 0x40; }); break;
					case 1: ops.push_back([this] { PC = 0x48; }); break;
					case 2: ops.push_back([this] { PC = 0x50; }); break;
					case 3: ops.push_back([this] { PC = 0x58; }); break;
					case 4: ops.push_back([this] { PC = 0x60; }); break;
				}

				return 0;
			}
		}
	}

	return 0;
}

void Limeboy::DMG::CPU::decode()
{
	if (fHALT)
	{
		opcode = DMG::mmu.read8(PC);
		fHALT = false;
		printf("HALT bug\n");
		return;
	}

	tmp_8[0] = tmp_8[1] = tmp_16[0] = tmp_16[1] = 0;
	const uint16_t old_PC = PC;
	opcode = DMG::mmu.read8(PC++);

	switch (opcode)
	{
		// unclassified
		// ***************************************************************************************
		case 0x00: CPU_LOG(DMG::must_log, old_PC, "NOP"); break;
		case 0x10:
			{
				CPU_LOG(DMG::must_log, old_PC, "STOP");
				uint8_t JOYP = DMG::mmu.read8(0xFF00);
				if ((JOYP & 0x0F) != 0x0F && (JOYP & 0x30) != 0x30)
				{
					// Button is held and selected

					if ((REG_IE & REG_IF) == 0)
					{
						// No interrupt pending
						EXTRAOP { } EXTRAOP_END // This should read the second byte as an opcode but it is ignored
						fHALT = true;
					}
					// else: do nothing
				}
				else
				{
					// KEY1 speed switch not requested
					// TO-DO

					if ((REG_IE & REG_IF) == 0)
					{
						// No interrupt pending
						EXTRAOP { } EXTRAOP_END // This should read the second byte as an opcode but it is ignored
					}

					fSTOP = true;
					mmu.memory[0xFF04] = 0; // reset DIV
				}
				break;
			}
		case 0xFB: CPU_LOG(DMG::must_log, old_PC, "EI"); fIME = true; break;
		case 0xF3: CPU_LOG(DMG::must_log, old_PC, "DI"); fIME = false; break;
		case 0x37: CPU_LOG(DMG::must_log, old_PC, "SCF"); fN = false; fH = false; fC = true; break;
		case 0x2F: CPU_LOG(DMG::must_log, old_PC, "CPL"); A = ~A; fN = true; fH = true; break;
		case 0x3F: CPU_LOG(DMG::must_log, old_PC, "CCF"); fN = false; fH = false; fC = !fC; break;
		case 0x27:
			{
				CPU_LOG(DMG::must_log, old_PC, "DAA");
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
			break;

		// RET
		// ***************************************************************************************
		#define RET		tmp_16[0] |= DMG::mmu.read8(SP++); \
						EXTRAOP { tmp_16[0] |= (DMG::mmu.read8(SP++) << 8); } EXTRAOP_END \
						EXTRAOP { PC = tmp_16[0]; } EXTRAOP_END \
						break;

		case 0xC9: CPU_LOG(DMG::must_log, old_PC, "RET"); RET;
		case 0xD9: CPU_LOG(DMG::must_log, old_PC, "RETI"); fIME = true; RET;
		case 0xC0: CPU_LOG(DMG::must_log, old_PC, "RET NZ"); if (!fZ) { RET } else { break; }
		case 0xD0: CPU_LOG(DMG::must_log, old_PC, "RET NC"); if (!fC) { RET } else { break; }
		case 0xC8: CPU_LOG(DMG::must_log, old_PC, "RET Z"); if (fZ) { RET } else { break; }
		case 0xD8: CPU_LOG(DMG::must_log, old_PC, "RET C"); if (fC) { RET } else { break; }
		#undef RET

		// RST
		// ***************************************************************************************
		#define RST(value)		EXTRAOP { SP--; } EXTRAOP_END \
								EXTRAOP { DMG::mmu.write8(SP, PC >> 8 & 0xFF); SP--; } EXTRAOP_END \
								EXTRAOP { \
									DMG::mmu.write8(SP, PC & 0xFF); \
									PC = value; \
								} EXTRAOP_END

		case 0xC7: CPU_LOG(DMG::must_log, old_PC, "RST $00"); RST(0x00); break;
		case 0xD7: CPU_LOG(DMG::must_log, old_PC, "RST $10"); RST(0x10); break;
		case 0xE7: CPU_LOG(DMG::must_log, old_PC, "RST $20"); RST(0x20); break;
		case 0xF7: CPU_LOG(DMG::must_log, old_PC, "RST $30"); RST(0x30); break;
		case 0xCF: CPU_LOG(DMG::must_log, old_PC, "RST $08"); RST(0x08); break;
		case 0xDF: CPU_LOG(DMG::must_log, old_PC, "RST $18"); RST(0x18); break;
		case 0xEF: CPU_LOG(DMG::must_log, old_PC, "RST $28"); RST(0x28); break;
		case 0xFF: CPU_LOG(DMG::must_log, old_PC, "RST $38"); RST(0x38); break;
		#undef RST

		// ADD HL
		// ***************************************************************************************
		#define ADD_HL(r16)		tmp_16[0] = REG_HL; \
								tmp_16[1] = r16; \
								\
								fN = false; \
								fH = ((tmp_16[0] & 0x0FFF) + (tmp_16[1] & 0x0FFF)) > 0x0FFF; \
								fC = tmp_16[0] + tmp_16[1] > 0xFFFF; \
								tmp_16[0] += tmp_16[1]; \
								\
								L = tmp_16[0] & 0xFF; \
								EXTRAOP { H = tmp_16[0] >> 8 & 0xFF; } EXTRAOP_END

		case 0x09: { CPU_LOG(DMG::must_log, old_PC, "ADD HL, BC"); ADD_HL(REG_BC); break; }
		case 0x19: { CPU_LOG(DMG::must_log, old_PC, "ADD HL, DE"); ADD_HL(REG_DE); break; }
		case 0x29: { CPU_LOG(DMG::must_log, old_PC, "ADD HL, HL"); ADD_HL(REG_HL); break; }
		case 0x39: { CPU_LOG(DMG::must_log, old_PC, "ADD HL, SP"); ADD_HL(SP); break; }
		#undef ADD_HL

		// ADD SP, s8
		// ***************************************************************************************
		case 0xE8: {
					 CPU_LOG(DMG::must_log, old_PC, "ADD SP, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						signed char offset = (signed char) DMG::mmu.read8(PC++);
						tmp_16[0] = SP + offset;
						fZ = false;
						fN = false;
						fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
						fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					 }
					 EXTRAOP_END
					 EXTRAOP {
						SP = tmp_16[0];
					 } EXTRAOP_END
					 break;
				   }

		// LD HL, SP+s8
		// ***************************************************************************************
		case 0xF8: {
					 CPU_LOG(DMG::must_log, old_PC, "LD HL, SP+%02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						signed char offset = (signed char) DMG::mmu.read8(PC++);
						tmp_16[0] = SP + offset;
						fZ = false;
						fN = false;
						fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
						fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
						L = tmp_16[0] & 0xFF;
					 }
					 EXTRAOP_END
					 EXTRAOP {
						H = tmp_16[0] >> 8 & 0xFF;
					 } EXTRAOP_END
					 break;
				   }

		// ADD r8
		// ***************************************************************************************
		#define ADD_OP(r8)	const int value = A + (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x80: { CPU_LOG(DMG::must_log, old_PC, "ADD A, B"); ADD_OP(B); break; }
		case 0x81: { CPU_LOG(DMG::must_log, old_PC, "ADD A, C"); ADD_OP(C); break; }
		case 0x82: { CPU_LOG(DMG::must_log, old_PC, "ADD A, D"); ADD_OP(D); break; }
		case 0x83: { CPU_LOG(DMG::must_log, old_PC, "ADD A, E"); ADD_OP(E); break; }
		case 0x84: { CPU_LOG(DMG::must_log, old_PC, "ADD A, H"); ADD_OP(H); break; }
		case 0x85: { CPU_LOG(DMG::must_log, old_PC, "ADD A, L"); ADD_OP(L); break; }
		case 0x86: {
					 CPU_LOG(DMG::must_log, old_PC, "ADD A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { ADD_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x87: { CPU_LOG(DMG::must_log, old_PC, "ADD A, A"); ADD_OP(A); break; }
		case 0xC6: {
					 CPU_LOG(DMG::must_log, old_PC, "ADD A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { ADD_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef ADD_OP

		// ADC
		// ***************************************************************************************
		#define ADC_OP(r8)	const int value = A + (r8) + fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = false; \
							fH = (A & 0x0F) + ((r8) & 0x0F) + fC > 0x0F; \
							fC = value > 0xFF; \
							A = value;

		case 0x88: { CPU_LOG(DMG::must_log, old_PC, "ADC A, B"); ADC_OP(B); break; }
		case 0x89: { CPU_LOG(DMG::must_log, old_PC, "ADC A, C"); ADC_OP(C); break; }
		case 0x8A: { CPU_LOG(DMG::must_log, old_PC, "ADC A, D"); ADC_OP(D); break; }
		case 0x8B: { CPU_LOG(DMG::must_log, old_PC, "ADC A, E"); ADC_OP(E); break; }
		case 0x8C: { CPU_LOG(DMG::must_log, old_PC, "ADC A, H"); ADC_OP(H); break; }
		case 0x8D: { CPU_LOG(DMG::must_log, old_PC, "ADC A, L"); ADC_OP(L); break; }
		case 0x8E: {
					 CPU_LOG(DMG::must_log, old_PC, "ADC A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { ADC_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x8F: { CPU_LOG(DMG::must_log, old_PC, "ADC A, A"); ADC_OP(A); break; }
		case 0xCE: {
					 CPU_LOG(DMG::must_log, old_PC, "ADC A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { ADC_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef ADC_OP

		// SUB
		// ***************************************************************************************
		#define SUB_OP(r8)	const int value = A - (r8); \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
							fC = value < 0; \
							A = value;

		case 0x90: { CPU_LOG(DMG::must_log, old_PC, "SUB A, B"); SUB_OP(B); break; }
		case 0x91: { CPU_LOG(DMG::must_log, old_PC, "SUB A, C"); SUB_OP(C); break; }
		case 0x92: { CPU_LOG(DMG::must_log, old_PC, "SUB A, D"); SUB_OP(D); break; }
		case 0x93: { CPU_LOG(DMG::must_log, old_PC, "SUB A, E"); SUB_OP(E); break; }
		case 0x94: { CPU_LOG(DMG::must_log, old_PC, "SUB A, H"); SUB_OP(H); break; }
		case 0x95: { CPU_LOG(DMG::must_log, old_PC, "SUB A, L"); SUB_OP(L); break; }
		case 0x96: {
					 CPU_LOG(DMG::must_log, old_PC, "SUB A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { SUB_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x97: { CPU_LOG(DMG::must_log, old_PC, "SUB A, A"); SUB_OP(A); break; }
		case 0xD6: {
					 CPU_LOG(DMG::must_log, old_PC, "SUB A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { SUB_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef SUB_OP

		// SBC
		// ***************************************************************************************
		#define SBC_OP(r8)	const int value = A - (r8) - fC; \
							fZ = static_cast<uint8_t>(value) == 0; \
							fN = true; \
							fH = (A & 0x0F) - ((r8) & 0x0F) - fC < 0x00; \
							fC = value < 0; \
							A = static_cast<uint8_t>(value);

		case 0x98: { CPU_LOG(DMG::must_log, old_PC, "SBC A, B"); SBC_OP(B); break; }
		case 0x99: { CPU_LOG(DMG::must_log, old_PC, "SBC A, C"); SBC_OP(C); break; }
		case 0x9A: { CPU_LOG(DMG::must_log, old_PC, "SBC A, D"); SBC_OP(D); break; }
		case 0x9B: { CPU_LOG(DMG::must_log, old_PC, "SBC A, E"); SBC_OP(E); break; }
		case 0x9C: { CPU_LOG(DMG::must_log, old_PC, "SBC A, H"); SBC_OP(H); break; }
		case 0x9D: { CPU_LOG(DMG::must_log, old_PC, "SBC A, L"); SBC_OP(L); break; }
		case 0x9E: {
					 CPU_LOG(DMG::must_log, old_PC, "SBC A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { SBC_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x9F: { CPU_LOG(DMG::must_log, old_PC, "SBC A, A"); SBC_OP(A); break; }
		case 0xDE: {
					 CPU_LOG(DMG::must_log, old_PC, "SBC A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { SBC_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef SBC_OP

		// INC r8
		// ***************************************************************************************
		#define INC_OP(r8)	const uint8_t value = (r8) + 1; \
							fZ = value == 0; \
							fN = false; \
							fH = (((r8) & 0x0F) + 1) > 0x0F; \
							r8 = value; \
							/* carry not set ? */

		case 0x04: { CPU_LOG(DMG::must_log, old_PC, "INC B"); INC_OP(B); break; }
		case 0x0C: { CPU_LOG(DMG::must_log, old_PC, "INC C"); INC_OP(C); break; }
		case 0x14: { CPU_LOG(DMG::must_log, old_PC, "INC D"); INC_OP(D); break; }
		case 0x1C: { CPU_LOG(DMG::must_log, old_PC, "INC E"); INC_OP(E); break; }
		case 0x24: { CPU_LOG(DMG::must_log, old_PC, "INC H"); INC_OP(H); break; }
		case 0x2C: { CPU_LOG(DMG::must_log, old_PC, "INC L"); INC_OP(L); break; }
		case 0x34: {
					 CPU_LOG(DMG::must_log, old_PC, "INC (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { INC_OP(tmp_8[0]); DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x3C: { CPU_LOG(DMG::must_log, old_PC, "INC A"); INC_OP(A); break; }
		#undef INC_OP

		// DEC r8
		// ***************************************************************************************
		#define DEC_OP(r8)	const uint8_t value = (r8) - 1; \
							fZ = value == 0; \
							fN = true; \
							fH = (((r8) & 0x0F) - 1) < 0x00; \
							r8 = value; \
							/* carry not set ? */

		case 0x05: { CPU_LOG(DMG::must_log, old_PC, "DEC B"); DEC_OP(B); break; }
		case 0x0D: { CPU_LOG(DMG::must_log, old_PC, "DEC C"); DEC_OP(C); break; }
		case 0x15: { CPU_LOG(DMG::must_log, old_PC, "DEC D"); DEC_OP(D); break; }
		case 0x1D: { CPU_LOG(DMG::must_log, old_PC, "DEC E"); DEC_OP(E); break; }
		case 0x25: { CPU_LOG(DMG::must_log, old_PC, "DEC H"); DEC_OP(H); break; }
		case 0x2D: { CPU_LOG(DMG::must_log, old_PC, "DEC L"); DEC_OP(L); break; }
		case 0x35: {
					 CPU_LOG(DMG::must_log, old_PC, "DEC (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { DEC_OP(tmp_8[0]); DMG::mmu.write8(REG_HL, value); } EXTRAOP_END
					 break;
				   }
		case 0x3D: { CPU_LOG(DMG::must_log, old_PC, "DEC A"); DEC_OP(A); break; }
		#undef DEC_OP

		// INC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define INC_OP(A, B)	tmp_16[0] = (A << 8) | B; \
								tmp_16[0]++; \
								B = tmp_16[0] & 0xFF; \
								EXTRAOP { A = tmp_16[0] >> 8 & 0xFF; } EXTRAOP_END

		case 0x03: { CPU_LOG(DMG::must_log, old_PC, "INC BC"); INC_OP(B, C); break; }
		case 0x13: { CPU_LOG(DMG::must_log, old_PC, "INC DE"); INC_OP(D, E); break; }
		case 0x23: { CPU_LOG(DMG::must_log, old_PC, "INC HL"); INC_OP(H, L); break; }
		case 0x33: {
					 CPU_LOG(DMG::must_log, old_PC, "INC SP");
					 tmp_16[0] = SP + 1;
					 SP &= 0xFF00; SP |= tmp_16[0] & 0xFF;
					 EXTRAOP { SP = tmp_16[0]; } EXTRAOP_END
					 break;
				   }
		#undef INC_OP

		// DEC r16
		// ***************************************************************************************
		// no flags changed for all following operations
		#define DEC_OP(A, B)	tmp_16[0] = (A << 8) | B; \
								tmp_16[0]--; \
								B = tmp_16[0] & 0xFF; \
								EXTRAOP { A = tmp_16[0] >> 8 & 0xFF; } EXTRAOP_END

		case 0x0B: { CPU_LOG(DMG::must_log, old_PC, "DEC BC"); DEC_OP(B, C); break; }
		case 0x1B: { CPU_LOG(DMG::must_log, old_PC, "DEC DE"); DEC_OP(D, E); break; }
		case 0x2B: { CPU_LOG(DMG::must_log, old_PC, "DEC HL"); DEC_OP(H, L); break; }
		case 0x3B: {
					 CPU_LOG(DMG::must_log, old_PC, "DEC SP");
					 tmp_16[0] = SP - 1;
					 SP &= 0xFF00;  SP |= tmp_16[0] & 0xFF;
					 EXTRAOP { SP = tmp_16[0]; } EXTRAOP_END
					 break;
				   }
		#undef DEC_OP

		// AND
		// ***************************************************************************************
		#define AND_OP(r8)	A &= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = true; \
							fC = false;

		case 0xA0: { CPU_LOG(DMG::must_log, old_PC, "AND A, B"); AND_OP(B); break; }
		case 0xA1: { CPU_LOG(DMG::must_log, old_PC, "AND A, C"); AND_OP(C); break; }
		case 0xA2: { CPU_LOG(DMG::must_log, old_PC, "AND A, D"); AND_OP(D); break; }
		case 0xA3: { CPU_LOG(DMG::must_log, old_PC, "AND A, E"); AND_OP(E); break; }
		case 0xA4: { CPU_LOG(DMG::must_log, old_PC, "AND A, H"); AND_OP(H); break; }
		case 0xA5: { CPU_LOG(DMG::must_log, old_PC, "AND A, L"); AND_OP(L); break; }
		case 0xA6: {
					 CPU_LOG(DMG::must_log, old_PC, "AND A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { AND_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0xA7: { CPU_LOG(DMG::must_log, old_PC, "AND A, A"); AND_OP(A); break; }
		case 0xE6: {
					 CPU_LOG(DMG::must_log, old_PC, "AND A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { AND_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef AND_OP

		// XOR
		// ***************************************************************************************
		#define XOR_OP(r8)	A ^= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xA8: { CPU_LOG(DMG::must_log, old_PC, "XOR A, B"); XOR_OP(B); break; }
		case 0xA9: { CPU_LOG(DMG::must_log, old_PC, "XOR A, C"); XOR_OP(C); break; }
		case 0xAA: { CPU_LOG(DMG::must_log, old_PC, "XOR A, D"); XOR_OP(D); break; }
		case 0xAB: { CPU_LOG(DMG::must_log, old_PC, "XOR A, E"); XOR_OP(E); break; }
		case 0xAC: { CPU_LOG(DMG::must_log, old_PC, "XOR A, H"); XOR_OP(H); break; }
		case 0xAD: { CPU_LOG(DMG::must_log, old_PC, "XOR A, L"); XOR_OP(L); break; }
		case 0xAE: {
					 CPU_LOG(DMG::must_log, old_PC, "XOR A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { XOR_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0xAF: { CPU_LOG(DMG::must_log, old_PC, "XOR A, A"); XOR_OP(A); break; }
		case 0xEE: {
					 CPU_LOG(DMG::must_log, old_PC, "XOR A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { XOR_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef XOR_OP

		// OR
		// ***************************************************************************************
		#define OR_OP(r8)	A |= (r8); \
							fZ = A == 0; \
							fN = false; \
							fH = false; \
							fC = false;

		case 0xB0: { CPU_LOG(DMG::must_log, old_PC, "OR A, B"); OR_OP(B); break; }
		case 0xB1: { CPU_LOG(DMG::must_log, old_PC, "OR A, C"); OR_OP(C); break; }
		case 0xB2: { CPU_LOG(DMG::must_log, old_PC, "OR A, D"); OR_OP(D); break; }
		case 0xB3: { CPU_LOG(DMG::must_log, old_PC, "OR A, E"); OR_OP(E); break; }
		case 0xB4: { CPU_LOG(DMG::must_log, old_PC, "OR A, H"); OR_OP(H); break; }
		case 0xB5: { CPU_LOG(DMG::must_log, old_PC, "OR A, L"); OR_OP(L); break; }
		case 0xB6: {
					 CPU_LOG(DMG::must_log, old_PC, "OR A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { OR_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0xB7: { CPU_LOG(DMG::must_log, old_PC, "OR A, A"); OR_OP(A); break; }
		case 0xF6: {
					 CPU_LOG(DMG::must_log, old_PC, "OR A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { OR_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef OR_OP

		// CP
		// ***************************************************************************************
		#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
							fN = true; \
							fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
							fC = A - (r8) < 0x00; \

		case 0xB8: { CPU_LOG(DMG::must_log, old_PC, "CP A, B"); CP_OP(B); break; }
		case 0xB9: { CPU_LOG(DMG::must_log, old_PC, "CP A, C"); CP_OP(C); break; }
		case 0xBA: { CPU_LOG(DMG::must_log, old_PC, "CP A, D"); CP_OP(D); break; }
		case 0xBB: { CPU_LOG(DMG::must_log, old_PC, "CP A, E"); CP_OP(E); break; }
		case 0xBC: { CPU_LOG(DMG::must_log, old_PC, "CP A, H"); CP_OP(H); break; }
		case 0xBD: { CPU_LOG(DMG::must_log, old_PC, "CP A, L"); CP_OP(L); break; }
		case 0xBE: {
					 CPU_LOG(DMG::must_log, old_PC, "CP A, (HL)");
					 tmp_8[0] = DMG::mmu.read8(REG_HL);
					 EXTRAOP { CP_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0xBF: { CPU_LOG(DMG::must_log, old_PC, "CP A, A"); CP_OP(A); break; }
		case 0xFE: {
					 CPU_LOG(DMG::must_log, old_PC, "CP A, %02X", DMG::mmu.memory[PC]);
					 tmp_8[0] = DMG::mmu.read8(PC++);
					 EXTRAOP { CP_OP(tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		#undef CP_OP

		// LDH n8, A
		// ***************************************************************************************
		// no flags changed
		case 0xE0: {
					 CPU_LOG(DMG::must_log, old_PC, "LDH $FF%02X, A", DMG::mmu.memory[PC]);
					 EXTRAOP { tmp_8[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { DMG::mmu.write8(0xFF00 | tmp_8[0], A); } EXTRAOP_END
					 break;
				   }

		// LDH A, n8
		// ***************************************************************************************
		// no flags changed
		case 0xF0: {
					 CPU_LOG(DMG::must_log, old_PC, "LDH A, $FF%02X", DMG::mmu.memory[PC]);
					 EXTRAOP { tmp_8[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { A = DMG::mmu.read8(0xFF00 | tmp_8[0]); } EXTRAOP_END
					 break;
				   }

		// LDH (C), A
		// ***************************************************************************************
		// no flags changed
		case 0xE2: {
					 CPU_LOG(DMG::must_log, old_PC, "LDH $FF%02X, A", C);
					 EXTRAOP { DMG::mmu.write8(0xFF00 | C, A); } EXTRAOP_END
					 break;
				   }

		// LDH A, (C)
		// ***************************************************************************************
		// no flags changed
		case 0xF2: {
					 CPU_LOG(DMG::must_log, old_PC, "LDH A, $FF%02X", C);
					 EXTRAOP { A = DMG::mmu.read8(0xFF00 | C); } EXTRAOP_END
					 break;
				   }

		// LD n16, A
		// ***************************************************************************************
		// no flags changed
		case 0xEA: {
					 CPU_LOG(DMG::must_log, old_PC, "LD %04X, A", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; } EXTRAOP_END
					 EXTRAOP { DMG::mmu.write8(tmp_16[0], A); } EXTRAOP_END
					 break;
				   }

		// LD A, n16
		// ***************************************************************************************
		// no flags changed
		case 0xFA: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; } EXTRAOP_END
					 EXTRAOP { A = DMG::mmu.read8(tmp_16[0]); } EXTRAOP_END
					 break;
				   }

		// LD r16, n16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x01: {
					 CPU_LOG(DMG::must_log, old_PC, "LD BC, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { C = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { B = DMG::mmu.read8(PC++); } EXTRAOP_END
					 break;
				   }
		case 0x11: {
					 CPU_LOG(DMG::must_log, old_PC, "LD DE, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { E = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { D = DMG::mmu.read8(PC++); } EXTRAOP_END
					 break;
				   }
		case 0x21: {
					 CPU_LOG(DMG::must_log, old_PC, "LD HL, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { L = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { H = DMG::mmu.read8(PC++); } EXTRAOP_END
					 break;
				   }
		case 0x31: {
					 CPU_LOG(DMG::must_log, old_PC, "LD SP, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { SP &= 0xFF00; SP |= DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { SP &= 0x00FF; SP |= DMG::mmu.read8(PC++) << 8; } EXTRAOP_END
					 break;
				   }

		// LD SP, HL
		// ***************************************************************************************
		// no flags changed
		case 0xF9: {
					 CPU_LOG(DMG::must_log, old_PC, "LD SP, HL");
					 EXTRAOP { SP &= 0xFF00; SP |= L; } EXTRAOP_END
					 EXTRAOP { SP &= 0x00FF; SP |= H << 8; } EXTRAOP_END
					 break;
				   }

		// LD n16, SP
		// ***************************************************************************************
		// no flags changed
		case 0x08: {
					 CPU_LOG(DMG::must_log, old_PC, "LD %04X, SP", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; } EXTRAOP_END
					 EXTRAOP { DMG::mmu.write8(tmp_16[0]++, SP & 0xFF); } EXTRAOP_END
					 EXTRAOP { DMG::mmu.write8(tmp_16[0], SP >> 8 & 0xFF); } EXTRAOP_END
					 break;
				   }

		// LD r8, n8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x06: {
					 CPU_LOG(DMG::must_log, old_PC, "LD B, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						B = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x0E: {
					 CPU_LOG(DMG::must_log, old_PC, "LD C, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						C = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x16: {
					 CPU_LOG(DMG::must_log, old_PC, "LD D, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						D = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x1E: {
					 CPU_LOG(DMG::must_log, old_PC, "LD E, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						E = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x26: {
					 CPU_LOG(DMG::must_log, old_PC, "LD H, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						H = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x2E: {
					 CPU_LOG(DMG::must_log, old_PC, "LD L, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						L = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }
		case 0x36: {
					 CPU_LOG(DMG::must_log, old_PC, "LD (HL), %02X", DMG::mmu.memory[PC]);
					 EXTRAOP { tmp_8[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
					 break;
				   }
		case 0x3E: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, %02X", DMG::mmu.memory[PC]);
					 EXTRAOP {
						tmp_8[0] = DMG::mmu.read8(PC++);
						A = tmp_8[0];
					 } EXTRAOP_END
					 break;
				   }

		// LD A, r16mem
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x0A: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, (BC)");
					 EXTRAOP { A = DMG::mmu.read8(REG_BC); } EXTRAOP_END
					 break;
				   }
		case 0x1A: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, (DE)");
					 EXTRAOP { A = DMG::mmu.read8(REG_DE); } EXTRAOP_END
					 break;
				   }
		case 0x2A: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, (HL+)");
					 EXTRAOP {
						uint16_t HL = REG_HL;
						A = DMG::mmu.read8(HL++);
						H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 } EXTRAOP_END
					 break;
				   }
		case 0x3A: {
					 CPU_LOG(DMG::must_log, old_PC, "LD A, (HL-)");
					 EXTRAOP {
						uint16_t HL = REG_HL;
						A = DMG::mmu.read8(HL--);
						H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 } EXTRAOP_END
					 break;
				   }

		// LD r16mem, A
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x02: {
					 CPU_LOG(DMG::must_log, old_PC, "LD (BC), A");
					 EXTRAOP { DMG::mmu.write8(REG_BC, A); } EXTRAOP_END
					 break;
				   }
		case 0x12: {
					 CPU_LOG(DMG::must_log, old_PC, "LD (DE), A");
					 EXTRAOP { DMG::mmu.write8(REG_DE, A); } EXTRAOP_END
					 break;
				   }
		case 0x22: {
					 CPU_LOG(DMG::must_log, old_PC, "LD (HL+), A");
					 EXTRAOP {
						uint16_t HL = REG_HL;
						DMG::mmu.write8(HL++, A);
						H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 } EXTRAOP_END
					 break;
				   }
		case 0x32: {
					 CPU_LOG(DMG::must_log, old_PC, "LD (HL-), A");
					 EXTRAOP {
						uint16_t HL = REG_HL;
						DMG::mmu.write8(HL--, A);
						H = HL >> 8 & 0xFF; L = HL & 0xFF;
					 } EXTRAOP_END
					 break;
				   }

		// LD r8, r8
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0x40: { CPU_LOG(DMG::must_log, old_PC, "LD B, B"); B = B; break; }
		case 0x41: { CPU_LOG(DMG::must_log, old_PC, "LD B, C"); B = C; break; }
		case 0x42: { CPU_LOG(DMG::must_log, old_PC, "LD B, D"); B = D; break; }
		case 0x43: { CPU_LOG(DMG::must_log, old_PC, "LD B, E"); B = E; break; }
		case 0x44: { CPU_LOG(DMG::must_log, old_PC, "LD B, H"); B = H; break; }
		case 0x45: { CPU_LOG(DMG::must_log, old_PC, "LD B, L"); B = L; break; }
		case 0x46: { CPU_LOG(DMG::must_log, old_PC, "LD B, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { B = tmp_8[0]; } EXTRAOP_END break; }
		case 0x47: { CPU_LOG(DMG::must_log, old_PC, "LD B, A"); B = A; break; }

		case 0x48: { CPU_LOG(DMG::must_log, old_PC, "LD C, B"); C = B; break; }
		case 0x49: { CPU_LOG(DMG::must_log, old_PC, "LD C, C"); C = C; break; }
		case 0x4A: { CPU_LOG(DMG::must_log, old_PC, "LD C, D"); C = D; break; }
		case 0x4B: { CPU_LOG(DMG::must_log, old_PC, "LD C, E"); C = E; break; }
		case 0x4C: { CPU_LOG(DMG::must_log, old_PC, "LD C, H"); C = H; break; }
		case 0x4D: { CPU_LOG(DMG::must_log, old_PC, "LD C, L"); C = L; break; }
		case 0x4E: { CPU_LOG(DMG::must_log, old_PC, "LD C, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { C = tmp_8[0]; } EXTRAOP_END break; }
		case 0x4F: { CPU_LOG(DMG::must_log, old_PC, "LD C, A"); C = A; break; }

		case 0x50: { CPU_LOG(DMG::must_log, old_PC, "LD D, B"); D = B; break; }
		case 0x51: { CPU_LOG(DMG::must_log, old_PC, "LD D, C"); D = C; break; }
		case 0x52: { CPU_LOG(DMG::must_log, old_PC, "LD D, D"); D = D; break; }
		case 0x53: { CPU_LOG(DMG::must_log, old_PC, "LD D, E"); D = E; break; }
		case 0x54: { CPU_LOG(DMG::must_log, old_PC, "LD D, H"); D = H; break; }
		case 0x55: { CPU_LOG(DMG::must_log, old_PC, "LD D, L"); D = L; break; }
		case 0x56: { CPU_LOG(DMG::must_log, old_PC, "LD D, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { D = tmp_8[0]; } EXTRAOP_END break; }
		case 0x57: { CPU_LOG(DMG::must_log, old_PC, "LD D, A"); D = A; break; }

		case 0x58: { CPU_LOG(DMG::must_log, old_PC, "LD E, B"); E = B; break; }
		case 0x59: { CPU_LOG(DMG::must_log, old_PC, "LD E, C"); E = C; break; }
		case 0x5A: { CPU_LOG(DMG::must_log, old_PC, "LD E, D"); E = D; break; }
		case 0x5B: { CPU_LOG(DMG::must_log, old_PC, "LD E, E"); E = E; break; }
		case 0x5C: { CPU_LOG(DMG::must_log, old_PC, "LD E, H"); E = H; break; }
		case 0x5D: { CPU_LOG(DMG::must_log, old_PC, "LD E, L"); E = L; break; }
		case 0x5E: { CPU_LOG(DMG::must_log, old_PC, "LD E, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { E = tmp_8[0]; } EXTRAOP_END break; }
		case 0x5F: { CPU_LOG(DMG::must_log, old_PC, "LD E, A"); E = A; break; }

		case 0x60: { CPU_LOG(DMG::must_log, old_PC, "LD H, B"); H = B; break; }
		case 0x61: { CPU_LOG(DMG::must_log, old_PC, "LD H, C"); H = C; break; }
		case 0x62: { CPU_LOG(DMG::must_log, old_PC, "LD H, D"); H = D; break; }
		case 0x63: { CPU_LOG(DMG::must_log, old_PC, "LD H, E"); H = E; break; }
		case 0x64: { CPU_LOG(DMG::must_log, old_PC, "LD H, H"); H = H; break; }
		case 0x65: { CPU_LOG(DMG::must_log, old_PC, "LD H, L"); H = L; break; }
		case 0x66: { CPU_LOG(DMG::must_log, old_PC, "LD H, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { H = tmp_8[0]; } EXTRAOP_END break; }
		case 0x67: { CPU_LOG(DMG::must_log, old_PC, "LD H, A"); H = A; break; }

		case 0x68: { CPU_LOG(DMG::must_log, old_PC, "LD L, B"); L = B; break; }
		case 0x69: { CPU_LOG(DMG::must_log, old_PC, "LD L, C"); L = C; break; }
		case 0x6A: { CPU_LOG(DMG::must_log, old_PC, "LD L, D"); L = D; break; }
		case 0x6B: { CPU_LOG(DMG::must_log, old_PC, "LD L, E"); L = E; break; }
		case 0x6C: { CPU_LOG(DMG::must_log, old_PC, "LD L, H"); L = H; break; }
		case 0x6D: { CPU_LOG(DMG::must_log, old_PC, "LD L, L"); L = L; break; }
		case 0x6E: { CPU_LOG(DMG::must_log, old_PC, "LD L, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { L = tmp_8[0]; } EXTRAOP_END break; }
		case 0x6F: { CPU_LOG(DMG::must_log, old_PC, "LD L, A"); L = A; break; }

		case 0x70: { CPU_LOG(DMG::must_log, old_PC, "LD HL, B"); EXTRAOP { DMG::mmu.write8(REG_HL, B); } EXTRAOP_END break; }
		case 0x71: { CPU_LOG(DMG::must_log, old_PC, "LD HL, C"); EXTRAOP { DMG::mmu.write8(REG_HL, C); } EXTRAOP_END break; }
		case 0x72: { CPU_LOG(DMG::must_log, old_PC, "LD HL, D"); EXTRAOP { DMG::mmu.write8(REG_HL, D); } EXTRAOP_END break; }
		case 0x73: { CPU_LOG(DMG::must_log, old_PC, "LD HL, E"); EXTRAOP { DMG::mmu.write8(REG_HL, E); } EXTRAOP_END break; }
		case 0x74: { CPU_LOG(DMG::must_log, old_PC, "LD HL, H"); EXTRAOP { DMG::mmu.write8(REG_HL, H); } EXTRAOP_END break; }
		case 0x75: { CPU_LOG(DMG::must_log, old_PC, "LD HL, L"); EXTRAOP { DMG::mmu.write8(REG_HL, L); } EXTRAOP_END break; }
		case 0x76: { CPU_LOG(DMG::must_log, old_PC, "HALT"); fHALT = true; break; }
		case 0x77: { CPU_LOG(DMG::must_log, old_PC, "LD HL, A"); EXTRAOP { DMG::mmu.write8(REG_HL, A); } EXTRAOP_END break; }

		case 0x78: { CPU_LOG(DMG::must_log, old_PC, "LD A, B"); A = B; break; }
		case 0x79: { CPU_LOG(DMG::must_log, old_PC, "LD A, C"); A = C; break; }
		case 0x7A: { CPU_LOG(DMG::must_log, old_PC, "LD A, D"); A = D; break; }
		case 0x7B: { CPU_LOG(DMG::must_log, old_PC, "LD A, E"); A = E; break; }
		case 0x7C: { CPU_LOG(DMG::must_log, old_PC, "LD A, H"); A = H; break; }
		case 0x7D: { CPU_LOG(DMG::must_log, old_PC, "LD A, L"); A = L; break; }
		case 0x7E: { CPU_LOG(DMG::must_log, old_PC, "LD A, (HL)"); tmp_8[0] = DMG::mmu.read8(REG_HL); EXTRAOP { A = tmp_8[0]; } EXTRAOP_END break; }
		case 0x7F: { CPU_LOG(DMG::must_log, old_PC, "LD A, A"); A = A; break; }

		// PUSH r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC5: { CPU_LOG(DMG::must_log, old_PC, "PUSH BC"); STACK_WRITE(REG_BC); break; }
		case 0xD5: { CPU_LOG(DMG::must_log, old_PC, "PUSH DE"); STACK_WRITE(REG_DE); break; }
		case 0xE5: { CPU_LOG(DMG::must_log, old_PC, "PUSH HL"); STACK_WRITE(REG_HL); break; }
		case 0xF5: { CPU_LOG(DMG::must_log, old_PC, "PUSH AF"); STACK_WRITE(REG_AF); break; }

		// POP r16
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xC1: {
					 CPU_LOG(DMG::must_log, old_PC, "POP BC");
					 EXTRAOP { C = DMG::mmu.read8(SP++); } EXTRAOP_END
					 EXTRAOP { B = DMG::mmu.read8(SP++); } EXTRAOP_END
					 break;
				   }
		case 0xD1: {
					 CPU_LOG(DMG::must_log, old_PC, "POP DE");
					 EXTRAOP { E = DMG::mmu.read8(SP++); } EXTRAOP_END
					 EXTRAOP { D = DMG::mmu.read8(SP++); } EXTRAOP_END
					 break;
				   }
		case 0xE1: {
					 CPU_LOG(DMG::must_log, old_PC, "POP HL");
					 EXTRAOP { L = DMG::mmu.read8(SP++); } EXTRAOP_END
					 EXTRAOP { H = DMG::mmu.read8(SP++); } EXTRAOP_END
					 break;
				   }
		case 0xF1: {
					 CPU_LOG(DMG::must_log, old_PC, "POP AF");
					 EXTRAOP {
						fZ = DMG::mmu.memory[SP] & 0x80;
						fN = DMG::mmu.memory[SP] & 0x40;
						fH = DMG::mmu.memory[SP] & 0x20;
						fC = DMG::mmu.memory[SP] & 0x10;
						SP++;
					 }
					 EXTRAOP_END
					 EXTRAOP { A = DMG::mmu.read8(SP++); } EXTRAOP_END
					 break;
					}

		// CALL
		// ***************************************************************************************
		// no flags changed for all following operations
		#define CALL_OP			EXTRAOP { SP--; } EXTRAOP_END \
								EXTRAOP { DMG::mmu.write8(SP, PC >> 8 & 0xFF); SP--; } EXTRAOP_END \
								EXTRAOP { \
									DMG::mmu.write8(SP, PC & 0xFF); \
									PC = tmp_16[0]; \
								} EXTRAOP_END
		#define CALL_COND(cond) if (cond) { CALL_OP; }
		case 0xCD: {
					 CPU_LOG(DMG::must_log, old_PC, "CALL %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP {
						tmp_16[0] |= DMG::mmu.read8(PC++) << 8;
						CALL_OP
					 } EXTRAOP_END
					 break;
				   }
		case 0xC4: {
					 CPU_LOG(DMG::must_log, old_PC, "CALL NZ, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP {
						tmp_16[0] |= DMG::mmu.read8(PC++) << 8;
						CALL_COND(!fZ)
					 } EXTRAOP_END
					 break;
				   }
		case 0xD4: {
					 CPU_LOG(DMG::must_log, old_PC, "CALL NC, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP {
						tmp_16[0] |= DMG::mmu.read8(PC++) << 8;
						CALL_COND(!fC)
					 } EXTRAOP_END
					 break;
				   }
		case 0xCC: {
					 CPU_LOG(DMG::must_log, old_PC, "CALL Z, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP {
						tmp_16[0] |= DMG::mmu.read8(PC++) << 8;
						CALL_COND(fZ)
					 } EXTRAOP_END
					 break;
				   }
		case 0xDC: {
					 CPU_LOG(DMG::must_log, old_PC, "CALL C, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP {
						tmp_16[0] |= DMG::mmu.read8(PC++) << 8;
						CALL_COND(fC)
					 } EXTRAOP_END
					 break;
				   }
		#undef CALL_COND
		#undef CALL_OP

		// JP
		// ***************************************************************************************
		// no flags changed for all following operations
		case 0xE9: CPU_LOG(DMG::must_log, old_PC, "JP HL"); PC = REG_HL; break;

		#define JP_OP		  PC &= 0xFF00; PC |= tmp_16[0] & 0xFF; EXTRAOP { PC = tmp_16[0]; } EXTRAOP_END
		#define JP_COND(cond) if (cond) { JP_OP }
		case 0xC3: {
					 CPU_LOG(DMG::must_log, old_PC, "JP %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; JP_OP } EXTRAOP_END
					 break;
				   }
		case 0xC2: {
					 CPU_LOG(DMG::must_log, old_PC, "JP NZ, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; JP_COND(!fZ) } EXTRAOP_END
					 break;
				   }
		case 0xD2: {
					 CPU_LOG(DMG::must_log, old_PC, "JP NC, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; JP_COND(!fC) } EXTRAOP_END
					 break;
				   }
		case 0xCA: {
					 CPU_LOG(DMG::must_log, old_PC, "JP Z, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; JP_COND(fZ) } EXTRAOP_END
					 break;
				   }
		case 0xDA: {
					 CPU_LOG(DMG::must_log, old_PC, "JP C, %04X", DMG::mmu.memory[PC] | (DMG::mmu.memory[PC+1] << 8));
					 EXTRAOP { tmp_16[0] = DMG::mmu.read8(PC++); } EXTRAOP_END
					 EXTRAOP { tmp_16[0] |= DMG::mmu.read8(PC++) << 8; JP_COND(fC) } EXTRAOP_END
					 break;
				   }
		#undef JP_COND
		#undef JP_OP

		// JR
		// ***************************************************************************************
		// no flags changed for all following operations
		#define JR_OP			EXTRAOP { \
									signed char offset = (signed char) DMG::mmu.read8(PC++); \
									tmp_16[0] = PC + offset; \
								} \
								EXTRAOP_END \
								EXTRAOP { \
									PC = tmp_16[0]; \
								} EXTRAOP_END
		#define JR_COND(cond)	if (cond) { JR_OP } else { EXTRAOP { PC++; } EXTRAOP_END }
		case 0x18: {
					 CPU_LOG(DMG::must_log, old_PC, "JR %02X", DMG::mmu.memory[PC]);
					 JR_OP;
					 break;
				   }
		case 0x20: {
					 CPU_LOG(DMG::must_log, old_PC, "JR NZ, %02X", DMG::mmu.memory[PC]);
					 JR_COND(!fZ)
					 break;
				   }
		case 0x30: {
					 CPU_LOG(DMG::must_log, old_PC, "JR NC, %02X", DMG::mmu.memory[PC]);
					 JR_COND(!fC)
					 break;
				   }
		case 0x28: {
					 CPU_LOG(DMG::must_log, old_PC, "JR Z, %02X", DMG::mmu.memory[PC]);
					 JR_COND(fZ)
					 break;
				   }
		case 0x38: {
					 CPU_LOG(DMG::must_log, old_PC, "JR C, %02X", DMG::mmu.memory[PC]);
					 JR_COND(fC)
					 break;
				   }
		#undef JR_COND
		#undef JR_OP

		// RLCA
		// ***************************************************************************************
		case 0x07: {
					 CPU_LOG(DMG::must_log, old_PC, "RLCA");
					 uint8_t value = ((A << 1) & 0b11111110) | ((A >> 7) & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 break;
				   }

		// RRCA
		// ***************************************************************************************
		case 0x0F: {
					 CPU_LOG(DMG::must_log, old_PC, "RRCA");
					 uint8_t value = ((A & 0b11111110) >> 1) | ((A & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 break;
				   }

		// RLA
		// ***************************************************************************************
		case 0x17: {
					 CPU_LOG(DMG::must_log, old_PC, "RLA");
					 uint8_t value = ((A & 0b01111111) << 1) | (fC & 1);
					 fZ = false; fN = false; fH = false; fC = (A & 0x80) != 0;
					 A = value;
					 break;
				   }

		// RRA
		// ***************************************************************************************
		case 0x1F: {
					 CPU_LOG(DMG::must_log, old_PC, "RRA");
					 uint8_t value = ((A & 0b11111110) >> 1) | ((fC & 1) << 7);
					 fZ = false; fN = false; fH = false; fC = A & 0x01;
					 A = value;
					 break;
				   }

		// ***************************************************************************************
		case 0xCB:
			EXTRAOP {
				opcode = DMG::mmu.read8(PC);
				switch (opcode)
				{
					// RLC r8
					// ***************************************************************************************
					#define RLC_OP(r8)	uint8_t value = (((r8) << 1) & 0b11111110) | (((r8) >> 7) & 1); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x80; \
										r8 = value;

					case 0x00: { CPU_LOG(DMG::must_log, PC, "RLC B"); RLC_OP(B); break; }
					case 0x01: { CPU_LOG(DMG::must_log, PC, "RLC C"); RLC_OP(C); break; }
					case 0x02: { CPU_LOG(DMG::must_log, PC, "RLC D"); RLC_OP(D); break; }
					case 0x03: { CPU_LOG(DMG::must_log, PC, "RLC E"); RLC_OP(E); break; }
					case 0x04: { CPU_LOG(DMG::must_log, PC, "RLC H"); RLC_OP(H); break; }
					case 0x05: { CPU_LOG(DMG::must_log, PC, "RLC L"); RLC_OP(L); break; }
					case 0x06: {
								 CPU_LOG(DMG::must_log, PC, "RLC (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									RLC_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x07: { CPU_LOG(DMG::must_log, PC, "RLC A"); RLC_OP(A); break; }
					#undef RLC_OP

					// RRC r8
					// ***************************************************************************************
					#define RRC_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | (((r8) & 1) << 7); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x01; \
										r8 = value;

					case 0x08: { CPU_LOG(DMG::must_log, PC, "RRC B"); RRC_OP(B); break; }
					case 0x09: { CPU_LOG(DMG::must_log, PC, "RRC C"); RRC_OP(C); break; }
					case 0x0A: { CPU_LOG(DMG::must_log, PC, "RRC D"); RRC_OP(D); break; }
					case 0x0B: { CPU_LOG(DMG::must_log, PC, "RRC E"); RRC_OP(E); break; }
					case 0x0C: { CPU_LOG(DMG::must_log, PC, "RRC H"); RRC_OP(H); break; }
					case 0x0D: { CPU_LOG(DMG::must_log, PC, "RRC L"); RRC_OP(L); break; }
					case 0x0E: {
								 CPU_LOG(DMG::must_log, PC, "RRC (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									RRC_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x0F: { CPU_LOG(DMG::must_log, PC, "RRC A"); RRC_OP(A); break; }
					#undef RRC_OP

					// RL r8
					// ***************************************************************************************
					#define RL_OP(r8)	uint8_t value = (((r8) & 0b01111111) << 1) | (fC & 1); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = ((r8) & 0x80) != 0; \
										r8 = value;

					case 0x10: { CPU_LOG(DMG::must_log, PC, "RL B"); RL_OP(B); break; }
					case 0x11: { CPU_LOG(DMG::must_log, PC, "RL C"); RL_OP(C); break; }
					case 0x12: { CPU_LOG(DMG::must_log, PC, "RL D"); RL_OP(D); break; }
					case 0x13: { CPU_LOG(DMG::must_log, PC, "RL E"); RL_OP(E); break; }
					case 0x14: { CPU_LOG(DMG::must_log, PC, "RL H"); RL_OP(H); break; }
					case 0x15: { CPU_LOG(DMG::must_log, PC, "RL L"); RL_OP(L); break; }
					case 0x16: {
								 CPU_LOG(DMG::must_log, PC, "RL (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									RL_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x17: { CPU_LOG(DMG::must_log, PC, "RL A"); RL_OP(A); break; }
					#undef RL_OP

					// RR r8
					// ***************************************************************************************
					#define RR_OP(r8)	uint8_t value = (((r8) & 0b11111110) >> 1) | ((fC & 1) << 7); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x01; \
										r8 = value;

					case 0x18: { CPU_LOG(DMG::must_log, PC, "RR B"); RR_OP(B); break; }
					case 0x19: { CPU_LOG(DMG::must_log, PC, "RR C"); RR_OP(C); break; }
					case 0x1A: { CPU_LOG(DMG::must_log, PC, "RR D"); RR_OP(D); break; }
					case 0x1B: { CPU_LOG(DMG::must_log, PC, "RR E"); RR_OP(E); break; }
					case 0x1C: { CPU_LOG(DMG::must_log, PC, "RR H"); RR_OP(H); break; }
					case 0x1D: { CPU_LOG(DMG::must_log, PC, "RR L"); RR_OP(L); break; }
					case 0x1E: {
								 CPU_LOG(DMG::must_log, PC, "RR (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									RR_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x1F: { CPU_LOG(DMG::must_log, PC, "RR A"); RR_OP(A); break; }
					#undef RR_OP

					// SLA r8
					// ***************************************************************************************
					#define SLA_OP(r8)	uint8_t value = ((r8) << 1) & 0xFE; \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x80; \
										r8 = value;

					case 0x20: { CPU_LOG(DMG::must_log, PC, "SLA B"); SLA_OP(B); break; }
					case 0x21: { CPU_LOG(DMG::must_log, PC, "SLA C"); SLA_OP(C); break; }
					case 0x22: { CPU_LOG(DMG::must_log, PC, "SLA D"); SLA_OP(D); break; }
					case 0x23: { CPU_LOG(DMG::must_log, PC, "SLA E"); SLA_OP(E); break; }
					case 0x24: { CPU_LOG(DMG::must_log, PC, "SLA H"); SLA_OP(H); break; }
					case 0x25: { CPU_LOG(DMG::must_log, PC, "SLA L"); SLA_OP(L); break; }
					case 0x26: {
								 CPU_LOG(DMG::must_log, PC, "SLA (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									SLA_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x27: { CPU_LOG(DMG::must_log, PC, "SLA A"); SLA_OP(A); break; }
					#undef SLA_OP

					// SRA r8
					// ***************************************************************************************
					#define SRA_OP(r8)	uint8_t value = (((r8) >> 1) & 0x7F) | ((r8) & 0x80); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x01; \
										r8 = value;

					case 0x28: { CPU_LOG(DMG::must_log, PC, "SRA B"); SRA_OP(B); break; }
					case 0x29: { CPU_LOG(DMG::must_log, PC, "SRA C"); SRA_OP(C); break; }
					case 0x2A: { CPU_LOG(DMG::must_log, PC, "SRA D"); SRA_OP(D); break; }
					case 0x2B: { CPU_LOG(DMG::must_log, PC, "SRA E"); SRA_OP(E); break; }
					case 0x2C: { CPU_LOG(DMG::must_log, PC, "SRA H"); SRA_OP(H); break; }
					case 0x2D: { CPU_LOG(DMG::must_log, PC, "SRA L"); SRA_OP(L); break; }
					case 0x2E: {
								 CPU_LOG(DMG::must_log, PC, "SRA (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									SRA_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x2F: { CPU_LOG(DMG::must_log, PC, "SRA A"); SRA_OP(A); break; }
					#undef SRA_OP

					// SWAP r8
					// ***************************************************************************************
					#define SWAP_OP(r8)	uint8_t value = (((r8) << 4) & 0xF0) | (((r8) >> 4) & 0x0F); \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = false; \
										r8 = value;

					case 0x30: { CPU_LOG(DMG::must_log, PC, "SWAP B"); SWAP_OP(B); break; }
					case 0x31: { CPU_LOG(DMG::must_log, PC, "SWAP C"); SWAP_OP(C); break; }
					case 0x32: { CPU_LOG(DMG::must_log, PC, "SWAP D"); SWAP_OP(D); break; }
					case 0x33: { CPU_LOG(DMG::must_log, PC, "SWAP E"); SWAP_OP(E); break; }
					case 0x34: { CPU_LOG(DMG::must_log, PC, "SWAP H"); SWAP_OP(H); break; }
					case 0x35: { CPU_LOG(DMG::must_log, PC, "SWAP L"); SWAP_OP(L); break; }
					case 0x36: {
								 CPU_LOG(DMG::must_log, PC, "SWAP (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									SWAP_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x37: { CPU_LOG(DMG::must_log, PC, "SWAP A"); SWAP_OP(A); break; }
					#undef SWAP_OP

					// SRL r8
					// ***************************************************************************************
					#define SRL_OP(r8)	uint8_t value = ((r8) >> 1) & 0x7F; \
										fZ = value == 0; \
										fN = false; \
										fH = false; \
										fC = (r8) & 0x01; \
										r8 = value;

					case 0x38: { CPU_LOG(DMG::must_log, PC, "SRL B"); SRL_OP(B); break; }
					case 0x39: { CPU_LOG(DMG::must_log, PC, "SRL C"); SRL_OP(C); break; }
					case 0x3A: { CPU_LOG(DMG::must_log, PC, "SRL D"); SRL_OP(D); break; }
					case 0x3B: { CPU_LOG(DMG::must_log, PC, "SRL E"); SRL_OP(E); break; }
					case 0x3C: { CPU_LOG(DMG::must_log, PC, "SRL H"); SRL_OP(H); break; }
					case 0x3D: { CPU_LOG(DMG::must_log, PC, "SRL L"); SRL_OP(L); break; }
					case 0x3E: {
								 CPU_LOG(DMG::must_log, PC, "SRL (HL)");
								 EXTRAOP {
									tmp_8[0] = DMG::mmu.read8(REG_HL);
									SRL_OP(tmp_8[0]);
								 }
								 EXTRAOP_END
								 EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
								 break;
							   }
					case 0x3F: { CPU_LOG(DMG::must_log, PC, "SRL A"); SRL_OP(A); break; }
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
						tmp_8[0] = opcode >> 3 & 0b111;
						fN = false; fH = true;
						if (operand == 0) { CPU_LOG(DMG::must_log, PC, "BIT %d, B", tmp_8[0]); fZ = (B & (1 << tmp_8[0])) == 0; }
						else if (operand == 1) { CPU_LOG(DMG::must_log, PC, "BIT %d, C", tmp_8[0]); fZ = (C & (1 << tmp_8[0])) == 0; }
						else if (operand == 2) { CPU_LOG(DMG::must_log, PC, "BIT %d, D", tmp_8[0]); fZ = (D & (1 << tmp_8[0])) == 0; }
						else if (operand == 3) { CPU_LOG(DMG::must_log, PC, "BIT %d, E", tmp_8[0]); fZ = (E & (1 << tmp_8[0])) == 0; }
						else if (operand == 4) { CPU_LOG(DMG::must_log, PC, "BIT %d, H", tmp_8[0]); fZ = (H & (1 << tmp_8[0])) == 0; }
						else if (operand == 5) { CPU_LOG(DMG::must_log, PC, "BIT %d, L", tmp_8[0]); fZ = (L & (1 << tmp_8[0])) == 0; }
						else if (operand == 6) {
							CPU_LOG(DMG::must_log, PC, "BIT %d, (HL)", tmp_8[0]);
							EXTRAOP { fZ = (DMG::mmu.read8(REG_HL) & (1 << tmp_8[0])) == 0; } EXTRAOP_END
						}
						else if (operand == 7) { CPU_LOG(DMG::must_log, PC, "BIT %d, A", tmp_8[0]); fZ = (A & (1 << tmp_8[0])) == 0; }
						break;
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
						tmp_8[0] = opcode >> 3 & 0b111;
						if (operand == 0) { CPU_LOG(DMG::must_log, PC, "RES %d, B", tmp_8[0]); B &= ~(1 << tmp_8[0]);}
						else if (operand == 1) { CPU_LOG(DMG::must_log, PC, "RES %d, C", tmp_8[0]); C &= ~(1 << tmp_8[0]);}
						else if (operand == 2) { CPU_LOG(DMG::must_log, PC, "RES %d, D", tmp_8[0]); D &= ~(1 << tmp_8[0]);}
						else if (operand == 3) { CPU_LOG(DMG::must_log, PC, "RES %d, E", tmp_8[0]); E &= ~(1 << tmp_8[0]);}
						else if (operand == 4) { CPU_LOG(DMG::must_log, PC, "RES %d, H", tmp_8[0]); H &= ~(1 << tmp_8[0]);}
						else if (operand == 5) { CPU_LOG(DMG::must_log, PC, "RES %d, L", tmp_8[0]); L &= ~(1 << tmp_8[0]);}
						else if (operand == 6) {
							CPU_LOG(DMG::must_log, PC, "RES %d, (HL)", tmp_8[0]);
							EXTRAOP { tmp_8[0] = DMG::mmu.read8(REG_HL) & ~(1 << tmp_8[0]); } EXTRAOP_END
							EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
						}
						else if (operand == 7) { CPU_LOG(DMG::must_log, PC, "RES %d, A", tmp_8[0]); A &= ~(1 << tmp_8[0]);}
						break;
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
						tmp_8[0] = opcode >> 3 & 0b111;
						if (operand == 0) { CPU_LOG(DMG::must_log, PC, "SET %d, B", tmp_8[0]); B |= (1 << tmp_8[0]);}
						else if (operand == 1) { CPU_LOG(DMG::must_log, PC, "SET %d, C", tmp_8[0]); C |= (1 << tmp_8[0]);}
						else if (operand == 2) { CPU_LOG(DMG::must_log, PC, "SET %d, D", tmp_8[0]); D |= (1 << tmp_8[0]);}
						else if (operand == 3) { CPU_LOG(DMG::must_log, PC, "SET %d, E", tmp_8[0]); E |= (1 << tmp_8[0]);}
						else if (operand == 4) { CPU_LOG(DMG::must_log, PC, "SET %d, H", tmp_8[0]); H |= (1 << tmp_8[0]);}
						else if (operand == 5) { CPU_LOG(DMG::must_log, PC, "SET %d, L", tmp_8[0]); L |= (1 << tmp_8[0]);}
						else if (operand == 6) {
							CPU_LOG(DMG::must_log, PC, "SET %d, (HL)", tmp_8[0]);
							EXTRAOP { tmp_8[0] = DMG::mmu.read8(REG_HL) | (1 << tmp_8[0]); } EXTRAOP_END
							EXTRAOP { DMG::mmu.write8(REG_HL, tmp_8[0]); } EXTRAOP_END
						}
						else if (operand == 7) { CPU_LOG(DMG::must_log, PC, "SET %d, A", tmp_8[0]); A |= (1 << tmp_8[0]);}
						break;
					}

					// ***************************************************************************************
					default:
						printf("Unimplemented instruction 1%02X at $%04X, exiting.", opcode, PC);
						exit(0);
						break;
				}
				PC++;
			} EXTRAOP_END
			break;

		// ***************************************************************************************
		default:
			printf("Unimplemented instruction %02X at $%04X, exiting.", opcode, PC);
			exit(0);
			break;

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
			fHANG = true;
			printf("Illegal opcode %02X at $%04X, halting CPU.\n", opcode, PC);
			break;
	}
}

void Limeboy::DMG::CPU::step()
{
	ticks++;
	if (ticks >= 4)
	{
		ticks = 0;
		if (!(fHALT && (fIME || (REG_IF & REG_IE) == 0)) && !fHANG)
		{
			if (ops.size() == 0)
				decode(); // this fetches the opcode and takes another cycle, so we have to wait
			else {
				ops.front()();
				ops.pop_front();
			}
		}
	}
}