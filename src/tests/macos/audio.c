#include <CoreAudio/CoreAudio.h>
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include "../../bme/bme_main.h"
#include "../../bme/bme_snd.h"
#include "../../bme/bme_err.h"

int bme_error;
static SDL_atomic_t mixed;

static void mix(Sint32 *output, unsigned frames)
{
  for (unsigned i = 0; i < frames * 2; i++) output[i] = 256 * 100;
  SDL_AtomicAdd(&mixed, (int)frames);
}

int main(int argc, char **argv)
{
  const AudioObjectPropertyAddress address = {
    kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, 0
  };
  AudioDeviceID device = kAudioObjectUnknown;
  UInt32 bytes = sizeof device;
  int dummy = argc > 1;
  (void)argv;

  if (!dummy && (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL,
      &bytes, &device) != noErr || device == kAudioObjectUnknown))
  {
    puts("No default Core Audio output on this runner");
    return 0;
  }
  assert(SDL_Init(SDL_INIT_AUDIO | SDL_INIT_TIMER) == 0);
  snd_setcustommixer(mix);
  for (unsigned frames = 32; frames <= 128; frames *= 2)
  {
    unsigned start;

    snd_buffersamples = frames;
    SDL_AtomicSet(&mixed, 0);
    assert(snd_init(48000, SIXTEENBIT | STEREO, 32, 1, 0) == BME_OK);
    assert(snd_mixrate == 48000 && snd_obtainedsamples);
    if (dummy) assert(snd_obtainedsamples == frames);
    start = SDL_GetTicks();
    while (SDL_AtomicGet(&mixed) < 1024 && SDL_GetTicks() - start < 2000)
      SDL_Delay(5);
    assert(SDL_AtomicGet(&mixed) >= 1024);
    printf("Requested %u samples, obtained %u\n", frames, snd_obtainedsamples);
    snd_uninit();
  }
  SDL_Quit();
  return 0;
}
