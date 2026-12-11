//
// GOATTRACKER v2.82
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
//

#define GOATTRK2_C

#ifdef __WIN32__
#include <windows.h>
#endif

#include "goattrk2.h"
#include "bme.h"
#include "gui/gui.h"
#include "gmacfile.h"
#include "gmidiexport.h"
#include "gfermatax.h"
#include "gpatch.h"
#include "gswm.h"
#include "gmod.h"
#ifdef GT_PLUGIN
#include "plugin/gtplugin.h"
#endif

static void mainloopframe(void);
static void retromainloop(void);
static int chooseinterface(void);
static void presskey(int newrawkey, int newkey, int shift);
static void startplay(int mode);
static void midichordassign(void);
static void resosync(void);

int menu = 0;
//int editorInfo.editmode = EDIT_PATTERN;
// Edit mode (notes are entered) or jam mode (0: notes are only played). The
// program starts in jam mode
int recordmode = 0;

// MIDI input (MIDI INPUT at the bottom of the screen), midiinputsel:
// - 0 = MIDI CURSOR: the notes of every MIDI channel go to the cursor's
//   channel, or with 2-3 PATTERNS (midichord) to that many channels from
//   the cursor's on (after channel 3 comes channel 1)
// - 1-3 = MIDI INPUT 1-3: MIDI channels 1, 2 and 3 go to channels (tracks)
//   1, 2 and 3, each with its own 1-3 PATTERNS (midichncount): with 2-3 to
//   its own channel and the next ones (or the ones before, at the right
//   edge: MIDI channel 3 on 2 patterns plays channels 3 and 2). All three
//   work at once; the setting chosen only picks which one the screen shows
//   and changes. Other MIDI channels go to the cursor as with MIDI CURSOR
// On 2-3 channels the notes are shared out so that they can ring on
// together:
// - a note played on its own goes to the next of these channels in turn
//   (ping-pong), on the cursor's row, and the cursor moves down
// - keys struck together (a chord) go to the next channels too, all on the
//   row of the first one; keys beyond the last channel are left out
// The turn starts again at the first channel when the cursor has been
// moved. MIDI CURSOR on 1 pattern is the usual input: every note goes to the
// cursor's channel. Both the plugin and the standalone program start with
// MIDI CURSOR (Scott's list: the first choice; the plugin had MIDI INPUT 1)
int midiinputsel = 0;
int midichord = 1;
int midichncount[MAX_CHN] = {1, 1, 1};
// STEPS (0-16): rows skipped after a note is entered, so that the cursor
// moves down 1 + editstep rows
int editstep = 0;
// RESO: the rows per beat times 1 (off), 2, 4, 8 or 16 (3: songs made with X3), see setresomode()
int resomode = 1;
// Where the current MIDI note-on goes (set by midichordassign()): the
// channel (-1 = left out), the row, whether it starts a new row (the
// cursor moves down after it) and the channels of the chord's earlier notes
// (bit per channel)
int midichordchn = 0;
int midichordrow = 0;
int midichordfirst = 1;
int midichordmask = 0;
// Nonzero while the MIDI note goes to the voice of its MIDI channel
// (plugin: channels 1-3 to voices 1-3, see DAW SYNC)
int midinoterouted = 0;
// Nonzero when the MIDI note has been played already, as it came (see
// midinotehook()): the editor only enters it
int midinoteplayed = 0;
// Nonzero when the MIDI note is recorded on the row it sounded in, while
// following the playback (see patternrecording()): the pattern, row and
// the transpose it plays with there
int midirecord = 0;
int midirecpatt = 0;
int midirecrow = 0;
int midirectrans = 0;
static int midinotehook(int type, int channel, int midinote, unsigned time);
int followplay = 0;
int followmode = 1;
int hexnybble = -1;
int stepsize = 4;
int autoadvance = 0;
int defaultpatternlength = 64;
int cursorflash = 0;
int cursorcolortable[] = { 1,2,7,2 };
int exitprogram = 0;
//int eacolumn = 0;
int eamode = 0;

unsigned keypreset = KEY_TRACKER;
unsigned playerversion = 0;
int fileformat = FORMAT_SID;
int zeropageadr = 0xfc;
int playeradr = 0x1000;
//unsigned editorInfo.sidmodel = 0;
//unsigned multiplier = 1;
//unsigned adparam = 0x0f00;
//unsigned ntsc = 0;
unsigned patterndispmode = 0;
unsigned sidaddress = 0xd400;
//unsigned finevibrato = 1;
//unsigned optimizepulse = 1;
//unsigned optimizerealtime = 1;
unsigned customclockrate = 0;
//unsigned usefinevib = 0;
unsigned b = DEFAULTBUF;
unsigned mr = DEFAULTMIXRATE;
// The audio output chosen in the preferences: the buffer length in samples
// (0 = b milliseconds) and the device's name ("" = the system's default)
unsigned audiobuffer = 32;
char audiodevice[MAX_PATHNAME] = "";
unsigned writer = 0;
unsigned hardsid = 0;
unsigned catweasel = 0;
unsigned interpolate = 0;
unsigned residdelay = 0;
unsigned hardsidbufinteractive = 20;
unsigned hardsidbufplayback = 400;
unsigned uimode = UI_RETRO;  // Interface in use: modern or retro
static int uiarg = -1;       // -u on the command line (-1 = not given)
float basepitch = 434.03f;
float equaldivisionsperoctave = 12.0f;
int tuningcount = 0;
double tuning[96];
static unsigned char defaultfreqtbllo[96], defaultfreqtblhi[96];
extern unsigned bigwindow;

char configbuf[MAX_PATHNAME];
char loadedsongfilename[MAX_FILENAME];
char songfilename[MAX_FILENAME];
char songfilter[MAX_FILENAME];
char songpath[MAX_PATHNAME];
char instrfilename[MAX_FILENAME];
char instrfilter[MAX_FILENAME];
char instrpath[MAX_PATHNAME];
// Folder shown by the SID designer's instrument browser ("" = not chosen)
char browserfolder[MAX_PATHNAME];
char sidbrowserfolder[MAX_PATHNAME];
char packedpath[MAX_PATHNAME];
char importpath[MAX_PATHNAME];
// The folders of the other kinds of imports and exports (gt_folder())
char importmidipath[MAX_PATHNAME];
char importpatchpath[MAX_PATHNAME];
char exportmidipath[MAX_PATHNAME];
char exportpatchpath[MAX_PATHNAME];
// The folders read from the config file (see gt_folder())
static char configfolder[FOLDER_KINDS][MAX_PATHNAME];

extern char *notename[];
char *programname = PROGRAMNAME;
// For the macOS About panel (gmacmenu.m)
const char abouttext[] = ABOUTTEXT;
char specialnotenames[186];
char scalatuningfilepath[MAX_PATHNAME];
char tuningname[64];

char textbuffer[MAX_PATHNAME];

unsigned char hexkeytbl[] = { '0', '1', '2', '3', '4', '5', '6', '7',
  '8', '9', 'a', 'b', 'c', 'd', 'e', 'f' };

extern unsigned char datafile[];

char* usage[] = {
	"Usage: goattrk2 [songname] [options]",
	"Options:",
	"-Axx Set ADSR parameter for hardrestart in hex. DEFAULT=0F00",
	"-Bxx Set sound buffer length in milliseconds DEFAULT=15",
	"-Cxx Use CatWeasel MK3 PCI SID (0 = off, 1 = on)",
	"-Dxx Pattern row display (0 = decimal, 1 = hex, 2 = decimal w/dots, 3 = hex w/dots)",
	"-Exx Set emulated SID model (0 = 6581 1 = 8580) DEFAULT=8580",
	"-Fxx Set custom SID clock cycles per second (0 = use PAL/NTSC default)",
	"-Gxx Set pitch of A-4 in Hz (0 = use default frequencytable, close to 440Hz)",
	"-Hxx Use HardSID (0 = off, 1 = HardSID ID0 2 = HardSID ID1 etc.)",
	"-Ixx Set reSID interpolation (0 = off, 1 = on, 2 = distortion, 3 = distortion & on) DEFAULT=3",
	"-Jxx Set special note names (2 chars for every note in an octave/cycle, e.g. C-DbD-EbE-F-GbG-AbA-BbB-)",
	"-Kxx Note-entry mode (0 = Protracker, 1 = DMC, 2 = Janko) DEFAULT=Protracker",
	"-Lxx SID memory location in hex. DEFAULT=D400",
	"-Mxx Set sound mixing rate DEFAULT=44100",
	"-Oxx Set pulseoptimization/skipping (0 = off, 1 = on) DEFAULT=on",
	"-Qxx Set equal divisions per octave (12 = default, 8.2019143 = Bohlen-Pierce)",
	"-Rxx Set realtime-effect optimization/skipping (0 = off, 1 = on) DEFAULT=on",
	"-Sxx Set speed multiplier (0 for 25Hz, 1 for 1x, 2 for 2x etc.)",
	"-Txx Set HardSID interactive mode sound buffer length in milliseconds DEFAULT=20, max.buffering=0",
	"-Uxx Set HardSID playback mode sound buffer length in milliseconds DEFAULT=400, max.buffering=0",
	"-Vxx Set finevibrato conversion (0 = off, 1 = on) DEFAULT=on",
	"-Xxx Set window type (0 = window, 1 = fullscreen) DEFAULT=window, ALT+ENTER toggles",
	"-Yxx Path to a Scala tuning file .scl",
	"-Zxx Set random reSID write delay in cycles (0 = off) DEFAULT=off",
	"-wxx Set initial window size (1 to 4 = 1 to 4 times 800x518). The window can be resized freely",
	"-mxx MIDI keyboard input (0 = off, 1 = on) DEFAULT=on",
	"-fxx Follow playback in the pattern editor (0 = off, 1 = on) DEFAULT=on",
	"-uxx Interface (0 = ask at startup, 1 = modern, 2 = retro) DEFAULT=retro",
	"-N   Use NTSC timing",
	"-P   Use PAL timing (DEFAULT)",
	"-W   Write sound output to a file SIDAUDIO.RAW",
	"-?   Show this info again",
	"-??  Standalone online help window",
};

int usagelen = (sizeof usage / sizeof usage[0]);

// Nonzero if the path is an existing folder (a slash at the end is fine)
static int isfolder(const char *path)
{
	char dir[MAX_PATHNAME];
	struct stat st;
	int len;

	if ((!path) || (!path[0])) return 0;
	snprintf(dir, sizeof dir, "%s", path);
	len = (int)strlen(dir);
	while ((len > 1) && ((dir[len - 1] == '/') || (dir[len - 1] == '\\')) && (dir[len - 2] != ':')) dir[--len] = 0;
	if (stat(dir, &st)) return 0;
	return (st.st_mode & S_IFDIR) != 0;
}

#ifndef GT_PLUGIN
static void loadmididevices(void);
#endif

#ifdef GT_PLUGIN
// The plugin's GoatTracker thread runs this (plugin/gtplugin.c)
int gt_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
	char filename[MAX_PATHNAME];
	char startfile[MAX_PATHNAME];
	FILE *configfile;
	int c;
	int showhelpatstart = 0;

	startfile[0] = 0;

	// DEFAULT SETTINGS (those that differ from GoatTracker's are Scott's:
	// 6581, no pulse and realtime skipping, 48 kHz, no interpolation, SID
	// files from the packer, A-4 at 434.03 Hz, the gradient background and
	// his meter colors)
	editorInfo.adparam = 0x0f00;
	editorInfo.editmode = EDIT_PATTERN;
	editorInfo.esmarkchn = -1;
	editorInfo.epoctave = 2;
	editorInfo.epmarkchn = -1;
	editorInfo.etmarknum = -1;
	editorInfo.etlock = 1;
	editorInfo.ntsc = 0;
	editorInfo.multiplier = 1;
	editorInfo.sidmodel = 0;
	editorInfo.finevibrato = 1;
	editorInfo.optimizepulse = 0;
	editorInfo.optimizerealtime = 0;

	programname += sizeof "$VER:";
	// Open datafile
	io_openlinkeddatafile(datafile);

	// Load configuration
#ifdef GT_PLUGIN
	// The plugin's own folder (in a host the program file is the host's)
	gtplugin_configpath("goattrk2.cfg", filename, MAX_PATHNAME);
#elif defined(__WIN32__)
	GetModuleFileName(NULL, filename, MAX_PATHNAME);
	filename[strlen(filename) - 3] = 'c';
	filename[strlen(filename) - 2] = 'f';
	filename[strlen(filename) - 1] = 'g';
#elif __amigaos__
	strcpy(filename, "PROGDIR:goattrk2.cfg");
#else
	strcpy(filename, getenv("HOME"));
	strcat(filename, "/.goattrk/goattrk2.cfg");
#endif
	specialnotenames[0] = 0;
	scalatuningfilepath[0] = 0;
#if defined(__APPLE__) && !defined(GT_PLUGIN)
	// Scott's folders next to the program, used when they are there
	strcpy(configfolder[FOLDER_IMPORT], "/Applications/GoatTracker Ultimate/SID Music/");
	strcpy(browserfolder, "/Applications/GoatTracker Ultimate/Instruments/");
#endif
	configfile = fopen(filename, "rt");
	if (configfile)
	{
		getparam(configfile, &b);
		getparam(configfile, &mr);
		getparam(configfile, &hardsid);
		getparam(configfile, &editorInfo.sidmodel);
		getparam(configfile, &editorInfo.ntsc);
		getparam(configfile, (unsigned *)&fileformat);
		getparam(configfile, (unsigned *)&playeradr);
		getparam(configfile, (unsigned *)&zeropageadr);
		getparam(configfile, &playerversion);
		getparam(configfile, &keypreset);
		getparam(configfile, (unsigned *)&stepsize);
		getparam(configfile, &editorInfo.multiplier);
		getparam(configfile, &catweasel);
		getparam(configfile, &editorInfo.adparam);
		getparam(configfile, &interpolate);
		getparam(configfile, &patterndispmode);
		getparam(configfile, &sidaddress);
		getparam(configfile, &editorInfo.finevibrato);
		getparam(configfile, &editorInfo.optimizepulse);
		getparam(configfile, &editorInfo.optimizerealtime);
		getparam(configfile, &residdelay);
		getparam(configfile, &customclockrate);
		getparam(configfile, &hardsidbufinteractive);
		getparam(configfile, &hardsidbufplayback);
		getfloatparam(configfile, &filterparams.distortionrate);
		getfloatparam(configfile, &filterparams.distortionpoint);
		getfloatparam(configfile, &filterparams.distortioncfthreshold);
		getfloatparam(configfile, &filterparams.type3baseresistance);
		getfloatparam(configfile, &filterparams.type3offset);
		getfloatparam(configfile, &filterparams.type3steepness);
		getfloatparam(configfile, &filterparams.type3minimumfetresistance);
		getfloatparam(configfile, &filterparams.type4k);
		getfloatparam(configfile, &filterparams.type4b);
		getfloatparam(configfile, &filterparams.voicenonlinearity);
		getparam(configfile, (unsigned*)&win_fullscreen);
		getparam(configfile, &bigwindow);
		getfloatparam(configfile, &basepitch);
		getfloatparam(configfile, &equaldivisionsperoctave);
		getstringparam(configfile, specialnotenames);
		getstringparam(configfile, scalatuningfilepath);
		getparam(configfile, &windowedxsize);
		getparam(configfile, &windowedysize);
		getparam(configfile, &midiinput);
		getparam(configfile, (unsigned *)&followmode);
		getparam(configfile, &textsizepercent);
		// Older config files have the interface used last (1 or 2) here: a
		// folder line is never just that, so such a line is skipped
		getpathparam(configfile, configfolder[0]);
		if ((!strcmp(configfolder[0], "1")) || (!strcmp(configfolder[0], "2")))
			getpathparam(configfile, configfolder[0]);
		for (c = 1; c < FOLDER_OLDKINDS; c++)
			getpathparam(configfile, configfolder[c]);
		getparam(configfile, &retrogradient);
		for (c = 0; c < 3; c++)
			getparam(configfile, &retrometercolors[c]);
		for (c = 0; c < METERPRESETS * 3; c++)
			getparam(configfile, &retrometerpresets[c / 3][c % 3]);
		getpathparam(configfile, browserfolder);
		getparam(configfile, &windowposset);
		{
			// The position may be negative (a screen left of or above the
			// main one)
			float x = (float)windowedxpos;
			float y = (float)windowedypos;
			getfloatparam(configfile, &x);
			getfloatparam(configfile, &y);
			windowedxpos = (int)x;
			windowedypos = (int)y;
		}
		for (c = FOLDER_OLDKINDS; c < FOLDER_KINDS; c++)
			getpathparam(configfile, configfolder[c]);
		getparam(configfile, &audiobuffer);
		getpathparam(configfile, audiodevice);
		if (!strcmp(audiodevice, "0")) audiodevice[0] = 0;
		getpathparam(configfile, midi_inputdevice);
		if (!strcmp(midi_inputdevice, "0")) midi_inputdevice[0] = 0;
		getpathparam(configfile, midi_controllerdevice);
		if (!strcmp(midi_controllerdevice, "0")) midi_controllerdevice[0] = 0;
		getpathparam(configfile, sidbrowserfolder);
		if (!strcmp(sidbrowserfolder, "0")) sidbrowserfolder[0] = 0;
		fclose(configfile);

		// A config file saved with an old default sound buffer gets the
		// new, shorter one (a length set by hand stays)
		if ((b == OLDDEFAULTBUF) || (b == PREVDEFAULTBUF)) b = DEFAULTBUF;
	}
	// The song at the start is a new song: PAL, 125 BPM, speed X1, not the
	// clock and multiplier of the config file (-N / -P still choose; a song
	// opened or a plugin state restored brings its own)
	editorInfo.ntsc = 0;
	editorInfo.multiplier = 1;
	stepsize = 4;

	// Init pathnames. The file dialogs start in the folders used last time
	initpaths();
	strcpy(importpath, songpath);
	for (c = FOLDER_OLDKINDS; c < FOLDER_KINDS; c++)
		strcpy(gt_folder(c), songpath);
	// Folders not saved yet: those of the older kinds they were part of
	if ((strcmp(configfolder[FOLDER_IMPORT], "0")) && (isfolder(configfolder[FOLDER_IMPORT])))
	{
		strcpy(importmidipath, configfolder[FOLDER_IMPORT]);
		strcpy(importpatchpath, configfolder[FOLDER_IMPORT]);
	}
	if ((strcmp(configfolder[FOLDER_EXPORT], "0")) && (isfolder(configfolder[FOLDER_EXPORT])))
	{
		strcpy(exportmidipath, configfolder[FOLDER_EXPORT]);
		strcpy(exportpatchpath, configfolder[FOLDER_EXPORT]);
	}
	for (c = 0; c < FOLDER_KINDS; c++)
	{
		if ((strcmp(configfolder[c], "0")) && (isfolder(configfolder[c])))
			strcpy(gt_folder(c), configfolder[c]);
	}
	if (!isfolder(browserfolder)) browserfolder[0] = 0;

	// Scan command line
	for (c = 1; c < argc; c++)
	{
		// Old macOS versions pass a process serial number when started from
		// the Finder
		if (!strncmp(argv[c], "-psn_", 5))
			continue;

#ifdef __WIN32__
		if ((argv[c][0] == '-') || (argv[c][0] == '/'))
#else
		if (argv[c][0] == '-')
#endif
		{
			int y;
			switch (argv[c][1]) //switch (toupper(argv[c][1]))
			{
			case '-':
				if (strcmp(argv[c], "--help"))
					break;
			case '?':
				if (argv[c][2] == '?')
				{
					// Open with the help window shown
					showhelpatstart = 1;
					break;
				}
				for (y = 0; y < usagelen; ++y)
					printf("%s\n", usage[y]);
				return EXIT_SUCCESS;

			case 'Z':
				sscanf(&argv[c][2], "%u", &residdelay);
				break;

			case 'A':
				sscanf(&argv[c][2], "%x", &editorInfo.adparam);
				break;

			case 'S':
				sscanf(&argv[c][2], "%u", &editorInfo.multiplier);
				break;

			case 'B':
				sscanf(&argv[c][2], "%u", &b);
				break;

			case 'D':
				sscanf(&argv[c][2], "%u", &patterndispmode);
				break;

			case 'E':
				sscanf(&argv[c][2], "%u", &editorInfo.sidmodel);
				break;

			case 'I':
				sscanf(&argv[c][2], "%u", &interpolate);
				break;

			case 'K':
				sscanf(&argv[c][2], "%u", &keypreset);
				break;

			case 'L':
				sscanf(&argv[c][2], "%x", &sidaddress);
				break;

			case 'N':
				editorInfo.ntsc = 1;
				customclockrate = 0;
				break;

			case 'P':
				editorInfo.ntsc = 0;
				customclockrate = 0;
				break;

			case 'F':
				sscanf(&argv[c][2], "%u", &customclockrate);
				break;

			case 'M':
				sscanf(&argv[c][2], "%u", &mr);
				break;

			case 'O':
				sscanf(&argv[c][2], "%u", &editorInfo.optimizepulse);
				break;

			case 'R':
				sscanf(&argv[c][2], "%u", &editorInfo.optimizerealtime);
				break;

			case 'H':
				sscanf(&argv[c][2], "%u", &hardsid);
				break;

			case 'V':
				sscanf(&argv[c][2], "%u", &editorInfo.finevibrato);
				break;

			case 'T':
				sscanf(&argv[c][2], "%u", &hardsidbufinteractive);
				break;

			case 'U':
				sscanf(&argv[c][2], "%u", &hardsidbufplayback);
				break;

			case 'W':
				writer = 1;
				break;

			case 'X':
				sscanf(&argv[c][2], "%u", &win_fullscreen);
				break;

			case 'm':
				sscanf(&argv[c][2], "%u", &midiinput);
				break;

			case 'f':
				sscanf(&argv[c][2], "%d", &followmode);
				break;

			case 'u':
				sscanf(&argv[c][2], "%d", &uiarg);
				break;

			case 'C':
				sscanf(&argv[c][2], "%u", &catweasel);
				break;

			case 'G':
				sscanf(&argv[c][2], "%f", &basepitch);
				break;

			case 'Q':
				sscanf(&argv[c][2], "%f", &equaldivisionsperoctave);
				break;

			case 'J':
				sscanf(&argv[c][2], "%s", specialnotenames);
				break;

			case 'Y':
				sscanf(&argv[c][2], "%s", scalatuningfilepath);
				break;

			case 'w':
				sscanf(&argv[c][2], "%u", &bigwindow);
				bigwindowcmdline = 1;
				break;
			}
		}
		else
		{
			// A file to open (song, instrument, SID, MIDI...), made into a
			// full path name
			int isabsolute = (argv[c][0] == '/') || (argv[c][0] == '\\');
#ifdef __WIN32__
			if ((argv[c][0]) && (argv[c][1] == ':')) isabsolute = 1;
#endif
			if ((!isabsolute) && (getcwd(startfile, MAX_PATHNAME)))
			{
				if (strlen(startfile) + strlen(argv[c]) + 2 < MAX_PATHNAME)
				{
					strcat(startfile, "/");
					strcat(startfile, argv[c]);
				}
				else startfile[0] = 0;
			}
			else if (strlen(argv[c]) < MAX_PATHNAME)
				strcpy(startfile, argv[c]);
		}
	}

	// Validate parameters
	editorInfo.sidmodel &= 1;
	editorInfo.adparam &= 0xffff;
	zeropageadr &= 0xff;
	playeradr &= 0xff00;
	sidaddress &= 0xffff;
	if (!stepsize) stepsize = 4;
	if (editorInfo.multiplier > 16) editorInfo.multiplier = 16;
	if (keypreset > 2) keypreset = 0;
	if (midiinput > 1) midiinput = 1;
	if (followmode) followmode = 1;
	// The retro interface, always: the one used last (in the config file) is
	// not chosen again. -u (or SHIFT / OPTION held at startup) chooses
	if ((uiarg >= UI_ASK) && (uiarg <= UI_RETRO)) uimode = uiarg;
	else uimode = UI_RETRO;
