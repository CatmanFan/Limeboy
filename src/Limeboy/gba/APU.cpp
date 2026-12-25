#include "Limeboy/GBA.hpp"

#define OUTPUT_SAMPLE_RATE 44100
#define OUTPUT_VOLUME 40
#define AGB_CPU_RATE 16777216

#if defined(LIMEBOY_3DS__)
#elif defined(LIMEBOY_SDL2__)
#include <SDL2/SDL.h>
#endif

#define IO_SOUNDCNT_HL	AGB::bus.IO[0x082]
#define IO_SOUNDCNT_HH	AGB::bus.IO[0x083]

static int SDL_audio_device = 0;

void Limeboy::AGB::APU::step()
{
	cycles++;
	if (cycles >= AGB_CPU_RATE / OUTPUT_SAMPLE_RATE)
	{
		cycles = 0;

		int pcm_a = (int8_t)AGB::bus.IO[0xA0];
		int pcm_b = (int8_t)AGB::bus.IO[0xA4];

		pcm_a <<= 2;
		pcm_a = pcm_a < -0x200 ? -0x200 : pcm_a > 0x1FF ? 0x1FF : pcm_a;

		// int pcm_mixed = (pcm_a << (1 + Ch_DMA[0].doubleVolume)) + (pcm_b << (1 + Ch_DMA[1].doubleVolume));
		int16_t pcm_out = pcm_a;

		if (pcm_out != 0)
		{
			// printf("pcm_out: %d\n", pcm_out);
			samples[sample_count] = samples[sample_count+1] = pcm_out * 10;
			sample_count += 2;
		}

		#if defined(LIMEBOY_3DS__)

			// 3DS Audio Driver (to-do)

		#elif defined(LIMEBOY_SDL2__)

			if (sample_count >= 512)
			{
				// SDL_QueueAudio(SDL_audio_device, &samples[0], 512 * sizeof(int16_t));
				sample_count = 0;
			}

		#endif
	}
}

void Limeboy::AGB::APU::reset()
{
	#if defined(LIMEBOY_3DS__)

		// 3DS Audio Driver (to-do)

	#elif defined(LIMEBOY_SDL2__)

		if (SDL_audio_device > 0)
			SDL_ClearQueuedAudio(SDL_audio_device);

	#endif
}

Limeboy::AGB::APU::APU()
{
	cycles = 0;

	#if defined(LIMEBOY_3DS__)

		// 3DS Audio Driver (to-do)

	#elif defined(LIMEBOY_SDL2__)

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
	#if defined(LIMEBOY_3DS__)

		// 3DS Audio Driver (to-do)

	#elif defined(LIMEBOY_SDL2__)

		if (SDL_audio_device > 0)
		{
			SDL_CloseAudioDevice(SDL_audio_device);
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
			SDL_audio_device = 0;
		}

	#endif
}