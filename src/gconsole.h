#ifndef GCONSOLE_H
#define GCONSOLE_H

// GoatTracker "console": keyboard/mouse input state that the editors read,
// plus the classic 100x37 text screen. With the modern interface the text
// screen is only used by the few remaining classic full-screen dialogs (file
// selector on non-macOS systems, packer/relocator options); the GUI layer
// draws it as an overlay on top of the new interface while such a dialog
// runs. With the retro interface the text screen is the whole interface, as
// in the original GoatTracker.

#define MAX_COLUMNS 100
#define MAX_ROWS 37
#define HOLDDELAY 24
#define DOUBLECLICKDELAY 15

// Commands from the menu bar and CMD key shortcuts that have no key of
// their own (menucommand)
#define MENUCMD_NONE 0
#define MENUCMD_UNDO 1
#define MENUCMD_RECORD 2
#define MENUCMD_FOLLOW 3
#define MENUCMD_PLAYSTOP 4
#define MENUCMD_SELECTALL 5
#define MENUCMD_IMPORTMIDI 6
#define MENUCMD_SELECTALLCHN 7

// Modifier bits of a queued key event
#define KMOD_GT_SHIFT 1
#define KMOD_GT_CTRL 2
#define KMOD_GT_ALT 4
#define KMOD_GT_META 8

#ifdef __cplusplus
extern "C" {
#endif

int initscreen(void);
void closescreen(void);
void clearscreen(void);
void fliptoscreen(void);
void printtext(int x, int y, int color, const char *text);
void printtextc(int y, int color, const char *text);
void printtextcp(int cp, int y, int color, const char *text);
void printblank(int x, int y, int length);
void printblankc(int x, int y, int color, int length);
void drawbox(int x, int y, int color, int sx, int sy);
void printbg(int x, int y, int color, int length);
// Prints text centered on the line between columns centerx - 1 and centerx:
// text of an odd length is drawn half a character to the left (CELL_HALFLEFT)
void printtextcentered(int centerx, int y, int color, const char *text);
// The same, drawn a third (thirds = 1) or two thirds (2) of a row lower than
// row y (CELL_DOWN): it reaches into row y + 1, which should be empty there
void printtextcentereddown(int centerx, int y, int thirds, int color, const char *text);
// Runs one frame of the user interface (with the text screen shown, as the
// classic dialogs expect) and takes the next key / mouse input
void getkey(void);
void changetextsize(int dir);
void togglefullscreen(void);

// Key event queue, filled by the GUI layer from SDL events. rawkey is an
// SDL keycode (KEY_xxx), key the typed character (0 if none) and mods a
// combination of KMOD_GT_xxx
void input_pushkey(int rawkey, int key, int mods);
// Adds a typed character to the key event just pushed, or queues it on its
// own if it does not belong to one
void input_pushtext(int key, int mods);
// Takes the next queued key event into key/rawkey/shiftpressed etc. and
// applies the macOS/numpad key conversions. Returns 0 if the queue was empty
// (key and rawkey are then 0)
int input_nextkey(void);
// Discards all queued key events
void input_clearkeys(void);
// Takes the next MIDI note event into midinoteon/midinoteoff. Returns 0 if
// there was none
int input_nextmidi(void);

// The text screen: one unsigned per character, char | flags | color << 16
extern unsigned *scrbuffer;
// Flags of a character (bits 8-15): drawn half a character to the left;
// drawn n thirds of a row lower (CELL_DOWN(n), n 0-2, read with
// CELL_DOWNTHIRDS())
#define CELL_HALFLEFT 0x100
#define CELL_DOWNMASK 0x600
#define CELL_DOWN(n) (((unsigned)(n) << 9) & CELL_DOWNMASK)
#define CELL_DOWNTHIRDS(cell) (((cell) & CELL_DOWNMASK) >> 9)
// Set while a classic dialog is drawing on the text screen
extern int textscreenactive;
// Nonzero with the retro interface (the classic full-window text screen)
extern int retromode;
// Set by the retro main loop while it waits for input on the main screen
// (not in a classic dialog such as the file selector or the online help)
extern int retroatmainscreen;
extern int retromainshown;
// The mouse position on the text screen, as character cells (set by the GUI
// while the text screen is shown)
extern int textscreenmousex, textscreenmousey;

extern int key, rawkey, shiftpressed, ctrlpressed, altpressed, metapressed, shiftonlypressed, cursorflashdelay;
extern int midinoteon, midinoteoff;
// The sustain pedal (MIDI CC 64) was pressed: a note off (---) in the
// pattern editor
extern int midikeyoff;
// When the MIDI note event arrived (milliseconds, SDL_GetTicks())
extern unsigned midinotetime;
extern int midinotechannel;
// What the note hook made of the MIDI note (see goattrk2.c midinotehook())
extern int midinoteassign;
// The instrument the MIDI note is entered and played with: in the plugin
// the one its MIDI channel chose with a program change, else the editor's.
// The same for a note from MIDI channel channel (0-15)
int midinoteinstr(void);
int midichannelinstr(int channel);
extern int menucommand;
extern int mouseb, prevmouseb;
extern int mousewheel;
extern int mouseheld;
extern int mousex, mousey;
extern unsigned bigwindow;
extern unsigned bigwindowcmdline;
extern unsigned windowedxsize;
extern unsigned windowedysize;
extern unsigned windowposset;
extern int windowedxpos;
extern int windowedypos;
extern unsigned textsizepercent;
extern unsigned retrogradient;
#define DEFAULT_METERBOTTOM 0x53190f30u
#define DEFAULT_METERMIDDLE 0xe65744c3u
#define DEFAULT_METERTOP 0x21a5a1bcu
extern unsigned retrometercolors[3];
#define METERPRESETS 4
extern unsigned retrometerpresets[METERPRESETS][3];

#ifdef __cplusplus
}
#endif

#endif