#ifdef GT_PLUGIN
	// The plugin: always retro, no hardware SID output
	uimode = UI_RETRO;
	hardsid = 0;
	catweasel = 0;
	writer = 0;
#endif
	if (retrogradient) retrogradient = 1;

	// removing 'usefinevib' since it's not actually being used and is
	// not being saved. Code suggests FV not to be used for multi-speed. 
	// Unfinished implementation?  /RaveGuru
	// if ((editorInfo.finevibrato == 1) && (editorInfo.multiplier < 2)) editorInfo.usefinevib = 1;
	
	if (editorInfo.finevibrato > 1) editorInfo.finevibrato = 1;
	if (editorInfo.optimizepulse > 1) editorInfo.optimizepulse = 1;
	if (editorInfo.optimizerealtime > 1) editorInfo.optimizerealtime = 1;
	if (residdelay > 63) residdelay = 63;
	if (customclockrate < 100) customclockrate = 0;
	if (bigwindow < 1) bigwindow = 1;
	if (bigwindow > 4) bigwindow = 4;

	// The standard frequency table, for setbasepitch()
	memcpy(defaultfreqtbllo, freqtbllo, sizeof defaultfreqtbllo);
	memcpy(defaultfreqtblhi, freqtblhi, sizeof defaultfreqtblhi);

	// Read Scala tuning file
	if (scalatuningfilepath[0] != '0' && scalatuningfilepath[1] != '\0')
	{
		readscalatuningfile();
	}

	// Calculate frequencytable if necessary
	if (basepitch < 0.0f)
		basepitch = 0.0f;
	if (basepitch > 0.0f)
		calculatefreqtable();

	// Set special note names
	if (specialnotenames[1] != '\0')
	{
		setspecialnotenames();
	}

	// Set screenmode
	if (!initscreen())
		return EXIT_FAILURE;

	// Modern or retro interface. It is asked unless chosen for good before;
	// holding SHIFT (or OPTION on macOS) while starting asks again
	if (!chooseinterface())
		return EXIT_SUCCESS;

	// The credits, for a while at the start (in the message area, like the
	// other messages; a file opened at the start shows its message instead)
	gui_message("%s", ABOUTTEXT);

	// Reset channels/song
	initchannels();
	clearsong(1, 1, 1, 1, 1);

	undoInitAllAreas();	// Must be called after clearSong. Creates undo buffers, containing duplicates of each GT area.

	gui_marksongsaved();

	// Init sound
#ifndef GT_PLUGIN
	snd_devicename = audiodevice;
	snd_buffersamples = audiobuffer;
	// The device chosen in the preferences may be gone: then the default
	if ((!sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate)) &&
		(!reopenaudio()) && (!snd_sndinitted))
#else
	if (!sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate))
#endif
	{
		gui_alert("Sound init failed", "GoatTracker runs without sound. Notice that the song timer won't start.");
	}

	// MIDI notes are played as they come (see midinotehook())
	midi_setnotehook(midinotehook);
#ifndef GT_PLUGIN
	// The MIDI devices chosen last (their own file, see savemididevices())
	loadmididevices();
	// Open MIDI input devices (the plugin gets its MIDI from the host)
	if (midiinput)
		midi_init();
#endif

	// Open and play the file given on the command line, if any (also a file
	// double-clicked on Windows). Files opened from the macOS Finder arrive as
	// drop events instead, and are played too
	if (startfile[0])
		runcommand(GTCMD_OPENFILEPLAY, startfile);

#ifdef GT_PLUGIN
	gtplugin_started();
#endif

	// Start editor mainloop
	if (retromode)
	{
		if (showhelpatstart)
			onlinehelp(0, 0);
		retromainloop();
	}
	else
	{
		if (showhelpatstart)
			gui_command(GTCMD_HELP);
		while (!exitprogram)
		{
			mainloopframe();
		}
	}

	// Shutdown sound output & MIDI input now
	sound_uninit();
	midi_uninit();

	// Save configuration
#ifdef GT_PLUGIN
	gtplugin_configpath("goattrk2.cfg", filename, MAX_PATHNAME);
#elif !defined(__WIN32__)
#ifdef __amigaos__
	strcpy(filename, "PROGDIR:goattrk2.cfg");
#else
	strcpy(filename, getenv("HOME"));
	strcat(filename, "/.goattrk");
	mkdir(filename, S_IRUSR | S_IWUSR | S_IXUSR);
	strcat(filename, "/goattrk2.cfg");
#endif
#endif
	configfile = fopen(filename, "wt");
	if (configfile)
	{
		fprintf(configfile, ";------------------------------------------------------------------------------\n"
			";GT2 config file. Rows starting with ; are comments. Hexadecimal parameters are\n"
			";to be preceded with $ and decimal parameters with nothing.                    \n"
			";------------------------------------------------------------------------------\n"
			"\n"
			";reSID buffer length (in milliseconds)\n%d\n\n"
			";reSID mixing rate (in Hz)\n%d\n\n"
			";Hardsid device number (0 = off)\n%d\n\n"
			";reSID model (0 = 6581, 1 = 8580)\n%d\n\n"
			";Timing mode (0 = PAL, 1 = NTSC)\n%d\n\n"
			";Packer/relocator fileformat (0 = SID, 1 = PRG, 2 = BIN)\n%d\n\n"
			";Packer/relocator player address\n$%04x\n\n"
			";Packer/relocator zeropage baseaddress\n$%02x\n\n"
			";Packer/relocator player type (0 = standard ... 3 = minimal)\n%d\n\n"
			";Key entry mode (0 = Protracker, 1 = DMC, 2 = Janko)\n%d\n\n"
			";Pattern highlight step size\n%d\n\n"
			";Speed multiplier (0 = 25Hz, 1 = 1X, 2 = 2X etc.)\n%d\n\n"
			";Use CatWeasel SID (0 = off, 1 = on)\n%d\n\n"
			";Hardrestart ADSR parameter\n$%04x\n\n"
			";reSID interpolation (0 = off, 1 = on, 2 = distortion, 3 = distortion & on)\n%d\n\n"
			";Pattern display mode (0 = decimal, 1 = hex, 2 = decimal w/dots, 3 = hex w/dots)\n%d\n\n"
			";SID baseaddress\n$%04x\n\n"
			";Finevibrato mode (0 = off, 1 = on)\n%d\n\n"
			";Pulseskipping (0 = off, 1 = on)\n%d\n\n"
			";Realtime effect skipping (0 = off, 1 = on)\n%d\n\n"
			";Random reSID write delay in cycles (0 = off)\n%d\n\n"
			";Custom SID clock cycles per second (0 = use PAL/NTSC default)\n%d\n\n"
			";HardSID interactive mode buffer size (in milliseconds, 0 = maximum/no flush)\n%d\n\n"
			";HardSID playback mode buffer size (in milliseconds, 0 = maximum/no flush)\n%d\n\n"
			";reSID-fp distortion rate\n%f\n\n"
			";reSID-fp distortion point\n%f\n\n"
			";reSID-fp distortion CF threshold\n%f\n\n"
			";reSID-fp type 3 base resistance\n%f\n\n"
			";reSID-fp type 3 base offset\n%f\n\n"
			";reSID-fp type 3 base steepness\n%f\n\n"
			";reSID-fp type 3 minimum FET resistance\n%f\n\n"
			";reSID-fp type 4 k\n%f\n\n"
			";reSID-fp type 4 b\n%f\n\n"
			";reSID-fp voice nonlinearity\n%f\n\n"
			";Window type (0 = window, 1 = fullscreen)\n%d\n\n"
			";Window scale factor if no window size is saved below (1 = automatic, 2 to 4 = 2 to 4 times 800x518)\n%d\n\n"
			";Base pitch of A-4 in Hz (0 = use default frequencytable)\n%f\n\n"
			";Equal divisions per octave (12 = default, 8.2019143 = Bohlen-Pierce)\n%f\n\n"
			";Special note names (2 chars for every note in an octave/cycle, 0 = none)\n%s\n\n"
			";Path to a Scala tuning file .scl (0 = none)\n%s\n\n"
			";Window width in windowed mode (0 = automatic)\n%d\n\n"
			";Window height in windowed mode (0 = automatic)\n%d\n\n"
			";MIDI keyboard input (0 = off, 1 = on)\n%d\n\n"
			";Follow playback in the pattern editor (0 = off, 1 = on)\n%d\n\n"
			";Text size in percent (100 = default)\n%d\n\n"
			";Folder of the song file dialogs (0 = none)\n%s\n\n"
			";Folder of the instrument file dialogs (0 = none)\n%s\n\n"
			";Folder of the SID import dialog (0 = none)\n%s\n\n"
			";Folder of the SID / PRG / BIN export dialog (0 = none)\n%s\n\n"
			";Retro screen background (0 = black, 1 = gradient)\n%d\n\n"
			";Retro level meter colors at the bottom, middle and top ($AARRGGBB, AA = opacity)\n$%08X\n$%08X\n$%08X\n\n",
			b,
			mr,
			hardsid,
			editorInfo.sidmodel,
			editorInfo.ntsc,
			fileformat,
			playeradr,
			zeropageadr,
			playerversion,
			keypreset,
			stepsize / resomode,
			editorInfo.multiplier,
			catweasel,
			editorInfo.adparam,
			interpolate,
			patterndispmode,
			sidaddress,
			editorInfo.finevibrato,
			editorInfo.optimizepulse,
			editorInfo.optimizerealtime,
			residdelay,
			customclockrate,
			hardsidbufinteractive,
			hardsidbufplayback,
			filterparams.distortionrate,
			filterparams.distortionpoint,
			filterparams.distortioncfthreshold,
			filterparams.type3baseresistance,
			filterparams.type3offset,
			filterparams.type3steepness,
			filterparams.type3minimumfetresistance,
			filterparams.type4k,
			filterparams.type4b,
			filterparams.voicenonlinearity,
			win_fullscreen,
			bigwindow,
			basepitch,
			equaldivisionsperoctave,
			// Empty strings are written as 0: a blank line would be skipped
			// when reading, shifting the values after it
			specialnotenames[0] ? specialnotenames : "0",
			scalatuningfilepath[0] ? scalatuningfilepath : "0",
			windowedxsize,
			windowedysize,
			midiinput,
			followmode,
			textsizepercent,
			songpath[0] ? songpath : "0",
			instrpath[0] ? instrpath : "0",
			importpath[0] ? importpath : "0",
			packedpath[0] ? packedpath : "0",
			retrogradient,
			retrometercolors[0],
			retrometercolors[1],
			retrometercolors[2]);
		fprintf(configfile, ";Meter color presets of your own: bottom, middle, top of each ($AARRGGBB, 0 = empty)\n");
		for (c = 0; c < METERPRESETS * 3; c++)
			fprintf(configfile, "$%08X\n", retrometerpresets[c / 3][c % 3]);
		fprintf(configfile, "\n;Folder of the SID designer's instrument browser (0 = none)\n%s\n\n", browserfolder[0] ? browserfolder : "0");
		fprintf(configfile, ";Window position in windowed mode: saved (0 = no: centered), left, top\n%d\n%d\n%d\n\n", windowposset, windowedxpos, windowedypos);
		fprintf(configfile, ";Folders of the MIDI import, chipsynth import, MIDI export and chipsynth export dialogs (0 = none)\n%s\n%s\n%s\n%s\n\n",
			importmidipath[0] ? importmidipath : "0", importpatchpath[0] ? importpatchpath : "0",
			exportmidipath[0] ? exportmidipath : "0", exportpatchpath[0] ? exportpatchpath : "0");
		fprintf(configfile, ";Audio output buffer in samples (0 = the reSID buffer length above, in milliseconds)\n%d\n\n", audiobuffer);
		fprintf(configfile, ";Audio output device (0 = the system's default)\n%s\n\n", audiodevice[0] ? audiodevice : "0");
		fprintf(configfile, ";MIDI input device: notes and knobs (0 = every device)\n%s\n\n", midi_inputdevice[0] ? midi_inputdevice : "0");
		fprintf(configfile, ";MIDI controller device: its buttons are the transport (0 = none)\n%s\n\n", midi_controllerdevice[0] ? midi_controllerdevice : "0");
		fprintf(configfile, ";Last SID instrument browser folder (0 = import folder)\n%s\n\n", sidbrowserfolder[0] ? sidbrowserfolder : "0");
		fclose(configfile);
	}
	savemididevices();

	// Exit
	return EXIT_SUCCESS;
}

// One pass of the main loop: draw the user interface, then run the
// commands, key presses and MIDI notes it received
static void mainloopframe(void)
{
	int cmd;
	char path[MAX_PATHNAME];

	// A classic dialog that has finished leaves its text behind
	if (textscreenactive)
	{
		clearscreen();
		textscreenactive = 0;
	}
	cursorflashdelay += win_getspeed(50);
	resosync();
	multipliersync();
	displayupdate();
	followplayback();
	gui_frame(0);
	macmenu_setstate(recordmode, followmode);

	// Menus, toolbar, drag & drop
	while (cmd_poll(&cmd, path, MAX_PATHNAME))
	{
		runcommand(cmd, path);
		if (exitprogram) return;
	}

	// Keys for the editors
	while (input_nextkey())
	{
		converthex();
		docommand();
		if (exitprogram) return;
	}

	// MIDI keyboard notes
	while (input_nextmidi())
	{
		key = 0;
		rawkey = 0;
		hexnybble = -1;
		docommand();
	}

	// Window closed / CMD+Q
	if (win_quitted)
	{
		win_quitted = 0;
		runcommand(GTCMD_QUIT, NULL);
	}
}

