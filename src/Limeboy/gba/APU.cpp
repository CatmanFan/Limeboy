#include "Limeboy/GBA.hpp"

#define OUTPUT_SAMPLE_RATE 44100
#define OUTPUT_VOLUME 40
#define AGB_CPU_RATE 16777216

#ifdef __3DS__
#else
#include <SDL2/SDL.h>
#endif

#define IO_SOUNDCNT_HL	AGB::bus.IO[0x082]
#define IO_SOUNDCNT_HH	AGB::bus.IO[0x083]

using namespace Limeboy;

static int SDL_audio_device = 0;

void Limeboy::AGB::APU::step()
{
	if (AGB::timers.counter[Ch_DMA[0].timer] == 0xFFFF && AGB::bus.DMA[1].timing_mode == 3 && (AGB::bus.DMA[1].dest_addr == 0x040000A0 || AGB::bus.DMA[1].dest_addr == 0x040000A4))
		AGB::bus.dma_call(1);
	if (AGB::timers.counter[Ch_DMA[1].timer] == 0xFFFF && AGB::bus.DMA[2].timing_mode == 3 && (AGB::bus.DMA[2].dest_addr == 0x040000A0 || AGB::bus.DMA[2].dest_addr == 0x040000A4))
		AGB::bus.dma_call(2);
}

void Limeboy::AGB::APU::reset()
{
	#ifdef __3DS__

		// 3DS Audio Driver (to-do)

	#else

		// Assume SDL2
		if (SDL_audio_device > 0)
			SDL_ClearQueuedAudio(SDL_audio_device);

	#endif
}

Limeboy::AGB::APU::APU()
{
	cycles = 0;

	#ifdef __3DS__

		// 3DS Audio Driver (to-do)

	#else

		// Assume SDL2
		if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0)
		{
			SDL_AudioSpec obtained;
			SDL_AudioSpec desired;
			desired.freq = OUTPUT_SAMPLE_RATE;
			desired.format = AUDIO_S16SYS;
			desired.channels = 2;
			desired.samples = 1024;
			desired.callback = NULL; // no callback = uses SDL_QueueAudio()

			SDL_audio_device = SDL_OpenAudioDevice(NULL, false, &desired, &obtained, 0);
			if (SDL_audio_device > 0)
			{
				SDL_PauseAudioDevice(SDL_audio_device, 0);
			}
		}
		else
			SDL_audio_device = 0;

	#endif
}

Limeboy::AGB::APU::~APU()
{
	#ifdef __3DS__

		// 3DS Audio Driver (to-do)

	#else

		// Assume SDL2
		if (SDL_audio_device > 0)
		{
			SDL_CloseAudioDevice(SDL_audio_device);
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
			SDL_audio_device = 0;
		}

	#endif
}