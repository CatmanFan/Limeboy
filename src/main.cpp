#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>
#include <vector>
#include <thread>

#include <SDL2/SDL.h>
#include "Limeboy/Limeboy.hpp"

#define USE_IMGUI
// #define AGB_MODE

#ifndef AGB_MODE
// #define USE_SINGLE_STEP_TESTS
#endif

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
	static void Run_Test(Limeboy::DMG &gameboy)
	{
		int test = 0;
		int file = 0;

		for (const auto & json_path : std::filesystem::directory_iterator("D:/EmuDev/Limeboy/json/"))
		{
			std::ifstream jStream(json_path.path());
			json j = json::parse(jStream);

			int pc = 0, sp = 0, a = 0, b = 0, c = 0, d = 0, e = 0, h = 0, l = 0, f = 0, ime = 0;

			if (test >= (int)j.size()) test = 0;
			while (test < (int)j.size())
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

				test++;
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
// *********************************************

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

	#ifdef AGB_MODE

		Limeboy::AGB gba;

		std::error_code ec;
		if (access(argv[1], F_OK) == 0 && std::filesystem::is_regular_file(argv[1], ec))
			gba.load_file(0x08000000, argv[1]);

		if (access(argv[2], F_OK) == 0)
			gba.load_file(0x00000000, argv[2]);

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

	#endif

	#ifdef USE_IMGUI
		SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
		window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 640, 480, SDL_WINDOW_RESIZABLE);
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
	bool has_quit = false;
	bool throttled = false;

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

						gba.step();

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
						// to-do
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
				static bool active = false;
				gba.must_log = true;
			#else // DMG/CGB_MODE
				static bool active = true;
				gameboy.must_log = !active;

				if (active)
				{
					const auto time = std::chrono::steady_clock::now();

					// Run a frame at 60Hz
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
				}
			#endif
		#endif

		#ifdef USE_IMGUI
			// Start the Dear ImGui frame
			ImGui_ImplSDLRenderer2_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();

			// Create the ImGui interface
			ImGui::SetNextWindowPos(ImVec2(152,12), ImGuiCond_FirstUseEver);
			ImGui::Begin("Information", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
				#ifdef AGB_MODE
					static MemoryEditor mem_editor;
					mem_editor.DrawWindow("Memory Editor (BIOS)", gba.bus.BIOS, 0x4000);
					mem_editor.DrawWindow("Memory Editor (Flash ROM)", gba.bus.FlashROM, 0x2000000);

					ImGui::Text("R0:   %08X   R1:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R0), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R1));
					ImGui::Text("R2:   %08X   R3:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R2), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R3));
					ImGui::Text("R4:   %08X   R5:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R4), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R5));
					ImGui::Text("R6:   %08X   R7:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R6), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R7));
					ImGui::Text("R8:   %08X   R9:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R8), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R9));
					ImGui::Text("R10:  %08X   R11: %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R10), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R11));
					ImGui::Text("R12:  %08X   SP:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R12), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R13));
					ImGui::Text("LR:   %08X   PC:  %08X", gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R14), gba.cpu.regGet(Limeboy::AGB::ARM7TDMI::R15));
					ImGui::Text("CPSR: %08X", gba.cpu.CPSR);
					ImGui::Text("Imm4: %02X%02X%02X%02X", gba.bus.read8(gba.cpu.R[15]), gba.bus.read8(gba.cpu.R[15]+1), gba.bus.read8(gba.cpu.R[15]+2), gba.bus.read8(gba.cpu.R[15]+3));

					ImGui::Separator();
				#else // DMG/CGB_MODE
					#ifndef USE_SINGLE_STEP_TESTS
					ImGui::Image((ImTextureID)(intptr_t)framebuffer, ImVec2(240, 160));
					ImGui::Separator();
					#endif

					ImGui::Text("SP: %04X  PC: %04X", gameboy.cpu.SP, gameboy.cpu.PC);
					ImGui::Text("A:  %02X    B:  %02X", gameboy.cpu.A, gameboy.cpu.B);
					ImGui::Text("C:  %02X    D:  %02X", gameboy.cpu.C, gameboy.cpu.D);
					ImGui::Text("E:  %02X    H:  %02X", gameboy.cpu.E, gameboy.cpu.H);
					ImGui::Text("L:  %02X    F:  %s%s%s%s", gameboy.cpu.L, gameboy.cpu.fZ ? "Z" : "-", gameboy.cpu.fN ? "N" : "-", gameboy.cpu.fH ? "H" : "-", gameboy.cpu.fC ? "C" : "-");
					ImGui::Text("IME: %s  HALT: %s", gameboy.cpu.fIME ? "yes" : "no", gameboy.cpu.fHALT ? "yes" : "no");

					// static MemoryEditor mem_editor;
					// mem_editor.DrawWindow("Memory Editor", gameboy.mmu.memory, 0x10000);

					ImGui::Separator();
				#endif

				#ifdef USE_SINGLE_STEP_TESTS
					if (ImGui::Button("Test")) { Run_Test(gameboy); }
					ImGui::SameLine();
				#else
				ImGui::Checkbox("Running", &active);
				ImGui::SameLine();
				ImGui::Checkbox("Limit framerate", &throttled);
				ImGui::Separator();
				if (active) ImGui::BeginDisabled();
				if (ImGui::Button("Step intr."))
				{
					#ifdef AGB_MODE

						gba.step();

					#else // DMG/CGB_MODE

						do { gameboy.step(); } while (gameboy.cpu.ops.size() != 0 || gameboy.cpu.ticks != 0);
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));

					#endif
				}
				ImGui::SameLine();
				if (ImGui::Button("Step frame"))
				{
					#ifdef AGB_MODE

						for (int i = 0; i < 279620; i++)
							gba.step();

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