// Nonzero if SHIFT (or OPTION on macOS) is held down while the program
// starts
static int startupmodifierheld(void)
{
#ifdef GT_PLUGIN
	return 0;
#elif defined(__APPLE__)
	return macfile_modifiersheld();
#elif defined(__WIN32__)
	return (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 1 : 0;
#else
	SDL_PumpEvents();
	return (SDL_GetModState() & KMOD_SHIFT) ? 1 : 0;
#endif
}

// Sets up the interface: the retro one, unless -u chose another. With -u0,
// or SHIFT / OPTION held while the program starts, the user picks one for
// this time. Returns 0 if the window was closed instead
static int chooseinterface(void)
{
	int choice = uimode;

#ifdef GT_PLUGIN
	// The plugin: always the retro interface
	choice = UI_RETRO;
#else
	if ((choice == UI_ASK) || (startupmodifierheld()))
	{
		choice = gui_chooseinterface(choice == UI_MODERN ? UI_MODERN : UI_RETRO);
		if (choice == UI_ASK) return 0;
	}
#endif
	uimode = choice;
	retromode = (choice == UI_RETRO);
	gui_setretro(retromode);
	return 1;
}

// The retro interface's main loop: the classic main screen, with its keys
// and mouse, plus the menu commands and drag & drop of the new version
// A MIDI recording pass is one undo step: the notes recorded from MIDI
// while the song plays in edit mode, from the first one until the playback
// stops (or starts again) or edit mode is left. Each recorded note's undo
// step is joined to the pass's step before it, unless something else was
// done or undone in between. top = the undo position before the note's step
// was added; newpass = it starts a pass anyway (the plugin's notes recorded
// from the host: the host's transport started)
static int recpasstop = -1;
static int recpasscount = -1;
static unsigned recpassplay = 0;

void recordpassundo(int top, int newpass)
{
	if (playstarts != recpassplay) newpass = 1;
	recpassplay = playstarts;
	if ((!newpass) && (recpasstop == top) && (recpasscount == undoCounter - 1)) undoJoinStep(top);
	recpasstop = currentUndoPosition;
	recpasscount = undoCounter;
}

// Once a frame: the pass ends when the recording does
static void recordpasscheck(void)
{
	if ((!recordmode) || (!isplaying())) recpasstop = -1;
}

static void retromainloop(void)
{
	int cmd;
	char path[MAX_PATHNAME];

	printmainscreen();
	while (!exitprogram)
	{
		int input = 0;

		// Wait for a key, mouse button or wheel, MIDI note or a command
		retroatmainscreen = 1;
		for (;;)
		{
			resosync();
			multipliersync();
#ifndef GT_PLUGIN
			midi_checkdevices();
#endif
			followplayback();
			recordpasscheck();
			displayupdate();
			getkey();
			macmenu_setstate(recordmode, followmode);
			if ((rawkey) || (key) || (mouseb) || ((prevmouseb) && (!mouseb)) || (mousewheel) || (midinoteon) || (midinoteoff) || (midikeyoff) || (menucommand))
			{
				input = 1;
				break;
			}
			if ((win_quitted) || (exitprogram) || (cmd_pending())) break;
		}
		retroatmainscreen = 0;

		if ((input) && (!exitprogram))
		{
			int midi = (midinoteon) || (midinoteoff) || (midikeyoff);

			converthex();
			docommand();

			// More MIDI notes waiting (the rest of a chord) are handled now,
			// not one per frame. The mouse has been handled already
			if (midi)
			{
				int mb = mouseb, pmb = prevmouseb, mw = mousewheel;

				mouseb = 0;
				prevmouseb = 0;
				mousewheel = 0;
				while ((!exitprogram) && (input_nextmidi()))
				{
					key = 0;
					rawkey = 0;
					hexnybble = -1;
					docommand();
				}
				mouseb = mb;
				prevmouseb = pmb;
				mousewheel = mw;
			}
		}

		// Menus, drag & drop, commands from the dialogs
		while ((!exitprogram) && (cmd_poll(&cmd, path, MAX_PATHNAME)))
			runcommand(cmd, path);

		// Window closed / CMD+Q
		if (win_quitted)
		{
			win_quitted = 0;
			runcommand(GTCMD_QUIT, NULL);
		}
	}
}

// The classic dialogs wait for keys with these. Each call of getkey() runs
// one frame of the user interface with the classic text screen shown
void waitkey(void)
{
	for (;;)
	{
		displayupdate();
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
	}

	converthex();
}

void waitkeymouse(void)
{
	for (;;)
	{
		displayupdate();
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
		if (mouseb) break;
		if ((midinoteon) || (midinoteoff) || (midikeyoff)) break;
		if (menucommand) break;
	}

	converthex();
}

void waitkeymousenoupdate(void)
{
	for (;;)
	{
		getkey();
		if ((rawkey) || (key)) break;
		if (win_quitted) break;
		if (mouseb) break;
	}

	converthex();
}

void waitkeynoupdate(void)
{
	for (;;)
	{
		getkey();
		if ((rawkey) || (key)) break;
		if ((mouseb) && (!prevmouseb)) break;
		if (win_quitted) break;
	}
}

void converthex()
{
	int c;

	hexnybble = -1;
	for (c = 0; c < 16; c++)
	{
		if (tolower(key) == hexkeytbl[c])
		{
			if (c >= 10)
			{
				if (!shiftpressed) hexnybble = c;
			}
			else
			{
				hexnybble = c;
			}
		}
	}
}

#ifndef GT_PLUGIN
// The MIDI devices chosen in Preferences also have a file of their own,
// goattrk2-midi.cfg next to goattrk2.cfg, written at once when they are
// chosen (and at exit) and read after goattrk2.cfg, by the standalone
// program only. goattrk2.cfg is written only at exit, and on macOS the plugin
// shares it: a plugin (or another copy of the program) quitting later wrote
// back what it had read before the devices were chosen, and a crash lost
// them. A device that isn't there when the program starts stays chosen and is
// used when it is plugged in
static void mididevicesfile(char *filename)
{
#ifdef __WIN32__
	char *dot;

	GetModuleFileName(NULL, filename, MAX_PATHNAME - 16);
	dot = strrchr(filename, '.');
	if ((dot) && (!strchr(dot, '\\'))) *dot = 0;
	strcat(filename, "-midi.cfg");
#elif __amigaos__
	strcpy(filename, "PROGDIR:goattrk2-midi.cfg");
#else
	strcpy(filename, getenv("HOME"));
	strcat(filename, "/.goattrk");
	mkdir(filename, S_IRUSR | S_IWUSR | S_IXUSR);
	strcat(filename, "/goattrk2-midi.cfg");
#endif
}

void savemididevices(void)
{
	char filename[MAX_PATHNAME];
	FILE *handle;

	mididevicesfile(filename);
	handle = fopen(filename, "wt");
	if (!handle) return;
	fprintf(handle, ";MIDI input device: notes and knobs (0 = every device)\n%s\n\n", midi_inputdevice[0] ? midi_inputdevice : "0");
	fprintf(handle, ";MIDI controller device: its buttons are the transport (0 = none)\n%s\n", midi_controllerdevice[0] ? midi_controllerdevice : "0");
	fclose(handle);
}

static void loadmididevices(void)
{
	char filename[MAX_PATHNAME];
	char input[MAX_PATHNAME], controller[MAX_PATHNAME];
	FILE *handle;

	mididevicesfile(filename);
	handle = fopen(filename, "rt");
	if (!handle) return;
	input[0] = controller[0] = 0;
	getpathparam(handle, input);
	getpathparam(handle, controller);
	fclose(handle);
	if (!input[0]) return;
	snprintf(midi_inputdevice, MIDI_DEVICENAMELEN, "%s", strcmp(input, "0") ? input : "");
	snprintf(midi_controllerdevice, MIDI_DEVICENAMELEN, "%s", ((controller[0]) && (strcmp(controller, "0"))) ? controller : "");
}
#else
void savemididevices(void)
{
}
#endif

void do_sound_init() {
	sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate);
}

// The speed multiplier changed where the sound wasn't told (the BPM wheel,
// undo, redo): the player's frames follow it
void multipliersync(void)
{
#ifndef GT_PLUGIN
	if (editorInfo.multiplier == sound_multiplier()) return;
	if (!sound_setmultiplier(editorInfo.multiplier, editorInfo.ntsc)) do_sound_init();
#endif
}

int reopenaudio(void)
{
#ifndef GT_PLUGIN
	int ok;

	sound_closeoutput();
	snd_devicename = audiodevice;
	snd_buffersamples = audiobuffer;
	ok = sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate);
	if ((!ok) && (audiodevice[0]))
	{
		sound_closeoutput();
		snd_devicename = NULL;
		sound_init(b, mr, writer, hardsid, editorInfo.sidmodel, editorInfo.ntsc, editorInfo.multiplier, catweasel, interpolate, customclockrate);
	}
	return ok;
#else
	return 1;
#endif
}

void toggle_interpolation_mode() {
	interpolate++;
	if (interpolate == 2)  // skip FP only mode
		interpolate++;
	interpolate &= 3;
	stopsong();
	do_sound_init();
}

// SPACE starts playing from the cursor / stops, in every editor except where
// text is typed (the song name, author & copyright and the instrument name).
// In the orderlist the playback starts at the position under the cursor.
// Stopping puts the editor back where the playback started (as in a DAW).
// SHIFT+SPACE plays without following. Returns nonzero if it was SPACE
static int spacecommand(void)
{
	if (rawkey != KEY_SPACE) return 0;
	if ((altpressed) || (metapressed)) return 0;
	if (editorInfo.editmode == EDIT_NAMES) return 0;
	if ((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)) return 0;

	if (shiftpressed)
	{
		if (editorInfo.editmode == EDIT_ORDERLIST) playfromrow(0, 0);
		else playfromcursor(0);
	}
	else
		playstopreturn(followmode, editorInfo.editmode == EDIT_ORDERLIST);
	followsuspended = 0;
	key = 0;
	rawkey = 0;
	return 1;
}

void docommand(void)
{
	// Where a MIDI note goes (MIDI chord input)
	if (midinoteon) midichordassign();

	// Menu bar & CMD key commands
	if (menucommands()) return;

	// Numpad play/stop, pattern row jumps, edit/jam mode & channel select
	if (numpadcommands()) return;

	// SPACE plays / stops in every editor
	if (spacecommand()) return;

	// Mouse operation is handled by the GUI panels (gui/), in the retro
	// interface by the classic main screen
	if (retromode) retro_mousecommands();

	GTUNDO_OBJECT *ed = undoCreateEditorInfo();
	int undotop;

	// Mode-specific commands
	switch (editorInfo.editmode)
	{
	case EDIT_ORDERLIST:

		for (int i = 0;i < MAX_CHN;i++)
		{
			undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, i + (editorInfo.esnum*MAX_CHN), UNDO_AREA_DIRTY_CHECK);
		}
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);

		orderlistcommands();
		break;

	case EDIT_INSTRUMENT:
		undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, editorInfo.einum, UNDO_AREA_DIRTY_CHECK);
		instrumentcommands();
		break;

	case EDIT_TABLES:
		undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, editorInfo.einum, UNDO_AREA_DIRTY_CHECK);
		undoAreaSetCheckForChange(UNDO_AREA_TABLES + editorInfo.etnum, 0, UNDO_AREA_DIRTY_CHECK);	// left table
		undoAreaSetCheckForChange(UNDO_AREA_TABLES + editorInfo.etnum, 1, UNDO_AREA_DIRTY_CHECK);	// right table
		tablecommands();
		break;

	case EDIT_PATTERN:
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[editorInfo.epchn].epnum, UNDO_AREA_DIRTY_CHECK);
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN_LEN, 0, UNDO_AREA_DIRTY_CHECK);
		for (int i = 0;i < MAX_CHN;i++)
		{
			undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, i + (editorInfo.esnum*MAX_CHN), UNDO_AREA_DIRTY_CHECK);
		}
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);
		// The notes of a MIDI chord go to the other channels' patterns too,
		// so does a note nudged to the next track (CTRL+LEFT/RIGHT); ALT+UP/
		// DOWN transposes the marked rows, maybe on another track
		// DEL / BACKSPACE clear the marked rows, maybe on another track
		// (ALT+DEL marks the patterns it changes itself)
		if (((rawkey == KEY_DEL) || (rawkey == KEY_BACKSPACE)) && (editorInfo.epmarkchn != -1))
			undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum, UNDO_AREA_DIRTY_CHECK);
		if (((midinoteon) && ((midichord > 1) || (midinoterouted))) || (midikeyoff) || ((ctrlpressed) && ((rawkey == KEY_LEFT) || (rawkey == KEY_RIGHT))) ||
			((altpressed) && ((rawkey == KEY_UP) || (rawkey == KEY_DOWN))))
		{
			for (int i = 0;i < MAX_CHN;i++)
				undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[i].epnum, UNDO_AREA_DIRTY_CHECK);
		}
		// Notes recorded while following the playback go to the patterns the
		// channels play, or the next ones (see patternrecording())
		if ((patternrecording()) || ((midinoteon) && (midirecord)))
		{
			for (int i = 0;i < MAX_CHN;i++)
			{
				int p, t;
				undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[i].epnum, UNDO_AREA_DIRTY_CHECK);
				undoAreaSetCheckForChange(UNDO_AREA_PATTERN, chn[i].playpatt, UNDO_AREA_DIRTY_CHECK);
				undoAreaSetCheckForChange(UNDO_AREA_PATTERN, chn[i].readpatt, UNDO_AREA_DIRTY_CHECK);
				if (playnextpattern(i, &p, &t)) undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
			}
			if ((midinoteon) && (midirecord)) undoAreaSetCheckForChange(UNDO_AREA_PATTERN, midirecpatt, UNDO_AREA_DIRTY_CHECK);
		}

		patterncommands();
		break;

	case EDIT_NAMES:
		namecommands();
		break;
	}

	// A note recorded from MIDI joins the recording pass's undo step
	undotop = currentUndoPosition;
	if (undoValidateUndoAreas(ed) == 0)
	{
		undoFreeUndoObject((GTUNDO_OBJECT*)ed);
	}
	else if ((editorInfo.editmode == EDIT_PATTERN) && (midinoteon) && (midirecord))
		recordpassundo(undotop, 0);
	// MIDI keyboard note on/off
	midicommands();

	// General commands
	generalcommands();
}

// Handles the command from the menu bar or a CMD key shortcut, if any.
// Returns nonzero if nothing else is to be done for this keypress
int menucommands(void)
{
	switch (menucommand)
	{
	case MENUCMD_UNDO:
		undoPerform();
		return 1;

	case MENUCMD_RECORD:
		recordmode ^= 1;
		return 1;

	case MENUCMD_FOLLOW:
		followmode ^= 1;
		if (isplaying()) followplay = followmode;
		return 1;

	case MENUCMD_PLAYSTOP:
		playstop();
		return 1;

	case MENUCMD_IMPORTMIDI:
		runcommand(GTCMD_IMPORTMIDI, NULL);
		return 1;

	case MENUCMD_SELECTALL:
		// Mark the whole pattern / orderlist (SHIFT+L)
		if ((editorInfo.editmode == EDIT_PATTERN) || (editorInfo.editmode == EDIT_ORDERLIST))
		{
			rawkey = KEY_L;
			key = 0;
			shiftpressed = 1;
		}
		break;

	case MENUCMD_SELECTALLCHN:
		runcommand(GTCMD_SELECTALLCHN, NULL);
		return 1;
	}
	return 0;
}

// Numpad keys:
// - CTRL + numpad 1-3 = put the cursor on track (channel) 1-3 in the pattern
//   editor, from any editor
// - Numpad 0 = play from the cursor / stop, like SPACE: stopping puts the
//   editor back where the playback started (SHIFT: play the other follow
//   way, like SHIFT+F1-F3)
// - Numpad 1-8 = go to pattern row 0, 8, 16, 24, 32, 40, 48 or 56 in the
//   pattern editor
// - Numpad . = switch between edit mode and jam mode
// The plain numpad keys don't work in the songname editor, nor with
// CTRL/CMD (CTRL/CMD + numpad 0 is the default text size).
// Returns nonzero if nothing else is to be done for this keypress
int numpadcommands(void)
{
	// SDL2: KP_1-KP_9 are consecutive, but KP_0 comes after KP_9
	if ((ctrlpressed) && (!metapressed) && (!altpressed) && (rawkey >= KEY_KP1) && (rawkey <= KEY_KP3))
	{
		int len;

		editorInfo.editmode = EDIT_PATTERN;
		editorInfo.epchn = rawkey - KEY_KP1;
		len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
		if (editorInfo.eppos > len) editorInfo.eppos = len;
		key = 0;
		rawkey = 0;
		return 1;
	}

	if ((editorInfo.editmode == EDIT_NAMES) || (ctrlpressed) || (metapressed) || (altpressed))
		return 0;

	if (rawkey == KEY_KP0)
	{
		playstopreturn(followmode ^ shiftonlypressed, 0);
		followsuspended = 0;
		key = 0;
		rawkey = 0;
		return 1;
	}

	if ((rawkey >= KEY_KP1) && (rawkey <= KEY_KP8) && (editorInfo.editmode == EDIT_PATTERN))
	{
		patternjump((rawkey - KEY_KP1) * 8);
		key = 0;
		rawkey = 0;
		return 1;
	}

	if (rawkey == KEY_KPPERIOD)
	{
		recordmode ^= 1;
		gui_message(recordmode ? "Edit mode: notes are entered" : "Jam mode: notes are only played");
		key = 0;
		rawkey = 0;
		return 1;
	}
	return 0;
}

// The state below up to midinextslot belongs to the note hook
// (midinotehook()), which runs in the MIDI input's thread under the MIDI
// queue's lock: the editor changes it only under that lock.
// MIDI keys held down: the channel each plays on + 1 (-1 = left out of the
// chord, 0 = not held)
static int midiheldchn[16][LASTNOTE + 1];
static int midiheldcount = 0;
// The MIDI key assigned to each voice, including its source channel.
static int midichnnote[MAX_CHN];
// The chord being played: notes so far, its channels (bits) and when its
// first key was struck
static int chordnotes = 0;
static int chordmask = 0;
static unsigned chordtime = 0;
// Keys struck within this many milliseconds of the first one, while it is
// held, make a chord. A later key is a note of its own, even if the earlier
// ones are still held (legato playing)
#define MIDICHORDTIME 60
// For each group of channels (see midigroupof()): the next channel in turn
// (0 = the group's first), and the chord's notes in the group so far. And
// (the editor's) where the cursor was after the last note
static int midinextslot[MAX_CHN + 1];
static int chordgroupnotes[MAX_CHN + 1];
static volatile int miditurnchn = -1;
static volatile int miditurnrow = -1;
// The editor's: the row of the chord's first note
static int chordrow = 0;
// Whether the chord's first note was recorded on the next row (see
// patternrecordpos())
static int chordrecnext = 0;

