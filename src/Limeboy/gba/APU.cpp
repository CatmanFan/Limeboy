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

	if (cycles++ >= AGB_CPU_RATE / OUTPUT_SAMPLE_RATE)
	{
		cycles = 0;

		if (PCM[0].size() > 0)
		{
			samples[sample_count] = samples[sample_count+1] = PCM[0][0];
			if (samples[sample_count] || samples[sample_count+1])
				sample_count+=2;

			PCM[0].clear();
		}

		#ifdef __3DS__
			// 3DS Audio Driver (to-do)
		#else
			// Assume SDL2
			if (sample_count >= 512)
			{
				SDL_QueueAudio(SDL_audio_device, &samples[0], 512 * sizeof(int16_t));
				sample_count = 0;
			}
		#endif
	}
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