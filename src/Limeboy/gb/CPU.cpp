#include "Limeboy/GB.hpp"

// Function macros
#define EXTRAOP					ops.push_back([this] {
#define EXTRAOP_END				} );
// #define EXTRAOP					{
// #define EXTRAOP_END				cycles += 4; }

// Hardware Registers
#define REG_IF					DMG::mmu.memory[0xFF0F]
#define REG_IE					DMG::mmu.memory[0xFFFF]
#define STAT					DMG::mmu.memory[0xFF41]
#define KEY1					DMG::mmu.memory[0xFF4D]

#include <stdarg.h>
using namespace Limeboy;

inline void Limeboy::DMG::CPU::handle_interrupts(uint8_t flag)
{
	bool has_IF = REG_IF & flag;
	bool has_IE = REG_IE & flag;
	if (has_IF && has_IE)
	{
		fHALT = false;
		if (fIME)
		{
			fIME = false;
			REG_IF &= ~flag; // unset IF flag

			// Wait for 2 M-cycles
			EXTRAOP EXTRAOP_END
			EXTRAOP EXTRAOP_END

			// Push PC to stack (consumes 2 M-cycles)
			EXTRAOP
				tmp_8[0] = PC >> 8;
				SP--;
				DMG::mmu.write8(SP, tmp_8[0]);
			EXTRAOP_END
			EXTRAOP
				tmp_8[0] = PC & 0xFF;
				SP--;
				DMG::mmu.write8(SP, tmp_8[0]);
			EXTRAOP_END

			// Set PC to interrupt handler (consumes another M-cycle)
			switch (flag)
			{
				case 0x01:
					EXTRAOP
						PC = 0x40;
					EXTRAOP_END
					break;
				case 0x02:
					EXTRAOP
						PC = 0x48;
					EXTRAOP_END
					break;
				case 0x04:
					EXTRAOP
						PC = 0x50;
					EXTRAOP_END
					break;
				case 0x08:
					EXTRAOP
						PC = 0x58;
					EXTRAOP_END
					break;
				case 0x10:
					EXTRAOP
						PC = 0x60;
					EXTRAOP_END
					break;
			}
		}
	}
}

