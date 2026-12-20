#pragma once
#include <stdio.h>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cassert>
#include <stdarg.h>
#include <algorithm>

// #define AGB_SKIP_BIOS
#define AGB_USE_SCHEDULER
// #define GBA_DEBUG

#ifdef AGB_USE_SCHEDULER
#include <vector>
#endif

namespace Limeboy
{
	struct AGB
	{
		struct ARM7TDMI
		{
			enum A7TDMI_Regs
			{
				R0 = 0,
				R1 = 1,
				R2 = 2,
				R3 = 3,
				R4 = 4,
				R5 = 5,
				R6 = 6,
				R7 = 7,
				R8 = 8,
				R9 = 9,
				R10 = 10,
				R11 = 11,
				R12 = 12,
				R13 = 13,
				R14 = 14,
				R15 = 15,
				SP,
				LR,
				PC,
				SPSR
			};

			enum A7TDMI_CpsrFlags
			{
				fN = 0x80000000,
				fZ = 0x40000000,
				fC = 0x20000000,
				fV = 0x10000000,
				fI = 0x00000080,
				fF = 0x00000040,
				fT = 0x00000020,

				UserMode = 0x00000000,
				FIQMode = 0x00000001,
				IRQMode = 0x00000002,
				SupervisorMode = 0x00000003,
				AbortMode = 0x00000007,
				UndefinedMode = 0x0000000B,
				SystemMode = 0x0000000F
			};

			enum ARM7TDMI_Instr
			{
				ARM_Unknown = 0,
				THUMB_Unknown,

				ARM_MUL_MLA = 2,
				ARM_MULL_MLAL,
				ARM_SWP,
				ARM_LDRH_STRH,
				ARM_LDRSB_LDRSH,
				ARM_MRS,
				ARM_MSR_Reg,
				ARM_MSR_Imm,
				ARM_BX,
				ARM_DataProc_ImmS,
				ARM_DataProc_RegS,
				ARM_DataProc_Undef,
				ARM_DataProc_ImmV,
				ARM_LDR_STR_Imm,
				ARM_LDR_STR_Reg,
				ARM_LDM_STM,
				ARM_B_BL,
				ARM_STC_LDC,
				ARM_CDP,
				ARM_MCR_MRC,
				ARM_SWI,

				THUMB_ADD_SUB = 23,
				THUMB_LSL_LSR_ASR,
				THUMB_MOV_CMP_ADD_SUB,
				THUMB_DataProc,
				THUMB_BX,
				THUMB_ADD_CMP_MOV_HighReg,
				THUMB_LDR_RelPC,
				THUMB_LDRH_STRH_Reg,
				THUMB_LDRSH_LDRSB_Reg,
				THUMB_LDR_STR_Reg,
				THUMB_LDRB_STRB_Reg,
				THUMB_LDR_STR_Imm,
				THUMB_LDRB_STRB_Imm,
				THUMB_LDRH_STRH_Imm,
				THUMB_LDR_STR_RelSP,
				THUMB_ADD_sp_pc,
				THUMB_ADD_SUB_sp,
				THUMB_PUSH_POP,
				THUMB_LDM_STM,
				THUMB_SWI,
				THUMB_Bcc_Undef,
				THUMB_Bcc_Cond,
				THUMB_B_Uncond,
				THUMB_BL_BLX_Prefix,
				THUMB_BL_Suffix
			};

			enum A7TDMI_Exceptions
			{
				ExceptionReset = 0,
				ExceptionUndefinedInstr,
				ExceptionSWI,
				ExceptionPrefetchAbort,
				ExceptionDataAbort,
				Exception26bitExceed,
				ExceptionIRQ,
				ExceptionFIQ
			};

			int arm_bx(uint32_t opcode);
			int arm_b_bl(uint32_t opcode);
			int arm_mul_mla(uint32_t opcode);
			int arm_mull_mlal(uint32_t opcode);
			int arm_swp(uint32_t opcode);
			int arm_ldr_str(uint32_t opcode);
			int arm_data_proc(uint32_t opcode);
			int arm_mrs(uint32_t opcode);
			int arm_msr(uint32_t opcode);
			int arm_swi(uint32_t opcode);
			int arm_ldrh_strh_ldrsb_ldrsh(uint32_t opcode);
			int arm_ldm_stm(uint32_t opcode);

