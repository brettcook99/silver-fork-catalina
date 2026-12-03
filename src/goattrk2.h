#ifndef GOATTRK2_H
#define GOATTRK2_H

#define PROGRAMNAME "$VER: GoatTracker Ultimate v2.82"
// The credit line of About GoatTracker Ultimate
#define ABOUTTEXT "An Ultimate rework by Scott Lee & Brett Cook"

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <math.h>
#include "bme.h"

#include "gcommon.h"
#include "gconsole.h"
#include "gsound.h"
#include "gsid.h"
#include "gundo.h"
#include "gsong.h"
#include "gplay.h"
#include "gdisplay.h"
#include "greloc.h"
#include "gfile.h"
#include "gpattern.h"
#include "gorder.h"
#include "ginstr.h"
#include "gtable.h"
#include "gmidi.h"
#include "gmidifile.h"
#include "gmacmenu.h"
#include "gcommand.h"
#include "gfileio.h"
#include "gretro.h"

#define EDIT_PATTERN 0
#define EDIT_ORDERLIST 1
#define EDIT_INSTRUMENT 2
#define EDIT_TABLES 3
#define EDIT_NAMES 4

#define KEY_TRACKER 0
#define KEY_DMC 1
#define KEY_JANKO 2

// The retro main screen shows the pattern rows from text row PATTROWY on,
// under the effects panel's value (gretro.c)
#define PATTROWY 6
#define VISIBLEPATTROWS 28
#define VISIBLEORDERLIST 12
#define VISIBLETABLEROWS 15
#define VISIBLEFILES 24

#define PGUPDNREPEAT 8
#define WHEELSCROLLROWS 1
// STEPS: at most this many rows are skipped after a note is entered
#define MAX_EDITSTEP 16

#ifndef GOATTRK2_C
extern int menu;
//extern int editorInfo.editmode;
extern int recordmode;
extern int midiinputsel;
extern int midichord;
extern int midichncount[MAX_CHN];
extern int midichordchn;
extern int midichordrow;
extern int midichordfirst;
extern int midichordmask;
extern int midinoterouted;
extern int midinoteplayed;
extern int midirecord;
void recordpassundo(int top, int newpass);
extern int midirecpatt;
extern int midirecrow;
extern int midirectrans;
extern int editstep;
extern int resomode;
extern int followplay;
extern int followmode;
extern int hexnybble;
extern int stepsize;
extern int autoadvance;
extern int defaultpatternlength;
extern int cursorflash;
extern int cursorcolortable[];
extern int exitprogram;
//extern int eacolumn;
extern int eamode;
extern unsigned keypreset;
extern unsigned playerversion;
extern int fileformat;
extern int zeropageadr;
extern int playeradr;
//extern unsigned sidmodel;
//extern unsigned multiplier;
//extern unsigned adparam;
//extern unsigned ntsc;
extern unsigned patterndispmode;
extern unsigned sidaddress;
//extern unsigned finevibrato;
//extern unsigned optimizepulse;
//extern unsigned optimizerealtime;
//extern unsigned usefinevib;
extern unsigned b;
extern unsigned mr;
extern unsigned audiobuffer;
extern char audiodevice[MAX_PATHNAME];
extern unsigned writer;
extern unsigned hardsid;
extern unsigned catweasel;
extern unsigned interpolate;
extern unsigned hardsidbufinteractive;
extern unsigned hardsidbufplayback;
extern float basepitch;
extern char configbuf[MAX_PATHNAME];
extern char loadedsongfilename[MAX_FILENAME];
extern char songfilename[MAX_FILENAME];
extern char songfilter[MAX_FILENAME];
extern char songpath[MAX_PATHNAME];
extern char instrfilename[MAX_FILENAME];
extern char browserfolder[MAX_PATHNAME];
extern char sidbrowserfolder[MAX_PATHNAME];
extern char instrfilter[MAX_FILENAME];
extern char instrpath[MAX_PATHNAME];
extern char packedpath[MAX_PATHNAME];
extern char importpath[MAX_PATHNAME];
extern char importmidipath[MAX_PATHNAME];
extern char importpatchpath[MAX_PATHNAME];
extern char exportmidipath[MAX_PATHNAME];
extern char exportpatchpath[MAX_PATHNAME];
extern char *programname;
extern char *notename[];
extern char textbuffer[MAX_PATHNAME];
extern unsigned char hexkeytbl[16];
extern unsigned char datafile[];
#endif

// Preferences (standalone): opens the audio output again with the device
// (audiodevice), mixing rate (mr) and buffer length (audiobuffer samples, 0 =
// b milliseconds) set now. If that fails, the system's default output is
// opened instead and 0 returned
int reopenaudio(void);
void getparam(FILE *handle, unsigned *value);
void getfloatparam(FILE *handle, float *value);
void getstringparam(FILE *handle, char *value);
void getpathparam(FILE *handle, char *value);
void waitkey(void);
void waitkeymouse(void);
void waitkeynoupdate(void);
void waitkeymousenoupdate(void);
void converthex(void);
void docommand(void);
void generalcommands(void);
void midicommands(void);
void setmidichord(int channels);
void setmidiinput(int input);
void setmidiinputcount(int channels);
int midiinputcount(void);
int midigroupof(int channel);
int midigroupvoices(int channel, int *voices);
void seteditstep(int steps);
void setresomode(int k);
void orderlistaddrow(void);
void orderlistremoverow(void);
int resonext(int k, int d, int round);
void resorestored(void);
int menucommands(void);
int numpadcommands(void);
void load(void);
void save(void);
void runcommand(int cmd, const char *path);
void clearsongparts(int optimize, int cs, int cp, int ci, int ct, int cn, int patternlength);
void sethradsr(unsigned value);
void do_sound_init(void);
void toggle_interpolation_mode(void);
void prevmultiplier(void);
void nextmultiplier(void);
void multipliersync(void);
// Writes the MIDI devices chosen in Preferences to their own file at once
// (standalone program)
void savemididevices(void);
int songreso(void);
// The classic online help screen (ghelp.c), used by the retro interface
void onlinehelp(int standalone, int context);
void calculatefreqtable(void);
void setbasepitch(float pitch);
void setspecialnotenames(void);
void readscalatuningfile(void);

#endif