// What the note hook made of a MIDI note (midinoteassign, kept with the
// event): the channel + 1 (0 = left out of a chord), whether it starts a
// new row (the cursor moves down after it), the channels of the chord's
// earlier notes (bits), whether it goes to the voice of its MIDI channel
// (plugin), whether the hook has played it, and where it is recorded while
// following the playback (MIDIASSIGN_REC: pattern, row, transpose + 16)
#define MIDIASSIGN_CHN 0x03
#define MIDIASSIGN_FIRST 0x04
#define MIDIASSIGN_MASKSHIFT 3
#define MIDIASSIGN_ROUTED 0x40
#define MIDIASSIGN_PLAYED 0x80
#define MIDIASSIGN_VALID 0x100
#define MIDIASSIGN_REC 0x200
#define MIDIASSIGN_RECPATTSHIFT 10
#define MIDIASSIGN_RECROWSHIFT 18
#define MIDIASSIGN_RECTRANSSHIFT 25

// Where a note from MIDI channel `channel` (0-15) may go: the group (0 =
// the cursor's: MIDI CURSOR, or a MIDI channel past 3; 1-3 = MIDI channel
// 1-3 with MIDI INPUT 1-3), see midiinputsel
int midigroupof(int channel)
{
	if ((midiinputsel >= 1) && (channel >= 0) && (channel < MAX_CHN)) return channel + 1;
	return 0;
}

// The group's channels (the one a note on its own goes to first, then the
// others in turn) into voices[]; returns how many (1-3)
int midigroupvoices(int channel, int *voices)
{
	int g = midigroupof(channel);
	int n, start, k;

	if (!g)
	{
		int cur = editorInfo.epchn;
		n = midichord;
		if (n < 1) n = 1;
		if (n > MAX_CHN) n = MAX_CHN;
		if ((cur < 0) || (cur >= MAX_CHN)) cur = 0;
		for (k = 0; k < n; k++) voices[k] = (cur + k) % MAX_CHN;
		return n;
	}
	n = midichncount[g - 1];
	if (n < 1) n = 1;
	if (n > MAX_CHN) n = MAX_CHN;
	start = g - 1;
	if (start > MAX_CHN - n) start = MAX_CHN - n;
	for (k = 0; k < n; k++) voices[k] = start + ((g - 1 - start) + k) % n;
	return n;
}

// The notes still sounding from the MIDI keyboard are released, and the
// keys still held forgotten (so that a lost note-off can't block chords for
// good)
static void midiinputreset(void)
{
	int c;

	midi_lock();
	for (c = 0; c < MAX_CHN; c++)
	{
		if ((midichnnote[c]) && (!gui_designeractive())) releasenote(c);
		midichnnote[c] = 0;
	}
	memset(midiheldchn, 0, sizeof midiheldchn);
	midiheldcount = 0;
	chordnotes = 0;
	memset(midinextslot, 0, sizeof midinextslot);
	memset(chordgroupnotes, 0, sizeof chordgroupnotes);
	midi_unlock();
}

// The patterns (channels) of the MIDI INPUT setting shown (see midiinputsel)
int midiinputcount(void)
{
	if ((midiinputsel >= 1) && (midiinputsel <= MAX_CHN)) return midichncount[midiinputsel - 1];
	return midichord;
}

static void midiinputmessage(void)
{
	int voices[MAX_CHN];
	int n, lo, hi, k;

	if (!midiinputsel)
	{
		if (midichord > 1)
			gui_message("MIDI CURSOR: any MIDI channel to %d channels from the cursor's, in turn", midichord);
		else
			gui_message("MIDI CURSOR: any MIDI channel to the cursor's channel");
		return;
	}
	n = midigroupvoices(midiinputsel - 1, voices);
	lo = hi = voices[0];
	for (k = 1; k < n; k++)
	{
		if (voices[k] < lo) lo = voices[k];
		if (voices[k] > hi) hi = voices[k];
	}
	if (n > 1)
		gui_message("MIDI channel %d plays channels %d-%d in turn (MIDI channels 1-3 all at once)", midiinputsel, lo + 1, hi + 1);
	else
		gui_message("MIDI channel %d plays channel %d (MIDI channels 1-3 all at once)", midiinputsel, lo + 1);
}

// Sets the patterns (1-3 channels) of the MIDI INPUT setting shown
void setmidiinputcount(int channels)
{
	if (channels < 1) channels = 1;
	if (channels > MAX_CHN) channels = MAX_CHN;
	if ((midiinputsel >= 1) && (midiinputsel <= MAX_CHN)) midichncount[midiinputsel - 1] = channels;
	else midichord = channels;
	midiinputreset();
	midiinputmessage();
}

// MIDI CURSOR's patterns (the modern screen's CHORD button)
void setmidichord(int channels)
{
	if (channels < 1) channels = 1;
	if (channels > MAX_CHN) channels = MAX_CHN;
	midichord = channels;
	midiinputreset();
	if (midichord > 1)
		gui_message("MIDI input: notes go to %d channels in turn, chords to %d channels", midichord, midichord);
	else
		gui_message("MIDI input: notes go to the cursor's channel");
}

// Chooses the MIDI INPUT setting: 0 = MIDI CURSOR, 1-3 = MIDI INPUT 1-3
void setmidiinput(int input)
{
	if (input < 0) input = MAX_CHN;
	if (input > MAX_CHN) input = 0;
	midiinputsel = input;
	midiinputreset();
	midiinputmessage();
}

// Sets STEPS (0-16): rows skipped after a note is entered
void seteditstep(int steps)
{
	if (steps < 0) steps = 0;
	if (steps > MAX_EDITSTEP) steps = MAX_EDITSTEP;
	editstep = steps;
}

// RESO (resolution): X2, X4, X8 or X16 times as many rows per beat, so that
// notes played in can land more finely (tuplets, fast runs). The music stays
// as it is: every pattern gets that many times the rows (its rows on every
// second, fourth... one), every tempo is divided and a beat is that many
// times the rows (stepsize), which also keeps the plugin in time with the
// host. New patterns get 128 rows. A pattern that would get more than 128
// rows is split into patterns of 128 (free pattern numbers; the orderlists
// play them one after the other). A tempo that can't be divided (rows
// shorter than the player's 3 frames, or not whole frames) makes the speed
// multiplier go up, with every tempo times as much, so that the BPM stays.
// X3 (three times) was there before: a song made with it shows X3.
//
// The song itself tells its RESO, so that it stays when saved and loaded, and
// so that undo and redo work: instrument $3F is named RESO X2, X4... (or
// DOUBLE, as songs made with the DOUBLE button are), and its attack/decay is
// the tempo the song starts with (the player's and the packer's "tempo
// instrument")
#define RESOINSTR (MAX_INSTR - 1)
#define RESOMAX 16
// The player's shortest row (tempo 3; lower values are funktempo)
#define RESOLOWEST 3

static int resooldlength = 64;

static const char doublename[] = "DOUBLE";

// The RESO settings in order (X3 only for songs made with it)
static const int resosteps[] = { 1, 2, 4, 8, 16 };
#define RESOSTEPS ((int)(sizeof resosteps / sizeof resosteps[0]))

static int resovalid(int k)
{
	return (k == 1) || (k == 2) || (k == 3) || (k == 4) || (k == 8) || (k == 16);
}

// Instrument $3F's name with RESO k
static const char *resoname(int k)
{
	static char name[MAX_INSTRNAMELEN];

	sprintf(name, "RESO X%d", k);
	return name;
}

// "X2", "X16" or "OFF"
static const char *resoshort(int k)
{
	static char text[8];

	if (k > 1) sprintf(text, "X%d", k);
	else strcpy(text, "OFF");
	return text;
}

// The RESO d steps on from k (d > 0 more rows, d < 0 fewer); round = 1: past
// the last one it starts again at the other end
int resonext(int k, int d, int round)
{
	int i;

	// X3 lies between X2 and X4
	if (k == 3) return (d > 0) ? 4 : 2;
	for (i = 0; (i < RESOSTEPS) && (resosteps[i] != k); i++);
	if (i >= RESOSTEPS) i = 0;
	i += d;
	if (round) i = ((i % RESOSTEPS) + RESOSTEPS) % RESOSTEPS;
	else if (i < 0) i = 0;
	else if (i > RESOSTEPS - 1) i = RESOSTEPS - 1;
	return resosteps[i];
}

// New patterns' rows with RESO k (X3: 96, two bars of 12 rows a beat)
static int resopatternlength(int k)
{
	return (k == 3) ? 96 : MAX_PATTROWS;
}

// Frames per row the song starts with when nothing else says so
static int resodefaulttempo(void)
{
	return editorInfo.multiplier ? 6 * editorInfo.multiplier : 6;
}

// The song's RESO (1 = off)
static int resomarked(void)
{
	return songreso();
}

// The RESO the song in memory is marked with (1 = off), also before
// resosync() has seen it
int songreso(void)
{
	INSTR *in = &instr[RESOINSTR];
	int k;

	if ((in->ad < 2) || (in->ptr[WTBL])) return 1;
	if (!strncmp(in->name, doublename, MAX_INSTRNAMELEN)) return 2;
	for (k = 2; k <= RESOMAX; k++)
	{
		if ((resovalid(k)) && (!strncmp(in->name, resoname(k), MAX_INSTRNAMELEN))) return k;
	}
	return 1;
}

// Marks the song as one with RESO k, starting at the default tempo (divided
// by k; at least the player's shortest row)
static void resomark(int k)
{
	INSTR *in = &instr[RESOINSTR];
	int t = resodefaulttempo() / k;

	clearinstr(RESOINSTR);
	in->ad = (t < RESOLOWEST) ? RESOLOWEST : t;
	strcpy(in->name, resoname(k));
}

// The speed multiplier in half steps (0 = 25 Hz)
static int resospeed(int m)
{
	return m ? 2 * m : 1;
}

// A tempo of the song with RESO from at speed multiplier m becomes this with
// RESO to at multiplier m2 (the same BPM; 0 if it can't: not a whole number
// of frames, or shorter than the player's rows)
static int resotempo(int tempo, int from, int to, int m, int m2)
{
	int num = tempo * from * resospeed(m2);
	int den = to * resospeed(m);

	if (num % den) return 0;
	tempo = num / den;
	if (tempo < RESOLOWEST) return 0;
	return (tempo > 0x7f) ? 0x7f : tempo;
}

static int rowempty(const unsigned char *row)
{
	return (row[0] == REST) && (!row[1]) && (!row[2]) && (!row[3]);
}

static int patternempty(int p)
{
	int d;

	for (d = 0; d < pattlen[p]; d++)
	{
		if (!rowempty(&pattern[p][d*4])) return 0;
	}
	return 1;
}

static int songempty(void)
{
	int c;

	for (c = 0; c < MAX_PATT; c++)
	{
		if (!patternempty(c)) return 0;
	}
	return 1;
}

// Slides and vibrato last for one row: on the finer song the rows in between
// go on with the same command
static int resocontinues(int command)
{
	return (command >= CMD_PORTAUP) && (command <= CMD_VIBRATO);
}

// A pattern's rows with RESO to instead of from
static int resolength(int len, int from, int to)
{
	return (len * to + from - 1) / from;
}

// The tempo the song starts with
static int resostarttempo(void)
{
	INSTR *in = &instr[RESOINSTR];

	return ((in->ad >= 2) && (!in->ptr[WTBL])) ? in->ad : resodefaulttempo();
}

// The patterns any orderlist plays (also those of incomplete subtunes)
static void resoreferenced(unsigned char *refd)
{
	int s, c, e;

	memset(refd, 0, MAX_PATT);
	for (s = 0; s < MAX_SONGS; s++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			for (e = 0; (e < MAX_SONGLEN) && (songorder[s][c][e] != LOOPSONG); e++)
			{
				if (songorder[s][c][e] < MAX_PATT) refd[songorder[s][c][e]] = 1;
			}
		}
	}
}

// Going to more rows (from -> to): the patterns that get more than 128 rows
// are split. pieces[p] = how many patterns p becomes (1 = not split); the
// new ones take the free pattern numbers (neither played nor holding
// anything) in order: freep[]. Returns the number of new patterns needed, or
// -1 if there aren't enough free ones (the message says so)
static int resopieces(int from, int to, int empty, unsigned char *pieces, int *freep, const char *what)
{
	unsigned char refd[MAX_PATT];
	int need = 0, nfree = 0, p;

	memset(pieces, 1, MAX_PATT);
	if ((empty) || (to <= from)) return 0;
	resoreferenced(refd);
	for (p = 0; p < MAX_PATT; p++)
	{
		int len = resolength(pattlen[p], from, to);

		if ((len > MAX_PATTROWS) && ((refd[p]) || (!patternempty(p))))
		{
			pieces[p] = (len + MAX_PATTROWS - 1) / MAX_PATTROWS;
			need += pieces[p] - 1;
		}
	}
	for (p = 0; p < MAX_PATT; p++)
	{
		if ((!refd[p]) && (patternempty(p)) && (pieces[p] == 1)) freep[nfree++] = p;
	}
	if (need > nfree)
	{
		gui_message("RESO %s: the patterns longer than %d rows would need %d new patterns, %d are free",
			resoshort(to), MAX_PATTROWS * from / to, need, nfree);
		return -1;
	}
	return need;
}

// The orderlist entries of subtune s, channel c with the split patterns
// played one after the other (a repeated split pattern is written out as
// often as it plays). The new entries go to out (with LOOPSONG and the
// restart position after them); returns how many there are (more than fit:
// MAX_SONGLEN)
static int resoorderlist(int s, int c, const unsigned char *pieces, unsigned char piecepatt[MAX_PATT][MAX_SONGLEN],
	unsigned char *out)
{
	unsigned char *ol = songorder[s][c];
	int newpos[MAX_SONGLEN + 1];
	int len = 0, n = 0, e, k, r;

	while ((len < MAX_SONGLEN) && (ol[len] != LOOPSONG)) len++;
	for (e = 0; e < len; e++)
	{
		newpos[e] = n;
		// A repeat before a split pattern: the pieces that many times
		if ((ol[e] >= REPEAT) && (ol[e] < TRANSDOWN) && (e + 1 < len) && (ol[e + 1] < MAX_PATT) && (pieces[ol[e + 1]] > 1))
		{
			int p = ol[e + 1];
			newpos[e + 1] = n;
			for (r = 0; r <= ol[e] - REPEAT; r++)
			{
				for (k = 0; k < pieces[p]; k++)
				{
					if (n >= MAX_SONGLEN - 1) return MAX_SONGLEN;
					out[n++] = k ? piecepatt[p][k] : p;
				}
			}
			e++;
			continue;
		}
		if ((ol[e] < MAX_PATT) && (pieces[ol[e]] > 1))
		{
			for (k = 0; k < pieces[ol[e]]; k++)
			{
				if (n >= MAX_SONGLEN - 1) return MAX_SONGLEN;
				out[n++] = k ? piecepatt[ol[e]][k] : ol[e];
			}
			continue;
		}
		if (n >= MAX_SONGLEN - 1) return MAX_SONGLEN;
		out[n++] = ol[e];
	}
	newpos[len] = n;
	out[n] = LOOPSONG;
	// The restart position
	r = (len < MAX_SONGLEN) ? ol[len + 1] : 0;
	out[n + 1] = (r <= len) ? newpos[r] : 0;
	return n;
}

// The speed multiplier the song needs for RESO to: the lowest from the one
// set up to 16x that divides every tempo (the start tempo and the tempo
// commands) into whole frames, rows longer than the highest gate timer of
// the instruments used (maxgate, when the rows get shorter). The shortest
// tempo then goes to *fastest. -1 if none does; the message says why
static int resomultiplier(int from, int to, int maxgate, int gateins, int *fastest, const char *what)
{
	int m = editorInfo.multiplier;
	int m2, c, d, divided = 0;

	for (m2 = m; m2 <= 16; m2 = m2 ? m2 + 1 : 1)
	{
		int ok = 1;
		int f = resotempo(resostarttempo(), from, to, m, m2);

		if (!f) ok = 0;
		for (c = 0; (c < MAX_PATT) && (ok); c++)
		{
			for (d = 0; (d < pattlen[c]) && (ok); d++)
			{
				unsigned char *row = &pattern[c][d*4];

				if (row[2] == CMD_SETTEMPO)
				{
					int t = resotempo(row[3] & 0x7f, from, to, m, m2);
					if (!t) ok = 0;
					else if (t < f) f = t;
				}
			}
		}
		if (ok) divided = 1;
		// The player reads the next row this many frames before it starts
		if ((ok) && (to > from) && (f <= maxgate)) ok = 0;
		if (ok)
		{
			*fastest = f;
			return m2;
		}
	}
	if (divided)
		gui_message("%s: instrument %02X's gate timer %02X needs longer rows, even at speed multiplier X16", what, gateins, maxgate);
	else
		gui_message("%s: the tempo (F%02X) can't be made whole frames a row, even at speed multiplier X16", what, resostarttempo());
	return -1;
}

// Whether the song can go from RESO from to RESO to, and how: the speed
// multiplier (*mult) and the patterns split (pieces[], freep[], *needed).
// If not, the message says why. Off always works (notes in between move to
// the nearest row)
static int resocanchange(int from, int to, int *mult, unsigned char *pieces, int *freep, int *needed)
{
	INSTR *in = &instr[RESOINSTR];
	unsigned char used[MAX_INSTR];
	int fastest, empty, c, d, m, maxgate = -1, gateins = 1;
	char what[16];

	strcpy(what, "RESO ");
	strcat(what, resoshort(to));
	*mult = editorInfo.multiplier;
	*needed = 0;
	memset(pieces, 1, MAX_PATT);
	if (to == 1) return 1;
	if ((from == 1) && ((in->name[0]) || (in->ptr[WTBL]) || (in->ptr[PTBL]) || (in->ptr[FTBL]) || (in->ptr[STBL])))
	{
		gui_message("%s needs instrument 3F, which is in use", what);
		return 0;
	}

	findusedpatterns();
	empty = songempty();
	memset(used, 0, sizeof used);
	used[1] = 1;  // Every channel starts on instrument 1
	for (c = 0; c < MAX_PATT; c++)
	{
		for (d = 0; d < pattlen[c]; d++)
		{
			unsigned char *row = &pattern[c][d*4];

			if (row[1] < MAX_INSTR) used[row[1]] = 1;
			if ((row[2] == CMD_FUNKTEMPO) || ((row[2] == CMD_SETTEMPO) && ((row[3] & 0x7f) < 2)))
			{
				gui_message("%s: the funktempo in pattern %02X can't be divided", what, c);
				return 0;
			}
		}
	}
	for (c = 1; c < RESOINSTR; c++)
	{
		if ((used[c]) && ((int)(instr[c].gatetimer & 0x3f) > maxgate))
		{
			maxgate = instr[c].gatetimer & 0x3f;
			gateins = c;
		}
	}
	m = resomultiplier(from, to, maxgate, gateins, &fastest, what);
	if (m < 0) return 0;
	*needed = resopieces(from, to, empty, pieces, freep, what);
	if (*needed < 0) return 0;

	// The orderlists with the split patterns must fit
	if (*needed)
	{
		static unsigned char piecepatt[MAX_PATT][MAX_SONGLEN];
		unsigned char out[MAX_SONGLEN + 2];
		int s, n = 0, p, k;

		for (p = 0; p < MAX_PATT; p++)
		{
			for (k = 1; k < pieces[p]; k++) piecepatt[p][k] = (unsigned char)freep[n++];
		}
		for (s = 0; s < MAX_SONGS; s++)
		{
			for (c = 0; c < MAX_CHN; c++)
			{
				if (resoorderlist(s, c, pieces, piecepatt, out) >= MAX_SONGLEN)
				{
					gui_message("%s: subtune %02X's orderlist would get too long with the patterns split", what, s);
					return 0;
				}
			}
		}
	}
	*mult = m;
	return 1;
}

