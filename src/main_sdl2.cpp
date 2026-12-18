#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <filesystem>
#include <vector>
#include <thread>

#include <SDL2/SDL.h>
#include "Limeboy/Limeboy.hpp"

// #define USE_IMGUI
#define AGB_MODE

#include <chrono>
class FPSLimiter {
  private:
	static constexpr int64_t frameTime = 16666666;

  public:
    explicit FPSLimiter() { reset(); }
	bool active;

    void run() {
        m_sleepTime = (m_frameTime - m_frameTimeDebt) - (std::chrono::high_resolution_clock::now().time_since_epoch().count() - m_startTime);
        if (m_sleepTime > 0) {
            std::this_thread::sleep_for(std::chrono::nanoseconds(m_sleepTime));
        }
        m_frameTimeDebt = (std::chrono::high_resolution_clock::now().time_since_epoch().count() - m_startTime) - (m_frameTime - m_frameTimeDebt);
        m_startTime = std::chrono::high_resolution_clock::now().time_since_epoch().count();
		active = true;
    }

    void reset() {
        m_frameTime     = frameTime;
        m_startTime     = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        m_sleepTime     = 0;
        m_frameTimeDebt = 0;
		active = false;
    }

  private:
    int64_t m_frameTime;
    int64_t m_startTime;
    int64_t m_sleepTime;
    int64_t m_frameTimeDebt;
};
static FPSLimiter fpsLimiter;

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

		int64_t m_elapsedTime = 0;
		int64_t m_startTime = 0;
		size_t m_frames = 0;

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

			m_frames++;
			m_elapsedTime = std::chrono::high_resolution_clock::now().time_since_epoch().count() - m_startTime;
			if (m_elapsedTime >= 1000000000)
			{
				char title[64];
				sprintf(title, "Limeboy (%lld FPS)", m_frames);
				SDL_SetWindowTitle(this->window, title);

				m_startTime = std::chrono::high_resolution_clock::now().time_since_epoch().count();
				m_elapsedTime = 0;
				m_frames = 0;
			}
		}

		SDL()
		{
			if (SDL_Init(SDL_INIT_VIDEO) == 0) {
				SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
				SDL_SetHint(SDL_HINT_RENDER_VSYNC, "0");
				// SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");

			#ifdef AGB_MODE
				this->window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 480, 320, SDL_WINDOW_RESIZABLE);
			#else // DMG/CGB_MODE
				this->window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 320, 288, SDL_WINDOW_RESIZABLE);
			#endif
				this->renderer = SDL_CreateRenderer(this->window, -1, SDL_RENDERER_ACCELERATED | /*SDL_RENDERER_PRESENTVSYNC |*/ SDL_RENDERER_TARGETTEXTURE);
			#ifdef AGB_MODE
				this->texture = SDL_CreateTexture(this->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 240, 160);
			#else // DMG/CGB_MODE
				this->texture = SDL_CreateTexture(this->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);
			#endif
				SDL_SetTextureScaleMode(this->texture, SDL_ScaleModeNearest);

				// SDL_SetRenderDrawBlendMode(this->renderer, SDL_BLENDMODE_BLEND);
				m_startTime = std::chrono::high_resolution_clock::now().time_since_epoch().count();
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

		std::error_code ec;
		if (access(argv[1], F_OK) == 0 && std::filesystem::is_regular_file(argv[1], ec))
			gameboy.load_file(0x0000, argv[1], false);

		if (access(argv[2], F_OK) == 0)
			gameboy.load_file(0x0000, argv[2], true);
		else
			gameboy.reset();

	#endif

	#ifdef USE_IMGUI
		SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
		window = SDL_CreateWindow("Limeboy", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 810, 400, SDL_WINDOW_RESIZABLE);
		renderer = SDL_CreateRenderer(window, -1, /*SDL_RENDERER_PRESENTVSYNC |*/ SDL_RENDERER_ACCELERATED);
		Init_ImGui();

		#ifdef AGB_MODE
			framebuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 240, 160);
		#else // DMG/CGB_MODE
			framebuffer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);
		#endif
		// SDL_SetTextureScaleMode(framebuffer, SDL_ScaleModeBest);
		SDL_SetTextureScaleMode(framebuffer, SDL_ScaleModeNearest);
	#else
		SDL screen;
	#endif

	// Main loop
	bool active = true; // Determines whether the emulator is running
	bool throttled = true;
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
					#ifdef AGB_MODE

						while (1) { if (gba.cpu.cycles == 0) { gba.step(); break; } else { gba.step(); } }

						#ifdef USE_IMGUI
						SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));
						#endif

					#else // DMG/CGB_MODE

						do { gameboy.step(); } while (/*gameboy.cpu.ops.size() != 0 ||*/ gameboy.cpu.cycles != 0);

						#ifdef USE_IMGUI
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));
						#endif

					#endif
					}
					else
					{
					#ifdef AGB_MODE
						if (e.key.keysym.sym == SDLK_x)			gba.pad.a = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_c)			gba.pad.b = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_SPACE)		gba.pad.select = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_RETURN)	gba.pad.start = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_RIGHT)		gba.pad.right = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_LEFT)		gba.pad.left = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_UP)		gba.pad.up = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_DOWN)		gba.pad.down = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_d)			gba.pad.r = e.key.state == SDL_PRESSED;
						if (e.key.keysym.sym == SDLK_s)			gba.pad.l = e.key.state == SDL_PRESSED;
					#else // DMG/CGB_MODE
						if (e.key.keysym.sym == SDLK_x)			gameboy.b_a = e.key.keysym.sym == SDLK_x;
						if (e.key.keysym.sym == SDLK_c)			gameboy.b_b = e.key.keysym.sym == SDLK_c;
						if (e.key.keysym.sym == SDLK_RETURN)	gameboy.b_start = e.key.keysym.sym == SDLK_RETURN;
						if (e.key.keysym.sym == SDLK_SPACE)		gameboy.b_select = e.key.keysym.sym == SDLK_SPACE;
						if (e.key.keysym.sym == SDLK_UP)		gameboy.b_up = e.key.keysym.sym == SDLK_UP;
						if (e.key.keysym.sym == SDLK_DOWN)		gameboy.b_down = e.key.keysym.sym == SDLK_DOWN;
						if (e.key.keysym.sym == SDLK_LEFT)		gameboy.b_left = e.key.keysym.sym == SDLK_LEFT;
						if (e.key.keysym.sym == SDLK_RIGHT)		gameboy.b_right = e.key.keysym.sym == SDLK_RIGHT;
					#endif
					#ifndef USE_IMGUI
						#ifdef AGB_MODE
							if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_r) gba.reset();
						#else // DMG/CGB_MODE
							if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_r) gameboy.reset();
						#endif
						if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_t) throttled = !throttled;
					#endif
					}
					break;
            }
        }

		#ifdef AGB_MODE
			static int frames_left = 0;
			gba.must_log = !active;
			if (active)
			{
				gba.run_frame();

				#ifdef USE_IMGUI
				SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));
				#endif

				// Sleep until next frame polled
				if (throttled)
					fpsLimiter.run();
				else if (fpsLimiter.active)
					fpsLimiter.reset();
			}
		#else // DMG/CGB_MODE
			gameboy.must_log = !active;
			if (active)
			{
				gameboy.run_frame();

				#ifdef USE_IMGUI
				SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));
				#endif

				// Sleep until next frame polled (59.73 Hz)
				if (throttled)
					fpsLimiter.run();
				else if (fpsLimiter.active)
					fpsLimiter.reset();
			}
		#endif

		#ifdef USE_IMGUI
			// Start the Dear ImGui frame
			ImGui_ImplSDLRenderer2_NewFrame();
			ImGui_ImplSDL2_NewFrame();
			ImGui::NewFrame();

			// Create the ImGui interface
			ImGui::SetNextWindowPos(ImVec2(520,11));
			ImGui::Begin(string_core.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize);
				#ifdef AGB_MODE
					ImGui::Text("R0:   %08X   R1:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R0), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R1));
					ImGui::Text("R2:   %08X   R3:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R2), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R3));
					ImGui::Text("R4:   %08X   R5:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R4), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R5));
					ImGui::Text("R6:   %08X   R7:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R6), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R7));
					ImGui::Text("R8:   %08X   R9:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R8), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R9));
					ImGui::Text("R10:  %08X   R11:  %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R10), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R11));
					ImGui::Text("R12:  %08X   SP:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R12), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R13));
					ImGui::Text("LR:   %08X   PC:   %08X", gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R14), gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::R15));
					switch (gba.cpu.CPSR & Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::SystemMode)
					{
						default:
							ImGui::Text("CPSR: %08X   SPSR: -", gba.cpu.CPSR);
							ImGui::Text("??? mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::UserMode:
							ImGui::Text("CPSR: %08X   SPSR: -", gba.cpu.CPSR);
							ImGui::Text("User mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::FIQMode:
							ImGui::Text("CPSR: %08X   SPSR: %08X", gba.cpu.CPSR, gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::SPSR));
							ImGui::Text("FIQ mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::IRQMode:
							ImGui::Text("CPSR: %08X   SPSR: %08X", gba.cpu.CPSR, gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::SPSR));
							ImGui::Text("IRQ mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::SupervisorMode:
							ImGui::Text("CPSR: %08X   SPSR: %08X", gba.cpu.CPSR, gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::SPSR));
							ImGui::Text("Supervisor mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::AbortMode:
							ImGui::Text("CPSR: %08X   SPSR: %08X", gba.cpu.CPSR, gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::SPSR));
							ImGui::Text("Abort mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::UndefinedMode:
							ImGui::Text("CPSR: %08X   SPSR: %08X", gba.cpu.CPSR, gba.cpu.register_read(Limeboy::AGB::ARM7TDMI::SPSR));
							ImGui::Text("Undefined mode");
							break;
						case Limeboy::AGB::ARM7TDMI::A7TDMI_CpsrFlags::SystemMode:
							ImGui::Text("CPSR: %08X   SPSR: -", gba.cpu.CPSR);
							ImGui::Text("System mode");
							break;
					}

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
					ImGui::Text("2xCPU: %s", gameboy.CGB.doubleSpeed ? "X" : " ");

					ImGui::Separator();
				#endif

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

						do { gameboy.step(); } while (/*gameboy.cpu.ops.size() != 0 ||*/ gameboy.cpu.cycles != 0);
						SDL_UpdateTexture(framebuffer, NULL, gameboy.get_video(), 160*sizeof(uint32_t));

					#endif
				}
				ImGui::SameLine();
				if (ImGui::Button("Step frame"))
				{
					#ifdef AGB_MODE

						gba.must_log = false;
						gba.run_frame();
						gba.must_log = !active;
						SDL_UpdateTexture(framebuffer, NULL, gba.get_video(), 240*sizeof(uint32_t));

					#else // DMG/CGB_MODE

						gameboy.must_log = false;
						gameboy.run_frame();
						gameboy.must_log = !active;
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
			ImGui::End();

			/*static MemoryEditor mem_editor;
			// mem_editor.DrawWindow("Memory Editor (IWRAM)", gba.bus.IWRAM, 0x8000);
			// mem_editor.DrawWindow("Memory Editor (EWRAM)", gba.bus.EWRAM, 0x40000);
			// mem_editor.DrawWindow("Memory Editor (VRAM)", gba.bus.VRAM, 0x18000);
			mem_editor.DrawWindow("Memory Editor (IO)", gba.bus.IO, 0x3FE);*/

			// static MemoryEditor mem_editor;
			// mem_editor.DrawWindow("Memory Editor", gameboy.mmu.memory, 0x10000);

			ImGui::SetNextWindowPos(ImVec2(13,11));
			ImGui::Begin("PPU", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize);
			#ifdef AGB_MODE
				ImGui::Image((ImTextureID)(intptr_t)framebuffer, ImVec2(480, 320));
			#else // DMG/CGB_MODE
				ImGui::Image((ImTextureID)(intptr_t)framebuffer, ImVec2(320, 288));
			#endif
			ImGui::Separator();
			ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
			ImGui::End();

			ImGui::EndFrame();
			ImGui::Render();

			SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
			SDL_RenderClear(renderer);
			ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData());

			SDL_RenderPresent(renderer);
		#elif defined(AGB_MODE)
			screen.update(gba.get_video(), 240*sizeof(uint32_t));
		#else // DMG/CGB_MODE
			screen.update(gameboy.get_video(), 160*sizeof(uint32_t));
		#endif
	}

	#ifdef USE_IMGUI
	Exit_ImGui();
	#endif

	return 0;
}