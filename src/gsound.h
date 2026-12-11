#ifndef GSOUND_H
#define GSOUND_H

#ifdef GSOUND_C

#ifdef __WIN32__
#include <winioctl.h>
#else
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include "cwsid.h"
#endif

#endif

#define MINMIXRATE 11025
#define MAXMIXRATE 48000
#define MINBUF 5
#define MAXBUF 2000
// Legacy buffer duration when the direct sample setting is disabled.
#define DEFAULTBUF 32
// The defaults before, still in old config files
#define OLDDEFAULTBUF 100
#define PREVDEFAULTBUF 25
#define DEFAULTMIXRATE 48000

#define PALFRAMERATE 50
#define PALCLOCKRATE 985248
#define NTSCFRAMERATE 60
#define NTSCCLOCKRATE 1022727

#define MIXBUFFERSIZE 65536

int sound_init(unsigned b, unsigned mr, unsigned writer, unsigned hardsid, unsigned m, unsigned ntsc, unsigned multiplier, unsigned catweasel, unsigned interpolate, unsigned customclockrate);
void sound_uninit(void);
void sound_suspend(void);
// Keeps the sound from calling the player between the two (the player's
// state changes, see stopsong())
void sound_lockplayer(void);
void sound_unlockplayer(void);
#ifndef GT_PLUGIN
void sound_closeoutput(void);
#endif
void sound_flush(void);
// The standalone program (reSID): the speed multiplier changed while playing
unsigned sound_multiplier(void);
int sound_setmultiplier(unsigned multiplier, unsigned ntsc);

#endif
