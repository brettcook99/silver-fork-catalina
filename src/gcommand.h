#ifndef GCOMMAND_H
#define GCOMMAND_H

// Commands from the menus (macOS menu bar or the in-window menu), toolbar
// buttons, drag & drop and keyboard shortcuts. They are queued while the
// user interface is drawn and run by the main loop afterwards, so that a
// command may open a modal dialog of its own.

enum
{
  GTCMD_NONE = 0,

  // File
  GTCMD_NEW,
  GTCMD_OPEN,             // Open song (native dialog)
  GTCMD_OPENFILE,         // Open the file given as path (drop, Finder, recent)
  GTCMD_SAVE,
  GTCMD_SAVEAS,
  GTCMD_MERGE,
  GTCMD_IMPORTMIDI,
  GTCMD_IMPORTSID,
  GTCMD_IMPORTSIDNOW,     // Convert the SID file given as path (from the import dialog)
  GTCMD_IMPORTPATCH,      // chipsynth C64 .fermatax
  GTCMD_LOADINSTR,
  GTCMD_SAVEINSTR,
  GTCMD_EXPORT,           // Pack, relocate & save (SID/PRG/BIN): the dialog
  GTCMD_EXPORTNOW,        // Choose the file and export with the dialog's options
  GTCMD_QUIT,

  // Edit
  GTCMD_UNDO,
  GTCMD_CUT,
  GTCMD_COPY,
  GTCMD_PASTE,
  GTCMD_DELETE,
  GTCMD_SELECTALL,
  GTCMD_CLEARSONG,        // Clear / optimize dialog
  GTCMD_HRADSR,           // Hard restart ADSR dialog

  // Transport
  GTCMD_PLAYSONG,
  GTCMD_PLAYPOS,
  GTCMD_PLAYPATTERN,
  GTCMD_PLAYCURSOR,
  GTCMD_STOP,
  GTCMD_PLAYSTOP,
  GTCMD_RECORD,
  GTCMD_FOLLOW,
  GTCMD_OCTAVEUP,
  GTCMD_OCTAVEDOWN,
  GTCMD_PREVSUBTUNE,
  GTCMD_NEXTSUBTUNE,

  // Editors
  GTCMD_EDITPATTERN,
  GTCMD_EDITORDER,
  GTCMD_EDITINSTR,
  GTCMD_EDITTABLES,
  GTCMD_EDITNAMES,

  // Pattern editor commands (work like their SHIFT+key)
  GTCMD_TRANSPOSEUP,
  GTCMD_TRANSPOSEDOWN,
  GTCMD_TRANSPOSEOCTUP,
  GTCMD_TRANSPOSEOCTDOWN,
  GTCMD_INSERTROW,
  GTCMD_DELETEROW,
  GTCMD_SHRINKPATTERN,
  GTCMD_EXPANDPATTERN,
  GTCMD_SPLITPATTERN,
  GTCMD_JOINPATTERN,
  GTCMD_INVERTSEL,

  // View (handled by the GUI)
  GTCMD_HELP,
  GTCMD_ZOOMIN,
  GTCMD_ZOOMOUT,
  GTCMD_ZOOMRESET,
  GTCMD_FULLSCREEN,
  GTCMD_RESETLAYOUT,
  GTCMD_TOGGLELIBRARY,
  GTCMD_TOGGLEINSPECTOR,
  GTCMD_TOGGLETRACKS,
  GTCMD_TOGGLETABLES,
  GTCMD_TOGGLESONG,

  // Added later: kept at the end so that the numbers above stay the same
  GTCMD_OPENFILEPLAY,     // Open the file given as path and play it (Finder, command line)
  GTCMD_ASKINTERFACE,     // (No longer used: the program always starts retro)
  GTCMD_DESIGNER,         // Switch between the tracker and the instrument designer
  GTCMD_RETROGRADIENT,    // Retro screen background: black / gradient
  GTCMD_METERCOLORS,      // Retro level meter colors dialog
  GTCMD_ABOUT,            // About GoatTracker Ultimate (Windows / Linux; macOS has its own)
  GTCMD_BROWSEFOLDER,     // Choose the folder of the SID designer's instrument browser
  GTCMD_IMPORTMIDINOW,    // Import the MIDI file given as path (from the import dialog)
  GTCMD_PLAYPATTSTART,    // Play from the start of the current pattern (F1)
  GTCMD_SONGSTART,        // Back to the song's start, stopped (RETURN)
  GTCMD_EXPORTMIDI,       // Save the song as a MIDI file
  GTCMD_EXPORTPATCH,      // Save the current instrument (its patch) as a chipsynth C64 preset
  GTCMD_EXPORTSID,        // The export dialog with the SID format chosen
  GTCMD_REDO,             // Do again what was undone (CTRL+Y, CTRL+SHIFT+Z)
  GTCMD_PATTCUT,          // Pattern menu (right click): the marked rows, nothing
  GTCMD_PATTCOPY,         //   marked: the cursor's track (its whole pattern)
  GTCMD_PATTPASTE,        //   pasted at the first marked row (a whole track: row 0, some rows: the row clicked)
  GTCMD_PATTCLEAR,
  GTCMD_CLEARTRACK,       // CLEAR menu (plugin): the cursor channel's pattern,
  GTCMD_CLEARPATTERNS,    //   the patterns of all channels shown,
  GTCMD_CLEARALL,         //   the whole song (asks first)
  GTCMD_PREFERENCES,      // Preferences: audio output, MIDI devices (standalone)
  GTCMD_IMPORTSWM,        // A SID-Wizard module (.swm) as the song
  GTCMD_EXPORTSWM,        // The song as a SID-Wizard module
  GTCMD_IMPORTMOD,        // A ProTracker module (.mod): the file, then the import dialog
  GTCMD_IMPORTMODNOW,     // Import the module given as path (from the import dialog)
  GTCMD_EXPORTMOD,        // The song as a ProTracker module
  GTCMD_SELECTALLCHN,     // Mark all three channels (CMD+SHIFT+A)

  GTCMD_SIDBROWSEFOLDER,  // Designer's SID song directory
  GTCMD_COUNT
};

#ifdef __cplusplus
extern "C" {
#endif

void cmd_post(int cmd);
void cmd_postfile(int cmd, const char *path);
// Takes the next queued command. path gets the file name of GTCMD_OPENFILE
// (empty for other commands). Returns 0 if the queue is empty
int cmd_poll(int *cmd, char *path, int pathsize);
// Nonzero if a command is waiting
int cmd_pending(void);

#ifdef __cplusplus
}
#endif

#endif