// Pattern p with RESO to instead of from: each row goes to the row nearest
// its time (an exact one if there is one). Going to fewer rows, a note that
// meets another one on its new row is lost (counted in lost), one that moves
// is counted in moved. With an empty song (empty) the pattern just gets the
// new patterns' length. The tempo commands go from speed multiplier m to m2
static void resopattern(int p, int from, int to, int m, int m2, int empty, int *moved, int *lost)
{
	unsigned char old[MAX_PATTROWS*4+4];
	unsigned char filled[MAX_PATTROWS];
	int oldlen = pattlen[p];
	int newlen = empty ? ((to > 1) ? resopatternlength(to) : resooldlength) : resolength(oldlen, from, to);
	int pass, d;

	if (newlen > MAX_PATTROWS) newlen = MAX_PATTROWS;
	if (newlen < 1) newlen = 1;
	memcpy(old, pattern[p], sizeof old);
	memset(pattern[p], 0, sizeof old);
	memset(filled, 0, sizeof filled);
	for (d = 0; d < newlen; d++) pattern[p][d*4] = REST;

	// The rows that fall exactly on a new row first, then the others
	for (pass = 0; pass < 2; pass++)
	{
		for (d = 0; d < oldlen; d++)
		{
			unsigned char *src = &old[d*4];
			unsigned char *dest;
			int exact = !((d * to) % from);
			int t = (2 * d * to + from - 1) / (2 * from);

			if (exact != (pass == 0)) continue;
			if (rowempty(src)) continue;
			if (t >= newlen) t = newlen - 1;
			dest = &pattern[p][t*4];
			if ((src[0] != REST) || (src[1]))
			{
				if ((dest[0] == REST) && (!dest[1]))
				{
					dest[0] = src[0];
					dest[1] = src[1];
					if ((!exact) && (src[0] != REST)) (*moved)++;
				}
				else if ((src[0] <= LASTNOTE) && ((src[0] != dest[0]) || (src[1] != dest[1]))) (*lost)++;
			}
			// A command: on the new row if it has none. A slide or vibrato
			// repeated on the rows in between is no loss
			if ((src[2]) && (!dest[2]))
			{
				dest[2] = src[2];
				dest[3] = src[3];
			}
			filled[t] = 1;
		}
	}

	// Going to more rows: the rows in between go on with a slide or vibrato
	if (to > from)
	{
		for (d = 1; d < newlen; d++)
		{
			unsigned char *row = &pattern[p][d*4];
			unsigned char *before = &pattern[p][(d-1)*4];

			if ((!filled[d]) && (rowempty(row)) && (resocontinues(before[2])))
			{
				row[2] = before[2];
				row[3] = before[3];
			}
		}
	}

	// The tempo commands
	for (d = 0; d < newlen; d++)
	{
		if (pattern[p][d*4+2] == CMD_SETTEMPO)
		{
			int tempo = pattern[p][d*4+3] & 0x7f;

			if (tempo >= 2)
			{
				int t = tempo * from * resospeed(m2) / (to * resospeed(m));

				if (t > 0x7f) t = 0x7f;
				if (t < RESOLOWEST) t = RESOLOWEST;
				pattern[p][d*4+3] = (pattern[p][d*4+3] & 0x80) | t;
			}
		}
	}
	for (d = newlen; d <= MAX_PATTROWS; d++) pattern[p][d*4] = ENDPATT;
	pattlen[p] = newlen;
}

// Splits pattern p (before it gets RESO to instead of from) into pieces[p]
// patterns of 128 rows' worth: p keeps the first, piecepatt[p][1...] get the
// others
static void resosplit(int p, int from, int to, int pieces, const unsigned char *piecepatt)
{
	int size = MAX_PATTROWS * from / to;
	int len = pattlen[p];
	int k, d;

	for (k = pieces - 1; k >= 0; k--)
	{
		int q = k ? piecepatt[k] : p;
		int first = k * size;
		int n = len - first;

		if (n > size) n = size;
		if (n < 1) n = 1;
		if (q != p)
		{
			memset(pattern[q], 0, (MAX_PATTROWS + 1) * 4);
			for (d = 0; d < n; d++) memcpy(&pattern[q][d*4], &pattern[p][(first + d)*4], 4);
		}
		for (d = n; d <= MAX_PATTROWS; d++) pattern[q][d*4] = ENDPATT;
		pattlen[q] = n;
	}
}

// Going to fewer rows (from -> to) the patterns get shorter, and a full
// pattern of RESO from (resopatternlength(from) rows: new patterns and the
// pieces of a split one) would get fewer rows than a new pattern has with
// RESO to: X4's 128 rows are 32 at OFF, where new patterns have 64. So the
// patterns an orderlist plays one after the other are joined into one again,
// in their order, until it has that many rows: the pieces of a split pattern
// become the pattern again, two 128-row patterns of X4 one 64-row pattern at
// OFF. A group starts with a full pattern and goes on while the pattern
// before was full (the last may be shorter, as a split pattern's last piece
// is), up to 128 rows; a command in the orderlist (transpose, repeat) and
// the restart position end it, and a repeated pattern (REPEAT) stays alone.
// A channel that only loops shorter patterns (all of it from the restart
// position) gets them played that many times over in one pattern, so the
// song sounds the same. Patterns no orderlist plays afterwards (their rows
// are in the joined ones) are emptied. The same patterns joined in several
// places (subtunes, channels) share one pattern
#define RESOJOINKEYS MAX_PATT

typedef struct
{
	int n;                              // the patterns joined, in order
	int reps;                           // played that many times over
	int dest;                           // the pattern they go into (-1: none free)
	unsigned char patt[MAX_PATTROWS];
} RESOJOIN;

static RESOJOIN resojoins[RESOJOINKEYS];
static int resojoincount = 0;
// The group starting at each orderlist entry (-1: none), and whether an entry
// is in the group of an entry before it
static short resojoinat[MAX_SONGS][MAX_CHN][MAX_SONGLEN];
static unsigned char resojoinedin[MAX_SONGS][MAX_CHN][MAX_SONGLEN];
static unsigned char resojoinrows[RESOJOINKEYS][MAX_PATTROWS*4];

// A pattern's rows with RESO to instead of from, as resopattern() makes it
static int resonewlength(int p, int from, int to)
{
	int len = resolength(pattlen[p], from, to);

	if (len > MAX_PATTROWS) len = MAX_PATTROWS;
	if (len < 1) len = 1;
	return len;
}

// The entries of subtune s, channel c's orderlist (before LOOPSONG)
static int resoorderlen(int s, int c)
{
	int len = 0;

	while ((len < MAX_SONGLEN) && (songorder[s][c][len] != LOOPSONG)) len++;
	return len;
}

// The rows a pattern has with RESO to when it is new (64 at OFF, unless the
// song had other new patterns before RESO)
static int resojointarget(int to)
{
	int target = (to > 1) ? resopatternlength(to) : resooldlength;

	if (target > MAX_PATTROWS) target = MAX_PATTROWS;
	if (target < 1) target = 1;
	return target;
}

// Whether every place pattern p is played starts group k
static int resojoinonly(int p, int k)
{
	int s, c, e;

	for (s = 0; s < MAX_SONGS; s++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			int len = resoorderlen(s, c);

			for (e = 0; e < len; e++)
			{
				if ((songorder[s][c][e] == p) && (resojoinat[s][c][e] != k)) return 0;
			}
		}
	}
	return 1;
}

// The groups going from RESO from to RESO to (before the patterns change).
// Returns how many joined patterns there will be
static int resojoinplan(int from, int to)
{
	unsigned char refd[MAX_PATT], taken[MAX_PATT];
	int target = resojointarget(to);
	int full = resopatternlength(from);
	int s, c, e, k, p, joined = 0;

	resojoincount = 0;
	memset(resojoinat, 0xff, sizeof resojoinat);
	memset(resojoinedin, 0, sizeof resojoinedin);
	if ((to >= from) || (from < 2)) return 0;

	for (s = 0; s < MAX_SONGS; s++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			unsigned char *ol = songorder[s][c];
			int len = resoorderlen(s, c);
			int restart = (len < MAX_SONGLEN) ? ol[len + 1] : 0;

			for (e = 0; e < len; )
			{
				RESOJOIN g;
				int f = e + 1, total, lastfull = 1, allfull = 1, i;

				// A group starts with a full pattern that isn't repeated
				if ((ol[e] >= MAX_PATT) || (pattlen[ol[e]] < full) ||
					((e > 0) && (ol[e - 1] >= REPEAT) && (ol[e - 1] < TRANSDOWN)))
				{
					e++;
					continue;
				}
				memset(&g, 0, sizeof g);
				g.patt[0] = ol[e];
				g.n = 1;
				g.reps = 1;
				g.dest = -1;
				total = resonewlength(ol[e], from, to);
				while ((total < target) && (lastfull) && (f < len) && (f != restart) && (ol[f] < MAX_PATT) &&
					(total + resonewlength(ol[f], from, to) <= MAX_PATTROWS) && (g.n < MAX_PATTROWS))
				{
					total += resonewlength(ol[f], from, to);
					lastfull = (pattlen[ol[f]] >= full);
					if (!lastfull) allfull = 0;
					g.patt[g.n++] = ol[f];
					f++;
				}
				// The full patterns left at the end of the run, if shorter
				// together than a new pattern, go in too (up to 128 rows)
				// instead of staying short
				if ((total >= target) && (lastfull))
				{
					int t = f, rest = 0, ended;

					while ((t < len) && (t != restart) && (ol[t] < MAX_PATT) && (pattlen[ol[t]] >= full) &&
						(rest < target) && (g.n + (t - f) < MAX_PATTROWS))
					{
						rest += resonewlength(ol[t], from, to);
						t++;
					}
					ended = (t >= len) || (t == restart) || (ol[t] >= MAX_PATT);
					if ((ended) && (t > f) && (rest < target) && (total + rest <= MAX_PATTROWS))
					{
						for (i = f; i < t; i++) g.patt[g.n++] = ol[i];
						total += rest;
						f = t;
						allfull = 0;
					}
				}
				// The channel loops these only: played over in one pattern
				if ((total < target) && (e == restart) && (f == len) && (allfull))
				{
					int reps = (target + total - 1) / total;
					if (total * reps <= MAX_PATTROWS) g.reps = reps;
				}
				if ((g.n > 1) || (g.reps > 1))
				{
					for (k = 0; k < resojoincount; k++)
					{
						if ((resojoins[k].n == g.n) && (resojoins[k].reps == g.reps) &&
							(!memcmp(resojoins[k].patt, g.patt, g.n))) break;
					}
					if ((k == resojoincount) && (resojoincount < RESOJOINKEYS)) resojoins[resojoincount++] = g;
					if (k < resojoincount)
					{
						resojoinat[s][c][e] = (short)k;
						for (i = e + 1; i < f; i++) resojoinedin[s][c][i] = 1;
					}
				}
				e = f;
			}
		}
	}

	// Where each group goes: its first pattern when that is played nowhere
	// else, otherwise a free one (neither played nor holding anything)
	resoreferenced(refd);
	memset(taken, 0, sizeof taken);
	for (k = 0; k < resojoincount; k++)
	{
		p = resojoins[k].patt[0];
		if ((!taken[p]) && (resojoinonly(p, k)))
		{
			resojoins[k].dest = p;
			taken[p] = 1;
		}
	}
	for (k = 0; k < resojoincount; k++)
	{
		if (resojoins[k].dest >= 0) continue;
		for (p = 0; p < MAX_PATT; p++)
		{
			if ((!refd[p]) && (!taken[p]) && (patternempty(p))) break;
		}
		if (p < MAX_PATT)
		{
			resojoins[k].dest = p;
			taken[p] = 1;
		}
	}
	// A group without a pattern stays as it is
	for (s = 0; s < MAX_SONGS; s++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			for (e = 0; e < MAX_SONGLEN; e++)
			{
				int i;
				k = resojoinat[s][c][e];
				if ((k < 0) || (resojoins[k].dest >= 0)) continue;
				resojoinat[s][c][e] = -1;
				for (i = e + 1; (i < MAX_SONGLEN) && (resojoinedin[s][c][i]); i++) resojoinedin[s][c][i] = 0;
			}
		}
	}
	for (k = 0; k < resojoincount; k++)
	{
		if (resojoins[k].dest >= 0) joined++;
	}
	return joined;
}

// Where pattern p of channel c (the editor's) goes when joined: its group's
// pattern (*dest) and its first row there (*offset); 0 if it isn't joined.
// The patterns have RESO to already, not yet joined
static int resojoinfind(int p, int c, int *dest, int *offset)
{
	int s = editorInfo.esnum;
	int pass;

	for (pass = 0; pass < 3; pass++)
	{
		int ss, cc;
		for (ss = 0; ss < MAX_SONGS; ss++)
		{
			for (cc = 0; cc < MAX_CHN; cc++)
			{
				int len, e;
				// Its own orderlist first, then the subtune's, then any
				if ((pass == 0) && ((ss != s) || (cc != c))) continue;
				if ((pass == 1) && (ss != s)) continue;
				len = resoorderlen(ss, cc);
				for (e = 0; e < len; e++)
				{
					int g = e, rows = 0, k, i;

					if ((songorder[ss][cc][e] != p) || ((resojoinat[ss][cc][e] < 0) && (!resojoinedin[ss][cc][e]))) continue;
					while ((g > 0) && (resojoinedin[ss][cc][g])) g--;
					k = resojoinat[ss][cc][g];
					if (k < 0) continue;
					for (i = g; i < e; i++) rows += pattlen[songorder[ss][cc][i]];
					*dest = resojoins[k].dest;
					*offset = rows;
					return 1;
				}
			}
		}
	}
	return 0;
}

// Joins the groups resojoinplan() found (the patterns have RESO to now): the
// patterns, the orderlists and the editor's positions in them. The edit
// cursor's row in its pattern goes to *cursorrow
static void resojoinapply(int to, int *cursorrow)
{
	unsigned char before[MAX_PATT], after[MAX_PATT];
	int lens[RESOJOINKEYS];
	int newepnum[MAX_CHN], offsets[MAX_CHN];
	int target = resojointarget(to);
	int s, c, e, k, r, i, p;

	if (!resojoincount) return;
	resoreferenced(before);

	// The editor's patterns: where they go
	for (c = 0; c < MAX_CHN; c++)
	{
		int e2 = editorUndoInfo.editorInfo[c].epnum;
		newepnum[c] = e2;
		offsets[c] = 0;
		if (e2 < MAX_PATT) resojoinfind(e2, c, &newepnum[c], &offsets[c]);
	}

	// The rows of each joined pattern, from the patterns as they are
	for (k = 0; k < resojoincount; k++)
	{
		RESOJOIN *g = &resojoins[k];
		int n = 0;

		lens[k] = 0;
		if (g->dest < 0) continue;
		for (r = 0; r < g->reps; r++)
		{
			for (i = 0; i < g->n; i++)
			{
				int q = g->patt[i];
				int len = pattlen[q];
				if (n + len > MAX_PATTROWS) len = MAX_PATTROWS - n;
				if (len <= 0) break;
				memcpy(&resojoinrows[k][n*4], pattern[q], len * 4);
				n += len;
			}
		}
		lens[k] = n;
	}
	for (k = 0; k < resojoincount; k++)
	{
		int dest = resojoins[k].dest;
		int d;

		if ((dest < 0) || (!lens[k])) continue;
		memset(pattern[dest], 0, (MAX_PATTROWS + 1) * 4);
		memcpy(pattern[dest], resojoinrows[k], lens[k] * 4);
		for (d = lens[k]; d <= MAX_PATTROWS; d++) pattern[dest][d*4] = ENDPATT;
		pattlen[dest] = lens[k];
	}

	// The orderlists play them
	updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
	undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	for (s = 0; s < MAX_SONGS; s++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			unsigned char *ol = songorder[s][c];
			unsigned char out[MAX_SONGLEN + 2];
			int newpos[MAX_SONGLEN + 1];
			int len = resoorderlen(s, c);
			int restart = (len < MAX_SONGLEN) ? ol[len + 1] : 0;
			int n = 0, changed = 0;

			for (e = 0; e < len; e++)
			{
				if (resojoinedin[s][c][e])
				{
					newpos[e] = n - 1;
					changed = 1;
					continue;
				}
				newpos[e] = n;
				k = resojoinat[s][c][e];
				if (k >= 0)
				{
					out[n++] = (unsigned char)resojoins[k].dest;
					changed = 1;
				}
				else out[n++] = ol[e];
			}
			if (!changed) continue;
			newpos[len] = n;
			out[n] = LOOPSONG;
			out[n + 1] = (unsigned char)((restart <= len) ? newpos[restart] : 0);
			undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, c + s * MAX_CHN, UNDO_AREA_DIRTY_CHECK);
			memset(ol, 0, MAX_SONGLEN + 2);
			memcpy(ol, out, n + 2);
			// The editor's positions in the subtune shown
			if (s == editorInfo.esnum)
			{
				CHN_EDITOR_INFO *ei = &editorUndoInfo.editorInfo[c];
				if ((ei->espos >= 0) && (ei->espos <= len)) ei->espos = newpos[ei->espos];
				if ((ei->esend >= 0) && (ei->esend <= len)) ei->esend = newpos[ei->esend];
				if ((c == editorInfo.eschn) && (editorInfo.eseditpos >= 0))
				{
					if (editorInfo.eseditpos <= len) editorInfo.eseditpos = newpos[editorInfo.eseditpos];
					else editorInfo.eseditpos = n + 1;
				}
			}
		}
	}
	editorInfo.esmarkchn = -1;

	// The patterns no longer played are emptied (their rows are in the
	// joined ones)
	resoreferenced(after);
	for (p = 0; p < MAX_PATT; p++)
	{
		int d;
		if ((!before[p]) || (after[p])) continue;
		memset(pattern[p], 0, (MAX_PATTROWS + 1) * 4);
		for (d = 0; d < target; d++) pattern[p][d*4] = REST;
		for (d = target; d <= MAX_PATTROWS; d++) pattern[p][d*4] = ENDPATT;
		pattlen[p] = target;
	}

	// The editor shows the same music
	for (c = 0; c < MAX_CHN; c++) editorUndoInfo.editorInfo[c].epnum = newepnum[c];
	*cursorrow += offsets[editorInfo.epchn];
	countpatternlengths();
}