			int thumb_bx(uint32_t opcode);
			int thumb_bcc(uint32_t opcode);
			int thumb_b(uint32_t opcode);
			int thumb_bl_blx(uint32_t opcode);
			int thumb_swi(uint32_t opcode);
			int thumb_ldr_relpc(uint32_t opcode);
			int thumb_lsl_lsr_asr(uint32_t opcode);
			int thumb_mov_cmp_add_sub(uint32_t opcode);
			int thumb_ldr_str_reg(uint32_t opcode);
			int thumb_ldr_str_imm(uint32_t opcode);
			int thumb_add_sub(uint32_t opcode);
			int thumb_push_pop(uint32_t opcode);
			int thumb_add_sub_sp(uint32_t opcode);
			int thumb_data_proc(uint32_t opcode);
			int thumb_ldm_stm(uint32_t opcode);
			int thumb_add_cmp_mov_hi(uint32_t opcode);
			int thumb_ldr_str_sp(uint32_t opcode);
			int thumb_add_sp_or_pc(uint32_t opcode);
			int thumb_ldrh_strh_ldrsh_ldrsb_reg(uint32_t opcode);
			int thumb_ldrh_strh_imm(uint32_t opcode);

			uint32_t R[16], CPSR;

			// Banked registers
			uint32_t R8_fiq, R9_fiq, R10_fiq, R11_fiq, R12_fiq, R13_fiq, R14_fiq, SPSR_fiq;
			uint32_t R13_svc, R14_svc, SPSR_svc;
			uint32_t R13_abt, R14_abt, SPSR_abt;
			uint32_t R13_irq, R14_irq, SPSR_irq;
			uint32_t R13_und, R14_und, SPSR_und;

			uint32_t *ptr_R[16] =
			{
				&R[0],
				&R[1],
				&R[2],
				&R[3],
				&R[4],
				&R[5],
				&R[6],
				&R[7],
				&R[8],
				&R[9],
				&R[10],
				&R[11],
				&R[12],
				&R[13],
				&R[14],
				&R[15]
			}, *ptr_SPSR = NULL;

			// Holds the pipelines
			uint32_t instr_data[2];
			uint8_t instr[2];
			uint8_t cycles = 0;
			bool pipeline_needs_flush;

			inline void update_CPSR(uint32_t value)
			{
				CPSR = value;
				switch (value & SystemMode)
				{
					default:
					case UserMode:
					case SystemMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R[13];
						ptr_R[14] = &R[14];
						ptr_SPSR = NULL;
						break;

					case FIQMode:
						ptr_R[8] = &R8_fiq;
						ptr_R[9] = &R9_fiq;
						ptr_R[10] = &R10_fiq;
						ptr_R[11] = &R11_fiq;
						ptr_R[12] = &R12_fiq;
						ptr_R[13] = &R13_fiq;
						ptr_R[14] = &R14_fiq;
						ptr_SPSR = &SPSR_fiq;
						break;

					case SupervisorMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_svc;
						ptr_R[14] = &R14_svc;
						ptr_SPSR = &SPSR_svc;
						break;

					case AbortMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_abt;
						ptr_R[14] = &R14_abt;
						ptr_SPSR = &SPSR_abt;
						break;

					case IRQMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_irq;
						ptr_R[14] = &R14_irq;
						ptr_SPSR = &SPSR_irq;
						break;

					case UndefinedMode:
						ptr_R[8] = &R[8];
						ptr_R[9] = &R[9];
						ptr_R[10] = &R[10];
						ptr_R[11] = &R[11];
						ptr_R[12] = &R[12];
						ptr_R[13] = &R13_und;
						ptr_R[14] = &R14_und;
						ptr_SPSR = &SPSR_und;
						break;
				}
			}

			struct A7TDMI_Instr
			{
				int (Limeboy::AGB::ARM7TDMI::*func)(uint32_t);
				int cycles; // number of static cycles
			};

