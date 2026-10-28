#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>
#include <vector>
#include <thread>

#include <SDL2/SDL.h>
#include "Limeboy/Limeboy.hpp"

#define USE_IMGUI
#define AGB_MODE
#ifdef AGB_MODE
	// #define USE_SINGLE_STEP_TESTS
#else
	// #define USE_SINGLE_STEP_TESTS
#endif

class FPS
{
	int frames;
	std::chrono::time_point<std::chrono::steady_clock> starttime;
	float fps;

public:
	void reset()
	{
		frames = 0;
		fps = 0.0f;
		starttime = std::chrono::steady_clock::now();
	}

	FPS()
	{
		reset();
	}

	void update()
	{
		frames++;
		const auto newtime = std::chrono::steady_clock::now();
		const std::chrono::duration<double> timepassed = newtime - starttime;
		if (timepassed.count() > 0.1)
		{
			fps = (double) frames / timepassed.count();
			starttime = newtime;
			frames = 0;
		}
	}

	float get() { return fps; }
};

#ifdef USE_IMGUI
	#include "imgui.h"
	#include "imgui_memory_editor.h"
	#include "backends/imgui_impl_sdl2.h"
	#include "backends/imgui_impl_sdlrenderer2.h"

	static ImGuiIO io;

	static SDL_Window* window;
	static SDL_Renderer* renderer;
	static SDL_Texture* framebuffer;

	static void Init_ImGui()
	{
		// Setup Dear ImGui context
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

		ImGui::StyleColorsClassic();
		ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
		ImGui_ImplSDLRenderer2_Init(renderer);
	}

	static void Exit_ImGui()
	{
		ImGui_ImplSDLRenderer2_Shutdown();
		ImGui_ImplSDL2_Shutdown();
		ImGui::DestroyContext();

		SDL_DestroyTexture(framebuffer);
		SDL_DestroyRenderer(renderer);
		SDL_DestroyWindow(window);
		SDL_Quit();
	}
#else
	class SDL
	{
		SDL_Window* window = nullptr;
		SDL_Renderer* renderer = nullptr;
		SDL_Texture* texture = nullptr;

	public:
		void update(void* display_output, int width)
		{
			// Clear screen
			SDL_SetRenderDrawColor(this->renderer, 0, 0, 0, 255);
			SDL_RenderClear(this->renderer);

			if (display_output) {
				// Draw screen
				SDL_UpdateTexture(this->texture, NULL, display_output, width);
				SDL_RenderCopy(this->renderer, this->texture, NULL, NULL);
			}

			SDL_RenderPresent(this->renderer);
		}

		SDL()
		{
			if (SDL_Init(SDL_INIT_VIDEO) == 0) {
				SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
				SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");

				this->window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320, 288, SDL_WINDOW_RESIZABLE);
				this->renderer = SDL_CreateRenderer(this->window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
			#ifdef AGB_MODE
				this->texture = SDL_CreateTexture(this->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 240, 160);
			#else // DMG/CGB_MODE
				this->texture = SDL_CreateTexture(this->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);
			#endif
				SDL_SetTextureScaleMode(this->texture, SDL_ScaleModeNearest);

				// SDL_SetRenderDrawBlendMode(this->renderer, SDL_BLENDMODE_BLEND);
			}
		}

		~SDL()
		{
			if (this->texture) SDL_DestroyTexture(this->texture);
			if (this->renderer) SDL_DestroyRenderer(this->renderer);
			if (this->window) SDL_DestroyWindow(this->window);

			SDL_Quit();
		}
	};
#endif