// What goes with the song's RESO: a beat's rows and new patterns' rows
static void resoapply(int k)
{
	int base = stepsize / resomode;

	if (base < 1) base = 1;
	if ((resomode == 1) && (k > 1)) resooldlength = defaultpatternlength;
	if (k > 1) defaultpatternlength = resopatternlength(k);
	else if (resomode > 1) defaultpatternlength = resooldlength;
	stepsize = base * k;
	if (stepsize > MAX_PATTROWS) stepsize = MAX_PATTROWS;
	if (stepsize < 2) stepsize = 2;
	resomode = k;
}

// The plugin's audio thread doesn't play the song while it changes, and
// follows the host's position again after it
static void resolock(void)
{
#ifdef GT_PLUGIN
	gtplugin_lockengine();
#endif
}

static void resounlock(void)
{
#ifdef GT_PLUGIN
	gtplugin_unlockengine();
	gtsync_requestresync();
#endif
}

// Sets RESO (1 = off, 2 = X2, 4 = X4, 8 = X8, 16 = X16; one undo step).
// Stays as it is if the song can't be changed
void setresomode(int k)
{
	static unsigned char piecepatt[MAX_PATT][MAX_SONGLEN];
	unsigned char pieces[MAX_PATT];
	int freep[MAX_PATT];
	INSTR *in = &instr[RESOINSTR];
	GTUNDO_OBJECT *undo;
	int from = resomode;
	int m = editorInfo.multiplier;
	int moved = 0, lost = 0, needed = 0, m2, split = 0, joined = 0, joinrow = 0;
	int empty, start, c, s, n, p;
	int cursorpiece = 0, cursorrow = editorInfo.eppos;
	int cursorpatt = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
	char extra[96];

	if (!resovalid(k)) k = 1;
	if (k == from) return;
	if (!resocanchange(from, k, &m2, pieces, freep, &needed)) return;

	// While following the host the plugin goes on playing
#ifdef GT_PLUGIN
	if (!gtsync_following()) stopsong();
#else
	stopsong();
#endif
	resolock();
	undo = undoCreateEditorInfo();
	for (c = 0; c < MAX_PATT; c++)
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN, c, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_PATTERN_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, RESOINSTR, UNDO_AREA_DIRTY_CHECK);

	empty = songempty();
	start = resostarttempo();

	// Patterns that would get more than 128 rows: split, the orderlists
	// play the pieces one after the other
	if (needed)
	{
		unsigned char out[MAX_SONGLEN + 2];

		n = 0;
		for (p = 0; p < MAX_PATT; p++)
		{
			int kk;
			for (kk = 1; kk < pieces[p]; kk++) piecepatt[p][kk] = (unsigned char)freep[n++];
		}
		for (s = 0; s < MAX_SONGS; s++)
		{
			for (c = 0; c < MAX_CHN; c++)
			{
				undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, c + s * MAX_CHN, UNDO_AREA_DIRTY_CHECK);
				n = resoorderlist(s, c, pieces, piecepatt, out);
				memcpy(songorder[s][c], out, n + 2);
			}
		}
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);
		updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
		undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);
		// The cursor goes to the piece with its row
		if (pieces[cursorpatt] > 1)
		{
			int size = MAX_PATTROWS * from / k;
			cursorpiece = cursorrow / size;
			if (cursorpiece >= pieces[cursorpatt]) cursorpiece = pieces[cursorpatt] - 1;
			cursorrow -= cursorpiece * size;
		}
		for (p = 0; p < MAX_PATT; p++)
		{
			if (pieces[p] > 1)
			{
				resosplit(p, from, k, pieces[p], piecepatt[p]);
				split++;
			}
		}
		for (c = 0; c < MAX_CHN; c++)
		{
			int e = editorUndoInfo.editorInfo[c].epnum;
			if ((e < MAX_PATT) && (pieces[e] > 1))
			{
				int piece = (cursorpiece < pieces[e]) ? cursorpiece : pieces[e] - 1;
				if (piece) editorUndoInfo.editorInfo[c].epnum = piecepatt[e][piece];
			}
		}
		countpatternlengths();
	}

	// Going to fewer rows: the patterns played one after the other that get
	// shorter than new ones are joined again (the pieces of a split one too)
	if ((!empty) && (k < from)) joined = resojoinplan(from, k);
	for (c = 0; c < MAX_PATT; c++) resopattern(c, from, k, m, m2, empty, &moved, &lost);
	if (joined) resojoinapply(k, &joinrow);
	start = start * from * resospeed(m2) / (k * resospeed(m));
	if (start > 0xff) start = 0xff;
	if (start < RESOLOWEST) start = RESOLOWEST;
	if (m2 != m)
	{
		editorInfo.multiplier = m2;
		multipliersync();
	}
	if (k > 1)
	{
		resomark(k);
		in->ad = start;
	}
	else
	{
		clearinstr(RESOINSTR);
		// A tempo of its own stays; the default one needs no instrument
		if (start != resodefaulttempo()) in->ad = start;
	}
	resoapply(k);

	// The cursor stays on the same music
	editorInfo.eppos = (2 * cursorrow * k + from - 1) / (2 * from) + joinrow;
	if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
		editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
	editorInfo.epview = editorInfo.eppos - VISIBLEPATTROWS / 2;
	editorInfo.epmarkchn = -1;

	if (undoValidateUndoAreas(undo) == 0) undoFreeUndoObject(undo);
	resounlock();

	extra[0] = 0;
	if (m2 != m)
	{
		char t[48];
		if (m) sprintf(t, ", speed multiplier X%d (was X%d)", m2, m);
		else sprintf(t, ", speed multiplier X%d (was 25 Hz)", m2);
		strcat(extra, t);
	}
	if (split)
	{
		char t[48];
		sprintf(t, ", %d pattern%s split", split, (split == 1) ? "" : "s");
		strcat(extra, t);
	}
	if (joined)
	{
		char t[48];
		sprintf(t, ", %d joined pattern%s", joined, (joined == 1) ? "" : "s");
		strcat(extra, t);
	}
	if ((lost) && (moved))
		gui_message("RESO %s: %d note%s moved to the nearest row, %d lost%s (CTRL+Z undoes)", resoshort(k),
			moved, (moved == 1) ? "" : "s", lost, extra);
	else if (lost)
		gui_message("RESO %s: %d note%s lost, meeting another on its row%s (CTRL+Z undoes)", resoshort(k),
			lost, (lost == 1) ? "" : "s", extra);
	else if (moved)
		gui_message("RESO %s: %d note%s moved to the nearest row%s", resoshort(k), moved, (moved == 1) ? "" : "s", extra);
	else if (k > 1)
		gui_message("RESO %s: %d times the rows per beat, new patterns %d rows%s", resoshort(k), k, resopatternlength(k), extra);
	else
		gui_message("RESO OFF%s", extra);
}

// The song has changed by itself (loaded, undo, redo): RESO follows it
static void resosync(void)
{
	int k = resomarked();

	if (k == resomode) return;
	resolock();
	resoapply(k);
	resounlock();
}

// The plugin's project has been restored, with the rows per beat it was saved
// with: only RESO itself follows the song
void resorestored(void)
{
	int k = resomarked();

	if ((k > 1) && (resomode == 1)) resooldlength = defaultpatternlength;
	if (k > 1) defaultpatternlength = resopatternlength(k);
	if ((k == 1) && (resomode > 1)) defaultpatternlength = resooldlength;
	resomode = k;
}

// The note hook (see gmidi.h): a MIDI note as it comes, in the MIDI input's
// thread (the plugin's audio thread). Where a note-on goes is decided here
// (see midichord) and it is played at once; a note-off releases its note.
// The editor enters the note later, where this has sent it
// (midichordassign()). Runs under the MIDI queue's lock
static int midinotehook(int type, int channel, int midinote, unsigned time)
{
	int note = FIRSTNOTE + midinote - 12;
	int midikey = (channel << 8) | note;
	int designer = gui_designeractive();
	int chn, first = 1, mask = 0, routed = 0, played = 0, rec = 0;

	if ((note < FIRSTNOTE) || (note > LASTNOTE)) return 0;

	if (type == MIDI_NOTEOFF)
	{
		// Releasing a key releases its note, like on a synth, unless another
		// key has taken the channel meanwhile (the instrument designer lets
		// go of its own notes)
		if (midiheldchn[channel][note])
		{
			int c = midiheldchn[channel][note] - 1;

			midiheldchn[channel][note] = 0;
			if (midiheldcount > 0) midiheldcount--;
			if ((c >= 0) && (midichnnote[c] == midikey))
			{
				if (!designer) releasenote(c);
				midichnnote[c] = 0;
			}
		}
		return MIDIASSIGN_VALID;
	}

	{
		// Where the note goes (see midiinputsel): its group's channels. A note
		// struck with the chord's first one, while that is held, goes on the
		// chord's row (also across the groups); keys beyond a group's last
		// channel are left out (a group on one channel takes every key)
		int voices[MAX_CHN];
		int g = midigroupof(channel);
		int n = midigroupvoices(channel, voices);
		int inchord = (midiheldcount) && (chordnotes) && (time - chordtime <= MIDICHORDTIME);

		if ((!g) && (n <= 1))
		{
			// Every note to the cursor, like a note key
			chn = editorInfo.epchn;
		}
		else
		{
			// Its own channel(s), on the cursor's row
			if (g) routed = 1;
			if (inchord)
			{
				first = 0;
				mask = chordmask;
			}
			else
			{
				chordmask = 0;
				chordnotes = 0;
				chordtime = time;
				memset(chordgroupnotes, 0, sizeof chordgroupnotes);
				// If the cursor has been moved, the turns start again
				if ((editorInfo.epchn != miditurnchn) || (editorInfo.eppos != miditurnrow))
					memset(midinextslot, 0, sizeof midinextslot);
			}
			if (n <= 1) chn = voices[0];
			else if (chordgroupnotes[g] < n)
			{
				chn = voices[midinextslot[g] % n];
				midinextslot[g] = (midinextslot[g] + 1) % n;
				chordgroupnotes[g]++;
			}
			else chn = -1;
			if (chn >= 0)
			{
				chordmask |= 1 << chn;
				chordnotes++;
			}
		}
	}
	if ((chn < 0) || (chn >= MAX_CHN)) chn = -1;

	// A key that sends note-on twice is counted once
	if (!midiheldchn[channel][note]) midiheldcount++;
	midiheldchn[channel][note] = (chn >= 0) ? chn + 1 : -1;
	if (chn >= 0) midichnnote[chn] = midikey;

	// It sounds now. The instrument designer plays its whole patch (when the
	// editor gets to the note), the song name editor nothing
	if ((chn >= 0) && (!designer) && (editorInfo.editmode != EDIT_NAMES))
	{
		playtestnote(note, midichannelinstr(channel), chn);
		played = 1;
	}

	// In edit mode, following the playback: recorded on the row it sounds
	// in, a chord's later notes on the row of its first (not at the cursor,
	// which is on the row the player reads next, where it would sound again)
	if (played)
	{
		int patt, row, trans;
		int r = patternrecordpos(chn, first ? -1 : chordrecnext, &patt, &row, &trans);

		if (first) chordrecnext = (r == 2);
		if ((r) && (row >= 0) && (row < MAX_PATTROWS) && ((signed char)trans >= -16) && ((signed char)trans <= 15))
			rec = MIDIASSIGN_REC | (patt << MIDIASSIGN_RECPATTSHIFT) | (row << MIDIASSIGN_RECROWSHIFT) |
				(((signed char)trans + 16) << MIDIASSIGN_RECTRANSSHIFT);
	}
	return MIDIASSIGN_VALID | (chn + 1) | (first ? MIDIASSIGN_FIRST : 0) | ((mask & 7) << MIDIASSIGN_MASKSHIFT) |
		(routed ? MIDIASSIGN_ROUTED : 0) | (played ? MIDIASSIGN_PLAYED : 0) | rec;
}

// Where the MIDI note-on midinoteon goes, as the note hook decided
// (midinoteassign): its channel, and the cursor's row (a chord's later
// notes go on the row of its first)
static void midichordassign(void)
{
	int a = midinoteassign;

	midinoterouted = 0;
	midinoteplayed = 0;
	midirecord = 0;
	if ((midinoteon < 0) || (midinoteon > LASTNOTE)) return;
	if (!(a & MIDIASSIGN_VALID))
	{
		// Not seen by the hook: to the cursor
		midichordfirst = 1;
		midichordchn = editorInfo.epchn;
		midichordrow = editorInfo.eppos;
		midichordmask = 0;
		return;
	}
	midichordchn = (a & MIDIASSIGN_CHN) - 1;
	midichordfirst = (a & MIDIASSIGN_FIRST) != 0;
	midichordmask = (a >> MIDIASSIGN_MASKSHIFT) & 7;
	midinoterouted = (a & MIDIASSIGN_ROUTED) != 0;
	midinoteplayed = (a & MIDIASSIGN_PLAYED) != 0;
	if (a & MIDIASSIGN_REC)
	{
		midirecord = 1;
		midirecpatt = (a >> MIDIASSIGN_RECPATTSHIFT) & 0xff;
		midirecrow = (a >> MIDIASSIGN_RECROWSHIFT) & 0x7f;
		midirectrans = ((a >> MIDIASSIGN_RECTRANSSHIFT) & 0x1f) - 16;
	}
	if (midichordfirst) chordrow = editorInfo.eppos;
	midichordrow = chordrow;
}

void midicommands(void)
{
	int designer = gui_designeractive();

	// The instrument designer plays its whole patch
	if (designer)
	{
		if ((midinoteon) || (midinoteoff)) gui_designermidi(midinoteon, midinoteoff);
	}
	else if ((midinoteon) && (midichordchn >= 0) && (!midinoteplayed))
	{
		// The pattern editor enters & plays the note like a note key does.
		// Elsewhere (except the songname editor) the note is just played,
		// the notes of a chord on their channels. (Played already as it
		// came, see midinotehook())
		if ((editorInfo.editmode != EDIT_PATTERN) && (editorInfo.editmode != EDIT_NAMES))
			playtestnote(midinoteon, midinoteinstr(), midichordchn);
	}

	// Where the cursor is after the note: the next channel in turn is used
	// while the cursor stays there
	if (midinoteon)
	{
		miditurnchn = editorInfo.epchn;
		miditurnrow = editorInfo.eppos;
	}

	// Releasing a key has released its note already (midinotehook())
}

void generalcommands(void)
{
	int c;

	switch (key)
	{
	case '?':
	case '-':
		if ((editorInfo.editmode != EDIT_NAMES) && (editorInfo.editmode != EDIT_ORDERLIST))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos == 9))) previnstr();
		}
		break;

	case '+':
	case '_':
		if ((editorInfo.editmode != EDIT_NAMES) && (editorInfo.editmode != EDIT_ORDERLIST))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9))) nextinstr();

		}
		break;

	case '*':
		if (editorInfo.editmode != EDIT_NAMES)
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave < 7) editorInfo.epoctave++;
			}
		}
		break;

	case '/':
	case '\'':
		if (editorInfo.editmode != EDIT_NAMES)
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave > 0) editorInfo.epoctave--;
			}
		}
		break;

	// < > select the instrument in the instrument & table editors and the
	// pattern editor (where [ ] select the pattern)
	case '<':
		if (((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos != 9)) || (editorInfo.editmode == EDIT_TABLES) ||
			(editorInfo.editmode == EDIT_PATTERN))
			previnstr();
		break;

	case '>':
		if (((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos != 9)) || (editorInfo.editmode == EDIT_TABLES) ||
			(editorInfo.editmode == EDIT_PATTERN))
			nextinstr();
		break;

	case ';':
		for (c = 0; c < MAX_CHN; c++)
		{
			if (editorUndoInfo.editorInfo[c].espos) editorUndoInfo.editorInfo[c].espos--;
			if (editorUndoInfo.editorInfo[c].espos < editorInfo.esview)
			{
				editorInfo.esview = editorUndoInfo.editorInfo[c].espos;
				editorInfo.eseditpos = editorUndoInfo.editorInfo[c].espos;
			}
		}
		updateviewtopos();
		rewindsong();
		break;

	case ':':
		for (c = 0; c < MAX_CHN; c++)
		{
			if (editorUndoInfo.editorInfo[c].espos < songlen[editorInfo.esnum][c] - 1)
				editorUndoInfo.editorInfo[c].espos++;
			if (editorUndoInfo.editorInfo[c].espos - editorInfo.esview >= VISIBLEORDERLIST)
			{
				editorInfo.esview = editorUndoInfo.editorInfo[c].espos - VISIBLEORDERLIST + 1;
				editorInfo.eseditpos = editorUndoInfo.editorInfo[c].espos;
			}
		}
		updateviewtopos();
		rewindsong();
		break;

	}
	switch (rawkey)
	{
	// ESC: switch between edit mode and jam mode, as NUMPAD . and the middle
	// mouse button (quit: the window's close button, the QUIT menu, CMD+Q
	// on macOS). SHIFT+ESC: clear / optimize the song
	case KEY_ESC:
		if (!shiftpressed)
		{
			recordmode ^= 1;
			gui_message(recordmode ? "Edit mode: notes are entered" : "Jam mode: notes are only played");
		}
		else
			gui_askclear();
		break;

	case KEY_KPMULTIPLY:
		if ((editorInfo.editmode != EDIT_NAMES) && (!key))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave < 7) editorInfo.epoctave++;
			}
		}
		break;

	case KEY_KPDIVIDE:
		if ((editorInfo.editmode != EDIT_NAMES) && (!key))
		{
			if (!((editorInfo.editmode == EDIT_INSTRUMENT) && (editorInfo.eipos >= 9)))
			{
				if (editorInfo.epoctave > 0) editorInfo.epoctave--;
			}
		}
		break;

	// CTRL+Z undo, CTRL+SHIFT+Z or CTRL+Y redo (CMD on macOS)
	case KEY_Z:
		if (ctrlpressed || metapressed)
		{
			if (shiftonlypressed) runcommand(GTCMD_REDO, NULL);
			else undoPerform();
		}
		break;

	case KEY_Y:
		if ((ctrlpressed || metapressed) && (!shiftonlypressed) && (!altpressed))
			runcommand(GTCMD_REDO, NULL);
		break;

	case KEY_F12:
		// The retro interface has the classic online help screen (SHIFT:
		// help for the current editor)
		if (retromode)
			onlinehelp(0, shiftpressed);
		else
			gui_command(GTCMD_HELP);
		break;

	case KEY_TAB:
		if (!shiftpressed) editorInfo.editmode++;
		else editorInfo.editmode--;
		if (editorInfo.editmode > EDIT_NAMES) editorInfo.editmode = EDIT_PATTERN;
		if (editorInfo.editmode < EDIT_PATTERN) editorInfo.editmode = EDIT_NAMES;
		break;

	case KEY_F1:
		// From the start of the current pattern (the patterns shown in the
		// pattern editor). RETURN goes to the song's start
		playpatternstart(followmode ^ shiftpressed);
		break;

	case KEY_F2:
		initsong(editorInfo.esnum, PLAY_POS);
		followplay = followmode ^ shiftpressed;
		followsuspended = 0;
		break;

	case KEY_F3:
		initsong(editorInfo.esnum, PLAY_PATTERN);
		followplay = followmode ^ shiftpressed;
		followsuspended = 0;
		break;

	case KEY_F4:
		if (shiftpressed)
			mutechannel(editorInfo.epchn);
		else
			stopplayback();
		break;

	case KEY_F5:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_PATTERN;
		else prevmultiplier();
		break;

	case KEY_F6:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_ORDERLIST;
		else nextmultiplier();
		break;

	case KEY_F7:
		if (!shiftpressed)
		{
			if (editorInfo.editmode == EDIT_INSTRUMENT)
				editorInfo.editmode = EDIT_TABLES;
			else
				editorInfo.editmode = EDIT_INSTRUMENT;
		}
		else gui_edithradsr();
		break;

	case KEY_F8:
		if (!shiftpressed)
			editorInfo.editmode = EDIT_NAMES;
		else
		{
			editorInfo.sidmodel ^= 1;
			do_sound_init();
		}
		break;

	case KEY_F9:
		if (!shiftpressed) {
		runcommand(GTCMD_EXPORT, NULL);
		}
		else
		{
			toggle_interpolation_mode();
		}
		break;

	case KEY_F10:
		load();
		break;

	case KEY_F11:
		save();
		break;
	}
}