			struct A7TDMI_Instr instructions[33]
			{
				{ NULL, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_bx, 3 },
				{ &Limeboy::AGB::ARM7TDMI::arm_b_bl, 3 },
				{ &Limeboy::AGB::ARM7TDMI::arm_mul_mla, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_mull_mlal, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_swp, 4 },
				{ &Limeboy::AGB::ARM7TDMI::arm_ldr_str, 2 },
				{ &Limeboy::AGB::ARM7TDMI::arm_data_proc, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_mrs, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_msr, 1 },
				{ &Limeboy::AGB::ARM7TDMI::arm_swi, 3 },
				{ &Limeboy::AGB::ARM7TDMI::arm_ldrh_strh_ldrsb_ldrsh, 2 },
				{ &Limeboy::AGB::ARM7TDMI::arm_ldm_stm, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_bx, 3 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_bcc, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_b, 3 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_bl_blx, 4 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_swi, 3 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldr_relpc, 3 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_lsl_lsr_asr, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_mov_cmp_add_sub, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_reg, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_imm, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_add_sub, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_push_pop, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_add_sub_sp, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_data_proc, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldm_stm, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_add_cmp_mov_hi, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldr_str_sp, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_add_sp_or_pc, 1 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_ldrsh_ldrsb_reg, 2 },
				{ &Limeboy::AGB::ARM7TDMI::thumb_ldrh_strh_imm, 2 }
			};
			uint8_t armLut[4096];
			uint8_t thumbLut[256];

			ARM7TDMI();
			void reset();
			void step();
			int run(int cycles);
			void call_exception(uint8_t type);
		};

		struct PPU
		{
			uint32_t lcd[240*160];
			uint16_t cycle;
			uint8_t LY;

			static inline struct OBJ
			{
				struct ObjAttr
				{
					enum ObjType
					{
						Default = 0,
						Affine = 1,
						Hide = 2,
						AffineDouble = 3
					};
					enum ObjMode
					{
						Normal = 0,
						SemiTransparent = 1,
						OBJWindow = 2,
					};

					int x;
					int y;
					int w;
					int h;

					uint16_t tileNum;
					uint8_t matrixNum;
					uint8_t palBank;

					uint8_t type;
					uint8_t visibility;
					uint8_t priority;

					bool mosaic;
					bool h_flip;
					bool v_flip;
					bool is_8bpp;
				} attr[128];

				bool visible;

				void draw_scanline(int scanline);

				uint16_t buffer[240];
				bool win[240];
				int displayed[240];
			} OBJ;

			static inline struct BG
			{
				uint16_t buffer[240];

				struct
				{
					int32_t X;
					int32_t Y;
					int16_t PA;
					int16_t PB;
					int16_t PC;
					int16_t PD;
				} affine;

				uint16_t offset_x;
				uint16_t offset_y;

				int map_w;
				int map_h;
				uint8_t map_block;
				uint8_t tile_block;
				uint8_t priority;

				bool visible;
				bool is_8bpp:2;
				bool has_affine:2;
				bool wraparound:2;
				bool mosaic:2;

				void draw_scanline(int scanline);
			} BG[4];

			static inline struct Window
			{
				int x1;
				int x2;
				int y1;
				int y2;

				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
				bool used;
			} WIN[2];

			static inline struct
			{
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
				bool used;
			} WINOBJ;

			static inline struct
			{
				bool show_bg[4];
				bool show_obj;
				bool color_special_effect;
			} WINOUT;

			PPU() { reset(); }

			void draw_composite_scanline(int scanline);
			void step();
			void hblank_start();
			void hblank_end();
			void reset();
		};

		struct APU
		{
			size_t cycles = 0;

			int16_t samples[1024];
			int sample_count = 0;

			struct
			{
				bool doubleVolume;
				bool leftSound;
				bool rightSound;
				uint8_t timer;
				int cycles;
			} Ch_DMA[2];

			APU();
			~APU();

			void step();
			void reset();
		};

		struct MemBus
		{
			static inline uint8_t BIOS[0x4000]; // BIOS ROM
			static inline uint8_t EWRAM[0x40000]; // "slow" external RAM
			static inline uint8_t IWRAM[0x8000]; // "fast" internal RAM
			static inline uint8_t IO[0x400];

			// Used by 2D Graphics Engine
			static inline uint8_t PalRAM[0x400];
			static inline uint8_t VRAM[0x18000];
			static inline uint8_t OAM[0x400];

			static inline uint8_t FlashROM[0x2000000];
			static inline uint8_t SRAM[0x10000];

			static inline struct
			{
				uint32_t source_addr;
				uint8_t source_adj;
				uint32_t dest_addr;
				uint8_t dest_adj;

				bool enabled;
				bool repeat:2;
				bool use_irq:2;
				uint8_t timing_mode;

				uint16_t chunk_size;
				bool chunk_32bit:2;

				bool game_pak:2;
			} DMA[4];

