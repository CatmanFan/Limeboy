#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <3ds.h>
#include <citro3d.h>
#define AGB_MODE
#define ENABLE_FPS

#include <citro2d.h>
#include <thread>
#include <chrono>

#ifdef AGB_MODE
	#include "Limeboy/GBA.hpp"
#else
	#include "Limeboy/GB.hpp"
#endif

#ifdef ENABLE_FPS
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

	void update(int increment = 1)
	{
		frames = frames + increment;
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
#endif

class EmulatorWindow
{
	C2D_Image img;
	C3D_Tex tex;
	Tex3DS_SubTexture subtex;
	uint16_t width, height;
	uint16_t tWidth, tHeight;
	float scale;

public:
	/*!
	 * @brief Creates a renderer with the specified width and height dimensions.
	 */
	EmulatorWindow(int width, int height)
	{
		this->width = width;
		this->height = height;

		// Image data
		this->img.tex = &this->tex;

		// Texture dimensions must be square powers of two between 64x64 and 1024x1024
		this->tex.width = this->tex.height = 64;
		while (this->tex.width < width && this->tex.width < 1024)
			this->tex.width <<= 1;
		while (this->tex.height < height && this->tex.height < 1024)
			this->tex.height <<= 1;
		if (this->tex.width > 1024)
			this->tex.width = 1024;
		if (this->tex.height > 1024)
			this->tex.height = 1024;

		// Subtexture
		this->img.subtex = &this->subtex;
		this->subtex.width = this->width;
		this->subtex.height = this->height;

		// (U, V) coordinates
		this->subtex.left = 0.0f;
		this->subtex.top = 1.0f;
		this->subtex.right = (float)this->width / (float)this->tex.width;
		this->subtex.bottom = 1.0 - ((float)this->height / (float)this->tex.height);

		// Initialize the texture with a specific format
		C3D_TexInit(&this->tex, this->tex.width, this->tex.height, GPU_RGBA8);
		C3D_TexSetFilter(&this->tex, GPU_LINEAR, GPU_LINEAR);

		this->scale = 240.0f/this->height;
	}

	~EmulatorWindow()
	{
		if (this->tex.data != NULL) {
			C3D_TexDelete(&this->tex);
		}
	}

	void Draw(bool origRes)
	{
		if (origRes)
			C2D_DrawImageAt(this->img, 200 - this->width / 2.0f, 120 - this->height / 2.0f, 0.5f, NULL, 1, 1);
		else
			C2D_DrawImageAt(this->img, 200 - (this->width / 2.0f * this->scale), 120 - (this->height / 2.0f * this->scale), 0.5f, NULL, this->scale, this->scale);
	}

	void Update_U32_RGBA8(uint32_t* display_output)
	{
		if (display_output) {
			// Clear texture data
			memset(this->tex.data, 0, this->tex.width * this->tex.height * sizeof(uint32_t));

			// Process the pixel data to convert it to the correct format and swizzle it
			for (int i = 0; i < this->width; i++) {
				for (int j = 0; j < this->height; j++) {
					// Swizzle magic to convert into a t3x format
					uint32_t dst_ptr_offset = ((((j >> 3) * (this->tex.width >> 3) + (i >> 3)) << 6) +
						((i & 1) | ((j & 1) << 1) | ((i & 2) << 1) |
							((j & 2) << 2) | ((i & 4) << 2) | ((j & 4) << 3)));

					// Store the swizzled pixel in the texture
					((uint32_t*)this->tex.data)[dst_ptr_offset] = display_output[j * this->width + i];
				}
			}
		}
	}
};

#ifdef ENABLE_FPS
static FPS fps;
#endif
static C2D_TextBuf dynamicBuffer;
static C3D_RenderTarget* top;

#ifdef AGB_MODE
	static EmulatorWindow display(240, 160);
	static Limeboy::AGB gba;
#else // DMG/CGB_MODE
	static EmulatorWindow display(160, 144);
	static Limeboy::DMG gameboy;
#endif

static void drawToScreen()
{
	#ifdef ENABLE_FPS
	fps.update(1);
	C2D_TextBufClear(dynamicBuffer);
	C2D_Text dynamicText;
	char buffer[64];
	snprintf(buffer, sizeof(buffer), "FPS: %.1f", fps.get());
	C2D_TextParse(&dynamicText, dynamicBuffer, buffer);
	C2D_TextOptimize(&dynamicText);
	#endif

	// C3D_FRAME_NONBLOCK = runs unthrottled
	// C3D_FRAME_SYNCDRAW = syncs to nearest 10 FPS multiple ?
	C3D_FrameBegin(C3D_FRAME_NONBLOCK);
	C2D_TargetClear(top, C2D_Color32(0x00, 0x00, 0x00, 0xFF));
	C2D_SceneBegin(top);

	#ifdef AGB_MODE
		display.Update_U32_RGBA8(gba.get_video());
	#else // DMG/CGB_MODE
		display.Update_U32_RGBA8(gameboy.get_video());
	#endif
	display.Draw(false);

	#ifdef ENABLE_FPS
	C2D_DrawText(&dynamicText, C2D_WithColor, 5, 6, 0.5f, 0.45f, 0.45f, C2D_Color32(0x00, 0x00, 0x00, 0x80));
	C2D_DrawText(&dynamicText, C2D_WithColor, 5, 5, 0.5f, 0.45f, 0.45f, C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF));
	#endif

	C3D_FrameEnd(0);
}