// F10 = open (with SHIFT: merge), in the instrument/table editor load an
// instrument
void load(void)
{
	if ((editorInfo.editmode == EDIT_INSTRUMENT) || (editorInfo.editmode == EDIT_TABLES))
		runcommand(GTCMD_LOADINSTR, NULL);
	else
		runcommand(shiftpressed ? GTCMD_MERGE : GTCMD_OPEN, NULL);
	key = 0;
	rawkey = 0;
}

// F11 = save, in the instrument/table editor save the instrument
void save(void)
{
	if ((editorInfo.editmode == EDIT_INSTRUMENT) || (editorInfo.editmode == EDIT_TABLES))
		runcommand(GTCMD_SAVEINSTR, NULL);
	else
		runcommand(GTCMD_SAVE, NULL);
	key = 0;
	rawkey = 0;
}

// Works like pressing a key (with SHIFT if shift is nonzero) in the current
// editor
static void presskey(int newrawkey, int newkey, int shift)
{
	rawkey = newrawkey;
	key = newkey;
	if ((shift) && (key >= 'a') && (key <= 'z')) key = toupper(key);
	shiftpressed = shift;
	shiftonlypressed = shift;
	ctrlpressed = 0;
	altpressed = 0;
	metapressed = 0;
	menucommand = 0;
	midinoteon = 0;
	midinoteoff = 0;
	converthex();
	docommand();
	key = 0;
	rawkey = 0;
	shiftpressed = 0;
	shiftonlypressed = 0;
}

// Pattern editor commands from the menus work in the pattern editor
static void patternkey(int newrawkey, int newkey, int shift)
{
	editorInfo.editmode = EDIT_PATTERN;
	presskey(newrawkey, newkey, shift);
}

static void startplay(int mode)
{
	initsong(editorInfo.esnum, mode);
	followplay = followmode;
	followsuspended = 0;
}

// Clears everything for a new song. It starts at PAL, 125 BPM (6 frames a
// row), speed X1 and RESO OFF, whatever the song before had
static void newsong(void)
{
	int c;
	int ntsc = editorInfo.ntsc;

	stopsong();
	if (resomode > 1) resoapply(1);
	stepsize = 4;
	editorInfo.ntsc = 0;
	editorInfo.multiplier = 1;
	if (ntsc) do_sound_init();
	else multipliersync();
	clearsong(1, 1, 1, 1, 1);
#ifdef GT_PLUGIN
	gtsync_requestresync();
#endif
	for (c = 0; c < MAX_CHN; c++)
	{
		editorUndoInfo.editorInfo[c].epnum = c;
		editorUndoInfo.editorInfo[c].espos = 0;
		editorUndoInfo.editorInfo[c].esend = 0;
	}
	editorInfo.eppos = 0;
	editorInfo.epview = -VISIBLEPATTROWS / 2;
	editorInfo.eseditpos = 0;
	editorInfo.esview = 0;
	editorInfo.esnum = 0;
	editorInfo.epmarkchn = -1;
	editorInfo.esmarkchn = -1;
	editorInfo.etmarknum = -1;
	undoInitAllAreas();
	currentsongpath[0] = 0;
	suggestedsongname[0] = 0;
	loadedsongfilename[0] = 0;
	songfilename[0] = 0;
	gui_marksongsaved();
	gui_message("New song: PAL, 125 BPM, X1");
}

// The "+" after POS in the orderlist's title (retro screen): one more
// orderlist row of the subtune shown, each channel getting a new empty
// pattern at its end. The numbers follow the highest pattern used (in an
// orderlist or holding anything): 00 01 02 -> 03 04 05. One undo step
void orderlistaddrow(void)
{
	int s = editorInfo.esnum;
	int high = -1, c, d, e, p;
	GTUNDO_OBJECT *undo;

	countpatternlengths();
	for (p = 0; p < MAX_PATT; p++)
	{
		if (!patternempty(p)) high = p;
	}
	for (d = 0; d < MAX_SONGS; d++)
	{
		for (c = 0; c < MAX_CHN; c++)
		{
			for (e = 0; e < songlen[d][c]; e++)
			{
				if ((songorder[d][c][e] < MAX_PATT) && (songorder[d][c][e] > high)) high = songorder[d][c][e];
			}
		}
	}
	if (high + MAX_CHN >= MAX_PATT)
	{
		gui_message("No new patterns: the last one, %02X, is used", MAX_PATT - 1);
		return;
	}
	for (c = 0; c < MAX_CHN; c++)
	{
		if (songlen[s][c] >= MAX_SONGLEN)
		{
			gui_message("No new patterns: channel %d's orderlist is full", c + 1);
			return;
		}
	}

	undo = undoCreateEditorInfo();
	updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
	undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_PATTERN_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	for (c = 0; c < MAX_CHN; c++)
	{
		unsigned char *ol = songorder[s][c];
		int len = songlen[s][c];

		p = high + 1 + c;
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, c + s * MAX_CHN, UNDO_AREA_DIRTY_CHECK);
		undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
		// New patterns get the rows of the song's RESO (64 at OFF)
		clearpattern(p);
		// The end mark and the restart position move one on (the player,
		// maybe playing, doesn't read the orderlist half changed)
		sound_lockplayer();
		ol[len + 2] = ol[len + 1];
		ol[len + 1] = LOOPSONG;
		ol[len] = (unsigned char)p;
		sound_unlockplayer();
		// The editor shows the new patterns
		editorUndoInfo.editorInfo[c].epnum = p;
		editorUndoInfo.editorInfo[c].espos = len;
		editorUndoInfo.editorInfo[c].esend = 0;
	}
	countpatternlengths();
	editorInfo.eseditpos = songlen[s][editorInfo.eschn] - 1;
	editorInfo.escolumn = 0;
	editorInfo.eppos = 0;
	editorInfo.epview = -VISIBLEPATTROWS / 2;
	editorInfo.esmarkchn = -1;
	editorInfo.epmarkchn = -1;
	if (undoValidateUndoAreas(undo) == 0) undoFreeUndoObject(undo);
	gui_message("Patterns %02X %02X %02X added to the orderlists", high + 1, high + 2, high + 3);
}

// The "-" beside "+": remove the last pattern of each channel atomically.
// Keep at least one pattern per channel, and keep any removed pattern that
// another orderlist still uses. The operation (including table-free pattern
// data, restart positions and cursor) is a single undo step.
void orderlistremoverow(void)
{
	int s = editorInfo.esnum, c, d, e, p;
	int cut[MAX_CHN], removed[MAX_CHN];
	GTUNDO_OBJECT *undo;
	countpatternlengths();
	for (c = 0; c < MAX_CHN; c++)
	{
		int previous = -1, last = -1;
		for (e = 0; e < songlen[s][c]; e++)
			if (songorder[s][c][e] < MAX_PATT) { previous = last; last = e; }
		if (previous < 0)
		{
			gui_message("Keep at least one pattern in each channel");
			return;
		}
		removed[c] = songorder[s][c][last];
		cut[c] = previous + 1; // Also remove commands belonging to the last pattern
	}
	stopsong();
	undo = undoCreateEditorInfo();
	updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
	undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	undoAreaSetCheckForChange(UNDO_AREA_PATTERN_LEN, 0, UNDO_AREA_DIRTY_CHECK);
	for (c = 0; c < MAX_CHN; c++)
	{
		unsigned char *ol = songorder[s][c];
		int restart = ol[songlen[s][c] + 1];
		undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, c + s * MAX_CHN, UNDO_AREA_DIRTY_CHECK);
		ol[cut[c]] = LOOPSONG;
		ol[cut[c] + 1] = restart < cut[c] ? restart : 0;
		editorUndoInfo.editorInfo[c].espos = cut[c] - 1;
		editorUndoInfo.editorInfo[c].epnum = ol[cut[c] - 1];
		editorUndoInfo.editorInfo[c].esend = 0;
	}
	countpatternlengths();
	for (c = 0; c < MAX_CHN; c++)
	{
		int used = 0;
		p = removed[c];
		for (d = 0; d < MAX_SONGS; d++)
			for (e = 0; e < MAX_CHN; e++)
				for (int n = 0; n < songlen[d][e]; n++)
					if (songorder[d][e][n] == p) used = 1;
		if (!used)
		{
			undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
			clearpattern(p);
		}
	}
	countpatternlengths();
	editorInfo.eseditpos = cut[editorInfo.eschn] - 1;
	editorInfo.escolumn = editorInfo.eppos = 0;
	editorInfo.epview = -VISIBLEPATTROWS / 2;
	editorInfo.esmarkchn = editorInfo.epmarkchn = -1;
	if (undoValidateUndoAreas(undo) == 0) undoFreeUndoObject(undo);
	gui_message("Removed the last pattern from each channel (Undo restores them)");
}

// Clears rows first-last of channel c's pattern (rests, no instruments or
// commands) as one undo step. last < 0: the whole pattern
static void clearpatternrows(int c, int first, int last)
{
	int p = editorUndoInfo.editorInfo[c].epnum;
	int r;

	if ((last < 0) || (last >= pattlen[p])) last = pattlen[p] - 1;
	if (first < 0) first = 0;
	undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
	for (r = first; r <= last; r++)
	{
		pattern[p][r * 4] = REST;
		pattern[p][r * 4 + 1] = 0;
		pattern[p][r * 4 + 2] = 0;
		pattern[p][r * 4 + 3] = 0;
	}
}

// The pattern menu's and the CLEAR menu's clearing: what = GTCMD_PATTCLEAR
// (the marked rows, nothing marked: the cursor's track), GTCMD_CLEARTRACK
// (the cursor's track) or GTCMD_CLEARPATTERNS (every channel's pattern)
static void clearpatterns(int what)
{
	GTUNDO_OBJECT *ed = undoCreateEditorInfo();
	int c;

	if ((what == GTCMD_PATTCLEAR) && (editorInfo.epmarkchn != -1))
	{
		int first = editorInfo.epmarkstart < editorInfo.epmarkend ? editorInfo.epmarkstart : editorInfo.epmarkend;
		int last = editorInfo.epmarkstart < editorInfo.epmarkend ? editorInfo.epmarkend : editorInfo.epmarkstart;
		clearpatternrows(editorInfo.epmarkchn, first, last);
		editorInfo.epmarkchn = -1;
		gui_message("Marked rows cleared");
	}
	else if (what == GTCMD_CLEARPATTERNS)
	{
		for (c = 0; c < MAX_CHN; c++) clearpatternrows(c, 0, -1);
		gui_message("Patterns %02X %02X %02X cleared", editorUndoInfo.editorInfo[0].epnum, editorUndoInfo.editorInfo[1].epnum, editorUndoInfo.editorInfo[2].epnum);
	}
	else
	{
		clearpatternrows(editorInfo.epchn, 0, -1);
		gui_message("Track %d (pattern %02X) cleared", editorInfo.epchn + 1, editorUndoInfo.editorInfo[editorInfo.epchn].epnum);
	}
	if (undoValidateUndoAreas(ed) == 0) undoFreeUndoObject(ed);
}