			MemBus()
			{
				memset(BIOS, 0, sizeof(BIOS));
				memset(EWRAM, 0, sizeof(EWRAM));
				memset(IWRAM, 0, sizeof(IWRAM));
				memset(IO, 0, sizeof(IO));

				memset(PalRAM, 0, sizeof(PalRAM));
				memset(VRAM, 0, sizeof(VRAM));
				memset(OAM, 0, sizeof(OAM));

				memset(FlashROM, 0, sizeof(FlashROM));
				memset(SRAM, 0, sizeof(SRAM));
			}

			static void dma_call(int num);
			static void dma_update(int num);

			static uint8_t read8(uint32_t addr);
			static uint16_t read16(uint32_t addr);
			static uint32_t read32(uint32_t addr);

			static void update_io(uint32_t addr);
			static void update_oam(uint32_t addr);
			static void write8(uint32_t addr, uint8_t value, bool update_reg = true);
			static void write16(uint32_t addr, uint16_t value, bool update_reg = true);
			static void write32(uint32_t addr, uint32_t value, bool update_reg = true);
		};

		struct Timers
		{
			struct
			{
				uint16_t counter;
				uint16_t reload;
				uint16_t divisor;
				int cycles;
				bool countup_timing:1;
				bool irq:1;
				bool active:1;
			} t[4];

			Timers() { reset(); }

			void reset()
			{
				t[0] = { 0 };
				t[1] = { 0 };
				t[2] = { 0 };
				t[3] = { 0 };
			}

			inline void increment(int i)
			{
				if (t[i].counter == 0xFFFF)
				{
					t[i].counter = t[i].reload;
					if (t[(i+1) & 3].countup_timing) increment((i+1) & 3);
					if (t[i].irq) AGB::bus.IO[0x202] |= 0x08 << i;

					// if (AGB::apu.Ch_DMA[0].timer == i && AGB::bus.DMA[1].timing_mode == 3 && AGB::bus.DMA[1].dest_addr == 0x040000A0)
						// AGB::bus.dma_call(1);
					// if (AGB::apu.Ch_DMA[1].timer == i && AGB::bus.DMA[2].timing_mode == 3 && (AGB::bus.DMA[2].dest_addr == 0x040000A0 || AGB::bus.DMA[2].dest_addr == 0x040000A4))
						// AGB::bus.dma_call(2);
				}
				else
					t[i].counter++;

				AGB::bus.IO[0x100 + (i << 2)] = t[i].counter & 0xFF;
				AGB::bus.IO[0x101 + (i << 2)] = t[i].counter >> 8;
			}

			template <int id, int cycles>
			inline void step()
			{
				t[id].cycles += cycles;
				while (t[id].cycles >= t[id].divisor) {
					increment(id);
					t[id].cycles -= t[id].divisor;
				}
			}
		};

		/** Main **/
		static inline struct ARM7TDMI cpu;
		static inline struct PPU ppu;
		static inline struct APU apu;
		static inline struct MemBus bus;
		static inline struct Timers timers;

		struct
		{
			bool a = false;
			bool b = false;
			bool l = false;
			bool r = false;
			bool start = false;
			bool select = false;
			bool up = false;
			bool down = false;
			bool left = false;
			bool right = false;
		} pad;

		static inline bool must_log = false;
		static inline bool draw_frame = true;

		uint32_t *get_video() { return ppu.lcd; }

		AGB() { }

		#ifdef AGB_USE_SCHEDULER
		static inline struct Scheduler
		{
			enum {
				Refresh = 0,
				EnterHBlank,
				ExitHBlank,
				NumEvents
			};
			int cycles[3];
		} scheduler;
		#endif