int main(int argc, char* argv[])
{
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();
	consoleInit(GFX_BOTTOM, NULL);

	osSetSpeedupEnable(true); // Enable full clock speed on N3DS
	top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);

	#ifdef AGB_MODE

		gba.must_log = false;

		if (access("sdmc:/3ds/Limeboy/gba/rom.gba", F_OK) == 0)
			gba.load_file(0x08000000, "sdmc:/3ds/Limeboy/gba/rom.gba");

		if (access("sdmc:/3ds/Limeboy/gba/bios.bin", F_OK) == 0)
			gba.load_file(0x00000000, "sdmc:/3ds/Limeboy/gba/bios.bin");

	#else // DMG/CGB_MODE

		gameboy.must_log = false;

		if (access("sdmc:/3ds/Limeboy/gb/rom.gb", F_OK) == 0)
			gameboy.load_file(0x0000, "sdmc:/3ds/Limeboy/gb/rom.gb", false);

		if (access("sdmc:/3ds/Limeboy/gb/bootrom.gb", F_OK) == 0)
			gameboy.load_file(0x0000, "sdmc:/3ds/Limeboy/gb/bootrom.gb", true);
		else
			gameboy.reset();

	#endif

	dynamicBuffer = C2D_TextBufNew(4096);

	while (aptMainLoop())
	{
		hidScanInput();

		u32 kDown = hidKeysDown();
		u32 kHeld = hidKeysHeld();

		if (kDown & KEY_ZR)
			break; // break in order to return to hbmenu

		#ifdef AGB_MODE

			if (kDown & KEY_ZL) gba.draw_frame = !gba.draw_frame;
			if (kDown & KEY_Y) gba.reset();

			gba.pad.a = kHeld & KEY_A;
			gba.pad.b = kHeld & KEY_B;
			gba.pad.select = kHeld & KEY_SELECT;
			gba.pad.start = kHeld & KEY_START;
			gba.pad.right = kHeld & KEY_RIGHT;
			gba.pad.left = kHeld & KEY_LEFT;
			gba.pad.up = kHeld & KEY_UP;
			gba.pad.down = kHeld & KEY_DOWN;
			gba.pad.l = kHeld & KEY_L;
			gba.pad.r = kHeld & KEY_R;
			gba.run_frame();
			// gba.draw_frame = !gba.draw_frame;

		#else // DMG/CGB_MODE

			if (kDown & KEY_ZL) gameboy.reset();

			gameboy.b_a			= kHeld & KEY_A;
			gameboy.b_b			= kHeld & KEY_B;
			gameboy.b_start		= kHeld & KEY_START;
			gameboy.b_select	= kHeld & KEY_SELECT;
			gameboy.b_up		= kHeld & KEY_UP;
			gameboy.b_down		= kHeld & KEY_DOWN;
			gameboy.b_left		= kHeld & KEY_LEFT;
			gameboy.b_right		= kHeld & KEY_RIGHT;
			gameboy.run_frame();

		#endif

		drawToScreen();
	}

	// Deinit libs
	// romfsExit();

	C2D_Fini();

	C3D_Fini();

	gfxExit();

	return 0;
}