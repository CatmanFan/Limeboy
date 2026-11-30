#include "Limeboy/GB.hpp"

// Hardware Registers
#define AUDVOL		DMG::mmu.memory[0xFF24]
#define AUDTERM		DMG::mmu.memory[0xFF25]
#define AUDENA		DMG::mmu.memory[0xFF26]

#define OUTPUT_SAMPLE_RATE 44100
#define OUTPUT_VOLUME 250
#define DMG_CPU_RATE 4194304

#ifdef __3DS__
#else
#include <SDL2/SDL.h>
#endif

using namespace Limeboy;

static int SDL_audio_device = 0;

void Limeboy::DMG::APU::step()
{
	if (!(AUDENA & 0x80))
		return;

	for (int i = 0; i < 2; i++)
	{
		const uint8_t bit = i == 1 ? 0x02 : 0x01;

		/*if ((DMG::mmu.memory[i == 1 ? 0xFF17 : 0xFF12] & 0xF8) == 0 || CH_Sq[i].volume <= 0 || CH_Sq[i].length_timer >= 64)
			AUDENA &= ~bit;
		else*/ if (/*(AUDENA & bit) &&*/ CH_Sq[i].freq)
		{
			CH_Sq[i].cycles++;
			if ((CH_Sq[i].cycles & 0x3FFF) == 0)
				CH_Sq[i].length_timer++;

			CH_Sq[i].volume_sweepCycles++;
			if (CH_Sq[i].volume_sweepCycles >= CH_Sq[i].volume_sweepRate)
			{
				CH_Sq[i].volume_sweepCycles = 0;
				CH_Sq[i].volume = CH_Sq[i].volume_increasingEnv ? std::min(CH_Sq[i].volume+1, 16) : std::max(CH_Sq[i].volume-1, 0);
			}

			if (CH_Sq[i].cycles >= DMG_CPU_RATE / (CH_Sq[i].freq*8))
			{
				CH_Sq[i].cycles = 0;
				CH_Sq[i].duty_steps = (CH_Sq[i].duty_steps + 1) & 7;
			}
		}
	}

	// i.e. if sample rate is 44100 Hz, it will take approximately 95 CPU ticks to gather samples.
	// With a sample size of 1024 (512 per channel) queued audio can be polled 43 times per second.
	if (cycles++ >= DMG_CPU_RATE / OUTPUT_SAMPLE_RATE)
	{
		cycles = 0;
		int16_t ch1_sample = duty_step_patterns[CH_Sq[0].duty_step_type][CH_Sq[0].duty_steps] ? CH_Sq[0].volume : -(CH_Sq[0].volume);
		int16_t ch2_sample = duty_step_patterns[CH_Sq[1].duty_step_type][CH_Sq[1].duty_steps] ? CH_Sq[1].volume : -(CH_Sq[1].volume);

		samples[sample_count+1] = samples[sample_count] = 0;

		if (AUDTERM & 0x10) samples[sample_count] += ch1_sample;
		if (AUDTERM & 0x20) samples[sample_count] += ch2_sample;
		if (AUDTERM & 0x01) samples[sample_count+1] += ch1_sample;
		if (AUDTERM & 0x02) samples[sample_count+1] += ch2_sample;
		samples[sample_count] = std::max(-32768, std::min(32767, samples[sample_count] * OUTPUT_VOLUME));
		samples[sample_count+1] = std::max(-32768, std::min(32767, samples[sample_count+1] * OUTPUT_VOLUME));

		if (samples[sample_count] || samples[sample_count+1])
			sample_count+=2;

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

Limeboy::DMG::APU::APU()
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
			desired.samples = 512;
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

Limeboy::DMG::APU::~APU()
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