// *********************************************
#ifdef USE_SINGLE_STEP_TESTS
	#include <fstream>
	#include "tests/json.hpp"
	using json = nlohmann::json;

	#ifdef AGB_MODE

		static void Run_Test(Limeboy::AGB &gba)
		{
			system("cls");

			for (const auto & bin_path : std::filesystem::directory_iterator("C:/Users/Mr._Lechkar/Desktop/ARM7TDMI/encoded/"))
			{
				printf("\n----- %ls -----\n", bin_path.path().stem().c_str());
				std::ifstream fStream(bin_path.path(), std::ios_base::in | std::ios_base::binary);

				struct State
				{
					uint32_t R[16];
					uint32_t R_fiq[7];
					uint32_t R_svc[2];
					uint32_t R_abt[2];
					uint32_t R_irq[2];
					uint32_t R_und[2];
					uint32_t CPSR;
					uint32_t SPSR[5];
					uint32_t pipeline[2];
					uint32_t access;
				};
				struct State matched = {{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}};

				uint32_t checksum;
				size_t tests;

				#define READ_WORD(VARIABLE, POS) { \
					char word[4]; \
					fStream.seekg((POS), std::ios::beg); \
					fStream.read((char*)&word[0], 4); \
					VARIABLE = ((unsigned char)word[3] << 24) | ((unsigned char)word[2] << 16) | ((unsigned char)word[1] << 8) | (unsigned char)word[0]; \
				}
				#define MAX_FULL_RESULTS 14554
				#define NUM_RESULTS 50 /* 50000 */

				READ_WORD(checksum, 0)
				if (checksum != 0xD33DBAE0) continue;

				READ_WORD(tests, 4)
				#ifdef NUM_RESULTS
				if (NUM_RESULTS < tests) tests = NUM_RESULTS;
				#endif
				gba.must_log = tests <= MAX_FULL_RESULTS;

				int ptr = 0x08;
				for (size_t test = 0; test < tests; test++)
				{
					ptr += 4; // goto state

					struct State initial;
					struct State fin;

					initial = {{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}};
					gba.cpu = Limeboy::AGB::ARM7TDMI();

					{
						uint32_t ptr_start = ptr;
						uint32_t full_size;
						uint32_t values[40];
						READ_WORD(full_size, ptr);
						ptr += 8;
						for (int i = 0; i < 40; i++) { READ_WORD(values[i], ptr); ptr += 4; }
						for (int i = 0; i < 16; i++) { gba.cpu.R[i] = initial.R[i] = values[i]; }
						gba.cpu.R8_fiq = initial.R_fiq[0] = values[16];
						gba.cpu.R9_fiq = initial.R_fiq[1] = values[17];
						gba.cpu.R10_fiq = initial.R_fiq[2] = values[18];
						gba.cpu.R11_fiq = initial.R_fiq[3] = values[19];
						gba.cpu.R12_fiq = initial.R_fiq[4] = values[20];
						gba.cpu.R13_fiq = initial.R_fiq[5] = values[21];
						gba.cpu.R14_fiq = initial.R_fiq[6] = values[22];
						gba.cpu.R13_svc = initial.R_svc[0] = values[23]; gba.cpu.R14_svc = initial.R_svc[1] = values[24];
						gba.cpu.R13_abt = initial.R_abt[0] = values[25]; gba.cpu.R14_abt = initial.R_abt[1] = values[26];
						gba.cpu.R13_irq = initial.R_irq[0] = values[27]; gba.cpu.R14_irq = initial.R_irq[1] = values[28];
						gba.cpu.R13_und = initial.R_und[0] = values[29]; gba.cpu.R14_und = initial.R_und[1] = values[30];
						gba.cpu.CPSR = initial.CPSR = values[31];
						gba.cpu.SPSR_fiq = initial.SPSR[0] = values[32];
						gba.cpu.SPSR_svc = initial.SPSR[1] = values[33];
						gba.cpu.SPSR_abt = initial.SPSR[2] = values[34];
						gba.cpu.SPSR_irq = initial.SPSR[3] = values[35];
						gba.cpu.SPSR_und = initial.SPSR[4] = values[36];
						initial.pipeline[0] = values[37];
						initial.pipeline[1] = values[38];
						initial.access = values[39];

						ptr = ptr_start + full_size;
					}

					fin = {{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}};
					{
						uint32_t ptr_start = ptr;
						uint32_t full_size;
						uint32_t values[40];
						READ_WORD(full_size, ptr);
						ptr += 8;
						for (int i = 0; i < 40; i++) { READ_WORD(values[i], ptr); ptr += 4; }
						for (int i = 0; i < 16; i++) { fin.R[i] = values[i]; }
						for (int i = 0; i < 7; i++) { fin.R_fiq[i] = values[i+16]; }
						for (int i = 0; i < 2; i++) { fin.R_svc[i] = values[i+23]; }
						for (int i = 0; i < 2; i++) { fin.R_abt[i] = values[i+25]; }
						for (int i = 0; i < 2; i++) { fin.R_irq[i] = values[i+27]; }
						for (int i = 0; i < 2; i++) { fin.R_und[i] = values[i+29]; }
						fin.CPSR = values[31];
						fin.SPSR[0] = values[32];
						fin.SPSR[1] = values[33];
						fin.SPSR[2] = values[34];
						fin.SPSR[3] = values[35];
						fin.SPSR[4] = values[36];
						fin.pipeline[0] = values[37];
						fin.pipeline[1] = values[38];
						fin.access = values[39];

						ptr = ptr_start + full_size;
					}

					// Read transactions
					{
						uint32_t ptr_start = ptr;
						uint32_t full_size, mn, num_transactions;
						uint32_t values[6];
						READ_WORD(full_size, ptr); ptr += 4;
						READ_WORD(mn, ptr); ptr += 4;
						READ_WORD(num_transactions, ptr); ptr += 4;

						gba.cpu.transactions.clear();
						for (uint32_t i = 0; i < num_transactions; i++)
						{
							for (int i = 0; i < 6; i++) { READ_WORD(values[i], ptr); ptr += 4; }
							Limeboy::AGB::ARM7TDMI::Transaction t =
							{
								.kind = values[0],
								.size = values[1],
								.addr = values[2],
								.data = values[3],
								.cycle = values[4],
								.access = values[5]
							};
							gba.cpu.transactions.push_back(t);
						}

						ptr = ptr_start + full_size;
					}

					// Read opcode
					{
						uint32_t ptr_start = ptr;
						uint32_t full_size, opcode, base_addr;
						READ_WORD(full_size, ptr); ptr += 8;
						READ_WORD(opcode, ptr); ptr += 4;
						READ_WORD(base_addr, ptr);

						// printf("$%08X = %08X\n", base_addr, opcode);
						gba.cpu.R[15] = base_addr;
						for (size_t i = 0; i < gba.cpu.transactions.size(); i++)
						{
							gba.cpu.transactions[i].base_addr = base_addr;
							gba.cpu.transactions[i].opcode = opcode;
						}

						ptr = ptr_start + full_size;
					}

					// if (!(test == 1676
					 // || test == 2920
					 // || test == 5044
					 // || test == 7016
					 // || test == 7423
					 // || test == 9183
					 // || test == 9927))
						// continue;

					for (int i = 0; i < 3; i++) gba.step();

					bool failed = false;
					bool print = tests <= MAX_FULL_RESULTS;
					#define PrintTestFailed if (!failed) { printf("(#%2lld) ", test+1); failed = true; } else { printf("      "); } \
											/* if (!failed) { printf("(#%2lld) [OP: %08X]\n", test+1, gba.cpu.transactions[0].opcode); failed = true; } printf("      "); */
					#define CheckTestFailed(GBA, SST) if (gba.cpu.GBA == fin.SST || gba.cpu.unpredictable.GBA) matched.SST++; else if (print) { PrintTestFailed printf("%s: %08X ==> %08X != %08X\n", #GBA , initial.SST, gba.cpu.GBA, fin.SST); }
					for (int i = 0; i < 16; i++) {
						if (gba.cpu.R[i] == fin.R[i] || gba.cpu.unpredictable.R[i]) matched.R[i]++;
						else if (print) { PrintTestFailed printf("R%d: %08X ==> %08X != %08X\n", i, initial.R[i], gba.cpu.R[i], fin.R[i]); }
					}
					CheckTestFailed(R8_fiq, R_fiq[0])
					CheckTestFailed(R9_fiq, R_fiq[1])
					CheckTestFailed(R10_fiq, R_fiq[2])
					CheckTestFailed(R11_fiq, R_fiq[3])
					CheckTestFailed(R12_fiq, R_fiq[4])
					CheckTestFailed(R13_fiq, R_fiq[5])
					CheckTestFailed(R14_fiq, R_fiq[6])
					CheckTestFailed(R13_svc, R_svc[0])
					CheckTestFailed(R14_svc, R_svc[1])
					CheckTestFailed(R13_abt, R_abt[0])
					CheckTestFailed(R14_abt, R_abt[1])
					CheckTestFailed(R13_irq, R_irq[0])
					CheckTestFailed(R14_irq, R_irq[1])
					CheckTestFailed(R13_und, R_und[0])
					CheckTestFailed(R14_und, R_und[1])
					CheckTestFailed(CPSR, CPSR)
					CheckTestFailed(SPSR_fiq, SPSR[0])
					CheckTestFailed(SPSR_svc, SPSR[1])
					CheckTestFailed(SPSR_abt, SPSR[2])
					CheckTestFailed(SPSR_irq, SPSR[3])
					CheckTestFailed(SPSR_und, SPSR[4])
					if (failed) { printf("\n"); }
					#undef PrintTestFailed
					#undef CheckTestFailed
				}

				#undef READ_WORD
				fStream.close();

				if (tests > MAX_FULL_RESULTS)
				{
					bool new_line = false;
					bool failed_print = false;

					for (int i = 0; i < 16; i++) { if (matched.R[i] != tests) {failed_print = true; new_line = true; printf("R%d=%u\n", i, matched.R[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 7; i++) { if (matched.R_fiq[i] != tests) {failed_print = true; new_line = true; printf("R%d(fiq)=%u\n", i, matched.R_fiq[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 2; i++) { if (matched.R_svc[i] != tests) {failed_print = true; new_line = true; printf("R%d(svc)=%u\n", i, matched.R_svc[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 2; i++) { if (matched.R_abt[i] != tests) {failed_print = true; new_line = true; printf("R%d(abt)=%u\n", i, matched.R_abt[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 2; i++) { if (matched.R_irq[i] != tests) {failed_print = true; new_line = true; printf("R%d(irq)=%u\n", i, matched.R_irq[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 2; i++) { if (matched.R_und[i] != tests) {failed_print = true; new_line = true; printf("R%d(und)=%u\n", i, matched.R_und[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					if (matched.CPSR != tests) {failed_print = true; new_line = true; printf("CPSR=%u\n", matched.CPSR);}
					if (new_line) { printf("\n"); new_line = false; }

					for (int i = 0; i < 5; i++) { if (matched.SPSR[i] != tests) {failed_print = true; new_line = true; printf("SPSR%d=%u\n", i, matched.SPSR[i]);} }
					if (new_line) { printf("\n"); new_line = false; }

					if (failed_print) { printf("Total: %lld\n", tests); failed_print = false; }
					else printf("All tests passed\n");
				}
			}
		}

	#else // DMG/CGB_MODE

		static void Run_Test(Limeboy::DMG &gameboy)
		{
			int file = 0;

			for (const auto & json_path : std::filesystem::directory_iterator("D:/EmuDev/Limeboy/json/"))
			{
				std::ifstream jStream(json_path.path());
				json j = json::parse(jStream);

				int pc = 0, sp = 0, a = 0, b = 0, c = 0, d = 0, e = 0, h = 0, l = 0, f = 0, ime = 0;

				for (size_t test = 0; test < j.size(); test++)
				{
					gameboy.cpu.PC = j[test]["initial"]["pc"].get<uint16_t>();
					gameboy.cpu.SP = j[test]["initial"]["sp"].get<uint16_t>();
					gameboy.cpu.A = j[test]["initial"]["a"].get<uint8_t>();
					gameboy.cpu.B = j[test]["initial"]["b"].get<uint8_t>();
					gameboy.cpu.C = j[test]["initial"]["c"].get<uint8_t>();
					gameboy.cpu.D = j[test]["initial"]["d"].get<uint8_t>();
					gameboy.cpu.E = j[test]["initial"]["e"].get<uint8_t>();
					gameboy.cpu.fZ = (j[test]["initial"]["f"].get<uint8_t>() & 0x80) != 0;
					gameboy.cpu.fN = (j[test]["initial"]["f"].get<uint8_t>() & 0x40) != 0;
					gameboy.cpu.fH = (j[test]["initial"]["f"].get<uint8_t>() & 0x20) != 0;
					gameboy.cpu.fC = (j[test]["initial"]["f"].get<uint8_t>() & 0x10) != 0;
					gameboy.cpu.H = j[test]["initial"]["h"].get<uint8_t>();
					gameboy.cpu.L = j[test]["initial"]["l"].get<uint8_t>();
					gameboy.cpu.fIME = (j[test]["initial"].contains("ie") && j[test]["initial"]["ie"].get<uint8_t>() == 1)
									|| (j[test]["initial"].contains("ei") && j[test]["initial"]["ei"].get<uint8_t>() == 1)
									|| j[test]["initial"]["ime"].get<uint8_t>() == 1;

					memset(gameboy.mmu.memory, 0, sizeof(gameboy.mmu.memory));
					for (size_t i = 0; i < j[test]["initial"]["ram"].size(); i++)
					{
						gameboy.mmu.memory[j[test]["initial"]["ram"][i][0].get<uint16_t>()] = j[test]["initial"]["ram"][i][1].get<uint8_t>();
					}

					do
					{
						gameboy.step();
						gameboy.cpu.fHALT = false;
					} while (gameboy.cpu.ops.size() != 0 || gameboy.cpu.PC != j[test]["final"]["pc"].get<uint16_t>());

					pc += gameboy.cpu.PC == j[test]["final"]["pc"].get<uint16_t>();
					sp += gameboy.cpu.SP == j[test]["final"]["sp"].get<uint16_t>();
					a += gameboy.cpu.A == j[test]["final"]["a"].get<uint8_t>();
					b += gameboy.cpu.B == j[test]["final"]["b"].get<uint8_t>();
					c += gameboy.cpu.C == j[test]["final"]["c"].get<uint8_t>();
					d += gameboy.cpu.D == j[test]["final"]["d"].get<uint8_t>();
					e += gameboy.cpu.E == j[test]["final"]["e"].get<uint8_t>();
					h += gameboy.cpu.H == j[test]["final"]["h"].get<uint8_t>();
					l += gameboy.cpu.L == j[test]["final"]["l"].get<uint8_t>();
					uint8_t flag = (gameboy.cpu.fZ << 7) | (gameboy.cpu.fN << 6) | (gameboy.cpu.fH << 5) | (gameboy.cpu.fC << 4);
					f += flag == j[test]["final"]["f"].get<uint8_t>();
					ime += gameboy.cpu.fIME == ((j[test]["final"].contains("ie") && j[test]["final"]["ie"].get<uint8_t>() == 1)
											 || (j[test]["final"].contains("ei") && j[test]["final"]["ei"].get<uint8_t>() == 1)
											 || j[test]["final"]["ime"].get<uint8_t>() == 1);

					/*if (gameboy.cpu.A != j[test]["final"]["a"].get<uint8_t>())
					{
						printf("%s - %02X (final) != %02X (emulated)\n", j[test]["name"].get<std::string>().c_str(), gameboy.cpu.A, j[test]["final"]["a"].get<uint8_t>());
					}*/

					for (size_t i = 0; i < j[test]["final"]["ram"].size(); i++)
					{
						if (gameboy.mmu.memory[j[test]["final"]["ram"][i][0].get<uint16_t>()] != j[test]["final"]["ram"][i][1].get<uint8_t>())
						{
							printf("(%s) $%04X: %02X != %02X\n", j[test]["name"].get<std::string>().c_str(),
																 j[test]["final"]["ram"][i][0].get<uint16_t>(),
																 gameboy.mmu.memory[j[test]["final"]["ram"][i][0].get<uint16_t>()],
																 j[test]["final"]["ram"][i][1].get<uint8_t>());
						}
					}
				}

				if (pc != 1000 || sp != 1000 || a != 1000 || b != 1000 || c != 1000 || d != 1000 || e != 1000 || h != 1000 || l != 1000 || f != 1000 || ime == 1000)
				{
					printf("(%s)", j[0]["name"].get<std::string>().c_str());
					if (pc != 1000) printf(" PC=%4d", pc);
					if (sp != 1000) printf(" SP=%4d", sp);
					if (a != 1000) printf(" A=%4d", a);
					if (b != 1000) printf(" B=%4d", b);
					if (c != 1000) printf(" C=%4d", c);
					if (d != 1000) printf(" D=%4d", d);
					if (e != 1000) printf(" E=%4d", e);
					if (h != 1000) printf(" H=%4d", h);
					if (l != 1000) printf(" L=%4d", l);
					if (f != 1000) printf(" F=%4d", f);
					if (ime == 1000) printf(" IME=%4d", ime);
					printf("\n");
				}
				/*else
				{
					printf("%s\n", j[0]["name"].get<std::string>().c_str());
				}*/

				file++;
			}
		}

	#endif
#endif
// *********************************************

static SDL_AudioDeviceID audio_device;

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        printf("usage: Limeboy.exe <rom.gb>\n");
        return 1;
    }

	if (argc == 2 && access(argv[1], F_OK) != 0)
    {
        printf("unable to access rom, exiting\n");
        return 1;
    }

	// std::string string_test = "Test";
	std::string string_test = "Tester les instructions";
	// std::string string_core = "Core";
	std::string string_core = "Processeur";
	// std::string string_run_instr = "Step intr.";
	std::string string_run_instr = "Exécuter une instruction";

	#ifdef AGB_MODE

		Limeboy::AGB gba;

		std::error_code ec;
		if (access(argv[1], F_OK) == 0 && std::filesystem::is_regular_file(argv[1], ec))
			gba.load_file(0x08000000, argv[1]);

		if (access(argv[2], F_OK) == 0)
			gba.load_file(0x00000000, argv[2]);

		gba.reset();

	#else // DMG/CGB_MODE

		Limeboy::DMG gameboy;

		#ifndef USE_SINGLE_STEP_TESTS
			std::error_code ec;
			if (access(argv[1], F_OK) == 0 && std::filesystem::is_regular_file(argv[1], ec))
				gameboy.load_file(0x0000, argv[1], false);

			if (access(argv[2], F_OK) == 0)
				gameboy.load_file(0x0000, argv[2], true);
			else
				gameboy.reset();
		#endif

		// Init audio driver
		SDL_InitSubSystem(SDL_INIT_AUDIO);
		SDL_AudioSpec audio_spec = {0};
		audio_spec.freq = 44100; // sampling rate
		audio_spec.format = AUDIO_S16SYS; // sample format
		audio_spec.channels = 1; // number of channels
		audio_spec.samples = 4096; // buffer size
		audio_spec.callback = NULL;
		audio_device = SDL_OpenAudioDevice(NULL, 0, &audio_spec, NULL, 0);

	#endif

	#ifdef USE_IMGUI
		SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
		window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1000, 563, SDL_WINDOW_RESIZABLE);
		renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
		Init_ImGui();

		#ifdef AGB_MODE
			framebuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 240, 160);
		#else // DMG/CGB_MODE
			framebuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);
		#endif
		SDL_SetTextureScaleMode(framebuffer, SDL_ScaleModeBest);
	#else
		SDL screen;
	#endif
	#ifndef USE_SINGLE_STEP_TESTS
	FPS fps;
	#endif
	bool has_quit = false;
	#ifdef AGB_MODE
		bool throttled = true;
	#else // DMG/CGB_MODE
		bool throttled = true;
	#endif

	while (!has_quit)
	{
        SDL_Event e;
        if (SDL_PollEvent(&e)) 
        {
			#ifdef USE_IMGUI
				ImGui_ImplSDL2_ProcessEvent(&e);
			#endif

            switch (e.type)
            {
				case SDL_QUIT:
					has_quit = true;
					break;

				case SDL_KEYDOWN:
				case SDL_KEYUP:
					if (e.key.keysym.sym == SDLK_F7 && e.key.state == SDL_PRESSED)
					{
					#ifdef AGB_MODE

						while (1) { if (gba.cpu.cycles == 0) { gba.step(); break; } else { gba.step(); } }

						#ifdef USE_IMGUI
						SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));
						#endif

					#else // DMG/CGB_MODE

						do { gameboy.step(); } while (gameboy.cpu.ops.size() != 0 || gameboy.cpu.ticks != 0);

						#ifdef USE_IMGUI
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));
						#endif

					#endif
					}
					else
					{
					#ifdef AGB_MODE
						gba.set_keypad_input(0x001, e.key.keysym.sym == SDLK_x && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x002, e.key.keysym.sym == SDLK_c && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x004, e.key.keysym.sym == SDLK_SPACE && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x008, e.key.keysym.sym == SDLK_RETURN && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x010, e.key.keysym.sym == SDLK_RIGHT && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x020, e.key.keysym.sym == SDLK_LEFT && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x040, e.key.keysym.sym == SDLK_UP && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x080, e.key.keysym.sym == SDLK_DOWN && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x100, e.key.keysym.sym == SDLK_s && e.key.state == SDL_PRESSED);
						gba.set_keypad_input(0x200, e.key.keysym.sym == SDLK_d && e.key.state == SDL_PRESSED);
					#else // DMG/CGB_MODE
						gameboy.b_a			= e.key.keysym.sym == SDLK_x && e.key.state == SDL_PRESSED;
						gameboy.b_b			= e.key.keysym.sym == SDLK_c && e.key.state == SDL_PRESSED;
						gameboy.b_start		= e.key.keysym.sym == SDLK_RETURN && e.key.state == SDL_PRESSED;
						gameboy.b_select	= e.key.keysym.sym == SDLK_SPACE && e.key.state == SDL_PRESSED;
						gameboy.b_up		= e.key.keysym.sym == SDLK_UP && e.key.state == SDL_PRESSED;
						gameboy.b_down		= e.key.keysym.sym == SDLK_DOWN && e.key.state == SDL_PRESSED;
						gameboy.b_left		= e.key.keysym.sym == SDLK_LEFT && e.key.state == SDL_PRESSED;
						gameboy.b_right		= e.key.keysym.sym == SDLK_RIGHT && e.key.state == SDL_PRESSED;
					#endif
					}
					break;
            }
        }

		#ifndef USE_SINGLE_STEP_TESTS
			#ifdef AGB_MODE
				static bool active = true;
				gba.must_log = !active;

				if (active)
				{
					const auto time = std::chrono::steady_clock::now();

					gba.run_frame();

					#ifdef USE_IMGUI
					SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));
					#endif

					// Sleep until next frame polled (59.73 Hz)
					if (throttled)
					{
						const std::chrono::duration<uint32_t, std::nano> t_duration = std::chrono::steady_clock::now() - time;
						if (t_duration.count() < 16666666) std::this_thread::sleep_for(std::chrono::nanoseconds(16666666 - t_duration.count()));
					}
					fps.update();
				}
			#else // DMG/CGB_MODE
				static bool active = true;
				gameboy.must_log = !active;

				if (active)
				{
					const auto time = std::chrono::steady_clock::now();

					gameboy.run_frame();

					#ifdef USE_IMGUI
					SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));
					#endif

					// Sleep until next frame polled (59.73 Hz)
					if (throttled)
					{
						const std::chrono::duration<uint32_t, std::nano> t_duration = std::chrono::steady_clock::now() - time;
						if (t_duration.count() < 16666666) std::this_thread::sleep_for(std::chrono::nanoseconds(16666666 - t_duration.count()));
					}
					fps.update();
				}
			#endif
			if (!active) fps.reset();
		#endif

		#ifdef USE_IMGUI
			// Start the Dear ImGui frame
			ImGui_ImplSDLRenderer2_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();

			// Create the ImGui interface
			ImGui::SetNextWindowPos(ImVec2(12,12), ImGuiCond_FirstUseEver);
			ImGui::Begin(string_core.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
				#ifdef AGB_MODE
					static MemoryEditor mem_editor;
					mem_editor.DrawWindow("Memory Editor (BIOS)", gba.bus.BIOS, 0x4000);
					mem_editor.DrawWindow("Memory Editor (Flash ROM)", gba.bus.FlashROM, 0x2000000);
					mem_editor.DrawWindow("Memory Editor (EWRAM)", gba.bus.EWRAM, 0x40000);

					ImGui::Text("R0:   %08X   R1:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R0), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R1));
					ImGui::Text("R2:   %08X   R3:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R2), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R3));
					ImGui::Text("R4:   %08X   R5:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R4), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R5));
					ImGui::Text("R6:   %08X   R7:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R6), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R7));
					ImGui::Text("R8:   %08X   R9:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R8), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R9));
					ImGui::Text("R10:  %08X   R11: %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R10), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R11));
					ImGui::Text("R12:  %08X   SP:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R12), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R13));
					ImGui::Text("LR:   %08X   PC:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R14), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R15));
					ImGui::Text("CPSR: %08X", gba.cpu.CPSR);

					ImGui::Separator();
				#else // DMG/CGB_MODE
					ImGui::Text("SP: %04X  PC: %04X", gameboy.cpu.SP, gameboy.cpu.PC);
					ImGui::Text("A:  %02X    B:  %02X", gameboy.cpu.A, gameboy.cpu.B);
					ImGui::Text("C:  %02X    D:  %02X", gameboy.cpu.C, gameboy.cpu.D);
					ImGui::Text("E:  %02X    H:  %02X", gameboy.cpu.E, gameboy.cpu.H);
					ImGui::Text("L:  %02X    F:  %s%s%s%s", gameboy.cpu.L, gameboy.cpu.fZ ? "Z" : "-", gameboy.cpu.fN ? "N" : "-", gameboy.cpu.fH ? "H" : "-", gameboy.cpu.fC ? "C" : "-");
					ImGui::Separator();
					ImGui::Text("IME:  %s  HALT: %s", gameboy.cpu.fIME ? "X" : " ", gameboy.cpu.fHALT ? "X" : " ");
					ImGui::Text("STOP: %s  HANG: %s", gameboy.cpu.fSTOP ? "X" : " ", gameboy.cpu.fHANG ? "X" : " ");

					// static MemoryEditor mem_editor;
					// mem_editor.DrawWindow("Memory Editor", gameboy.mmu.memory, 0x10000);

					ImGui::Separator();
				#endif

				#ifdef USE_SINGLE_STEP_TESTS
					if (ImGui::Button(string_test.c_str()))
					{
						#ifdef AGB_MODE
							Run_Test(gba);
						#else // DMG/CGB_MODE
							Run_Test(gameboy);
						#endif
						printf("Test completed, exiting\n");
						exit(0);
					}
					ImGui::SameLine();
				#else
				ImGui::Checkbox("Running", &active);
				ImGui::SameLine();
				ImGui::Checkbox("Limit framerate", &throttled);
				ImGui::Separator();
				if (active) ImGui::BeginDisabled();
				if (ImGui::Button(string_run_instr.c_str()))
				{
					#ifdef AGB_MODE

						while (1) { if (gba.cpu.cycles == 0) { gba.step(); break; } else { gba.step(); } }
						SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));

					#else // DMG/CGB_MODE

						do { gameboy.step(); } while (gameboy.cpu.ops.size() != 0 || gameboy.cpu.ticks != 0);
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));

					#endif
				}
				ImGui::SameLine();
				if (ImGui::Button("Step frame"))
				{
					#ifdef AGB_MODE

						gba.must_log = false;
						gba.run_frame();
						gba.must_log = active;
						SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));

					#else // DMG/CGB_MODE

						gameboy.must_log = false;
						gameboy.run_frame();
						gameboy.must_log = active;
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));

					#endif
				}
				if (active) ImGui::EndDisabled();
				if (ImGui::Button("Reset"))
				{
					#ifdef AGB_MODE
						gba.reset();
					#else // DMG/CGB_MODE
						gameboy.reset();
					#endif
				}
				#endif
			ImGui::End();

			#ifndef USE_SINGLE_STEP_TESTS
				ImGui::SetNextWindowPos(ImVec2(400,12), ImGuiCond_FirstUseEver);
				ImGui::Begin("PPU", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
				#ifdef AGB_MODE
					ImGui::Image((ImTextureID)(intptr_t)framebuffer, ImVec2(240, 160));
				#else // DMG/CGB_MODE
					ImGui::Image((ImTextureID)(intptr_t)framebuffer, ImVec2(160, 144));
				#endif
				ImGui::Separator();
				ImGui::Text("FPS: %.1f", fps.get());
				ImGui::End();
			#endif

			ImGui::EndFrame();
			ImGui::Render();

			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
			SDL_RenderClear(renderer);
			ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData());

			SDL_RenderPresent(renderer);
		#elif defined(AGB_MODE)
		#else // DMG/CGB_MODE
			screen.update(gameboy.get_video(), 160*sizeof(uint32_t));
		#endif
	}

	#ifdef USE_IMGUI
	Exit_ImGui();
	#endif

	return 0;
}