void Limeboy::DMG::CPU::step()
{
	if (cycles && cycles--) return;

	cpu.handle_interrupts(0x01);
	cpu.handle_interrupts(0x02);
	cpu.handle_interrupts(0x04);
	cpu.handle_interrupts(0x08);
	cpu.handle_interrupts(0x10);

	if (!(fHALT && (fIME || (REG_IF & REG_IE) == 0)) && !fHANG)
	{
		if (ops.size() == 0)
		{
			// Reset temporary variables
			tmp_8[0] = 0;
			tmp_8[1] = 0;
			tmp_16[0] = 0;
			tmp_16[1] = 0;

			if (fHALT)
			{
				opcode = DMG::mmu.read8(PC);
				fHALT = false;
				printf("HALT bug\n");
			}
			else
			{
				opcode = DMG::mmu.read8(PC);
				PC++;
			}

			// Reading the opcode and any other bytes takes another M-cycle
			cycles += 4;

			switch (opcode)
			{
				/// NOP
				case 0x00:
					break;

				/// STOP
				case 0x10:
					{
						uint8_t JOYP = DMG::mmu.read8(0xFF00);
						if ((JOYP & 0x0F) != 0x0F && (JOYP & 0x30) != 0x30)
						{
							// Button is held and selected

							if ((REG_IE & REG_IF) == 0)
							{
								// No interrupt pending

								// STOP becomes two-byte. This should read the second byte as an opcode but it is ignored
								EXTRAOP
								EXTRAOP_END

								fHALT = true;
							}
							// else: do nothing
						}
						else
						{
							if (KEY1 & 1)
							{
								// KEY1 speed switch requested

								if ((REG_IE & REG_IF) == 0)
								{
									// No interrupt pending

									// STOP becomes two-byte. This should read the second byte as an opcode but it is ignored
									EXTRAOP
									EXTRAOP_END

									fHALT = true; // Note: in this circumstance it is set to exit after 0x20000 T-cycles or if interrupt is triggered earlier
									mmu.memory[0xFF04] = 0; // reset DIV

									// Change CPU speed
									KEY1 &= ~0x81;
									DMG::CGB.doubleSpeed = !DMG::CGB.doubleSpeed;
									if (DMG::CGB.doubleSpeed)
										KEY1 |= 0x80;
								}
								else
								{
									// Interrupt pending
									if (fIME)
									{
										mmu.memory[0xFF04] = 0; // reset DIV

										// Change CPU speed
										KEY1 &= ~0x81;
										DMG::CGB.doubleSpeed = !DMG::CGB.doubleSpeed;
										if (DMG::CGB.doubleSpeed)
											KEY1 |= 0x80;
									}
								}
							}
							else
							{
								// KEY1 speed switch not requested

								if ((REG_IE & REG_IF) == 0)
								{
									// No interrupt pending

									// STOP becomes two-byte. This should read the second byte as an opcode but it is ignored
									EXTRAOP
									EXTRAOP_END
								}

								fSTOP = true;
								mmu.memory[0xFF04] = 0; // reset DIV
							}
						}
						break;
					}

				/// EI (enable interrupts)
				case 0xFB:
					fIME = true;
					break;

				/// DI (disable interrupts)
				case 0xF3:
					fIME = false;
					break;

				/// SCF
				case 0x37:
					fN = false;
					fH = false;
					fC = true;
					break;

				/// CPL
				case 0x2F:
					A = ~A;
					fN = true;
					fH = true;
					break;

				/// CCF
				case 0x3F:
					fN = false;
					fH = false;
					fC = !fC;
					break;

				/// DAA
				case 0x27:
					{
						int adjustment = 0;
						if (fN)
						{
							if (fH) adjustment += 0x06;
							if (fC) adjustment += 0x60;
							A -= adjustment;
						}
						else
						{
							if (((A & 0x0F) > 0x09) || fH)
								adjustment += 0x06;

							if (A > 0x99 || fC)
							{
								adjustment += 0x60;
								fC = true;
							}

							A += adjustment;
						}

						fZ = A == 0;
						fH = 0;
					}
					break;

				// RET
				// ***************************************************************************************
				#define RET_COND(cond)	EXTRAOP \
											if (cond) { \
												EXTRAOP \
												tmp_16[0] |= DMG::mmu.read8(SP++); \
												EXTRAOP_END \
												EXTRAOP \
													uint16_t v = DMG::mmu.read8(SP++); \
													tmp_16[0] |= (v << 8); \
												EXTRAOP_END \
												EXTRAOP \
													PC = tmp_16[0]; \
												EXTRAOP_END \
											} \
										EXTRAOP_END

				/// RET
				case 0xC9:
					tmp_16[0] |= DMG::mmu.read8(SP++);
					EXTRAOP
						uint16_t v = DMG::mmu.read8(SP++);
						tmp_16[0] |= (v << 8);
					EXTRAOP_END
					EXTRAOP
						PC = tmp_16[0];
					EXTRAOP_END
					break;

				/// RETI
				case 0xD9:
					tmp_16[0] |= DMG::mmu.read8(SP++);
					EXTRAOP
						uint16_t v = DMG::mmu.read8(SP++);
						tmp_16[0] |= (v << 8);
					EXTRAOP_END
					EXTRAOP
						PC = tmp_16[0];
						fIME = true;
					EXTRAOP_END
					break;

				/// RET NZ
				case 0xC0:
					RET_COND(!fZ)
					break;

				/// RET NC
				case 0xD0:
					RET_COND(!fC)
					break;

				/// RET Z
				case 0xC8:
					RET_COND(fZ)
					break;

				/// RET C
				case 0xD8:
					RET_COND(fC)
					break;

				#undef RET

				// RST
				// ***************************************************************************************
				#define RST(value)		EXTRAOP \
											SP--; \
										EXTRAOP_END \
										EXTRAOP \
											uint8_t v = PC >> 8; \
											DMG::mmu.write8(SP, v); \
											SP--; \
										EXTRAOP_END \
										EXTRAOP \
											uint8_t v = PC & 0xFF; \
											DMG::mmu.write8(SP, v); \
											PC = value; \
										EXTRAOP_END

				/// RST $00
				case 0xC7:
					RST(0x00);
					break;

				/// RST $10
				case 0xD7:
					RST(0x10);
					break;

				/// RST $20
				case 0xE7:
					RST(0x20);
					break;

				/// RST $30
				case 0xF7:
					RST(0x30);
					break;

				/// RST $08
				case 0xCF:
					RST(0x08);
					break;

				/// RST $18
				case 0xDF:
					RST(0x18);
					break;

				/// RST $28
				case 0xEF:
					RST(0x28);
					break;

				/// RST $38
				case 0xFF:
					RST(0x38);
					break;

				#undef RST

				// ADD HL
				// ***************************************************************************************
				#define ADD_HL(r16)		tmp_16[0] = HL_get(); \
										tmp_16[1] = r16; \
										\
										fN = false; \
										fH = ((tmp_16[0] & 0x0FFF) + (tmp_16[1] & 0x0FFF)) > 0x0FFF; \
										fC = tmp_16[0] + tmp_16[1] > 0xFFFF; \
										tmp_16[0] += tmp_16[1]; \
										\
										L = tmp_16[0] & 0xFF; \
										EXTRAOP \
											H = tmp_16[0] >> 8; \
										EXTRAOP_END

				/// ADD HL, BC
				case 0x09:
					ADD_HL(BC_get());
					break;

				/// ADD HL, DE
				case 0x19:
					ADD_HL(DE_get());
					break;

				/// ADD HL, HL
				case 0x29:
					ADD_HL(HL_get());
					break;

				/// ADD HL, SP
				case 0x39:
					ADD_HL(SP);
					break;

				/// ADD SP, s8
				case 0xE8:
					EXTRAOP
						signed char offset = (signed char) DMG::mmu.read8(PC++);
						tmp_16[0] = SP + offset;
						fZ = false;
						fN = false;
						fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
						fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
					EXTRAOP_END
					EXTRAOP
						SP = tmp_16[0];
					EXTRAOP_END
					break;

				/// LD HL, SP+s8
				case 0xF8:
					EXTRAOP
						signed char offset = (signed char) DMG::mmu.read8(PC++);
						tmp_16[0] = SP + offset;
						fZ = false;
						fN = false;
						fH = ((SP & 0x0F) + (offset & 0x0F)) > 0x0F;
						fC = ((SP & 0xFF) + (offset & 0xFF)) > 0xFF;
						L = tmp_16[0] & 0xFF;
					EXTRAOP_END
					EXTRAOP
						H = tmp_16[0] >> 8;
					EXTRAOP_END
					break;

				// ADD r8
				// ***************************************************************************************
				#define ADD_OP(r8)	{ \
										const int value = A + (r8); \
										fH = (A & 0x0F) + ((r8) & 0x0F) > 0x0F; \
										fC = value > 0xFF; \
										A = value; \
										fZ = A == 0; \
										fN = false; \
									}

				/// ADD A, B
				case 0x80:
					ADD_OP(B);
					break;

				/// ADD A, C
				case 0x81:
					ADD_OP(C);
					break;

				/// ADD A, D
				case 0x82:
					ADD_OP(D);
					break;

				/// ADD A, E
				case 0x83:
					ADD_OP(E);
					break;

				/// ADD A, H
				case 0x84:
					ADD_OP(H);
					break;

				/// ADD A, L
				case 0x85:
					ADD_OP(L);
					break;

				/// ADD A, [HL]
				case 0x86:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						ADD_OP(tmp_8[0]);
					EXTRAOP_END
					break;

				/// ADD A, A
				case 0x87:
					ADD_OP(A);
					break;

				/// ADD A, imm8
				case 0xC6:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						ADD_OP(tmp_8[0]);
					EXTRAOP_END
					break;

				#undef ADD_OP

				// ADC
				// ***************************************************************************************
				#define ADC_OP(r8)	{ \
										const int value = A + (r8) + fC; \
										fH = (A & 0x0F) + ((r8) & 0x0F) + fC > 0x0F; \
										fC = value > 0xFF; \
										A = value; \
										fZ = A == 0; \
										fN = false; \
									}

				/// ADC A, B
				case 0x88:
					ADC_OP(B);
					break;

				/// ADC A, C
				case 0x89:
					ADC_OP(C);
					break;

				/// ADC A, D
				case 0x8A:
					ADC_OP(D);
					break;

				/// ADC A, E
				case 0x8B:
					ADC_OP(E);
					break;

				/// ADC A, H
				case 0x8C:
					ADC_OP(H);
					break;

				/// ADC A, L
				case 0x8D:
					ADC_OP(L);
					break;

				/// ADC A, [HL]
				case 0x8E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						ADC_OP(tmp_8[0]);
					EXTRAOP_END
					break;

				/// ADC A, A
				case 0x8F:
					ADC_OP(A);
					break;

				/// ADC A, imm8
				case 0xCE:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						ADC_OP(tmp_8[0]);
					EXTRAOP_END
					break;

				#undef ADC_OP

				// SUB
				// ***************************************************************************************
				#define SUB_OP(r8)	{ \
										const int value = A - (r8); \
										fZ = static_cast<uint8_t>(value) == 0; \
										fN = true; \
										fH = (A & 0x0F) - ((r8) & 0x0F) < 0x00; \
										fC = value < 0; \
										A = value; \
									}

				/// SUB A, B
				case 0x90:
					SUB_OP(B);
					break;
				/// SUB A, C
				case 0x91:
					SUB_OP(C);
					break;
				/// SUB A, D
				case 0x92:
					SUB_OP(D);
					break;
				/// SUB A, E
				case 0x93:
					SUB_OP(E);
					break;
				/// SUB A, H
				case 0x94:
					SUB_OP(H);
					break;
				/// SUB A, L
				case 0x95:
					SUB_OP(L);
					break;
				/// SUB A, [HL]
				case 0x96:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						SUB_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// SUB A, A
				case 0x97:
					SUB_OP(A);
					break;
				/// SUB A, imm8
				case 0xD6:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						SUB_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef SUB_OP

				// SBC
				// ***************************************************************************************
				#define SBC_OP(r8)	{ \
										const int value = A - (r8) - fC; \
										fZ = static_cast<uint8_t>(value) == 0; \
										fN = true; \
										fH = (A & 0x0F) - ((r8) & 0x0F) - fC < 0x00; \
										fC = value < 0; \
										A = static_cast<uint8_t>(value); \
									}

				/// SBC A, B
				case 0x98:
					SBC_OP(B);
					break;
				/// SBC A, C
				case 0x99:
					SBC_OP(C);
					break;
				/// SBC A, D
				case 0x9A:
					SBC_OP(D);
					break;
				/// SBC A, E
				case 0x9B:
					SBC_OP(E);
					break;
				/// SBC A, H
				case 0x9C:
					SBC_OP(H);
					break;
				/// SBC A, L
				case 0x9D:
					SBC_OP(L);
					break;
				/// SBC A, [HL]
				case 0x9E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						SBC_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// SBC A, A
				case 0x9F:
					SBC_OP(A);
					break;
				/// SBC A, imm8
				case 0xDE:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						SBC_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef SBC_OP

				// INC r8
				// ***************************************************************************************
				#define INC_OP(r8)	tmp_8[0] = (r8) + 1; \
									fZ = tmp_8[0] == 0; \
									fN = false; \
									fH = (((r8) & 0x0F) + 1) > 0x0F; \
									r8 = tmp_8[0]; \
									/* carry not set ? */

				/// INC B
				case 0x04:
					INC_OP(B);
					break;
				/// INC C
				case 0x0C:
					INC_OP(C);
					break;
				/// INC D
				case 0x14:
					INC_OP(D);
					break;
				/// INC E
				case 0x1C:
					INC_OP(E);
					break;
				/// INC H
				case 0x24:
					INC_OP(H);
					break;
				/// INC L
				case 0x2C:
					INC_OP(L);
					break;
				/// INC [HL]
				case 0x34:
					tmp_8[1] = DMG::mmu.read8(HL_get());
					EXTRAOP
						INC_OP(tmp_8[1]);
						DMG::mmu.write8(HL_get(), tmp_8[1]);
					EXTRAOP_END
					break;
				/// INC A
				case 0x3C:
					INC_OP(A);
					break;
				#undef INC_OP

				// DEC r8
				// ***************************************************************************************
				#define DEC_OP(r8)	tmp_8[0] = (r8) - 1; \
									fZ = tmp_8[0] == 0; \
									fN = true; \
									fH = (((r8) & 0x0F) - 1) < 0x00; \
									r8 = tmp_8[0]; \
									/* carry not set ? */

				/// DEC B
				case 0x05:
					DEC_OP(B);
					break;
				/// DEC C
				case 0x0D:
					DEC_OP(C);
					break;
				/// DEC D
				case 0x15:
					DEC_OP(D);
					break;
				/// DEC E
				case 0x1D:
					DEC_OP(E);
					break;
				/// DEC H
				case 0x25:
					DEC_OP(H);
					break;
				/// DEC L
				case 0x2D:
					DEC_OP(L);
					break;
				/// DEC [HL]
				case 0x35:
					tmp_8[1] = DMG::mmu.read8(HL_get());
					EXTRAOP
						DEC_OP(tmp_8[1]);
						DMG::mmu.write8(HL_get(), tmp_8[1]);
					EXTRAOP_END
					break;
				/// DEC A
				case 0x3D:
					DEC_OP(A);
					break;
				#undef DEC_OP

				// INC r16
				// ***************************************************************************************
				// no flags changed for all following operations
				#define INC_OP(A, B)	tmp_16[0] = (A << 8) | B; \
										tmp_16[0]++; \
										B = tmp_16[0] & 0xFF; \
										EXTRAOP \
											A = tmp_16[0] >> 8; \
										EXTRAOP_END

				/// INC BC
				case 0x03:
					INC_OP(B, C);
					break;
				/// INC DE
				case 0x13:
					INC_OP(D, E);
					break;
				/// INC HL
				case 0x23:
					INC_OP(H, L);
					break;
				/// INC SP
				case 0x33:
					tmp_16[0] = SP + 1;
					SP &= 0xFF00;
					SP |= tmp_16[0] & 0xFF;
					EXTRAOP
						SP = tmp_16[0];
					EXTRAOP_END
					break;
				#undef INC_OP

				// DEC r16
				// ***************************************************************************************
				// no flags changed for all following operations
				#define DEC_OP(A, B)	tmp_16[0] = (A << 8) | B; \
										tmp_16[0]--; \
										B = tmp_16[0] & 0xFF; \
										EXTRAOP \
											A = tmp_16[0] >> 8; \
										EXTRAOP_END

				/// DEC BC
				case 0x0B:
					DEC_OP(B, C);
					break;
				/// DEC DE
				case 0x1B:
					DEC_OP(D, E);
					break;
				/// DEC HL
				case 0x2B:
					DEC_OP(H, L);
					break;
				/// DEC SP
				case 0x3B:
					tmp_16[0] = SP - 1;
					SP &= 0xFF00;
					SP |= tmp_16[0] & 0xFF;
					EXTRAOP
						SP = tmp_16[0];
					EXTRAOP_END
					break;
				#undef DEC_OP

				// AND
				// ***************************************************************************************
				#define AND_OP(r8)	A &= (r8); \
									fZ = A == 0; \
									fN = false; \
									fH = true; \
									fC = false;

				/// AND A, B
				case 0xA0:
					AND_OP(B);
					break;
				/// AND A, C
				case 0xA1:
					AND_OP(C);
					break;
				/// AND A, D
				case 0xA2:
					AND_OP(D);
					break;
				/// AND A, E
				case 0xA3:
					AND_OP(E);
					break;
				/// AND A, H
				case 0xA4:
					AND_OP(H);
					break;
				/// AND A, L
				case 0xA5:
					AND_OP(L);
					break;
				/// AND A, [HL]
				case 0xA6:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						AND_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// AND A, A
				case 0xA7:
					AND_OP(A);
					break;
				/// AND A, imm8
				case 0xE6:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						AND_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef AND_OP

				// XOR
				// ***************************************************************************************
				#define XOR_OP(r8)	A ^= (r8); \
									fZ = A == 0; \
									fN = false; \
									fH = false; \
									fC = false;

				/// XOR A, B
				case 0xA8:
					XOR_OP(B);
					break;
				/// XOR A, C
				case 0xA9:
					XOR_OP(C);
					break;
				/// XOR A, D
				case 0xAA:
					XOR_OP(D);
					break;
				/// XOR A, E
				case 0xAB:
					XOR_OP(E);
					break;
				/// XOR A, H
				case 0xAC:
					XOR_OP(H);
					break;
				/// XOR A, L
				case 0xAD:
					XOR_OP(L);
					break;
				/// XOR A, [HL]
				case 0xAE:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						XOR_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// XOR A, A
				case 0xAF:
					XOR_OP(A);
					break;
				/// XOR A, imm8
				case 0xEE:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						XOR_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef XOR_OP

				// OR
				// ***************************************************************************************
				#define OR_OP(r8)	A |= (r8); \
									fZ = A == 0; \
									fN = false; \
									fH = false; \
									fC = false;

				/// OR A, B
				case 0xB0:
					OR_OP(B);
					break;
				/// OR A, C
				case 0xB1:
					OR_OP(C);
					break;
				/// OR A, D
				case 0xB2:
					OR_OP(D);
					break;
				/// OR A, E
				case 0xB3:
					OR_OP(E);
					break;
				/// OR A, H
				case 0xB4:
					OR_OP(H);
					break;
				/// OR A, L
				case 0xB5:
					OR_OP(L);
					break;
				/// OR A, [HL]
				case 0xB6:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						OR_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// OR A, A
				case 0xB7:
					OR_OP(A);
					break;
				/// OR A, imm8
				case 0xF6:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						OR_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef OR_OP

				// CP
				// ***************************************************************************************
				#define CP_OP(r8)	fZ = (A - (r8)) == 0; \
									fN = true; \
									fH = ((A & 0x0F) - ((r8) & 0x0F)) < 0x00; \
									fC = A - (r8) < 0x00; \

				/// CP A, B
				case 0xB8:
					CP_OP(B);
					break;
				/// CP A, C
				case 0xB9:
					CP_OP(C);
					break;
				/// CP A, D
				case 0xBA:
					CP_OP(D);
					break;
				/// CP A, E
				case 0xBB:
					CP_OP(E);
					break;
				/// CP A, H
				case 0xBC:
					CP_OP(H);
					break;
				/// CP A, L
				case 0xBD:
					CP_OP(L);
					break;
				case 0xBE:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						CP_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				/// CP A, A
				case 0xBF:
					CP_OP(A);
					break;
				case 0xFE:
					tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP
						CP_OP(tmp_8[0]);
					EXTRAOP_END
					break;
				#undef CP_OP

				// LD/LDH
				// ***************************************************************************************

				/// LDH n8, A
				case 0xE0:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(0xFF00 | tmp_8[0], A);
					EXTRAOP_END
					break;

				/// LDH A, n8
				case 0xF0:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
						tmp_16[0] |= 0xFF00;
					EXTRAOP_END
					EXTRAOP
						A = DMG::mmu.read8(tmp_16[0]);
					EXTRAOP_END
					break;

				/// LDH (C), A
				case 0xE2:
					EXTRAOP
						tmp_16[0] = 0xFF00 | C;
						DMG::mmu.write8(tmp_16[0], A);
					EXTRAOP_END
					break;

				/// LDH A, (C)
				case 0xF2:
					EXTRAOP
						tmp_16[0] = 0xFF00 | C;
						A = DMG::mmu.read8(0xFF00 | C);
					EXTRAOP_END
					break;

				/// LD n16, A
				case 0xEA:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC++);
						tmp_16[0] |= tmp_8[0] << 8;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(tmp_16[0], A);
					EXTRAOP_END
					break;

				/// LD A, n16
				case 0xFA:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC++);
						tmp_16[0] |= tmp_8[0] << 8;
					EXTRAOP_END
					EXTRAOP
						A = DMG::mmu.read8(tmp_16[0]);
					EXTRAOP_END
					break;

				// LD r16, n16
				// ***************************************************************************************

				/// LD BC, n16
				case 0x01:
					EXTRAOP
						C = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						B = DMG::mmu.read8(PC++);
					EXTRAOP_END
					break;

				/// LD DE, n16
				case 0x11:
					EXTRAOP
						E = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						D = DMG::mmu.read8(PC++);
					EXTRAOP_END
					break;

				/// LD HL, n16
				case 0x21:
					EXTRAOP
						L = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						H = DMG::mmu.read8(PC++);
					EXTRAOP_END
					break;

				/// LD SP, n16
				case 0x31:
					EXTRAOP
						SP &= 0xFF00;
						SP |= DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						SP &= 0x00FF;
						tmp_8[0] = DMG::mmu.read8(PC++);
						SP |= tmp_8[0] << 8;
					EXTRAOP_END
					break;

				/// LD SP, HL
				case 0xF9:
					EXTRAOP
						SP &= 0xFF00; SP |= L;
					EXTRAOP_END
					EXTRAOP
						SP &= 0x00FF; SP |= H << 8;
					EXTRAOP_END
					break;

				/// LD n16, SP
				case 0x08:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC++);
						tmp_16[0] |= tmp_8[0] << 8;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(tmp_16[0], SP & 0xFF);
						tmp_16[0]++;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(tmp_16[0], SP >> 8);
					EXTRAOP_END
					break;

				// LD r8, n8
				// ***************************************************************************************
				// no flags changed for all following operations

				/// LD B, n8
				case 0x06:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						B = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD C, n8
				case 0x0E:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						C = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD D, n8
				case 0x16:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						D = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD E, n8
				case 0x1E:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						E = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD H, n8
				case 0x26:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						H = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD L, n8
				case 0x2E:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						L = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				/// LD (HL), n8
				case 0x36:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						PC++;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(HL_get(), tmp_8[0]);
					EXTRAOP_END
					break;

				/// LD A, n8
				case 0x3E:
					EXTRAOP
						tmp_8[0] = DMG::mmu.read8(PC);
						A = tmp_8[0];
						PC++;
					EXTRAOP_END
					break;

				// LD A, r16mem
				// ***************************************************************************************
				// no flags changed for all following operations

				/// LD A, [BC]
				case 0x0A:
					EXTRAOP
						A = DMG::mmu.read8(BC_get());
					EXTRAOP_END
					break;

				/// LD A, [DE]
				case 0x1A:
					EXTRAOP
						A = DMG::mmu.read8(DE_get());
					EXTRAOP_END
					break;

				/// LD A, [HL+]
				case 0x2A:
					EXTRAOP
						uint16_t HL = HL_get();
						A = DMG::mmu.read8(HL);
						HL++;
						H = HL >> 8;
						L = HL & 0xFF;
					EXTRAOP_END
					break;

				/// LD A, [HL-]
				case 0x3A:
					EXTRAOP
						uint16_t HL = HL_get();
						A = DMG::mmu.read8(HL);
						HL--;
						H = HL >> 8;
						L = HL & 0xFF;
					EXTRAOP_END
					break;

				// LD r16mem, A
				// ***************************************************************************************
				// no flags changed for all following operations

				/// LD [BC], A
				case 0x02:
					EXTRAOP
						DMG::mmu.write8(BC_get(), A);
					EXTRAOP_END
					break;

				/// LD [DE], A
				case 0x12:
					EXTRAOP
						DMG::mmu.write8(DE_get(), A);
					EXTRAOP_END
					break;

				/// LD [HL+], A
				case 0x22:
					EXTRAOP
						uint16_t HL = HL_get();
						DMG::mmu.write8(HL, A);
						HL++;
						H = HL >> 8;
						L = HL & 0xFF;
					EXTRAOP_END
					break;

				/// LD [HL-], A
				case 0x32:
					EXTRAOP
						uint16_t HL = HL_get();
						DMG::mmu.write8(HL, A);
						HL--;
						H = HL >> 8;
						L = HL & 0xFF;
					EXTRAOP_END
					break;

				// LD r8, r8
				// ***************************************************************************************
				// no flags changed for all following operations

				/// LD B, B
				/// LD C, C
				/// LD D, D
				/// LD E, E
				/// LD H, H
				/// LD L, L
				/// LD A, A
				case 0x40:
				case 0x49:
				case 0x52:
				case 0x5B:
				case 0x64:
				case 0x6D:
				case 0x7F:
					break;

				/// LD B, C
				case 0x41:
					B = C;
					break;
				/// LD B, D
				case 0x42:
					B = D;
					break;
				/// LD B, E
				case 0x43:
					B = E;
					break;
				/// LD B, H
				case 0x44:
					B = H;
					break;
				/// LD B, L
				case 0x45:
					B = L;
					break;
				/// LD B, (HL)
				case 0x46:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						B = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD B, A
				case 0x47:
					B = A;
					break;

				/// LD C, B
				case 0x48:
					C = B;
					break;
				/// LD C, D
				case 0x4A:
					C = D;
					break;
				/// LD C, E
				case 0x4B:
					C = E;
					break;
				/// LD C, H
				case 0x4C:
					C = H;
					break;
				/// LD C, L
				case 0x4D:
					C = L;
					break;
				/// LD C, (HL)
				case 0x4E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						C = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD C, A
				case 0x4F:
					C = A;
					break;


				/// LD D, B
				case 0x50:
					D = B;
					break;
				/// LD D, C
				case 0x51:
					D = C;
					break;
				/// LD D, E
				case 0x53:
					D = E;
					break;
				/// LD D, H
				case 0x54:
					D = H;
					break;
				/// LD D, L
				case 0x55:
					D = L;
					break;
				/// LD D, (HL)
				case 0x56:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						D = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD D, A
				case 0x57:
					D = A;
					break;

				/// LD E, B
				case 0x58:
					E = B;
					break;
				/// LD E, C
				case 0x59:
					E = C;
					break;
				/// LD E, D
				case 0x5A:
					E = D;
					break;
				/// LD E, H
				case 0x5C:
					E = H;
					break;
				/// LD E, L
				case 0x5D:
					E = L;
					break;
				/// LD E, (HL)
				case 0x5E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						E = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD E, A
				case 0x5F:
					E = A;
					break;

				/// LD H, B
				case 0x60:
					H = B;
					break;
				/// LD H, C
				case 0x61:
					H = C;
					break;
				/// LD H, D
				case 0x62:
					H = D;
					break;
				/// LD H, E
				case 0x63:
					H = E;
					break;
				/// LD H, L
				case 0x65:
					H = L;
					break;
				/// LD H, (HL)
				case 0x66:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						H = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD H, A
				case 0x67:
					H = A;
					break;

				/// LD L, B
				case 0x68:
					L = B;
					break;
				/// LD L, C
				case 0x69:
					L = C;
					break;
				/// LD L, D
				case 0x6A:
					L = D;
					break;
				/// LD L, E
				case 0x6B:
					L = E;
					break;
				/// LD L, H
				case 0x6C:
					L = H;
					break;
				/// LD L, (HL)
				case 0x6E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						L = tmp_8[0];
					EXTRAOP_END
					break;
				/// LD L, A
				case 0x6F:
					L = A;
					break;

				/// LD HL, B
				case 0x70:
					EXTRAOP
						DMG::mmu.write8(HL_get(), B);
					EXTRAOP_END
					break;
				/// LD HL, C
				case 0x71:
					EXTRAOP
						DMG::mmu.write8(HL_get(), C);
					EXTRAOP_END
					break;
				/// LD HL, D
				case 0x72:
					EXTRAOP
						DMG::mmu.write8(HL_get(), D);
					EXTRAOP_END
					break;
				/// LD HL, E
				case 0x73:
					EXTRAOP
						DMG::mmu.write8(HL_get(), E);
					EXTRAOP_END
					break;
				/// LD HL, H
				case 0x74:
					EXTRAOP
						DMG::mmu.write8(HL_get(), H);
					EXTRAOP_END
					break;
				/// LD HL, L
				case 0x75:
					EXTRAOP
						DMG::mmu.write8(HL_get(), L);
					EXTRAOP_END
					break;
				/// HALT
				case 0x76:
					fHALT = true;
					break;
				/// LD HL, A
				case 0x77:
					EXTRAOP
						DMG::mmu.write8(HL_get(), A);
					EXTRAOP_END
					break;

				/// LD A, B
				case 0x78:
					A = B;
					break;
				/// LD A, C
				case 0x79:
					A = C;
					break;
				/// LD A, D
				case 0x7A:
					A = D;
					break;
				/// LD A, E
				case 0x7B:
					A = E;
					break;
				/// LD A, H
				case 0x7C:
					A = H;
					break;
				/// LD A, L
				case 0x7D:
					A = L;
					break;
				/// LD A, (HL)
				case 0x7E:
					tmp_8[0] = DMG::mmu.read8(HL_get());
					EXTRAOP
						A = tmp_8[0];
					EXTRAOP_END
					break;

				// PUSH r16
				// ***************************************************************************************
				// no flags changed for all following operations

				/// PUSH BC
				case 0xC5:
				{
					tmp_16[0] = BC_get();
					EXTRAOP
						SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] >> 8); SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] & 0xFF);
					EXTRAOP_END
					break;
				}

				/// PUSH DE
				case 0xD5:
				{
					tmp_16[0] = DE_get();
					EXTRAOP
						SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] >> 8); SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] & 0xFF);
					EXTRAOP_END
					break;
				}

				/// PUSH HL
				case 0xE5:
				{
					tmp_16[0] = HL_get();
					EXTRAOP
						SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] >> 8); SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] & 0xFF);
					EXTRAOP_END
					break;
				}

				/// PUSH AF
				case 0xF5:
				{
					tmp_16[0] = AF_get();
					EXTRAOP
						SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] >> 8); SP--;
					EXTRAOP_END
					EXTRAOP
						DMG::mmu.write8(SP, tmp_16[0] & 0xFF);
					EXTRAOP_END
					break;
				}

				// POP r16
				// ***************************************************************************************
				// no flags changed for all following operations

				/// POP BC
				case 0xC1:
					EXTRAOP
						C = DMG::mmu.read8(SP++);
					EXTRAOP_END
					EXTRAOP
						B = DMG::mmu.read8(SP++);
					EXTRAOP_END
					break;

				/// POP DE
				case 0xD1:
					EXTRAOP
						E = DMG::mmu.read8(SP++);
					EXTRAOP_END
					EXTRAOP
						D = DMG::mmu.read8(SP++);
					EXTRAOP_END
					break;

				/// POP HL
				case 0xE1:
					EXTRAOP
						L = DMG::mmu.read8(SP++);
					EXTRAOP_END
					EXTRAOP
						H = DMG::mmu.read8(SP++);
					EXTRAOP_END
					break;

				/// POP AF
				case 0xF1:
					EXTRAOP
						uint8_t v = DMG::mmu.read8(SP);
						fZ = v & 0x80;
						fN = v & 0x40;
						fH = v & 0x20;
						fC = v & 0x10;
						SP++;
					EXTRAOP_END
					EXTRAOP
						A = DMG::mmu.read8(SP++);
					EXTRAOP_END
					break;

				// CALL
				// ***************************************************************************************
				// no flags changed for all following operations
				#define CALL_OP			EXTRAOP \
											SP--; \
										EXTRAOP_END \
										EXTRAOP \
											uint8_t v = PC >> 8; DMG::mmu.write8(SP, v); SP--; \
										EXTRAOP_END \
										EXTRAOP \
											uint8_t v = PC & 0xFF; \
											DMG::mmu.write8(SP, v); \
											PC = tmp_16[0]; \
										EXTRAOP_END

				#define CALL_COND(cond) if (cond) { CALL_OP; }

				/// CALL imm16
				case 0xCD:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						CALL_OP
					EXTRAOP_END
					break;

				/// CALL NZ, imm16
				case 0xC4:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						CALL_COND(!fZ)
					EXTRAOP_END
					break;

				/// CALL NC, imm16
				case 0xD4:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						CALL_COND(!fC)
					EXTRAOP_END
					break;

				/// CALL Z, imm16
				case 0xCC:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						CALL_COND(fZ)
					EXTRAOP_END
					break;

				/// CALL C, imm16
				case 0xDC:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						CALL_COND(fC)
					EXTRAOP_END
					break;

				#undef CALL_COND
				#undef CALL_OP

				// JP
				// ***************************************************************************************
				// no flags changed for all following operations

				/// JP HL
				case 0xE9:
					PC = HL_get();
					break;

				#define JP_OP		PC &= 0xFF00; \
									PC |= tmp_16[0] & 0xFF; \
									EXTRAOP \
										PC = tmp_16[0]; \
									EXTRAOP_END

				#define JP_COND(cond) if (cond) { JP_OP }

				/// JP imm16
				case 0xC3:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						JP_OP
					EXTRAOP_END
					break;

				/// JP NZ, imm16
				case 0xC2:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						JP_COND(!fZ)
					EXTRAOP_END
					break;

				/// JP NC, imm16
				case 0xD2:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						JP_COND(!fC)
					EXTRAOP_END
					break;

				/// JP Z, imm16
				case 0xCA:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						JP_COND(fZ)
					EXTRAOP_END
					break;

				/// JP C, imm16
				case 0xDA:
					EXTRAOP
						tmp_16[0] = DMG::mmu.read8(PC++);
					EXTRAOP_END
					EXTRAOP
						tmp_16[0] |= DMG::mmu.read8(PC) << 8;
						PC++;
						JP_COND(fC)
					EXTRAOP_END
					break;

				#undef JP_COND
				#undef JP_OP

				// JR
				// ***************************************************************************************
				// no flags changed for all following operations
				#define JR_OP			EXTRAOP \
											signed char offset = (signed char) DMG::mmu.read8(PC++); \
											tmp_16[0] = PC + offset; \
										EXTRAOP_END \
										EXTRAOP \
											PC = tmp_16[0]; \
										EXTRAOP_END
				#define JR_COND(cond)	if (cond) { \
											JR_OP \
										} else { \
											EXTRAOP \
												PC++; \
											EXTRAOP_END \
										}

				/// JR imm8
				case 0x18:
					JR_OP;
					break;

				/// JR NZ, imm8
				case 0x20:
					JR_COND(!fZ)
					break;

				/// JR NC, imm8
				case 0x30:
					JR_COND(!fC)
					break;

				/// JR Z, imm8
				case 0x28:
					JR_COND(fZ)
					break;

				/// JR C, imm8
				case 0x38:
					JR_COND(fC)
					break;

				#undef JR_COND
				#undef JR_OP

				// ***************************************************************************************
				/// RLCA
				case 0x07:
					tmp_8[0] = A & 0b01111111;
					tmp_8[0] <<= 1;
					tmp_8[0] |= (A >> 7);
					fZ = false;
					fN = false;
					fH = false;
					fC = A & 0x80;
					A = tmp_8[0];
					break;

				/// RRCA
				case 0x0F:
					tmp_8[0] = (A >> 1);
					tmp_8[0] |= (A & 1) << 7;
					fZ = false;
					fN = false;
					fH = false;
					fC = A & 0x01;
					A = tmp_8[0];
					break;

				/// RLA
				case 0x17:
					tmp_8[0] = A & 0b01111111;
					tmp_8[0] <<= 1;
					tmp_8[0] |= fC;
					fZ = false;
					fN = false;
					fH = false;
					fC = A & 0x80;
					A = tmp_8[0];
					break;

				/// RRA
				case 0x1F:
					tmp_8[0] = (A >> 1);
					tmp_8[0] |= fC << 7;
					fZ = false;
					fN = false;
					fH = false;
					fC = A & 0x01;
					A = tmp_8[0];
					break;

				// ***************************************************************************************
				case 0xCB:
					EXTRAOP
						opcode = DMG::mmu.read8(PC);
						switch (opcode)
						{
							// RLC r8
							// ***************************************************************************************
							#define RLC_OP(r8)	tmp_8[0] = (((r8) << 1) & 0b11111110) | (((r8) >> 7) & 1); \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x80; \
												r8 = tmp_8[0];

							case 0x00:
								RLC_OP(B);
								break;
							case 0x01:
								RLC_OP(C);
								break;
							case 0x02:
								RLC_OP(D);
								break;
							case 0x03:
								RLC_OP(E);
								break;
							case 0x04:
								RLC_OP(H);
								break;
							case 0x05:
								RLC_OP(L);
								break;
							case 0x06:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									RLC_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x07:
								RLC_OP(A);
								break;
							#undef RLC_OP

							// RRC r8
							// ***************************************************************************************
							#define RRC_OP(r8)	tmp_8[0] = ((r8) >> 1) | (((r8) & 1) << 7); \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x01; \
												r8 = tmp_8[0];

							case 0x08:
								RRC_OP(B);
								break;
							case 0x09:
								RRC_OP(C);
								break;
							case 0x0A:
								RRC_OP(D);
								break;
							case 0x0B:
								RRC_OP(E);
								break;
							case 0x0C:
								RRC_OP(H);
								break;
							case 0x0D:
								RRC_OP(L);
								break;
							case 0x0E:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									RRC_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x0F:
								RRC_OP(A);
								break;
							#undef RRC_OP

							// RL r8
							// ***************************************************************************************
							#define RL_OP(r8)	tmp_8[0] = (((r8) & 0b01111111) << 1) | fC; \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = ((r8) & 0x80) != 0; \
												r8 = tmp_8[0];

							case 0x10:
								RL_OP(B);
								break;
							case 0x11:
								RL_OP(C);
								break;
							case 0x12:
								RL_OP(D);
								break;
							case 0x13:
								RL_OP(E);
								break;
							case 0x14:
								RL_OP(H);
								break;
							case 0x15:
								RL_OP(L);
								break;
							case 0x16:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									RL_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x17:
								RL_OP(A);
								break;
							#undef RL_OP

							// RR r8
							// ***************************************************************************************
							#define RR_OP(r8)	tmp_8[0] = (((r8) & 0b11111110) >> 1) | ((fC & 1) << 7); \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x01; \
												r8 = tmp_8[0];

							case 0x18:
								RR_OP(B);
								break;
							case 0x19:
								RR_OP(C);
								break;
							case 0x1A:
								RR_OP(D);
								break;
							case 0x1B:
								RR_OP(E);
								break;
							case 0x1C:
								RR_OP(H);
								break;
							case 0x1D:
								RR_OP(L);
								break;
							case 0x1E:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									RR_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x1F:
								RR_OP(A);
								break;
							#undef RR_OP

							// SLA r8
							// ***************************************************************************************
							#define SLA_OP(r8)	tmp_8[0] = ((r8) << 1) & 0xFE; \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x80; \
												r8 = tmp_8[0];

							case 0x20:
								SLA_OP(B);
								break;
							case 0x21:
								SLA_OP(C);
								break;
							case 0x22:
								SLA_OP(D);
								break;
							case 0x23:
								SLA_OP(E);
								break;
							case 0x24:
								SLA_OP(H);
								break;
							case 0x25:
								SLA_OP(L);
								break;
							case 0x26:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									SLA_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x27:
								SLA_OP(A);
								break;
							#undef SLA_OP

							// SRA r8
							// ***************************************************************************************
							#define SRA_OP(r8)	tmp_8[0] = (((r8) >> 1) & 0x7F) | ((r8) & 0x80); \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x01; \
												r8 = tmp_8[0];

							case 0x28:
								SRA_OP(B);
								break;
							case 0x29:
								SRA_OP(C);
								break;
							case 0x2A:
								SRA_OP(D);
								break;
							case 0x2B:
								SRA_OP(E);
								break;
							case 0x2C:
								SRA_OP(H);
								break;
							case 0x2D:
								SRA_OP(L);
								break;
							case 0x2E:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									SRA_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x2F:
								SRA_OP(A);
								break;
							#undef SRA_OP

							// SWAP r8
							// ***************************************************************************************
							#define SWAP_OP(r8)	tmp_8[0] = (((r8) << 4) & 0xF0) | (((r8) >> 4) & 0x0F); \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = false; \
												r8 = tmp_8[0];

							case 0x30:
								SWAP_OP(B);
								break;
							case 0x31:
								SWAP_OP(C);
								break;
							case 0x32:
								SWAP_OP(D);
								break;
							case 0x33:
								SWAP_OP(E);
								break;
							case 0x34:
								SWAP_OP(H);
								break;
							case 0x35:
								SWAP_OP(L);
								break;
							case 0x36:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									SWAP_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x37:
								SWAP_OP(A);
								break;
							#undef SWAP_OP

							// SRL r8
							// ***************************************************************************************
							#define SRL_OP(r8)	tmp_8[0] = (r8) >> 1; \
												fZ = tmp_8[0] == 0; \
												fN = false; \
												fH = false; \
												fC = (r8) & 0x01; \
												r8 = tmp_8[0];

							case 0x38:
								SRL_OP(B);
								break;
							case 0x39:
								SRL_OP(C);
								break;
							case 0x3A:
								SRL_OP(D);
								break;
							case 0x3B:
								SRL_OP(E);
								break;
							case 0x3C:
								SRL_OP(H);
								break;
							case 0x3D:
								SRL_OP(L);
								break;
							case 0x3E:
								EXTRAOP
									tmp_8[1] = DMG::mmu.read8(HL_get());
									SRL_OP(tmp_8[1]);
								EXTRAOP_END
								EXTRAOP
									DMG::mmu.write8(HL_get(), tmp_8[1]);
								EXTRAOP_END
								break;
							case 0x3F:
								SRL_OP(A);
								break;
							#undef SRL_OP

							// BIT b3, r8
							// ***************************************************************************************
							#define BIT_OP(r8)	tmp_8[1] = (r8) & tmp_8[1]; \
												fZ = tmp_8[1] == 0;

							case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
							case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F:
							case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
							case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
							case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67:
							case 0x68: case 0x69: case 0x6A: case 0x6B: case 0x6C: case 0x6D: case 0x6E: case 0x6F:
							case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
							case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
							{
								uint8_t operand = opcode & 7;
								tmp_8[1] = opcode >> 3;
								tmp_8[1] &= 7;
								tmp_8[1] = 1 << tmp_8[1];

								if (operand == 0) {
									BIT_OP(B)
								}
								else if (operand == 1) {
									BIT_OP(C)
								}
								else if (operand == 2) {
									BIT_OP(D)
								}
								else if (operand == 3) {
									BIT_OP(E)
								}
								else if (operand == 4) {
									BIT_OP(H)
								}
								else if (operand == 5) {
									BIT_OP(L)
								}
								else if (operand == 6) {
									EXTRAOP
										uint8_t hl = DMG::mmu.read8(HL_get());
										hl &= tmp_8[1];
										fZ = hl == 0;
									EXTRAOP_END
								}
								else if (operand == 7) {
									BIT_OP(A)
								}
								fN = false;
								fH = true;
								break;
							}

							#undef BIT_OP

							// RES b3, r8
							// ***************************************************************************************
							#define RES_OP(r8)	tmp_8[1] = (1 << tmp_8[0]); \
												r8 &= ~tmp_8[0];

							case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87:
							case 0x88: case 0x89: case 0x8A: case 0x8B: case 0x8C: case 0x8D: case 0x8E: case 0x8F:
							case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
							case 0x98: case 0x99: case 0x9A: case 0x9B: case 0x9C: case 0x9D: case 0x9E: case 0x9F:
							case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5: case 0xA6: case 0xA7:
							case 0xA8: case 0xA9: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
							case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
							case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
							{
								uint8_t operand = opcode & 7;
								tmp_8[1] = opcode >> 3;
								tmp_8[1] &= 7;
								tmp_8[1] = 1 << tmp_8[1];

								if (operand == 0) {
									B &= ~tmp_8[1];
								}
								else if (operand == 1) {
									C &= ~tmp_8[1];
								}
								else if (operand == 2) {
									D &= ~tmp_8[1];
								}
								else if (operand == 3) {
									E &= ~tmp_8[1];
								}
								else if (operand == 4) {
									H &= ~tmp_8[1];
								}
								else if (operand == 5) {
									L &= ~tmp_8[1];
								}
								else if (operand == 6)
								{
									EXTRAOP
										uint8_t hl = DMG::mmu.read8(HL_get());
										tmp_8[0] = hl;
										tmp_8[0] &= ~tmp_8[1];
									EXTRAOP_END
									EXTRAOP
										DMG::mmu.write8(HL_get(), tmp_8[0]);
									EXTRAOP_END
								}
								else if (operand == 7) {
									A &= ~tmp_8[1];
								}
								break;
							}

							#undef RES_OP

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
								tmp_8[1] = opcode >> 3;
								tmp_8[1] &= 7;
								tmp_8[1] = 1 << tmp_8[1];

								if (operand == 0) {
									B |= tmp_8[1];
								}
								else if (operand == 1) {
									C |= tmp_8[1];
								}
								else if (operand == 2) {
									D |= tmp_8[1];
								}
								else if (operand == 3) {
									E |= tmp_8[1];
								}
								else if (operand == 4) {
									H |= tmp_8[1];
								}
								else if (operand == 5) {
									L |= tmp_8[1];
								}
								else if (operand == 6)
								{
									EXTRAOP
										uint8_t hl = DMG::mmu.read8(HL_get());
										tmp_8[0] = hl;
										tmp_8[0] |= tmp_8[1];
									EXTRAOP_END
									EXTRAOP
										DMG::mmu.write8(HL_get(), tmp_8[0]);
									EXTRAOP_END
								}
								else if (operand == 7) {
									A |= tmp_8[1];
								}
								break;
							}

							// ***************************************************************************************
							default:
								printf("Unimplemented instruction 1%02X at $%04X, exiting.", opcode, PC);
								exit(0);
								break;
						}
						PC++;
					EXTRAOP_END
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

		else
		{
			ops.front()();
			ops.pop_front();
			cycles += 4;
		}
	}
}