		void reset()
		{
			cpu.reset();

			// Clean volatile memory
			memset(bus.EWRAM, 0, sizeof(bus.EWRAM));
			memset(bus.IWRAM, 0, sizeof(bus.IWRAM));
			memset(bus.IO, 0, sizeof(bus.IO));
			memset(bus.PalRAM, 0, sizeof(bus.PalRAM));
			memset(bus.VRAM, 0, sizeof(bus.VRAM));
			memset(bus.OAM, 0, sizeof(bus.OAM));
			// memset(bus.SRAM, 0, sizeof(bus.SRAM));

			bus.IO[0x130] = bus.IO[0x131] = 0xFF; // KEYINPUT

			ppu.reset();
			apu.reset();
			timers.reset();

			#ifdef AGB_SKIP_BIOS
			int data = 0;
			for (int i = 0; i < 256; i++)
				data += bus.FlashROM[i];
			if (data > 0)
			{
			#else
			if ((bus.FlashROM[0] || bus.FlashROM[1]) && (bus.FlashROM[0x9C] & 0x7B) != 0x21 && (bus.FlashROM[0x9E] & 0xFC) != 0xF8)
			{
				printf("[Cart] Warning: Bad Nintendo logo, skipping BIOS intro\n");
			#endif
				// skip BIOS boot sequence
				cpu.R[15] = 0x08000000;
				cpu.R[13] = 0x03007F00;
				cpu.R13_irq = 0x03007FA0;
				cpu.R13_svc = 0x03007FE0;
				bus.IO[0x300] = 0x01; // POSTFLG
				bus.IO[0x089] = 0x02; // SOUNDBIAS
			}
		}

		void step()
		{
			cpu.step();
			ppu.step();
			if (timers.t[0].active) timers.step<0, 1>();
			// if (timers.t[1].active && !timers.t[0].countup_timing) timers.step<1, 1>();
			// if (timers.t[2].active && !timers.t[2].countup_timing) timers.step<2, 1>();
			// if (timers.t[3].active && !timers.t[3].countup_timing) timers.step<3, 1>();
			// apu.step();
		}

		void run_frame()
		{
			// Update button key bits
			uint16_t btns = 0xFFFF;
			if (pad.a) btns &= ~0x0001;
			if (pad.b) btns &= ~0x0002;
			if (pad.select) btns &= ~0x0004;
			if (pad.start) btns &= ~0x0008;
			if (pad.right) btns &= ~0x0010;
			if (pad.left) btns &= ~0x0020;
			if (pad.up) btns &= ~0x0040;
			if (pad.down) btns &= ~0x0080;
			if (pad.r) btns &= ~0x0100;
			if (pad.l) btns &= ~0x0200;
			bus.IO[0x130] = btns & 0xFF;
			bus.IO[0x131] = btns >> 8;

			/*uint16_t btn_ctrl = (bus.IO[0x133] << 8) | bus.IO[0x132];
			if (btn_ctrl & 0x8000)
			{
				if ((btn_ctrl & 0x03FF) == (~btns & 0x03FF))
					bus.IO[0x201] |= 0x10;
			}
			else
			{
				if (btn_ctrl & 0x03FF)
					bus.IO[0x201] |= 0x10;
			}*/

			#ifdef AGB_USE_SCHEDULER
			scheduler.cycles[Scheduler::Refresh] = 280896;
			scheduler.cycles[Scheduler::EnterHBlank] = 1008;
			scheduler.cycles[Scheduler::ExitHBlank] = 1232;

			while (true)
			{
				int cycles = cpu.run(std::max(0, std::min({
					scheduler.cycles[Scheduler::Refresh],
					scheduler.cycles[Scheduler::EnterHBlank],
					scheduler.cycles[Scheduler::ExitHBlank],
				})));

				scheduler.cycles[Scheduler::EnterHBlank] -= cycles;
				if (scheduler.cycles[Scheduler::EnterHBlank] <= 0) {
					scheduler.cycles[Scheduler::EnterHBlank] += 1232;
					ppu.hblank_start();
				}

				scheduler.cycles[Scheduler::ExitHBlank] -= cycles;
				if (scheduler.cycles[Scheduler::ExitHBlank] <= 0) {
					scheduler.cycles[Scheduler::ExitHBlank] += 1232;
					ppu.hblank_end();
				}

				scheduler.cycles[Scheduler::Refresh] -= cycles;
				if (scheduler.cycles[Scheduler::Refresh] <= 0) {
					break;
				}
			}
			#else
			for (int i = 0; i < 280896; i++)
				step();
			#endif
		}

		void load_file(uint32_t addr, const char* path)
		{
			std::ifstream rom(path, std::ios::binary);
			if (rom.is_open())
			{
				rom.seekg(0, std::ios::end);
				size_t size = static_cast<size_t>(rom.tellg());

				rom.seekg(0, std::ios::beg);
				if (addr == 0x00000000)
					rom.read((char*)&bus.BIOS[0], 0x4000);
				else
					rom.read((char*)&bus.FlashROM[0], size);

				rom.close();
			}
		}
	};
}