// Runs a command from the menus, the toolbar, drag & drop or a shortcut key.
// path is the file of GTCMD_OPENFILE
void runcommand(int cmd, const char *path)
{
	char newpath[MAX_PATHNAME];
	int filetype;

	switch (cmd)
	{
	case GTCMD_NEW:
		if (gui_asksavechanges(cmd, NULL)) break;
		newsong();
		break;

	case GTCMD_OPEN:
		if (filedialog_open(FOLDER_SONG, "Open a song, or import a SID, MIDI, SID-Wizard, ProTracker or chipsynth file", "sng;sid;mid;midi;swm;mod;ins;fermatax", newpath, MAX_PATHNAME))
			runcommand(GTCMD_OPENFILE, newpath);
		break;

	case GTCMD_OPENFILE:
		if ((!path) || (!path[0])) break;
		filetype = gt_filetype(path);
		// Instruments and patches go into the current song
		if ((filetype != GTFILE_INSTRUMENT) && (filetype != GTFILE_PATCH))
		{
			if (gui_asksavechanges(cmd, path)) break;
		}
		gt_openfile(path);
		break;

	case GTCMD_OPENFILEPLAY:
		// A file opened from the Finder or the command line: a song (or a
		// SID / MIDI file, converted at once) is loaded and played
		if ((!path) || (!path[0])) break;
		filetype = gt_filetype(path);
		if ((filetype == GTFILE_INSTRUMENT) || (filetype == GTFILE_PATCH))
		{
			gt_openfile(path);
			break;
		}
		if (gui_asksavechanges(cmd, path)) break;
		if (gt_openfile_direct(path))
			startplay(PLAY_BEGINNING);
		break;

	case GTCMD_SAVE:
		if (currentsongpath[0])
		{
			gui_savefinished(gt_savesong(currentsongpath));
			break;
		}
		// Not saved before: ask for the name
	case GTCMD_SAVEAS:
		{
			const char *suggest = "Untitled.sng";
			if (currentsongpath[0]) suggest = currentsongpath;
			else if (suggestedsongname[0]) suggest = suggestedsongname;
			if (filedialog_save(FOLDER_SONG, "Save the song", "sng", suggest, newpath, MAX_PATHNAME))
				gui_savefinished(gt_savesong(newpath));
			else
				gui_savefinished(0);
		}
		break;

	case GTCMD_MERGE:
		if (filedialog_open(FOLDER_SONG, "Merge a song into this one", "sng", newpath, MAX_PATHNAME))
			gt_mergesong(newpath);
		break;

	case GTCMD_IMPORTMIDI:
		if (filedialog_open(FOLDER_IMPORTMIDI, "Import a MIDI file", "mid;midi", newpath, MAX_PATHNAME))
			runcommand(GTCMD_OPENFILE, newpath);
		break;

	case GTCMD_IMPORTSID:
		if (filedialog_open(FOLDER_IMPORT, "Import a SID file", "sid", newpath, MAX_PATHNAME))
			runcommand(GTCMD_OPENFILE, newpath);
		break;

	case GTCMD_IMPORTSIDNOW:
		if ((path) && (path[0])) gt_importsid_run(path, &sidimportoptions);
		break;

	case GTCMD_IMPORTMIDINOW:
		if ((path) && (path[0])) gt_importmidi_run(path);
		break;

	case GTCMD_IMPORTMOD:
		if (filedialog_open(FOLDER_IMPORT, "Import a ProTracker module", "mod", newpath, MAX_PATHNAME))
			runcommand(GTCMD_OPENFILE, newpath);
		break;

	case GTCMD_IMPORTMODNOW:
		if ((path) && (path[0])) gt_importmod_run(path);
		break;

	case GTCMD_EXPORTMOD:
		{
			char suggest[MAX_PATHNAME];
			char report[256];
			const char *base = "Untitled";

			if (loadedsongfilename[0]) base = gt_basename(loadedsongfilename);
			else if (suggestedsongname[0]) base = suggestedsongname;
			gt_replaceext(base, ".mod", suggest, MAX_PATHNAME);
			if (!filedialog_save(FOLDER_EXPORT, "Export the song as a ProTracker module", "mod", suggest, newpath, MAX_PATHNAME))
				break;
			stopsong();
			if (mod_export(newpath, report, sizeof report))
				gui_message("Exported %s: %s", gt_basename(newpath), report);
			else
				gui_alert("ProTracker export failed", report);
		}
		break;

	case GTCMD_IMPORTSWM:
		if (filedialog_open(FOLDER_IMPORT, "Import a SID-Wizard module", "swm", newpath, MAX_PATHNAME))
			runcommand(GTCMD_OPENFILE, newpath);
		break;

	case GTCMD_EXPORTSWM:
		{
			char suggest[MAX_PATHNAME];
			char report[256];
			const char *base = "Untitled";

			if (loadedsongfilename[0]) base = gt_basename(loadedsongfilename);
			else if (suggestedsongname[0]) base = suggestedsongname;
			gt_replaceext(base, ".swm", suggest, MAX_PATHNAME);
			if (!filedialog_save(FOLDER_EXPORT, "Export the song as a SID-Wizard module", "swm", suggest, newpath, MAX_PATHNAME))
				break;
			stopsong();
			if (swm_export(newpath, report, sizeof report))
				gui_message("Exported %s: %s", gt_basename(newpath), report);
			else
				gui_alert("SID-Wizard export failed", report);
		}
		break;

	case GTCMD_IMPORTPATCH:
		if (filedialog_open(FOLDER_IMPORTPATCH, "Import a chipsynth C64 patch into the current instrument", "fermatax", newpath, MAX_PATHNAME))
			gt_importpatch(newpath);
		break;

	case GTCMD_LOADINSTR:
		if (filedialog_open(FOLDER_INSTR, "Load an instrument or a chipsynth C64 patch into the current slot", "ins;fermatax", newpath, MAX_PATHNAME))
		{
			if (gt_filetype(newpath) == GTFILE_PATCH)
				gt_importpatch(newpath);
			else
				gt_loadinstrument(newpath, editorInfo.einum ? editorInfo.einum : 1);
		}
		break;

	case GTCMD_BROWSEFOLDER:
		if (filedialog_folder("Choose the folder of instruments to browse", browserfolder[0] ? browserfolder : gt_folder(FOLDER_INSTR), newpath, MAX_PATHNAME))
			strcpy(browserfolder, newpath);
		break;

	case GTCMD_SIDBROWSEFOLDER:
		if (filedialog_folder("Choose a folder of SID songs", sidbrowserfolder[0] ? sidbrowserfolder : gt_folder(FOLDER_IMPORT), newpath, MAX_PATHNAME))
			strcpy(sidbrowserfolder, newpath);
		break;

	case GTCMD_SAVEINSTR:
		if (!editorInfo.einum)
		{
			gui_alert("Select an instrument first", "Instrument 00 is the empty instrument and can't be saved.");
			break;
		}
		{
			char suggest[MAX_PATHNAME];
			if (instr[editorInfo.einum].name[0])
				snprintf(suggest, MAX_PATHNAME, "%s.ins", instr[editorInfo.einum].name);
			else
				snprintf(suggest, MAX_PATHNAME, "Instrument %02X.ins", editorInfo.einum);
			if (filedialog_save(FOLDER_INSTR, "Save the instrument", "ins", suggest, newpath, MAX_PATHNAME))
				gt_saveinstrument(newpath, editorInfo.einum);
		}
		break;

	case GTCMD_EXPORT:
		stopsong();
		gui_openexport();
		break;

	case GTCMD_EXPORTSID:
		// The export dialog with the SID format (PRG / BIN can still be
		// chosen there)
		stopsong();
		fileformat = FORMAT_SID;
		gui_openexport();
		break;

	case GTCMD_EXPORTMIDI:
		{
			char suggest[MAX_PATHNAME];
			char report[256];
			const char *base = "Untitled";

			if (loadedsongfilename[0]) base = gt_basename(loadedsongfilename);
			else if (suggestedsongname[0]) base = suggestedsongname;
			gt_replaceext(base, ".mid", suggest, MAX_PATHNAME);
			if (!filedialog_save(FOLDER_EXPORTMIDI, "Export the song as a MIDI file", "mid", suggest, newpath, MAX_PATHNAME))
				break;
			if (midiexport(newpath, report, sizeof report))
				gui_message("%s", report);
			else
				gui_alert("MIDI export failed", report);
		}
		break;

	case GTCMD_EXPORTPATCH:
		if (!editorInfo.einum)
		{
			gui_alert("Select an instrument first", "Instrument 00 is the empty instrument and can't be exported.");
			break;
		}
		{
			char suggest[MAX_PATHNAME];
			char base[MAX_INSTRNAMELEN + 1];
			char report[256];

			// A patch is named after its base name ("NAME" of "NAME:1")
			patch_splitname(instr[editorInfo.einum].name, base);
			if (base[0])
				snprintf(suggest, MAX_PATHNAME, "%s.fermatax", base);
			else
				snprintf(suggest, MAX_PATHNAME, "Instrument %02X.fermatax", editorInfo.einum);
			if (!filedialog_save(FOLDER_EXPORTPATCH, "Export the instrument as a chipsynth C64 preset", "fermatax", suggest, newpath, MAX_PATHNAME))
				break;
			if (fermatax_export(newpath, editorInfo.einum, report, sizeof report))
				gui_message("%s", report);
			else
				gui_alert("Export failed", report);
		}
		break;

	case GTCMD_EXPORTNOW:
		{
			const char *ext = (fileformat == FORMAT_PRG) ? "prg" : (fileformat == FORMAT_BIN) ? "bin" : "sid";
			char dotext[8];
			char suggest[MAX_PATHNAME];
			const char *base = "Untitled";

			if (loadedsongfilename[0]) base = gt_basename(loadedsongfilename);
			else if (suggestedsongname[0]) base = suggestedsongname;
			snprintf(dotext, sizeof dotext, ".%s", ext);
			gt_replaceext(base, dotext, suggest, MAX_PATHNAME);
			if (!filedialog_save(FOLDER_EXPORT, "Export the song with its player", ext, suggest, newpath, MAX_PATHNAME))
				break;
			stopsong();
			strcpy(reloctarget, newpath);
			relocquiet = 1;
			relocator();
			relocquiet = 0;
			if (relocresult)
				gui_message("Exported %s. %s", gt_basename(newpath), relocreport);
			else if (relocreport[0])
				gui_alert("Export failed", relocreport);
		}
		break;

	case GTCMD_QUIT:
#ifdef GT_PLUGIN
		// The plugin ends when the host closes it (the song is saved with
		// the host's project)
		if (gtplugin_quitting()) exitprogram = 1;
		else gui_message("GoatTracker closes with the DAW project (the song is saved in it)");
		break;
#endif
		if (gui_asksavechanges(cmd, NULL)) break;
		exitprogram = 1;
		break;

	case GTCMD_UNDO:
		if (undoCanUndo()) undoPerform();
		else gui_message("Nothing to undo");
		break;

	case GTCMD_REDO:
		if (!undoRedo()) gui_message("Nothing to redo");
		break;

	// The pattern menu (right click on a pattern): the marked rows, or with
	// nothing marked the cursor's track (the menu put the cursor there). The
	// cursor row stays, so the patterns don't move
	case GTCMD_PATTCUT:
	case GTCMD_PATTCOPY:
		{
			int pos = editorInfo.eppos;
			int markchn = editorInfo.epmarkchn, markstart = editorInfo.epmarkstart, markend = editorInfo.epmarkend;
			editorInfo.editmode = EDIT_PATTERN;
			if (cmd == GTCMD_PATTCUT) presskey(KEY_X, 'x', 1);
			else
			{
				// Copying keeps the rows marked (SHIFT+C lets them go)
				presskey(KEY_C, 'c', 1);
				editorInfo.epmarkchn = markchn;
				editorInfo.epmarkstart = markstart;
				editorInfo.epmarkend = markend;
			}
			editorInfo.eppos = pos;
			gui_message("%s %d rows", cmd == GTCMD_PATTCUT ? "Cut" : "Copied", patterncopyrows);
		}
		break;

	// Paste: at the first row marked; nothing marked, a whole track cut /
	// copied goes to the track's row 0, some rows to the row right-clicked
	case GTCMD_PATTPASTE:
		if (patterncopyrows)
		{
			int pos = editorInfo.eppos;
			editorInfo.editmode = EDIT_PATTERN;
			if (editorInfo.epmarkchn != -1)
			{
				editorInfo.epchn = editorInfo.epmarkchn;
				editorInfo.eppos = editorInfo.epmarkstart < editorInfo.epmarkend ? editorInfo.epmarkstart : editorInfo.epmarkend;
			}
			else if (patterncopywhole) editorInfo.eppos = 0;
			else editorInfo.eppos = retro_pattmenurow;
			presskey(KEY_V, 'v', 1);
			editorInfo.eppos = pos;
			if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
				editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
			gui_message("Pasted %d rows", patterncopyrows);
		}
		else gui_message("Nothing to paste: cut or copy rows first");
		break;

	case GTCMD_PATTCLEAR:
	case GTCMD_CLEARTRACK:
	case GTCMD_CLEARPATTERNS:
		clearpatterns(cmd);
		break;

	case GTCMD_CLEARALL:
		gui_askclearall();
		break;

	case GTCMD_CUT:
		presskey(KEY_X, 'x', 1);
		break;

	case GTCMD_COPY:
		presskey(KEY_C, 'c', 1);
		break;

	case GTCMD_PASTE:
		presskey(KEY_V, 'v', 1);
		break;

	case GTCMD_DELETE:
		presskey(KEY_DEL, 0, 0);
		break;

	case GTCMD_SELECTALL:
		if ((editorInfo.editmode == EDIT_PATTERN) || (editorInfo.editmode == EDIT_ORDERLIST))
			presskey(KEY_L, 'l', 1);
		break;

	// CMD+SHIFT+A: all three channels marked, from any editor
	case GTCMD_SELECTALLCHN:
		editorInfo.editmode = EDIT_PATTERN;
		patternmarkall();
		break;

	case GTCMD_CLEARSONG:
		gui_askclear();
		break;

	case GTCMD_HRADSR:
		gui_edithradsr();
		break;

	case GTCMD_PLAYSONG:
		startplay(PLAY_BEGINNING);
		break;

	case GTCMD_PLAYPATTSTART:
		playpatternstart(followmode);
		break;

	case GTCMD_SONGSTART:
		gotosongstart();
		break;

	case GTCMD_PLAYPOS:
		startplay(PLAY_POS);
		break;

	case GTCMD_PLAYPATTERN:
		startplay(PLAY_PATTERN);
		break;

	case GTCMD_PLAYCURSOR:
		playfromcursor(followmode);
		followsuspended = 0;
		break;

	case GTCMD_STOP:
		stopplayback();
		break;

	case GTCMD_PLAYSTOP:
		playstop();
		followsuspended = 0;
		break;

	case GTCMD_RECORD:
		recordmode ^= 1;
		break;

	case GTCMD_FOLLOW:
		followmode ^= 1;
		if (isplaying()) followplay = followmode;
		followsuspended = 0;
		break;

	case GTCMD_OCTAVEUP:
		if (editorInfo.epoctave < 7) editorInfo.epoctave++;
		break;

	case GTCMD_OCTAVEDOWN:
		if (editorInfo.epoctave > 0) editorInfo.epoctave--;
		break;

	case GTCMD_NEXTSUBTUNE:
		nextsong();
		break;

	case GTCMD_PREVSUBTUNE:
		prevsong();
		break;

	case GTCMD_EDITPATTERN:
		editorInfo.editmode = EDIT_PATTERN;
		break;

	case GTCMD_EDITORDER:
		editorInfo.editmode = EDIT_ORDERLIST;
		break;

	case GTCMD_EDITINSTR:
		editorInfo.editmode = (editorInfo.editmode == EDIT_INSTRUMENT) ? EDIT_TABLES : EDIT_INSTRUMENT;
		break;

	case GTCMD_EDITTABLES:
		editorInfo.editmode = EDIT_TABLES;
		break;

	case GTCMD_EDITNAMES:
		editorInfo.editmode = EDIT_NAMES;
		break;

	case GTCMD_TRANSPOSEUP:
		patternkey(KEY_Q, 'q', 1);
		break;

	case GTCMD_TRANSPOSEDOWN:
		patternkey(KEY_A, 'a', 1);
		break;

	case GTCMD_TRANSPOSEOCTUP:
		patternkey(KEY_W, 'w', 1);
		break;

	case GTCMD_TRANSPOSEOCTDOWN:
		patternkey(KEY_S, 's', 1);
		break;

	case GTCMD_INSERTROW:
		patternkey(KEY_INS, 0, 0);
		break;

	case GTCMD_DELETEROW:
		// BACKSPACE deletes the row in the pattern editor (DEL clears)
		patternkey(KEY_BACKSPACE, 8, 0);
		break;

	case GTCMD_SHRINKPATTERN:
		patternkey(KEY_O, 'o', 1);
		break;

	case GTCMD_EXPANDPATTERN:
		patternkey(KEY_P, 'p', 1);
		break;

	case GTCMD_SPLITPATTERN:
		patternkey(KEY_K, 'k', 1);
		break;

	case GTCMD_JOINPATTERN:
		patternkey(KEY_J, 'j', 1);
		break;

	case GTCMD_INVERTSEL:
		patternkey(KEY_I, 'i', 1);
		break;

	case GTCMD_HELP:
		// The retro interface has the classic online help screen
		if (retromode)
			onlinehelp(0, 0);
		else
			gui_command(cmd);
		break;

	default:
		gui_command(cmd);
		break;
	}
}

// Clear dialog result: what to clear, or optimize everything
void clearsongparts(int optimize, int cs, int cp, int ci, int ct, int cn, int patternlength)
{
	stopsong();
	if (optimize)
	{
		optimizeeverything(1, 1);
		gui_message("Song optimized: unused patterns, instruments and table entries removed");
		return;
	}
	if (cp)
	{
		if (patternlength < 1) patternlength = 1;
		if (patternlength > MAX_PATTROWS) patternlength = MAX_PATTROWS;
		defaultpatternlength = patternlength;
	}
	if (cs | cp | ci | ct | cn)
	{
		clearsong(cs, cp, ci, ct, cn);
		// RESO stays when the instruments go
		if ((ci) && (resomode > 1)) resomark(resomode);
		undoInitAllAreas();
		gui_message("Song cleared");
	}
}

// Hard restart ADSR dialog result
void sethradsr(unsigned value)
{
	undoCreateEditorInfoBackup();
	editorInfo.adparam = value & 0xffff;
	undoAddEditorSettingsToList();
}

void getparam(FILE *handle, unsigned *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		if (!fgets(configbuf, MAX_PATHNAME, handle)) return;
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;
	if (*configptr == '$')
	{
		*value = 0;
		configptr++;
		for (;;)
		{
			char c = tolower(*configptr++);
			int h = -1;

			if ((c >= 'a') && (c <= 'f')) h = c - 'a' + 10;
			if ((c >= '0') && (c <= '9')) h = c - '0';

			if (h >= 0)
			{
				*value *= 16;
				*value += h;
			}
			else break;
		}
	}
	else
	{
		*value = 0;
		for (;;)
		{
			char c = tolower(*configptr++);
			int d = -1;

			if ((c >= '0') && (c <= '9')) d = c - '0';

			if (d >= 0)
			{
				*value *= 10;
				*value += d;
			}
			else break;
		}
	}
}

void getfloatparam(FILE *handle, float *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		if (!fgets(configbuf, MAX_PATHNAME, handle)) return;
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;
	*value = 0.0f;
	sscanf(configptr, "%f", value);
}

// A whole line (a folder may have spaces in its name), without the line end
void getpathparam(FILE *handle, char *value)
{
	int len;

	for (;;)
	{
		if (feof(handle)) return;
		if (!fgets(configbuf, MAX_PATHNAME, handle)) return;
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	len = (int)strlen(configbuf);
	while ((len > 0) && ((configbuf[len - 1] == 13) || (configbuf[len - 1] == 10))) len--;
	configbuf[len] = 0;
	strcpy(value, configbuf);
}

void getstringparam(FILE *handle, char *value)
{
	char *configptr;

	for (;;)
	{
		if (feof(handle)) return;
		if (!fgets(configbuf, MAX_PATHNAME, handle)) return;
		if ((configbuf[0]) && (configbuf[0] != ';') && (configbuf[0] != ' ') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
	}

	configptr = configbuf;

	sscanf(configptr, "%s", value);
}

// The speed multiplier one less / more (SHIFT+F5 / F6, the title bar): as
// the X value next to BPM changes it, with undo, also while playing
void prevmultiplier(void)
{
	retro_setframespeed((int)editorInfo.multiplier - 1);
}

void nextmultiplier(void)
{
	retro_setframespeed((int)editorInfo.multiplier + 1);
}

void calculatefreqtable()
{
	double basefreq = (double)basepitch * (16777216.0 / 985248.0) * pow(2.0, 0.25) / 32.0;
	double cyclebasefreq = basefreq;
	double freq = basefreq;
	int c;
	int i;

	if (tuningcount)
	{
		c = 0;
		while (c < 96)
		{
			for (i = 0; i < tuningcount; i++)
			{
				if (c < 96)
				{
					int intfreq = freq + 0.5;
					if (intfreq > 0xffff)
						intfreq = 0xffff;
					freqtbllo[c] = intfreq & 0xff;
					freqtblhi[c] = intfreq >> 8;
					freq = cyclebasefreq * tuning[i];
					c++;
				}
			}
			cyclebasefreq = freq;
		}
	}
	else
	{
		for (c = 0; c < 8 * 12; c++)
		{
			double note = c;
			double freq = basefreq * pow(2.0, note / (double)equaldivisionsperoctave);
			int intfreq = freq + 0.5;
			if (intfreq > 0xffff)
				intfreq = 0xffff;
			freqtbllo[c] = intfreq & 0xff;
			freqtblhi[c] = intfreq >> 8;
		}
	}
}

// The tuning a song needs (the SID import gives it, for a tune tuned
// otherwise than GoatTracker's table: an NTSC tune for its 60 Hz C64, say):
// the frequency table for a base pitch, A-4 in Hz on the PAL clock with 12
// notes an octave, or the standard table (0). Like the other editor settings
// it stays for the songs after, and is saved in the configuration
void setbasepitch(float pitch)
{
	basepitch = (pitch > 0.0f) ? pitch : 0.0f;
	equaldivisionsperoctave = 12.0f;
	tuningcount = 0;
	if (basepitch > 0.0f)
		calculatefreqtable();
	else
	{
		memcpy(freqtbllo, defaultfreqtbllo, sizeof defaultfreqtbllo);
		memcpy(freqtblhi, defaultfreqtblhi, sizeof defaultfreqtblhi);
	}
}

void setspecialnotenames()
{
	int i;
	int j;
	int oct;
	char *name;
	char octave[11];

	i = 0;
	oct = 0;
	while (i < 93)
	{
		for (j = 0; j < 186; j += 2)
		{
			if (specialnotenames[j] == '\0')
				break;
			if (i < 93)
			{
				name = malloc(4);
				strncpy(name, specialnotenames + j, 2);
				sprintf(octave, "%d", oct);
				strcpy(name + 2, octave);
				notename[i] = name;
				i++;
			}
		}
		oct++;
	}
}

void readscalatuningfile()
{
	FILE *scalatuningfile;
	char *configptr;
	char strbuf[64];
	char name[3];
	int i;
	double numerator;
	double denominator;
	double centvalue;

	scalatuningfile = fopen(scalatuningfilepath, "rt");
	if (scalatuningfile)
	{
		// Tuning name
		for (;;)
		{
			if (feof(scalatuningfile)) return;
			fgets(configbuf, MAX_PATHNAME, scalatuningfile);
			if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
		}
		configptr = configbuf;
		sscanf(configptr, "%63[^\t\n]", tuningname);

		// Tuning count
		for (;;)
		{
			if (feof(scalatuningfile)) return;
			fgets(configbuf, MAX_PATHNAME, scalatuningfile);
			if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
		}
		configptr = configbuf;
		sscanf(configptr, "%d", &tuningcount);

		// Tunings
		for (i = 0; i < tuningcount; i++)
		{
			for (;;)
			{
				if (feof(scalatuningfile)) return;
				fgets(configbuf, MAX_PATHNAME, scalatuningfile);
				if ((configbuf[0]) && (configbuf[0] != '!') && (configbuf[0] != 13) && (configbuf[0] != 10)) break;
			}
			configptr = configbuf;
			name[0] = '\0';
			sscanf(configptr, "%63s %2s", strbuf, name);
			if (!i)
			{
				strcpy(specialnotenames, name);
			}
			else
			{
				if (i == tuningcount - 1)
				{
					char *tmp = strdup(specialnotenames);
					strcpy(specialnotenames, name);
					strcat(specialnotenames, tmp);
					free(tmp);
				}
				else
				{
					strcat(specialnotenames, name);
				}
			}
			if (!strchr(strbuf, '.'))
			{
				sscanf(strbuf, "%lf", &numerator);
				if (strchr(strbuf, '/'))
				{
					sscanf(strchr(strbuf, '/') + 1, "%lf", &denominator);
					tuning[i] = numerator / denominator;
				}
			}
			else
			{
				sscanf(configptr, "%lf", &centvalue);
				tuning[i] = pow(2.0, centvalue / 1200.0);
			}
		}
		fclose(scalatuningfile);
	}
}
