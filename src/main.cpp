#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>
#include <vector>
#include <thread>

#include <SDL2/SDL.h>
#include "Limeboy/Limeboy.hpp"

#define USE_IMGUI
// #define USE_SINGLE_STEP_TESTS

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
				SDL_UpdateTexture(this->texture, NULL, display_output, width*sizeof(uint32_t));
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
				this->texture = SDL_CreateTexture(this->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);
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
	static int test = 0;
	static void Run_Test(Limeboy::DMG &gameboy)
	{
		for (const auto & testFile : std::filesystem::directory_iterator("D:/EmuDev/Limeboy/src/tests/json/"))
		{
			std::ifstream file(testFile.path());
			json j = json::parse(file);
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
				gameboy.cpu.fIME = j[test]["initial"]["ime"].get<uint8_t>() == 1;

				memset(gameboy.mmu.memory, 0, sizeof(gameboy.mmu.memory));
				for (size_t i = 0; i < j[test]["initial"]["ram"].size(); i++)
				{
					gameboy.mmu.memory[j[test]["initial"]["ram"][i][0].get<uint16_t>()] = j[test]["initial"]["ram"][i][1].get<uint8_t>();
				}

				while (gameboy.cpu.PC != j[test]["final"]["pc"].get<uint16_t>())
				{
					gameboy.step();
				}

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
				ime += gameboy.cpu.fIME == (j[test]["final"]["ime"].get<uint8_t>() == 1);

				test++;
			}

			if (pc != 1000 || sp != 1000 || a != 1000 || b != 1000 || c != 1000 || d != 1000 || e != 1000 || h != 1000 || l != 1000 || f != 1000 || ime != 1000)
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
				if (ime != 1000) printf(" IME=%4d", ime);
				printf("\n");
			}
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

	if (access(argv[1], F_OK) != 0)
    {
        printf("unable to access rom, exiting\n");
        return 1;
    }

	Limeboy::DMG gameboy;
	#ifndef USE_SINGLE_STEP_TESTS
		{
			std::ifstream s(argv[1], std::ios::binary);
			std::vector<uint8_t> a((std::istreambuf_iterator<char>(s)),(std::istreambuf_iterator<char>()));
			s.close();
			gameboy.load_binary(0x0000, &a[0], a.size());
		}
		if (access(argv[2], F_OK) == 0)
		{
			std::ifstream s(argv[2], std::ios::binary);
			std::vector<uint8_t> a((std::istreambuf_iterator<char>(s)),(std::istreambuf_iterator<char>()));
			s.close();
			gameboy.load_binary(0x0000, &a[0], std::min(0x100, (int)a.size()));
		}
		else
			gameboy.reset();
	#endif

	#ifdef USE_IMGUI
		SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
		window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 854, 480, SDL_WINDOW_RESIZABLE);
		renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
		framebuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);

		Init_ImGui();
	#else
		SDL screen;
	#endif
	bool has_quit = false;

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
						do { gameboy.step(); } while (gameboy.cpu_cycles > 0);
					}
					// register to numpad
					// chip8.numpad[0x0] = e.key.keysym.sym == SDLK_0 && e.key.state == SDL_PRESSED ? 1 : 0;
					break;
            }
        }

		#ifndef USE_SINGLE_STEP_TESTS
			static bool active = true;
			gameboy.must_log = !active;
			if (active)
			{
				/*const auto t1 = std::chrono::steady_clock::now();*/

				// Run a frame at 60Hz
				gameboy.run_frame();

				// Sleep until next frame polled
				/*const std::chrono::duration<uint_fast32_t, std::nano> t_duration = std::chrono::steady_clock::now() - t1;
				if (t_duration.count() < 16666667) {
					const int wait_ms = 16666667 - t_duration.count();
					std::this_thread::sleep_for(std::chrono::nanoseconds(wait_ms));
				}*/
			}
		#endif

		#ifdef USE_IMGUI
			// Start the Dear ImGui frame
			ImGui_ImplSDLRenderer2_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();

			// Create the ImGui interface
			ImGui::Begin("Status", NULL, ImGuiWindowFlags_NoSavedSettings);
			ImGui::Text("[Registers]");
			ImGui::Text("SP: %04X  PC: %04X", gameboy.cpu.SP, gameboy.cpu.PC);
			ImGui::Text("A:  %02X    B:  %02X", gameboy.cpu.A, gameboy.cpu.B);
			ImGui::Text("C:  %02X    D:  %02X", gameboy.cpu.C, gameboy.cpu.D);
			ImGui::Text("E:  %02X    H:  %02X", gameboy.cpu.E, gameboy.cpu.H);
			ImGui::Text("L:  %02X    F:  %s%s%s%s", gameboy.cpu.L, gameboy.cpu.fZ ? "Z" : "-", gameboy.cpu.fN ? "N" : "-", gameboy.cpu.fH ? "H" : "-", gameboy.cpu.fC ? "C" : "-");
			ImGui::Text("IME: %s  HALT: %s", gameboy.cpu.fIME ? "yes" : "no", gameboy.cpu.fHALT ? "yes" : "no");
			/*ImGui::Text("AF: %04X", gameboy.cpu.get_AF());
			ImGui::Text("BC: %04X", gameboy.cpu.get_BC());
			ImGui::Text("DE: %04X", gameboy.cpu.get_DE());
			ImGui::Text("HL: %04X", gameboy.cpu.get_HL());
			ImGui::Text("SP: %04X", gameboy.cpu.SP);
			ImGui::Text("PC: %04X", gameboy.cpu.PC);*/

			ImGui::Separator();
			#ifdef USE_SINGLE_STEP_TESTS
				if (ImGui::Button("Test")) { Run_Test(gameboy); }
				ImGui::SameLine();
			#else
			ImGui::Checkbox("Running", &active);
			ImGui::SameLine();
			if (active) ImGui::BeginDisabled();
			if (ImGui::Button("Step")) { do { gameboy.step(); } while (gameboy.cpu_cycles > 0); }
			if (active) ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Reset")) { gameboy.reset(); }
			#endif

			ImGui::End();

			static MemoryEditor mem_editor;
			mem_editor.DrawWindow("Memory Editor", gameboy.mmu.memory, 0x10000);

			ImGui::EndFrame();
			ImGui::Render();

			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
			SDL_RenderClear(renderer);
			int w, h;
			SDL_GetWindowSize(window, &w, &h);
			SDL_Rect rect = {w/2-160,h/2-144,320,288};
			SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));
			SDL_RenderCopy(renderer, framebuffer, NULL, &rect);
			ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData());

			SDL_RenderPresent(renderer);
		#else
			screen.update(gameboy.get_video(), 160);
		#endif
	}
	
	#ifdef USE_IMGUI
	Exit_ImGui();
	#endif

	return 0;
}