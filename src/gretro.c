//
// GOATTRACKER retro interface: the classic main screen and its mouse
// controls, as in GoatTracker v2.82 before the modern interface. The screen
// is drawn on the 100x37 text screen, which the GUI layer shows in the
// original font and colors (gui/gui_retro.cpp).
//

#define GRETRO_C

#include "goattrk2.h"
#include "gui/gui.h"

static char timechar[] = {':', ' '};

// The columns: the patterns at the left; from column RX on the orderlist,
// the instrument, the tables and the song info; between them the effects
// panel
#define RX 59

// The "+" after the orderlist's title: a click adds a row of new patterns
// (see orderlistaddrow())
#define ORDERPLUSX (RX + 35)
#define ORDERMINUSX (ORDERPLUSX + 2)

// The effects panel, between the patterns and the orderlist (its texts
// centered on the line between columns FXCENTER - 1 and FXCENTER):
// - the 16 pattern commands, one on each pattern row, named after what they
//   do. A left click picks one: it turns white (the others stay darker grey)
//   and its value shows in green above the list; the mouse wheel over the
//   panel sets the value, and so does a MIDI knob sending CC 90 (see
//   retro_fxknob()). The command is written into the pattern of the
//   cursor's channel: while the song plays on the row the playback reads
//   next (the playing row, so that it is heard at once), with the song
//   stopped on the cursor row. Another click on it, or jam mode, lets it go
// - OCTAVE: the wheel transposes the marked rows (nothing marked: the cursor
//   channel's pattern) an octave up or down, as SHIFT+W / SHIFT+S; "UP" or
//   "DOWN" in green tells which way it went last ("UP" at the start, so that
//   it shows what the control does)
// - LOOP: the wheel sets how many patterns the playback loops (playloop),
//   00 = no loop. Below 00 comes HIGHLIGHT: the rows marked in the pattern
//   editor loop (green while rows are marked, grey while none are)
// - CHN1-CHN3: each channel's song position / row (stopped: its start
//   position), on the last six pattern rows. The wheel moves the channel to
//   the next or previous pattern in its orderlist: while the song plays it
//   goes there at once (same row), stopped the start position goes there. A
//   click mutes it
// OCTAVE and LOOP (two rows each) share the six rows between TEMPO and CHN1
// evenly, as Scott placed them: OCTAVE two thirds of a row lower than row
// OCTAVEY, LOOP a third lower than LOOPY. The wheel works on all three rows
// of each
#define FXFIRSTCOLUMN (MAX_CHN * 15 + 2)   // Clicks & wheel: to column RX - 2
#define FXCENTER 52
#define FXVALUEY (PATTROWY - 2)
#define FXNUM 16
#define FXPAUSE 600                        // ms: a pause ends the wheel's undo step
#define OCTAVEY (PATTROWY + FXNUM)         // "OCTAVE", its value under it
#define OCTAVEDOWN 2
#define LOOPY (OCTAVEY + 3)                // "LOOP", its value under it
#define LOOPDOWN 1
#define CHNY (PATTROWY + VISIBLEPATTROWS - MAX_CHN * 2) // The channels, 2 rows each
#define CHNX (FXCENTER - 4)
#define CHNW 8
#define JUMPWAIT 100                       // ms: a channel's jump still pending

static const char *fxname[FXNUM] =
{
  "CLEAR", "UP", "DOWN", "TONE", "VIBE", "DECAY", "SUSTAIN", "REGISTER",
  "WAVE", "PULSE", "FILTER", "CONTROL", "CUTOFF", "VOLUME", "FUNK", "TEMPO"
};

// The controls whose wheel changes join into undo steps: the commands (their
// numbers) and OCTAVE
#define CONTROL_OCTAVE FXNUM

static int fxsel = -1;                     // The command picked, -1 = none
static unsigned char fxvalue[FXNUM];       // Each command's value set last
static int fxlast = -1;                    // What the wheel set last, when,
static unsigned fxtime = 0;                // and the undo list after it
static int fxundotop = -1;
static int fxundocount = -1;
static int octavelast = 1;                 // Last transpose: 1 up, -1 down
static int jumppos[MAX_CHN] = { -1, -1, -1 };  // A channel's jump asked for
static unsigned jumptime[MAX_CHN];

extern int psnum;                          // The subtune playing (gplay.c)

static int clampvalue(int value, int min, int max)
{
  if (value < min) return min;
  if (value > max) return max;
  return value;
}

// The pattern row a command goes to (see above). Returns 0 if there is none
static int fxrow(int *patt, int *row)
{
  int c = editorInfo.epchn;
  CHN *cptr = &chn[c];

  if (!isplaying())
  {
    *patt = editorUndoInfo.editorInfo[c].epnum;
    *row = editorInfo.eppos;
  }
  else if (playstarting()) return 0;
  else if (cptr->pattptr != 0x7fffffff)
  {
    *patt = cptr->pattnum;
    *row = cptr->pattptr / 4;
  }
  else
  {
    // After a pattern's last row: the first row of the next pattern, found
    // as the sequencer will find it
    unsigned char *order = songorder[psnum][c];
    int sp = cptr->songptr;

    *patt = cptr->pattnum;
    *row = 0;
    if (cptr->advance)
    {
      if (order[sp] == LOOPSONG) sp = order[sp + 1];
      if (sp >= songlen[psnum][c]) return 0;
      if ((order[sp] >= TRANSDOWN) && (order[sp] < LOOPSONG)) sp++;
      if ((order[sp] >= REPEAT) && (order[sp] < TRANSDOWN)) sp++;
      if (order[sp] >= MAX_PATT) return 0;
      *patt = order[sp];
    }
  }
  return (*row >= 0) && (*row < pattlen[*patt]);
}

// The value of the command picked: from the cursor row if the song is
// stopped and the row has that command, otherwise the value set last
static int fxcurrent(void)
{
  int patt, row;

  if ((!isplaying()) && (fxrow(&patt, &row)) && (pattern[patt][row * 4 + 2] == fxsel))
    return pattern[patt][row * 4 + 3];
  return fxvalue[fxsel];
}

// A channel's song position and row as the panel shows them: while playing
// where the playback is (a jump asked for shows at once), stopped its start
// position
static void chnposition(int c, int *pos, int *row)
{
  if (isplaying())
  {
    *pos = chn[c].songptr - 1;
    *row = chn[c].pattptr / 4;
    if (*row > pattlen[chn[c].pattnum]) *row = pattlen[chn[c].pattnum];
    if ((jumppos[c] >= 0) && (SDL_GetTicks() - jumptime[c] < JUMPWAIT)) *pos = jumppos[c];
  }
  else
  {
    *pos = editorUndoInfo.editorInfo[c].espos;
    *row = 0;
  }
  if (*pos < 0) *pos = 0;
  if (*row >= 100) *row -= 100;
}

static void fxprint(void)
{
  int c, k;

  if (!recordmode) fxsel = -1;

  for (k = FXVALUEY; k < CHNY + MAX_CHN * 2; k++)
    printblankc(FXFIRSTCOLUMN, k, CNORMAL, RX - 1 - FXFIRSTCOLUMN);

  if (fxsel >= 0)
  {
    sprintf(textbuffer, "%02X", fxcurrent());
    printtextcentered(FXCENTER, FXVALUEY, CEDIT, textbuffer);
  }
  for (k = 0; k < FXNUM; k++)
    printtextcentered(FXCENTER, PATTROWY + k, (k == fxsel) ? CTITLE : CNORMAL, fxname[k]);

  printtextcentereddown(FXCENTER, OCTAVEY, OCTAVEDOWN, CTITLE, "OCTAVE");
  if (octavelast) printtextcentereddown(FXCENTER, OCTAVEY + 1, OCTAVEDOWN, CEDIT, (octavelast > 0) ? "UP" : "DOWN");

  printtextcentereddown(FXCENTER, LOOPY, LOOPDOWN, CTITLE, "LOOP");
  if (playloop == PLAYLOOP_HIGHLIGHT)
  {
    int first, last;
    printtextcentereddown(FXCENTER, LOOPY + 1, LOOPDOWN, playhighlightrows(&first, &last) ? CEDIT : CNORMAL, "HIGHLIGHT");
  }
  else
  {
    sprintf(textbuffer, "%02X", playloop);
    printtextcentereddown(FXCENTER, LOOPY + 1, LOOPDOWN, CEDIT, textbuffer);
  }

  for (c = 0; c < MAX_CHN; c++)
  {
    int y = CHNY + c * 2;
    int pos, row;

    sprintf(textbuffer, "CHN%d", c + 1);
    printtextcentered(FXCENTER, y, chn[c].mute ? CMUTE : CTITLE, textbuffer);
    chnposition(c, &pos, &row);
    sprintf(textbuffer, "%03d/%02d", pos, row);
    printtextcentered(FXCENTER, y + 1, CEDIT, textbuffer);
  }
}

// A left click on a command picks it (in edit mode), on the one picked lets
// it go. A click on a channel mutes it (or lets it be heard again)
static void fxclick(void)
{
  int k = mousey - PATTROWY;

  if ((mousex >= CHNX) && (mousex < CHNX + CHNW) && (mousey >= CHNY) && (mousey < CHNY + MAX_CHN * 2))
  {
    mutechannel((mousey - CHNY) / 2);
    return;
  }
  if ((mousex < FXFIRSTCOLUMN) || (mousex > RX - 2) || (k < 0) || (k >= FXNUM)) return;
  if (k == fxsel)
  {
    fxsel = -1;
    return;
  }
  fxsel = k;
  if (!recordmode)
  {
    recordmode = 1;
    gui_message("Edit mode: the effect's value is entered");
  }
}

// Ends a change made with the wheel: its undo step (ed and top as they were
// before it). A control turned without a pause is one undo step
static void wheelundo(GTUNDO_OBJECT *ed, int top, int control)
{
  unsigned now = SDL_GetTicks();

  if (undoValidateUndoAreas(ed))
  {
    if ((fxlast == control) && (fxundotop == top) && (fxundocount == undoCounter - 1) && (now - fxtime < FXPAUSE))
      undoJoinStep(top);
    fxundotop = currentUndoPosition;
    fxundocount = undoCounter;
    fxlast = control;
    fxtime = now;
  }
  else undoFreeUndoObject(ed);
}

// OCTAVE: transposes by d octaves
static void octavewheel(int d)
{
  int top = currentUndoPosition;
  GTUNDO_OBJECT *ed = undoCreateEditorInfo();
  int patt = patterntranspose(d * 12);

  undoAreaSetCheckForChange(UNDO_AREA_PATTERN, patt, UNDO_AREA_DIRTY_CHECK);
  wheelundo(ed, top, CONTROL_OCTAVE);
  octavelast = (d > 0) ? 1 : -1;
  gui_message("Pattern %02X: octave %s", patt, (d > 0) ? "up" : "down");
}

// The orderlist position of the pattern d patterns after (d < 0: before)
// position pos in channel c's orderlist of subtune s, -1 if there is none
static int nextpatternpos(int s, int c, int pos, int d)
{
  int step = (d > 0) ? 1 : -1;
  int n = (d > 0) ? d : -d;

  while (n--)
  {
    do
    {
      pos += step;
      if ((pos < 0) || (pos >= songlen[s][c])) return -1;
    }
    while (songorder[s][c][pos] >= MAX_PATT);
  }
  return pos;
}

// The wheel over a channel (CHN1-3): the channel goes d patterns on in its
// orderlist
static void chnwheel(int c, int d)
{
  int pos, row, newpos;

  chnposition(c, &pos, &row);
  if (isplaying())
  {
    if ((playstarting()) || (!chn[c].advance)) return;
    newpos = nextpatternpos(psnum, c, pos, d);
    if (newpos < 0) return;
    playjump(c, newpos);
    jumppos[c] = newpos;
    jumptime[c] = SDL_GetTicks();
    return;
  }

  newpos = nextpatternpos(editorInfo.esnum, c, pos, d);
  if (newpos < 0) return;
  editorUndoInfo.editorInfo[c].espos = newpos;
  if (editorUndoInfo.editorInfo[c].esend <= newpos) editorUndoInfo.editorInfo[c].esend = 0;
  editorUndoInfo.editorInfo[c].epnum = songorder[editorInfo.esnum][c][newpos];
  if (editorInfo.epmarkchn == c) editorInfo.epmarkchn = -1;
  if ((editorInfo.epchn == c) && (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[c].epnum]))
    editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[c].epnum];
}

// Sets the value of the command picked (the wheel or MIDI CC 90): it is
// written with the command on its row (see fxrow()). Turned without a pause
// it is one undo step
static void fxset(int v)
{
  GTUNDO_OBJECT *ed;
  int top, patt, row;

  top = currentUndoPosition;
  ed = undoCreateEditorInfo();
  fxvalue[fxsel] = (unsigned char)v;
  if (fxrow(&patt, &row))
  {
    pattern[patt][row * 4 + 2] = (unsigned char)fxsel;
    pattern[patt][row * 4 + 3] = (unsigned char)v;
    undoAreaSetCheckForChange(UNDO_AREA_PATTERN, patt, UNDO_AREA_DIRTY_CHECK);
  }
  wheelundo(ed, top, fxsel);
}

// The mouse wheel over the effects panel (up = bigger): the value of the
// command picked, OCTAVE, LOOP or a channel. Returns nonzero if the
// wheel was over the panel
static int fxwheel(int d)
{
  if ((mousex < FXFIRSTCOLUMN) || (mousex > RX - 2) || (mousey < 2) || (mousey > PATTROWY + VISIBLEPATTROWS)) return 0;

  if ((mousey >= OCTAVEY) && (mousey <= OCTAVEY + 2))
  {
    octavewheel(d);
    return 1;
  }
  if ((mousey >= LOOPY) && (mousey <= LOOPY + 2))
  {
    int was = playloop;
    playloop = clampvalue(playloop + d, PLAYLOOP_HIGHLIGHT, 0xff);
    if ((playloop == PLAYLOOP_HIGHLIGHT) && (was != PLAYLOOP_HIGHLIGHT))
    {
      int first, last;
      if (playhighlightrows(&first, &last))
        gui_message("LOOP: rows %02d-%02d (the marked rows) play again and again", first, last);
      else
        gui_message("LOOP: mark rows (SHIFT+UP/DOWN or the right mouse button) to loop them");
    }
    return 1;
  }
  if ((mousey >= CHNY) && (mousey < CHNY + MAX_CHN * 2))
  {
    chnwheel((mousey - CHNY) / 2, d);
    return 1;
  }
  if (fxsel < 0) return 1;

  fxset(clampvalue(fxcurrent() + d, 0, 0xff));
  return 1;
}

// MIDI CC 90: a knob for the value of the command picked, as the wheel sets
// it. The knob's turn (0-127) spans the values that command uses: $00-$FF
// for the bytes (CLEAR, DECAY = AD, SUSTAIN = SR, REGISTER = waveform,
// CONTROL, CUTOFF), $0-$F for VOLUME, and 1:1 $00-$7F for the table and
// speed table indexes (UP, DOWN, TONE, VIBE, WAVE, PULSE, FILTER, FUNK) and
// TEMPO. The wheel still sets every value one by one
void retro_fxknob(int value)
{
  int v;

  if (fxsel < 0)
  {
    gui_message("MIDI CC 90: click an effect in the middle panel first (edit mode)");
    return;
  }
  value = clampvalue(value, 0, 127);
  switch (fxsel)
  {
    case CMD_DONOTHING:
    case CMD_SETAD:
    case CMD_SETSR:
    case CMD_SETWAVE:
    case CMD_SETFILTERCTRL:
    case CMD_SETFILTERCUTOFF:
    v = (value * 0xff + 63) / 127;
    break;

    case CMD_SETMASTERVOL:
    v = (value * 0x0f + 63) / 127;
    break;

    default:
    v = value;
    break;
  }
  fxset(v);
}

// The bottom rows: OCTAVE, PLAYING/STOPPED, MIDI INPUT, STEPS and RESO, two
// and a half columns apart (as Scott laid them out), each value under the
// middle of its title (MIDI INPUT's under its start). RESO ends under
// channel 3's command column. The message area is at the right, under the
// song info (from the C of COPYR.), the table view lock "U" in the corner
#define PLAYCENTER 14
// (MIDI INPUT a column left of where it was: "MIDI INPUT 1" is longer)
#define INPUTCOLUMN 19
#define INPUTWIDTH 12
#define STEPSCENTER 35
#define STEPSCOLUMN (STEPSCENTER - 3)
#define STEPSWIDTH 6
#define RESOCENTER 42
#define RESOCOLUMN (RESOCENTER - 2)
#define RESOWIDTH 5
// Under CHN3: BPM and the speed multiplier (see bpmwheel(), multwheel())
#define SPDCOLUMN (FXCENTER - 4)
#define SPDWIDTH 9
#define MSGCOLUMN RX
#define MSGWIDTH (MAX_COLUMNS - 2 - MSGCOLUMN)
#define LOCKCOLUMN (MAX_COLUMNS - 1)

// "POS xx" in the orderlist title
#define POSCOLUMN (RX + 27)
#define POSWIDTH 6

// The title bar (top row): the program and song name, then from column TBX
// on the settings that a click switches: fine vibrato, pulse and realtime
// optimization, PAL/NTSC, SID model, hard restart ADSR, speed multiplier,
// interpolation and reSID-fp. At the right end "SID Designer" (on the SID
// designer: "Tracker") switches between the two
#define TBX 48
#define TB_FV (TBX + 0)
#define TB_PO (TBX + 3)
#define TB_RO (TBX + 6)
#define TB_CLOCK (TBX + 9)
#define TB_MODEL (TBX + 14)
#define TB_HR (TBX + 19)        // "HR:" then the 4 digits
#define TB_MULT (TBX + 27)
#define TB_INT (TBX + 32)
#define TB_FP (TBX + 36)

// The tempo in beats per minute (BPM), right before FV. One beat = one
// highlighting step (SHIFT+M / N, 4 rows unless changed), as in other
// trackers: tempo 6 on PAL is 125 BPM
#define TB_BPMWIDTH 9
#define TB_BPM (TBX - 2 - TB_BPMWIDTH)

extern unsigned char funktable[2];         // Funktempo (gplay.c)

// Frames per row the song starts with: 6 (times the speed multiplier), the
// tempo instrument's ($3F: its AD, as the player takes it), or a tempo
// command on the first row of the subtune's first patterns
static double starttempo(void)
{
  double frames = editorInfo.multiplier ? 6 * editorInfo.multiplier : 6;
  int c;

  if ((instr[MAX_INSTR-1].ad >= 2) && (!(instr[MAX_INSTR-1].ptr[WTBL]))) frames = instr[MAX_INSTR-1].ad;
  for (c = 0; c < MAX_CHN; c++)
  {
    unsigned char *order = songorder[editorInfo.esnum][c];
    int e = 0;
    unsigned char *row;

    while ((e < songlen[editorInfo.esnum][c]) && (order[e] >= MAX_PATT) && (order[e] < LOOPSONG)) e++;
    if ((e >= songlen[editorInfo.esnum][c]) || (order[e] >= MAX_PATT) || (!pattlen[order[e]])) continue;
    row = &pattern[order[e]][0];
    if ((row[2] == CMD_SETTEMPO) && ((row[3] & 0x7f) >= 3)) return row[3] & 0x7f;
    if ((row[2] == CMD_FUNKTEMPO) && (row[3]) && (row[3] <= MAX_TABLELEN))
      return (ltable[STBL][row[3]-1] + rtable[STBL][row[3]-1]) / 2.0;
  }
  return frames;
}

static double currentbpm(void);

#ifdef GT_PLUGIN
#include "plugin/gtplugin.h"
// The song's own tempo, without the host (DAW SYNC dialog)
double retro_songbpm(void)
{
  return currentbpm();
}
// The title bar's SYNC: where it is (set when printed)
static int tbsyncx = -1;
// The plugin's menu bar (no menu bar of the system in a plugin): a right
// click on the title bar shows LOAD, SAVE, IMPORT, EXPORT, EDIT and CLEAR there
// instead, each a dropdown. Then, as in a system's menu bar, the mouse over
// an item opens its dropdown (no click needed), and moving along the bar
// opens the others. Letting go of the right button after holding it or
// moving chooses the dropdown's entry under the mouse, or with none there
// puts the title bar back (as a system's context menu does). A quick right
// click without moving leaves the bar shown, to be clicked: then it goes
// when the dropdown closes (something chosen in it, a click elsewhere) or,
// with no dropdown open, at a click elsewhere.
// A host's editor window may not report a left click while the right button
// is down, so the standalone program's way (hold the right button, click
// with the left) isn't needed
#define TB_MENUS 6
static const char *tbmenuname[TB_MENUS] = { "LOAD", "SAVE", "IMPORT", "EXPORT", "EDIT", "CLEAR" };
static int tbmenux[TB_MENUS];
static int tbmenuopen = 0;        // the menu bar is shown
static int tbmenuheld = 0;        // the right button that showed it is still down
static int tbmenupressx = 0;      // where it was pressed
static int tbmenumoved = 0;       // the mouse has moved since
static int tbmenudrop = -1;       // the item whose dropdown is open, -1 none
static Uint32 tbmenupresstime = 0; // when the right button was pressed
// A right click shorter than this (without moving) leaves the menu bar shown
#define TBMENUCLICKMS 400

// The menu at column x of the menu bar, -1 if none
static int tbmenuat(int x)
{
  int m;

  for (m = 0; m < TB_MENUS; m++)
  {
    if ((x >= tbmenux[m] - 1) && (x <= tbmenux[m] + (int)strlen(tbmenuname[m]))) return m;
  }
  return -1;
}

// Opens item m's dropdown (another one open closes)
static void tbmenuchoose(int m)
{
  tbmenudrop = m;
  gui_openfilemenu(m, tbmenux[m]);
}

static void tbmenuclose(void)
{
  tbmenuopen = 0;
  tbmenuheld = 0;
  tbmenudrop = -1;
}

// Once per frame (the mouse as getkey() read it last): shows, opens or
// hides the menu bar
static void tbmenuupdate(void)
{
  int pressed = mouseb & ~prevmouseb;
  int m;

  if (eamode)
  {
    tbmenuclose();
    return;
  }
  if (!tbmenuopen)
  {
    if ((pressed & MOUSEB_RIGHT) && (mousey == 0))
    {
      int mx = 1;

      for (m = 0; m < TB_MENUS; m++)
      {
        tbmenux[m] = mx;
        mx += (int)strlen(tbmenuname[m]) + 3;
      }
      tbmenuopen = 1;
      tbmenuheld = 1;
      tbmenupressx = mousex;
      tbmenupresstime = SDL_GetTicks();
      tbmenumoved = 0;
      tbmenudrop = -1;
    }
    return;
  }
  if ((mousey != 0) || (mousex != tbmenupressx)) tbmenumoved = 1;
  // (The dropdown has the mouse buttons: the right one as held now)
  if ((tbmenuheld) && (!(gui_mousebuttonsheld() & MOUSEB_RIGHT)))
  {
    tbmenuheld = 0;
    // Let go after holding or moving: the entry under the mouse is chosen;
    // nothing chosen, the title bar comes back
    if ((tbmenumoved) || (SDL_GetTicks() - tbmenupresstime >= TBMENUCLICKMS))
    {
      int cmd = (tbmenudrop >= 0) ? gui_filemenuhovered() : -1;

      if (cmd == GTCMD_OPENFILE) cmd_postfile(cmd, gui_filemenuhoveredpath());
      else if (cmd >= 0) cmd_post(cmd);
      gui_closefilemenu();
      tbmenuclose();
      return;
    }
  }
  m = (mousey == 0) ? tbmenuat(mousex) : -1;

  // A dropdown is open (the mouse buttons go to it): the mouse over another
  // item opens that one instead. When it closes the menu bar goes too
  if (tbmenudrop >= 0)
  {
    if (gui_filemenushown() < 0) tbmenuclose();
    else if ((m >= 0) && (m != tbmenudrop)) tbmenuchoose(m);
    return;
  }
  // The mouse over an item opens it, once it has moved (a right click
  // without moving only shows the menu bar); a click on it too
  if ((m >= 0) && ((tbmenumoved) || (pressed & MOUSEB_LEFT)))
  {
    tbmenuchoose(m);
    return;
  }
  // Any other click hides it
  if ((pressed) && (!tbmenuheld)) tbmenuclose();
}
#endif

// The tempo now (frames a row): while playing the cursor channel's
// (funktempo: the average of the two), stopped the one the song starts with
static double nowtempo(void)
{
  if ((isplaying()) && (!playstarting()))
  {
    CHN *cptr = &chn[editorInfo.epchn];
    if (cptr->tempo >= 2) return cptr->tempo + 1;
    return (funktable[0] + funktable[1] + 2) / 2.0;
  }
  return starttempo();
}

// BPM at speed multiplier m (0 = 25 Hz) and a tempo of f frames a row. One
// beat = one highlighting step (STEPS of rows)
static double tempobpm(int m, double f)
{
  double fps = editorInfo.ntsc ? 60.0 : 50.0;

  if (m) fps *= m;
  else fps /= 2;
  if (f < 1) f = 1;
  return fps * 60.0 / (f * (stepsize > 0 ? stepsize : 4));
}

// The tempo now in beats per minute
static double currentbpm(void)
{
  return tempobpm(editorInfo.multiplier, nowtempo());
}

// The speed multiplier as BPM shows it: X1-X16, or 25HZ
static const char *multname(int m)
{
  // (Two of them in one message: two buffers in turn)
  static char text[2][8];
  static int turn = 0;

  turn ^= 1;
  if (m) sprintf(text[turn], "X%d", m);
  else strcpy(text[turn], "25HZ");
  return text[turn];
}

// BPM under CHN3 (standalone and plugin, every RESO): the tempo, then the
// speed multiplier ("framespeed", the title bar's): "150 X2". The wheel over
// the BPM goes through the tempos the multiplier has, over the X value
// through the multipliers; the left / right button does one step up / down.
// The plugin shows SYNC there instead while it plays at the DAW's tempo (the
// default); a click on the title BPM (or on SYNC) switches to BPM, the song's
// own tempo and multiplier as in the standalone program, and back.
// Where the X value starts (set when printed)
static int bpmmultcolumn = -1;

#ifdef GT_PLUGIN
// SYNC: following the DAW at its tempo (rows on its beats), BPM shows SYNC
static int bpmsync(void)
{
  return (gtsync_enabled) && (!gtsync_bpmmode);
}
#endif

// The mouse on BPM: 1 = on the tempo, 2 = on the multiplier, 3 = on the
// title (plugin: SYNC / BPM switch; SYNC itself too), 0 = none of them
static int overbpm(void)
{
  if ((mousey < 35) || (mousey > 36) || (mousex < SPDCOLUMN) || (mousex >= SPDCOLUMN + SPDWIDTH)) return 0;
#ifdef GT_PLUGIN
  if ((mousey == 35) || (bpmsync())) return 3;
#endif
  if ((mousey == 36) && (bpmmultcolumn >= 0) && (mousex >= bpmmultcolumn)) return 2;
  return 1;
}

#define CONTROL_BPM (FXNUM + 1)
#define CONTROL_MULT (FXNUM + 2)
#define MAXMULTIPLIER 16                   // The speed multiplier goes up to 16x

// The pattern channel c starts the current subtune with, -1 if none
static int firstpattern(int c)
{
  unsigned char *order = songorder[editorInfo.esnum][c];
  int e = 0;

  while ((e < songlen[editorInfo.esnum][c]) && (order[e] >= MAX_PATT) && (order[e] < LOOPSONG)) e++;
  if ((e >= songlen[editorInfo.esnum][c]) || (order[e] >= MAX_PATT) || (!pattlen[order[e]])) return -1;
  return order[e];
}

// The tempo (frames per row) the song starts with, as the tempo command Fxx
// on the song's first row: the tempo (or funktempo) command there gets it,
// else one goes into the first track whose command column is empty there.
// The tempo instrument ($3F, RESO's mark too) gets it as well, so that the
// two agree. Returns 1 with Fxx there, 2 with only the tempo instrument, 0
// if neither could take it
static int setstarttempo(int f)
{
  int freep = -1, done = 0;
  int c;

  for (c = 0; (c < MAX_CHN) && (!done); c++)
  {
    int p = firstpattern(c);
    unsigned char *row;

    if (p < 0) continue;
    row = &pattern[p][0];
    if (((row[2] == CMD_SETTEMPO) && ((row[3] & 0x7f) >= 3)) ||
      ((row[2] == CMD_FUNKTEMPO) && (row[3]) && (row[3] <= MAX_TABLELEN)))
    {
      undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
      if (row[2] == CMD_FUNKTEMPO) row[3] = 0;
      row[2] = CMD_SETTEMPO;
      row[3] = (row[3] & 0x80) | f;
      done = 1;
    }
    else if ((freep < 0) && (!row[2]) && (!row[3])) freep = p;
  }
  if ((!done) && (freep >= 0))
  {
    undoAreaSetCheckForChange(UNDO_AREA_PATTERN, freep, UNDO_AREA_DIRTY_CHECK);
    pattern[freep][2] = CMD_SETTEMPO;
    pattern[freep][3] = f;
    done = 1;
  }
  if ((instr[MAX_INSTR-1].ad >= 2) && (!(instr[MAX_INSTR-1].ptr[WTBL])))
  {
    undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, MAX_INSTR-1, UNDO_AREA_DIRTY_CHECK);
    instr[MAX_INSTR-1].ad = f;
    if (!done) done = 2;
  }
  return done;
}

// Tempo f for the song's start (setstarttempo()) and, while playing, every
// channel at once
static int applytempo(int f)
{
  int stored = setstarttempo(f);
  int c;

  if (isplaying())
  {
    sound_lockplayer();
    for (c = 0; c < MAX_CHN; c++) chn[c].tempo = f - 1;
    sound_unlockplayer();
  }
  return stored;
}

// The highest HR/gate timer of the instruments the patterns use, instrument
// 1 (each channel starts with it) and the cursor's (notes played get it):
// the player reads a channel's next row when the channel's frame counter,
// going down from the tempo, reaches the gate timer of its instrument, so a
// tempo (frames a row) must be more than that, or the channel stops at that
// row (the C64 player too). The number of the instrument goes to *ins
static int highestgatetimer(int *ins)
{
  unsigned char used[MAX_INSTR];
  int p, r, i, g = -1;

  memset(used, 0, sizeof used);
  used[1] = 1;
  if ((editorInfo.einum > 0) && (editorInfo.einum < MAX_INSTR - 1)) used[editorInfo.einum] = 1;
  for (p = 0; p < MAX_PATT; p++)
  {
    for (r = 0; r < pattlen[p]; r++)
    {
      int n = pattern[p][r*4+1];
      if ((n > 0) && (n < MAX_INSTR)) used[n] = 1;
    }
  }
  *ins = 1;
  for (i = 1; i < MAX_INSTR; i++)
  {
    if ((used[i]) && ((instr[i].gatetimer & 0x3f) > g))
    {
      g = instr[i].gatetimer & 0x3f;
      *ins = i;
    }
  }
  return (g < 0) ? 0 : g;
}

// The fewest frames a row: 3 (the player's least) and more than the highest
// gate timer
static int fastesttempo(int *gatelimited, int *ins)
{
  int g = highestgatetimer(ins) + 1;

  *gatelimited = (g > 3);
  return (g > 3) ? g : 3;
}

// The tempo that plays bpm at speed multiplier m (the nearest; at least the
// fastest, at most $7F)
static int bpmtempo(double bpm, int m, int fastest)
{
  double fps = editorInfo.ntsc ? 60.0 : 50.0;
  int f;

  if (m) fps *= m;
  else fps /= 2;
  if (bpm <= 0.0) return fastest;
  f = (int)(fps * 60.0 / (bpm * (stepsize > 0 ? stepsize : 4)) + 0.5);
  return clampvalue(f, fastest, 0x7f);
}

#ifdef GT_PLUGIN
// While following the DAW in SYNC the rows go with its beats, at its tempo
// (in BPM the song keeps its own while the DAW plays)
static int bpmfollowing(void)
{
  return (bpmsync()) && (gtsync_following()) && (gtsync_hostbpm() > 0.0);
}

static double dawbpm(void)
{
  return gtsync_hostbpm();
}

// The title BPM (or SYNC) clicked: SYNC <-> BPM. Following the DAW goes on
// (switched on if the DAW Sync dialog had it off); while the DAW plays the
// song goes to the place the DAW's position has now
static void bpmswitch(void)
{
  gtsync_bpmmode = bpmsync() ? 1 : 0;
  gtsync_enabled = 1;
  gtsync_requestresync();
  if (gtsync_bpmmode)
    gui_message("BPM: the song's own tempo, %.1f BPM at %s; the DAW's play, stop and position still lead",
      currentbpm(), multname(editorInfo.multiplier));
  else
    gui_message("SYNC: the song plays at the DAW's tempo, its rows on the DAW's beats (click BPM for its own)");
}
#else
static int bpmfollowing(void)
{
  return 0;
}

static double dawbpm(void)
{
  return 0.0;
}
#endif

// BPM: the wheel goes a step faster or slower (CTRL: two steps) through
// every tempo the speed multiplier has: one frame a row less or more, from
// the fastest (3 frames, or more than the gate timers) to $7F. The
// multiplier stays (the X value next to BPM changes it). The tempo goes into
// the song as the tempo command Fxx on its first row (setstarttempo()), and
// while playing every channel gets it at once. While the plugin follows the
// DAW the rows go with the DAW's beats: the tempo then sets how many frames
// a row has (how fast tables and vibrato go along the rows), and it is what
// the song plays at without the DAW
static void bpmwheel(int d)
{
  GTUNDO_OBJECT *ed;
  double now = nowtempo();
  int cur = (int)(now + 0.5);
  int m = editorInfo.multiplier;
  int top, f, stored, gatelimited, ins, fastest;
  double bpm;

  fastest = fastesttempo(&gatelimited, &ins);
  // Up (d > 0) is faster: fewer frames a row
  f = clampvalue(cur - d, fastest, 0x7f);
  if ((f == cur) && (now == (double)cur))
  {
    bpm = tempobpm(m, now);
    if (d < 0) gui_message("%.1f BPM (F%02X) is the slowest at %s", bpm, f, multname(m));
    else if (gatelimited)
      gui_message("%.1f BPM (F%02X) is the fastest at %s: instrument %02X has HR/gate timer %02X", bpm, f,
        multname(m), ins, instr[ins].gatetimer & 0x3f);
    else gui_message("%.1f BPM (F%02X) is the fastest at %s", bpm, f, multname(m));
    return;
  }
  top = currentUndoPosition;
  ed = undoCreateEditorInfo();
  stored = applytempo(f);
  wheelundo(ed, top, CONTROL_BPM);
  bpm = tempobpm(m, f);
  if (bpmfollowing())
    gui_message("Song %.1f BPM (F%02X, %d frames a row at %s); SYNC plays the DAW's tempo", bpm, f, f, multname(m));
  else if (!stored)
    gui_message("%.1f BPM (%d frames a row at %s) until stopped: no room for F%02X on row 00", bpm, f, multname(m), f);
  else
    gui_message("%.1f BPM: F%02X (%d frames a row at %s)", bpm, f, f, multname(m));
}

// The speed multiplier ("framespeed", 0 = 25 Hz, up to 16x) becomes m: also
// while playing (the sound goes on). The tempo stays, so the song plays that
// much faster or slower and its tables, vibrato... with it (BPM shows it).
// While the plugin follows the DAW (SYNC) the rows stay with the DAW's beats:
// then the tempo becomes the one that plays the DAW's BPM at the new
// multiplier, so each row gets that many more (or fewer) frames and the
// tables, vibrato... go that much faster along the rows. One undo step a
// turn of the wheel. The title bar's multiplier and SHIFT+F5 / F6 come here
void retro_setframespeed(int m)
{
  int top = currentUndoPosition;
  int old = editorInfo.multiplier;
  int gatelimited, ins, f = 0, follow = bpmfollowing();
  double hostbpm = 0.0;

  m = clampvalue(m, 0, MAXMULTIPLIER);
  if (m == old)
  {
    if (m) gui_message("%s is the fastest speed multiplier", multname(m));
    else gui_message("25 Hz is the slowest speed multiplier");
    return;
  }
  if (follow)
  {
    hostbpm = dawbpm();
    f = bpmtempo(hostbpm, m, fastesttempo(&gatelimited, &ins));
  }
  // A new start tempo goes into the song: one undo step with the multiplier
  if ((follow) && ((int)(starttempo() + 0.5) != f))
  {
    GTUNDO_OBJECT *ed = undoCreateEditorInfo();
    editorInfo.multiplier = m;
    multipliersync();
    applytempo(f);
    wheelundo(ed, top, CONTROL_MULT);
  }
  else
  {
    undoCreateEditorInfoBackup();
    editorInfo.multiplier = m;
    multipliersync();
    if (follow) applytempo(f);
    undoAddEditorSettingsToList();
  }
  if (follow)
    gui_message("%s: %d frames a row (F%02X) at the DAW's %.1f BPM", multname(m), f, f, hostbpm);
  else
    gui_message("%s: %.1f BPM (%s before: %.1f)", multname(m), currentbpm(), multname(old), tempobpm(old, nowtempo()));
}

// The X value next to BPM: the wheel / a click goes d multipliers on
static void multwheel(int d)
{
  retro_setframespeed(clampvalue((int)editorInfo.multiplier + d, 0, MAXMULTIPLIER));
}

static const char *titlebarlabel(void)
{
  return gui_designershown() ? "Tracker" : "SID Designer";
}

// Starts playing like F1-F3 (SHIFT: the other follow way)
static void retroplay(int mode)
{
  initsong(editorInfo.esnum, mode);
  followplay = followmode ^ shiftpressed;
  followsuspended = 0;
}

// Prints the title bar on the top row. The SID designer shows it too (in
// both interfaces)
void retro_printtitlebar(void)
{
  int cc = cursorcolortable[cursorflash];
  int fg_active = 7;
  int fg_inactive = 8;
  const char *label = titlebarlabel();

  printblankc(0, 0, 15+16, MAX_COLUMNS);

  // The BPM, then the program and song name up to it (a name too long
  // without the version number)
  {
    double bpm = currentbpm();
    char text[16];
    int whole;
    int x;

#ifdef GT_PLUGIN
    // DAW SYNC in SYNC: the song plays at the host's tempo
    if ((bpmsync()) && (gtsync_hostbpm() > 0.0)) bpm = gtsync_hostbpm();
#endif
    whole = (int)(bpm + 0.5);

    if ((bpm >= 1000.0) || ((bpm - whole < 0.05) && (whole - bpm < 0.05)))
      snprintf(text, sizeof text, "%d BPM", whole);
    else
      snprintf(text, sizeof text, "%.1f BPM", bpm);
    x = TB_BPM + TB_BPMWIDTH - (int)strlen(text);
    printtext(x, 0, 15+16, text);
#ifdef GT_PLUGIN
    // SYNC before it: green while following the host's transport, white
    // when on, grey when off. A click opens the DAW SYNC settings
    x -= 5;
    tbsyncx = x;
    printtext(x, 0, (gtsync_following() ? 13 : gtsync_enabled ? fg_active : fg_inactive) + 16, "SYNC");
#endif

    if (!strlen(loadedsongfilename))
      sprintf(textbuffer, "%s", programname);
    else
    {
      sprintf(textbuffer, "%s - %s", programname, gt_basename(loadedsongfilename));
      if ((int)strlen(textbuffer) > x - 1)
      {
        const char *v = strrchr(programname, ' ');
        int n = v ? (int)(v - programname) : (int)strlen(programname);
        sprintf(textbuffer, "%.*s - %s", n, programname, gt_basename(loadedsongfilename));
      }
    }
    textbuffer[x - 1] = 0;
    printtext(0, 0, 15+16, textbuffer);
  }

  printtext(TB_FV, 0, fg_inactive+16, "FV PO RO");

  if (editorInfo.finevibrato)
    printtext(TB_FV, 0, fg_active+16, "FV");

  if (editorInfo.optimizepulse)
    printtext(TB_PO, 0, fg_active+16, "PO");

  if (editorInfo.optimizerealtime)
    printtext(TB_RO, 0, fg_active+16, "RO");

  if (editorInfo.ntsc)
    printtext(TB_CLOCK, 0, fg_active+16, "NTSC");
  else
    printtext(TB_CLOCK, 0, fg_active+16, " PAL");

  if (!editorInfo.sidmodel)
    printtext(TB_MODEL, 0, fg_active+16, "6581");
  else
    printtext(TB_MODEL, 0, fg_active+16, "8580");

  sprintf(textbuffer, "HR:%04X", editorInfo.adparam);
  printtext(TB_HR, 0, fg_active+16, textbuffer);
  if (eamode) printbg(TB_HR + 3 + editorInfo.eacolumn, 0, cc, 1);

  if (editorInfo.multiplier)
  {
    sprintf(textbuffer, "%2dx", editorInfo.multiplier);
    printtext(TB_MULT, 0, fg_active+16, textbuffer);
  }
  else printtext(TB_MULT, 0, fg_active+16, "25Hz");

  printtext(TB_INT, 0, fg_inactive+16, "INT FP");

  if (interpolate & 1) {
    printtext(TB_INT, 0, fg_active+16, "INT");
  }

  if (interpolate & 2) {
    printtext(TB_FP, 0, fg_active+16, "FP");
  }

  printtext(MAX_COLUMNS - (int)strlen(label), 0, 15+16, label);
}

// A left click on the title bar at column x: switches the setting there, or
// between the tracker and the SID designer
void retro_titlebarclick(int x)
{
#ifdef GT_PLUGIN
  if ((tbsyncx >= 0) && (x >= tbsyncx) && (x <= tbsyncx + 3))
  {
    gui_opendawsync();
    return;
  }
#endif
  if ((x >= TB_FV) && (x <= TB_FV + 1))
  {
    undoCreateEditorInfoBackup();
    editorInfo.finevibrato ^= 1;
    undoAddEditorSettingsToList();
  }
  if ((x >= TB_PO) && (x <= TB_PO + 1))
  {
    undoCreateEditorInfoBackup();
    editorInfo.optimizepulse ^= 1;
    undoAddEditorSettingsToList();
  }
  if ((x >= TB_RO) && (x <= TB_RO + 1))
  {
    undoCreateEditorInfoBackup();
    editorInfo.optimizerealtime ^= 1;
    undoAddEditorSettingsToList();
  }
  if ((x >= TB_CLOCK) && (x <= TB_CLOCK + 3))
  {
    undoCreateEditorInfoBackup();
    editorInfo.ntsc ^= 1;
    undoAddEditorSettingsToList();
    do_sound_init();
  }
  if ((x >= TB_MODEL) && (x <= TB_MODEL + 3))
  {
    undoCreateEditorInfoBackup();
    editorInfo.sidmodel ^= 1;
    undoAddEditorSettingsToList();
    do_sound_init();
  }
  if ((x >= TB_HR + 3) && (x <= TB_HR + 6)) gui_edithradsr();
  // The speed multiplier: the left half fewer, the right half more (with
  // undo, see retro_setframespeed())
  if ((x >= TB_MULT) && (x <= TB_MULT + 1)) prevmultiplier();
  if ((x >= TB_MULT + 2) && (x <= TB_MULT + 3)) nextmultiplier();
  if ((x >= TB_INT) && (x <= TB_INT + 2))
  {
    interpolate ^= 1;
    interpolate &= 1 + (interpolate << 1);  // turn off FP if INT is 0
    stopsong();
    do_sound_init();
  }
  if ((x >= TB_FP) && (x <= TB_FP + 1))
  {
    interpolate ^= 2;
    interpolate |= interpolate >> 1;  // turn on INT if FP is 1
    stopsong();
    do_sound_init();
  }
  if (x >= MAX_COLUMNS - (int)strlen(titlebarlabel())) cmd_post(GTCMD_DESIGNER);
}

void retro_printstatus(void)
{
  int c, d, color, color2;
  int cc = cursorcolortable[cursorflash];
  menu = 0;

#ifdef GT_PLUGIN
  tbmenuupdate();
  menu = tbmenuopen;
  if (!menu)
    retro_printtitlebar();
  else
  {
    int m;

    printblankc(0, 0, 15+16, MAX_COLUMNS);
    for (m = 0; m < TB_MENUS; m++)
      printtext(tbmenux[m], 0, 15+16, tbmenuname[m]);
    // The item whose dropdown is open: highlighted
    if (tbmenudrop >= 0) printbg(tbmenux[tbmenudrop] - 1, 0, 9, (int)strlen(tbmenuname[tbmenudrop]) + 2);
  }
#else
  if ((mouseb > MOUSEB_LEFT) && (mousey <= 1) && (!eamode)) menu = 1;

  if (!menu)
    retro_printtitlebar();
  else
  {
    // VIEW = a menu with the SID designer and the view settings
    printblankc(0, 0, 15+16, MAX_COLUMNS);
    printtext(0, 0, 15+16, " PLAY | PLAYPOS | PLAYPATT | STOP | LOAD | SAVE | PACK/RL | HELP | CLEAR | QUIT | A-A+ | FULL | VIEW");
  }
#endif

  // Following the playback is done by followplayback() in the main loop

  for (c = 0; c < MAX_CHN; c++)
  {
    sprintf(textbuffer, "CHN %d PATT.%02X", c+1, editorUndoInfo.editorInfo[c].epnum);
    printtext(2+c*15, 2, CTITLE, textbuffer);

    for (d = 0; d < VISIBLEPATTROWS; d++)
    {
      int p = editorInfo.epview+d;
      color = CNORMAL;
      if ((editorUndoInfo.editorInfo[c].epnum == chn[c].pattnum) && (isplaying()))
      {
        int chnrow = chn[c].pattptr / 4;
        if (chnrow > pattlen[chn[c].pattnum]) chnrow = pattlen[chn[c].pattnum];
        if (chnrow == p) color = CPLAYING;
      }

      if (chn[c].mute) color = CMUTE;
      if (p == editorInfo.eppos) color = CEDIT;
      if ((p < 0) || (p > pattlen[editorUndoInfo.editorInfo[c].epnum]))
      {
        sprintf(textbuffer, "             ");
      }
      else
      {
        if (!(patterndispmode & 1))
        {
          if (p < 100)
            sprintf(textbuffer, " %02d", p);
          else
            sprintf(textbuffer, "%03d", p);
        }
        else
          sprintf(textbuffer, " %02X", p);

        if (pattern[editorUndoInfo.editorInfo[c].epnum][p*4] == ENDPATT)
        {
          sprintf(&textbuffer[3], " PATT. END");
          if (color == CNORMAL) color = CCOMMAND;
        }
        else
        {
          sprintf(&textbuffer[3], " %s %02X%01X%02X",
            notename[pattern[editorUndoInfo.editorInfo[c].epnum][p*4]-FIRSTNOTE],
            pattern[editorUndoInfo.editorInfo[c].epnum][p*4+1],
            pattern[editorUndoInfo.editorInfo[c].epnum][p*4+2],
            pattern[editorUndoInfo.editorInfo[c].epnum][p*4+3]);
          if (patterndispmode & 2)
          {
            if (!pattern[editorUndoInfo.editorInfo[c].epnum][p*4+1])
              memset(&textbuffer[8], '.', 2);
            if (!pattern[editorUndoInfo.editorInfo[c].epnum][p*4+2])
              memset(&textbuffer[10], '.', 3);
          }
        }
      }
      textbuffer[3] = 0;
      if (p%stepsize)
      {
        printtext(2+c*15, PATTROWY+d, CNORMAL, textbuffer);
      }
      else
      {
        printtext(2+c*15, PATTROWY+d, CCOMMAND, textbuffer);
      }
      if (color == CNORMAL)
        color2 = CCOMMAND;
      else
        color2 = color;
      printtext(6+c*15, PATTROWY+d, color2, &textbuffer[4]);
      printtext(10+c*15, PATTROWY+d, color, &textbuffer[8]);
      printtext(12+c*15, PATTROWY+d, color2, &textbuffer[10]);
      printtext(13+c*15, PATTROWY+d, color, &textbuffer[11]);
      if ((c == editorInfo.epmarkchn) || ((patternmarkedall()) && (p < pattlen[editorUndoInfo.editorInfo[c].epnum])))
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          if ((p >= editorInfo.epmarkstart) && (p <= editorInfo.epmarkend))
            printbg(2+c*15+4, PATTROWY+d, 1, 9);
        }
        else
        {
          if ((p <= editorInfo.epmarkstart) && (p >= editorInfo.epmarkend))
            printbg(2+c*15+4, PATTROWY+d, 1, 9);
        }
      }
      if ((color == CEDIT) && (editorInfo.editmode == EDIT_PATTERN) && (editorInfo.epchn == c))
      {
        switch(editorInfo.epcolumn)
        {
          case 0:
          if (!eamode) printbg(2+c*15+4, PATTROWY+d, cc, 3);
          break;

          default:
          if (!eamode) printbg(2+c*15+7+editorInfo.epcolumn, PATTROWY+d, cc, 1);
          break;
        }
      }
    }
  }

  fxprint();

  sprintf(textbuffer, "CHN ORDERLIST (SUBTUNE %02X, POS %02X)", editorInfo.esnum, editorInfo.eseditpos);
  printtext(RX, 2, CTITLE, textbuffer);
  printtext(ORDERPLUSX, 2, CEDIT, "+");
  printtext(ORDERMINUSX, 2, CEDIT, "-");
  for (c = 0; c < MAX_CHN; c++)
  {
    sprintf(textbuffer, " %d ", c+1);
    printtext(RX, 3+c, 15, textbuffer);
    for (d = 0; d < VISIBLEORDERLIST; d++)
    {
      int p = editorInfo.esview+d;
      color = CNORMAL;
      if (isplaying())
      {
        int chnpos = chn[c].songptr;
        chnpos--;
        if (chnpos < 0) chnpos = 0;
        if ((p == chnpos) && (chn[c].advance)) color = CPLAYING;
      }
      if (p == editorUndoInfo.editorInfo[c].espos) color = CEDIT;
      if ((editorUndoInfo.editorInfo[c].esend) && (p == editorUndoInfo.editorInfo[c].esend)) color = CEDIT;

      if ((p < 0) || (p > (songlen[editorInfo.esnum][c]+1)) || (p > MAX_SONGLEN+1))
      {
        sprintf(textbuffer, "   ");
      }
      else
      {
        if (songorder[editorInfo.esnum][c][p] < LOOPSONG)
        {
          if ((songorder[editorInfo.esnum][c][p] < REPEAT) || (p >= songlen[editorInfo.esnum][c]))
          {
            sprintf(textbuffer, "%02X ", songorder[editorInfo.esnum][c][p]);
            if ((p >= songlen[editorInfo.esnum][c]) && (color == CNORMAL)) color = CCOMMAND;
          }
          else
          {
            if (songorder[editorInfo.esnum][c][p] >= TRANSUP)
            {
              sprintf(textbuffer, "+%01X ", songorder[editorInfo.esnum][c][p]&0xf);
              if (color == CNORMAL) color = CCOMMAND;
            }
            else
            {
              if (songorder[editorInfo.esnum][c][p] >= TRANSDOWN)
              {
                sprintf(textbuffer, "-%01X ", 16-(songorder[editorInfo.esnum][c][p] & 0x0f));
                if (color == CNORMAL) color = CCOMMAND;
              }
              else
              {
                sprintf(textbuffer, "R%01X ", (songorder[editorInfo.esnum][c][p]+1) & 0x0f);
                if (color == CNORMAL) color = CCOMMAND;
              }
            }
          }
        }
        if (songorder[editorInfo.esnum][c][p] == LOOPSONG)
        {
          sprintf(textbuffer, "RST");
          if (color == CNORMAL) color = CCOMMAND;
        }
      }
      printtext(RX+4+d*3, 3+c, color, textbuffer);
      if (c == editorInfo.esmarkchn)
      {
        if (editorInfo.esmarkstart <= editorInfo.esmarkend)
        {
          if ((p >= editorInfo.esmarkstart) && (p <= editorInfo.esmarkend))
          {
            if (p != editorInfo.esmarkend)
              printbg(RX+4+d*3, 3+c, 1, 3);
            else
              printbg(RX+4+d*3, 3+c, 1, 2);
          }
        }
        else
        {
          if ((p <= editorInfo.esmarkstart) && (p >= editorInfo.esmarkend))
          {
            if (p != editorInfo.esmarkstart)
              printbg(RX+4+d*3, 3+c, 1, 3);
            else
              printbg(RX+4+d*3, 3+c, 1, 2);
          }
        }
      }
      if ((p == editorInfo.eseditpos) && (editorInfo.editmode == EDIT_ORDERLIST) && (editorInfo.eschn == c))
      {
        if (!eamode) printbg(RX+4+d*3+editorInfo.escolumn, 3+c, cc, 1);
      }
    }
  }

  sprintf(textbuffer, "INSTRUMENT NUM. %02X  %-16s", editorInfo.einum, instr[editorInfo.einum].name);
  printtext(RX, 7, CTITLE, textbuffer);

  sprintf(textbuffer, "Attack/Decay    %02X", instr[editorInfo.einum].ad);
  if (editorInfo.eipos == 0) color = CEDIT; else color = CNORMAL;
  printtext(RX, 8, color, textbuffer);

  sprintf(textbuffer, "Sustain/Release %02X", instr[editorInfo.einum].sr);
  if (editorInfo.eipos == 1) color = CEDIT; else color = CNORMAL;
  printtext(RX, 9, color, textbuffer);

  sprintf(textbuffer, "Wavetable Pos   %02X", instr[editorInfo.einum].ptr[WTBL]);
  if (editorInfo.eipos == 2) color = CEDIT; else color = CNORMAL;
  printtext(RX, 10, color, textbuffer);

  sprintf(textbuffer, "Pulsetable Pos  %02X", instr[editorInfo.einum].ptr[PTBL]);
  if (editorInfo.eipos == 3) color = CEDIT; else color = CNORMAL;
  printtext(RX, 11, color, textbuffer);

  sprintf(textbuffer, "Filtertable Pos %02X", instr[editorInfo.einum].ptr[FTBL]);
  if (editorInfo.eipos == 4) color = CEDIT; else color = CNORMAL;
  printtext(RX, 12, color, textbuffer);

  sprintf(textbuffer, "Vibrato Param   %02X", instr[editorInfo.einum].ptr[STBL]);
  if (editorInfo.eipos == 5) color = CEDIT; else color = CNORMAL;
  printtext(RX+20, 8, color, textbuffer);

  sprintf(textbuffer, "Vibrato Delay   %02X", instr[editorInfo.einum].vibdelay);
  if (editorInfo.eipos == 6) color = CEDIT; else color = CNORMAL;
  printtext(RX+20, 9, color, textbuffer);

  sprintf(textbuffer, "HR/Gate Timer   %02X", instr[editorInfo.einum].gatetimer);
  if (editorInfo.eipos == 7) color = CEDIT; else color = CNORMAL;
  printtext(RX+20, 10, color, textbuffer);

  sprintf(textbuffer, "1stFrame Wave   %02X", instr[editorInfo.einum].firstwave);
  if (editorInfo.eipos == 8) color = CEDIT; else color = CNORMAL;
  printtext(RX+20, 11, color, textbuffer);

  if (editorInfo.editmode == EDIT_INSTRUMENT)
  {
    if (editorInfo.eipos < 9)
    {
      if (!eamode) printbg(RX+16+editorInfo.eicolumn+20*(editorInfo.eipos/5), 8+(editorInfo.eipos%5), cc, 1);
    }
    else
    {
      if (!eamode) printbg(RX+20+strlen(instr[editorInfo.einum].name), 7, cc, 1);
    }
  }

  sprintf(textbuffer, "WAVE TBL  PULSETBL  FILT.TBL  SPEEDTBL");
  printtext(RX, 14, CTITLE, textbuffer);

  for (c = 0; c < MAX_TABLES; c++)
  {
    for (d = 0; d < VISIBLETABLEROWS; d++)
    {
      int p = editorInfo.etview[c]+d;

      color = CNORMAL;
      switch (c)
      {
        case WTBL:
        if (ltable[c][p] >= WAVECMD) color = CCOMMAND;
        break;

        case PTBL:
        if (ltable[c][p] >= 0x80) color = CCOMMAND;
        break;

        case FTBL:
        if ((ltable[c][p] >= 0x80) || ((!ltable[c][p]) && (rtable[c][p]))) color = CCOMMAND;
        break;
      }
      if ((p == editorInfo.etpos) && (editorInfo.etnum == c)) color = CEDIT;
      sprintf(textbuffer, "%02X:%02X %02X", p+1, ltable[c][p], rtable[c][p]);
      printtext(RX+10*c, 15+d, color, textbuffer);

      if (editorInfo.etmarknum == c)
      {
        if (editorInfo.etmarkstart <= editorInfo.etmarkend)
        {
          if ((p >= editorInfo.etmarkstart) && (p <= editorInfo.etmarkend))
            printbg(RX+10*c+3, 15+d, 1, 5);
        }
        else
        {
          if ((p <= editorInfo.etmarkstart) && (p >= editorInfo.etmarkend))
            printbg(RX+10*c+3, 15+d, 1, 5);
        }
      }
    }
  }

  if (editorInfo.editmode == EDIT_TABLES)
  {
    if (!eamode) printbg(RX+3+editorInfo.etnum*10+(editorInfo.etcolumn & 1)+(editorInfo.etcolumn/2)*3, 15+editorInfo.etpos-editorInfo.etview[editorInfo.etnum], cc, 1);
  }

  printtext(RX, 31, CTITLE, "NAME   ");
  sprintf(textbuffer, "%-32s", songname);
  printtext(RX+7, 31, CEDIT, textbuffer);

  printtext(RX, 32, CTITLE, "AUTHOR ");
  sprintf(textbuffer, "%-32s", authorname);
  printtext(RX+7, 32, CEDIT, textbuffer);

  printtext(RX, 33, CTITLE, "COPYR. ");
  sprintf(textbuffer, "%-32s", copyrightname);
  printtext(RX+7, 33, CEDIT, textbuffer);

  if ((editorInfo.editmode == EDIT_NAMES) && (!eamode))
  {
    switch(editorInfo.enpos)
    {
      case 0:
      printbg(RX+7+strlen(songname), 31, cc, 1);
      break;
      case 1:
      printbg(RX+7+strlen(authorname), 32, cc, 1);
      break;
      case 2:
      printbg(RX+7+strlen(copyrightname), 33, cc, 1);
      break;
    }
  }
  sprintf(textbuffer, "OCTAVE %d", editorInfo.epoctave);
  printtext(0, 35, CTITLE, textbuffer);

  switch(autoadvance)
  {
    case 0:
    color = 10;
    break;

    case 1:
    color = 14;
    break;

    case 2:
    color = 12;
    break;
  }

  if (recordmode) printtext(0, 36, color, "EDITMODE");
  else printtext(0, 36, color, "JAM MODE");

  printblankc(PLAYCENTER - 4, 35, CNORMAL, 9);
  printtextcentered(PLAYCENTER, 35, CTITLE, isplaying() ? "PLAYING" : "STOPPED");

  // MIDI input (see midiinputsel): MIDI INPUT 1-3 (MIDI channels 1-3 to their
  // tracks) or MIDI CURSOR (any channel to the cursor's track), and how many
  // patterns (channels) that one's notes go to. Click or wheel the title to
  // choose, the value to change
  printblankc(INPUTCOLUMN, 35, CNORMAL, INPUTWIDTH);
  printblankc(INPUTCOLUMN, 36, CNORMAL, INPUTWIDTH);
  if (midiinputsel) sprintf(textbuffer, "MIDI INPUT %d", midiinputsel);
  else sprintf(textbuffer, "MIDI CURSOR");
  printtext(INPUTCOLUMN, 35, CTITLE, textbuffer);
  if (midiinputcount() > 1)
    sprintf(textbuffer, "%d PATTERNS", midiinputcount());
  else
    sprintf(textbuffer, "%d PATTERN", midiinputcount());
  printtext(INPUTCOLUMN, 36, CEDIT, textbuffer);

  // STEPS: rows skipped after a note is entered. Click or wheel to change
  printblankc(STEPSCOLUMN, 35, CNORMAL, STEPSWIDTH);
  printblankc(STEPSCOLUMN, 36, CNORMAL, STEPSWIDTH);
  printtextcentered(STEPSCENTER, 35, CTITLE, "STEPS");
  sprintf(textbuffer, "%d", editstep);
  printtextcentered(STEPSCENTER, 36, CEDIT, textbuffer);

  // RESO: the rows per beat times 2, 4, 8 or 16. Click or wheel to change (a
  // song made with X3 before shows X3)
  printblankc(RESOCOLUMN, 35, CNORMAL, RESOWIDTH);
  printblankc(RESOCOLUMN, 36, CNORMAL, RESOWIDTH);
  printtextcentered(RESOCENTER, 35, CTITLE, "RESO");
  if (resomode > 1) sprintf(textbuffer, "X%d", resomode);
  else strcpy(textbuffer, "OFF");
  printtextcentered(RESOCENTER, 36, CEDIT, textbuffer);

  // BPM under CHN3 (every RESO, standalone and plugin): the tempo, then the
  // speed multiplier ("150 X2"). The plugin shows SYNC while it plays at the
  // DAW's tempo (the default; a click on BPM switches)
  printblankc(SPDCOLUMN, 35, CNORMAL, SPDWIDTH);
  printblankc(SPDCOLUMN, 36, CNORMAL, SPDWIDTH);
#ifdef GT_PLUGIN
  if (bpmsync())
  {
    printtextcentered(FXCENTER, 35, CTITLE, "BPM");
    printtextcentered(FXCENTER, 36, CEDIT, "SYNC");
    bpmmultcolumn = -1;
  }
  else
#endif
  {
    double bpm = bpmfollowing() ? dawbpm() : currentbpm();
    int whole = (int)(bpm + 0.5);
    char num[16];

    printtextcentered(FXCENTER, 35, CTITLE, "BPM");
    if ((bpm >= 1000.0) || ((bpm - whole < 0.05) && (whole - bpm < 0.05))) sprintf(num, "%d", whole);
    else sprintf(num, "%.1f", bpm);
    sprintf(textbuffer, "%s %s", num, multname(editorInfo.multiplier));
    printtextcentered(FXCENTER, 36, CEDIT, textbuffer);
    bpmmultcolumn = FXCENTER - (int)strlen(textbuffer) / 2 + (int)strlen(num) + 1;
  }

  if (editorInfo.multiplier)
  {
    if (!editorInfo.ntsc)
      sprintf(textbuffer, " %02d%c%02d ", timemin, timechar[timeframe/(25* editorInfo.multiplier) & 1], timesec);
    else
      sprintf(textbuffer, " %02d%c%02d ", timemin, timechar[timeframe/(30* editorInfo.multiplier) & 1], timesec);
  }
  else
  {
    if (!editorInfo.ntsc)
      sprintf(textbuffer, " %02d%c%02d ", timemin, timechar[(timeframe/13) & 1], timesec);
    else
      sprintf(textbuffer, " %02d%c%02d ", timemin, timechar[(timeframe/15) & 1], timesec);
  }

  printblankc(PLAYCENTER - 4, 36, CNORMAL, 9);
  printtextcentered(PLAYCENTER, 36, CEDIT, textbuffer);

  // Messages (file opened, saved, imported...) under the song info. A long
  // one goes on two lines: broken near the middle if both halves fit,
  // otherwise as much as fits on the first
  printblankc(MSGCOLUMN, 35, CNORMAL, MSGWIDTH);
  printblankc(MSGCOLUMN, 36, CNORMAL, MSGWIDTH);
  {
    const char *msg = gui_currentmessage();
    if (msg)
    {
      char line[MSGWIDTH + 1];
      int len = (int)strlen(msg);

      if (len <= MSGWIDTH)
      {
        snprintf(line, sizeof line, "%s", msg);
        printtext(MSGCOLUMN, 36, CTITLE, line);
      }
      else
      {
        int cut = MSGWIDTH;
        int k;

        while ((cut > MSGWIDTH / 2) && (msg[cut] != ' ')) cut--;
        if (msg[cut] != ' ') cut = MSGWIDTH;
        for (k = 1; k < len; k++)
        {
          if ((msg[k] == ' ') && (k <= MSGWIDTH) && (len - k - 1 <= MSGWIDTH) &&
            ((msg[cut] != ' ') || (abs(2 * k - len) < abs(2 * cut - len))))
            cut = k;
        }
        snprintf(line, sizeof line, "%.*s", cut, msg);
        printtext(MSGCOLUMN, 35, CTITLE, line);
        while (msg[cut] == ' ') cut++;
        snprintf(line, sizeof line, "%s", msg + cut);
        printtext(MSGCOLUMN, 36, CTITLE, line);
      }
    }
  }

  // The channels' song positions are in the effects panel (fxprint())
  if (editorInfo.etlock) printtext(LOCKCOLUMN, 36, CTITLE, " ");
    else printtext(LOCKCOLUMN, 36, CTITLE, "U");

  // The level meters (gui/gui_retro.cpp) may be drawn over the patterns
  retromainshown = 1;
}

// Moves the orderlist cursor steps song positions on (wheel over "POS xx").
// The pattern editor shows the patterns at the new position, as SHIFT+RETURN
// does in the orderlist
static void retrosongpos(int steps)
{
  int len = songlen[editorInfo.esnum][editorInfo.eschn];
  int pos = editorInfo.eseditpos;
  int c, d;

  if (len < 1) return;
  if (pos >= len) pos = len - 1;
  pos = clampvalue(pos + steps, 0, len - 1);
  editorInfo.eseditpos = pos;
  editorInfo.escolumn = 0;
  if (editorInfo.eseditpos - editorInfo.esview < 0)
    editorInfo.esview = editorInfo.eseditpos;
  if (editorInfo.eseditpos - editorInfo.esview >= VISIBLEORDERLIST)
    editorInfo.esview = editorInfo.eseditpos - VISIBLEORDERLIST + 1;

  for (c = 0; c < MAX_CHN; c++)
  {
    for (d = pos; d < songlen[editorInfo.esnum][c]; d++)
    {
      if (songorder[editorInfo.esnum][c][d] < MAX_PATT)
      {
        editorUndoInfo.editorInfo[c].epnum = songorder[editorInfo.esnum][c][d];
        break;
      }
    }
  }
  editorInfo.epmarkchn = -1;
  if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
    editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
}

// Scrolls a table (wheel down = on). The edit cursor stays in view. With the
// table views locked together they all scroll
static void retrotablescroll(int num, int steps)
{
  int view = clampvalue(editorInfo.etview[num] + steps * WHEELSCROLLROWS, 0, MAX_TABLELEN - VISIBLETABLEROWS);
  int c;

  if (editorInfo.etlock)
  {
    for (c = 0; c < MAX_TABLES; c++) editorInfo.etview[c] = view;
  }
  else editorInfo.etview[num] = view;

  if ((editorInfo.etlock) || (num == editorInfo.etnum))
  {
    view = editorInfo.etview[editorInfo.etnum];
    editorInfo.etpos = clampvalue(editorInfo.etpos, view, view + VISIBLETABLEROWS - 1);
  }
}

// Mouse wheel over a table value changes it (up = bigger), over its left
// digit in steps of $10. Over the row numbers (and between the tables) the
// table scrolls. Returns nonzero if the wheel was over a table
static int retrotablewheel(int d)
{
  int num, x, pos, column, v;
  unsigned char *ptr;

  if ((mousey < 15) || (mousey >= 15 + VISIBLETABLEROWS) || (mousex < RX) || (mousex >= RX + MAX_TABLES * 10))
    return 0;

  // Each table is "nn:LL RR" and two spaces
  num = (mousex - RX) / 10;
  x = (mousex - RX) % 10;
  if ((x < 3) || (x > 7))
  {
    retrotablescroll(num, mousewheel);
    return 1;
  }
  if (x == 5) return 1;

  pos = editorInfo.etview[num] + mousey - 15;
  if ((pos < 0) || (pos >= MAX_TABLELEN)) return 1;
  column = (x < 5) ? x - 3 : x - 4;
  ptr = (column < 2) ? &ltable[num][pos] : &rtable[num][pos];
  v = clampvalue(*ptr + d * ((column & 1) ? 1 : 0x10), 0, 0xff);
  *ptr = (unsigned char)v;
  undoAreaSetCheckForChange(UNDO_AREA_TABLES + num, (column < 2) ? 0 : 1, UNDO_AREA_DIRTY_CHECK);

  // The value changed gets the table cursor (its row is highlighted)
  editorInfo.etnum = num;
  editorInfo.etpos = pos;
  editorInfo.etcolumn = column;
  return 1;
}

// Mouse wheel over a value changes it (up = bigger): the values that the
// mouse buttons change (pattern, subtune & instrument numbers, octave, MIDI
// input, steps), the instrument parameters, the table values, the song
// position ("POS xx"; while playing, the playback goes there too) and the
// pattern numbers in the orderlist, and the effects panel's value. Returns
// The MIDI INPUT setting d steps on, in the order MIDI CURSOR (the first
// choice), MIDI INPUT 1, 2, 3 (round)
static int nextmidiinput(int d)
{
  static const int order[MAX_CHN + 1] = {0, 1, 2, 3};
  int k;

  for (k = 0; k <= MAX_CHN; k++)
  {
    if (order[k] == midiinputsel) break;
  }
  if (k > MAX_CHN) k = 0;
  k = ((k + d) % (MAX_CHN + 1) + (MAX_CHN + 1)) % (MAX_CHN + 1);
  return order[k];
}

// nonzero if the wheel was over one of them
static int retrowheel(void)
{
  int d = -mousewheel;
  int c;

  // BPM under CHN3: the tempo, or the speed multiplier after it
#ifdef GT_PLUGIN
  if (overbpm() == 3)
  {
    if (!bpmsync()) bpmwheel(ctrlpressed ? d * 2 : d);
    else if (gtsync_hostbpm() > 0.0)
      gui_message("SYNC: the DAW's tempo (%.1f BPM); a click on BPM switches to the song's own", gtsync_hostbpm());
    else gui_message("SYNC: the DAW's tempo; a click on BPM switches to the song's own");
    return 1;
  }
#endif
  if (overbpm() == 1)
  {
    bpmwheel(ctrlpressed ? d * 2 : d);
    return 1;
  }
  if (overbpm() == 2)
  {
    multwheel(d);
    return 1;
  }

  // The effects panel
  if (fxwheel(d)) return 1;

  // Pattern number of a channel ("PATT.xx")
  for (c = 0; c < MAX_CHN; c++)
  {
    if ((mousey == 2) && (mousex >= 8 + c * 15) && (mousex <= 14 + c * 15))
    {
      int chn = editorInfo.epchn;
      editorInfo.epchn = c;
      for (; d > 0; d--) nextpattern();
      for (; d < 0; d++) prevpattern();
      editorInfo.epchn = chn;
      if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
        editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
      return 1;
    }
  }

  // Subtune number
  if ((mousey == 2) && (mousex >= RX + 23) && (mousex <= RX + 24))
  {
    for (; d > 0; d--) nextsong();
    for (; d < 0; d++) prevsong();
    return 1;
  }

  // "POS xx": goes through the song positions. While the song plays, the
  // playback jumps to the start of the position (and follows as before)
  if ((mousey == 2) && (mousex >= POSCOLUMN) && (mousex < POSCOLUMN + POSWIDTH))
  {
    retrosongpos(d);
    if (isplaying())
    {
      playfromrow(0, followplay);
      followsuspended = 0;
    }
    return 1;
  }

  // Table values
  if (retrotablewheel(d)) return 1;

  // Pattern numbers in the orderlist. The channel's pattern editor shows the
  // pattern chosen (as RETURN on it does)
  if ((mousey >= 3) && (mousey < 3 + MAX_CHN) && (mousex >= RX + 4) && (mousex < RX + 4 + VISIBLEORDERLIST * 3))
  {
    int chn = mousey - 3;
    int pos = editorInfo.esview + (mousex - RX - 4) / 3;
    unsigned char *entry;
    int patt;

    if ((pos < 0) || (pos >= songlen[editorInfo.esnum][chn])) return 1;
    entry = &songorder[editorInfo.esnum][chn][pos];
    if (*entry >= MAX_PATT) return 1;

    patt = clampvalue(*entry + d, 0, MAX_PATT - 1);
    *entry = (unsigned char)patt;
    undoAreaSetCheckForChange(UNDO_AREA_ORDERLIST, chn + editorInfo.esnum * MAX_CHN, UNDO_AREA_DIRTY_CHECK);

    editorUndoInfo.editorInfo[chn].epnum = patt;
    if ((editorInfo.epchn == chn) && (editorInfo.eppos > pattlen[patt])) editorInfo.eppos = pattlen[patt];
    if (editorInfo.epmarkchn == chn) editorInfo.epmarkchn = -1;
    return 1;
  }

  // Instrument number
  if ((mousey == 7) && (mousex >= RX) && (mousex <= RX + 17))
  {
    for (; d > 0; d--) nextinstr();
    for (; d < 0; d++) previnstr();
    return 1;
  }

  // Instrument parameters. Over the left digit in steps of $10. In the
  // attack/decay and sustain/release the digits are values of their own
  {
    int param = -1;
    int high = 0;

    if ((mousey >= 8) && (mousey <= 12) && (mousex >= RX) && (mousex <= RX + 17))
    {
      param = mousey - 8;
      high = (mousex == RX + 16);
    }
    if ((mousey >= 8) && (mousey <= 11) && (mousex >= RX + 20) && (mousex <= RX + 37))
    {
      param = mousey - 8 + 5;
      high = (mousex == RX + 36);
    }
    if (param >= 0)
    {
      // Instrument 0 is "no instrument" and can't be edited
      if (editorInfo.einum)
      {
        INSTR *iptr = &instr[editorInfo.einum];
        unsigned char *ptr = &iptr->ad + param;
        int v = *ptr;

        if (param < 2)
        {
          int hi = v >> 4;
          int lo = v & 0x0f;
          if (high) hi = clampvalue(hi + d, 0, 15);
          else lo = clampvalue(lo + d, 0, 15);
          v = (hi << 4) | lo;
        }
        else v = clampvalue(v + d * (high ? 0x10 : 1), 0, 0xff);
        *ptr = (unsigned char)v;
        // As when typing: the gate timer can't be 0
        if (!(iptr->gatetimer & 0x3f)) iptr->gatetimer |= 1;
        undoAreaSetCheckForChange(UNDO_AREA_INSTRUMENTS, editorInfo.einum, UNDO_AREA_DIRTY_CHECK);

        // The line of the value changed is highlighted
        editorInfo.eipos = param;
        editorInfo.eicolumn = high ? 0 : 1;
      }
      return 1;
    }
  }

  // Octave
  if ((mousey == 35) && (mousex <= 7))
  {
    editorInfo.epoctave = clampvalue(editorInfo.epoctave + d, 0, 7);
    return 1;
  }

  // MIDI input: the title chooses MIDI INPUT 1-3 / MIDI CURSOR, the value
  // sets its patterns (1-3)
  if ((mousey == 35) && (mousex >= INPUTCOLUMN) && (mousex < INPUTCOLUMN + INPUTWIDTH))
  {
    setmidiinput(nextmidiinput(d));
    return 1;
  }
  if ((mousey >= 36) && (mousex >= INPUTCOLUMN) && (mousex < INPUTCOLUMN + INPUTWIDTH))
  {
    setmidiinputcount(clampvalue(midiinputcount() + d, 1, MAX_CHN));
    return 1;
  }

  // STEPS
  if ((mousey >= 35) && (mousex >= STEPSCOLUMN) && (mousex < STEPSCOLUMN + STEPSWIDTH))
  {
    seteditstep(clampvalue(editstep + d, 0, MAX_EDITSTEP));
    return 1;
  }

  // RESO: up = more rows a beat (not round)
  if ((mousey >= 35) && (mousex >= RESOCOLUMN) && (mousex < RESOCOLUMN + RESOWIDTH))
  {
    int k = resonext(resomode, (d > 0) ? 1 : -1, 0);
    if (k != resomode) setresomode(k);
    else gui_message((d > 0) ? "RESO X16 is the most" : "RESO is OFF");
    return 1;
  }

  return 0;
}

// The left button pressed on a pattern row: 1 = not moved off the row yet
// (let go there it is a click, which puts the cursor on the row), 2 =
// dragged: the rows from the one pressed to the one under the mouse are
// marked. The patterns don't move while it is held, except at the top and
// bottom edge, where they scroll to mark more rows
static int pattdrag = 0;
static int pattdragchn = 0;
static int pattdragrow = 0;
int retro_pattmenurow = 0;

// The mouse is on a pattern row of channel c (the header row above them
// and the row below them count too, for the edge scrolling)
static int onpattern(int c)
{
  return (mousey >= 2) && (mousey <= PATTROWY + VISIBLEPATTROWS) && (mousex >= 6 + c * 15) && (mousex <= 14 + c * 15);
}

static void pattdragupdate(void)
{
  int len = pattlen[editorUndoInfo.editorInfo[pattdragchn].epnum];
  int row;

  if (len < 1) return;
  if (pattdrag == 2)
  {
    if ((mousey < PATTROWY) && (editorInfo.eppos > 0)) editorInfo.eppos--;
    if ((mousey >= PATTROWY + VISIBLEPATTROWS) && (editorInfo.eppos < len)) editorInfo.eppos++;
    editorInfo.epview = editorInfo.eppos - VISIBLEPATTROWS / 2;
  }
  row = mousey - PATTROWY + editorInfo.epview;
  if (mousey < PATTROWY) row = editorInfo.epview;
  if (mousey >= PATTROWY + VISIBLEPATTROWS) row = editorInfo.epview + VISIBLEPATTROWS - 1;
  if (row < 0) row = 0;
  if (row > len - 1) row = len - 1;
  if ((pattdrag == 1) && (row != pattdragrow))
  {
    int start = pattdragrow;
    if (start > len - 1) start = len - 1;
    pattdrag = 2;
    editorInfo.epmarkchn = pattdragchn;
    editorInfo.epmarkstart = start;
  }
  if (pattdrag == 2) editorInfo.epmarkend = row;
}

void retro_mousecommands(void)
{
  int c;

  // The left button let go after a press on a pattern row: not dragged, it
  // was a click, which puts the cursor there (the patterns scroll to show
  // it in the middle) and lets go of the rows marked
  if ((pattdrag) && (!(mouseb & MOUSEB_LEFT)))
  {
    if (pattdrag == 1)
    {
      int len = pattlen[editorUndoInfo.editorInfo[pattdragchn].epnum];
      editorInfo.eppos = pattdragrow > len ? len : pattdragrow;
      editorInfo.epmarkchn = -1;
    }
    pattdrag = 0;
  }

  // Mouse wheel over a value changes it. Over the patterns it scrolls the
  // pattern editor. While the song plays, the view then stops following the
  // playback (as in the modern interface) until playback is started again
  // or stops
  if ((mousewheel) && (!retrowheel()) && (mousey >= 2) && (mousey <= PATTROWY + VISIBLEPATTROWS) && (mousex < MAX_CHN * 15))
  {
    if ((isplaying()) && (followplay)) followsuspended = 1;
    patternscroll(mousewheel);
  }

  if (!mouseb) return;

  // Middle button, anywhere: switch between edit mode and jam mode. It does
  // nothing else
  if (mouseb & MOUSEB_MIDDLE)
  {
    if (!(prevmouseb & MOUSEB_MIDDLE))
    {
      recordmode ^= 1;
      gui_message(recordmode ? "Edit mode: notes are entered" : "Jam mode: notes are only played");
    }
    return;
  }

  // The effects panel: pick an effect or let it go
  if ((mouseb & MOUSEB_LEFT) && (!prevmouseb)) fxclick();

  // Dragging from a pattern row marks rows
  if ((pattdrag) && (mouseb & MOUSEB_LEFT)) pattdragupdate();

  // Pattern editpos & pattern number selection
  for (c = 0; c < MAX_CHN; c++)
  {
    if ((mousey == 2) && (mousex >= 13 + c * 15) && (mousex <= 14 + c * 15))
    {
      if ((!prevmouseb) || (mouseheld > HOLDDELAY))
      {
        if (mouseb & MOUSEB_LEFT)
        {
          editorInfo.epchn = c;
          nextpattern();
        }
        if (mouseb & MOUSEB_RIGHT)
        {
          editorInfo.epchn = c;
          prevpattern();
        }
      }
    }
    else if ((onpattern(c)) && (!prevmouseb))
    {
      // A press on a pattern row. The left button chooses the channel and
      // column at once; the row when it is let go without a drag (a drag
      // marks rows instead, see pattdragupdate()). The right button opens
      // the pattern menu: cut, copy, paste, clear, undo, redo of the rows
      // marked, or with nothing marked of the track clicked
      int x = mousex - 6 - c * 15;
      int len = pattlen[editorUndoInfo.editorInfo[c].epnum];
      int newpos = mousey - PATTROWY + editorInfo.epview;
      if (newpos < 0) newpos = 0;
      if (newpos > len) newpos = len;

      editorInfo.editmode = EDIT_PATTERN;

      if (mouseb & MOUSEB_RIGHT)
      {
        if (editorInfo.epmarkchn == -1)
        {
          editorInfo.epchn = c;
          if (editorInfo.eppos > len) editorInfo.eppos = len;
        }
        retro_pattmenurow = newpos;
        gui_openpatternmenu();
      }
      else if ((mouseb & MOUSEB_LEFT) && (mousey >= PATTROWY) && (mousey < PATTROWY + VISIBLEPATTROWS))
      {
        editorInfo.epchn = c;
        if (x < 4) editorInfo.epcolumn = 0;
        if (x >= 4) editorInfo.epcolumn = x - 3;
        if (editorInfo.eppos > len) editorInfo.eppos = len;
        pattdrag = 1;
        pattdragchn = c;
        pattdragrow = newpos;
      }
    }
  }

  // Song editpos & songnumber selection. Only the orderlist rows: the rows
  // below are the instrument's (the 6-channel layout this came from had 6
  // orderlist rows, and a click there chose a channel that doesn't exist)
  if ((mousey >= 3) && (mousey < 3 + MAX_CHN) && (mousex >= RX))
  {
    int newpos = editorInfo.esview + (mousex - RX - 4) / 3;
    int newcolumn = (mousex - RX - 4) % 3;
    int newchn = mousey - 3;
    if (newcolumn < 0) newcolumn = 0;
    if (newcolumn > 1) newcolumn = 1;
    if (newpos < 0)
    {
      newpos = 0;
      newcolumn = 0;
    }
    if (newpos == songlen[editorInfo.esnum][editorInfo.eschn])
    {
      newpos++;
      newcolumn = 0;
    }
    if (newpos > songlen[editorInfo.esnum][editorInfo.eschn] + 1)
    {
      newpos = songlen[editorInfo.esnum][editorInfo.eschn] + 1;
      newcolumn = 1;
    }

    editorInfo.editmode = EDIT_ORDERLIST;

    if ((mouseb & MOUSEB_RIGHT) && (!prevmouseb) && (newpos < songlen[editorInfo.esnum][editorInfo.eschn]))
    {
      if ((editorInfo.esmarkchn != newchn) || (newpos != editorInfo.esmarkend))
      {
        editorInfo.esmarkchn = newchn;
        editorInfo.esmarkstart = editorInfo.esmarkend = newpos;
      }
    }

    if (mouseb & MOUSEB_LEFT)
    {
      editorInfo.eschn = newchn;
      editorInfo.eseditpos = newpos;
      editorInfo.escolumn = newcolumn;
    }

    if ((mouseb & MOUSEB_RIGHT) && (newpos < songlen[editorInfo.esnum][editorInfo.eschn])) editorInfo.esmarkend = newpos;
  }
  if (((!prevmouseb) || (mouseheld > HOLDDELAY)) && (mousey == 2) && (mousex >= RX + 23) && (mousex <= RX + 24))
  {
    if (mouseb & MOUSEB_LEFT) nextsong();
    if (mouseb & MOUSEB_RIGHT) prevsong();
  }
  if ((!prevmouseb) && (mouseb == MOUSEB_LEFT) && (mousey == 2) && (mousex == ORDERPLUSX)) orderlistaddrow();
  if ((!prevmouseb) && (mouseb == MOUSEB_LEFT) && (mousey == 2) && (mousex == ORDERMINUSX)) orderlistremoverow();

  // Instrument editpos & instrument number selection
  if ((mousey >= 8) && (mousey <= 12) && (mousex >= RX + 16) && (mousex <= RX + 17))
  {
    editorInfo.editmode = EDIT_INSTRUMENT;
    editorInfo.eipos = mousey - 8;
    editorInfo.eicolumn = mousex - RX - 16;
  }
  if ((mousey >= 8) && (mousey <= 11) && (mousex >= RX + 36) && (mousex <= RX + 37))
  {
    editorInfo.editmode = EDIT_INSTRUMENT;
    editorInfo.eipos = mousey - 8 + 5;
    editorInfo.eicolumn = mousex - RX - 36;
  }
  if ((mousey == 7) && (mousex >= RX + 20))
  {
    editorInfo.editmode = EDIT_INSTRUMENT;
    editorInfo.eipos = 9;
  }
  if (((!prevmouseb) || (mouseheld > HOLDDELAY)) && (mousey == 7) && (mousex >= RX + 16) && (mousex <= RX + 17))
  {
    if (mouseb & MOUSEB_LEFT) nextinstr();
    if (mouseb & MOUSEB_RIGHT) previnstr();
  }

  // Table editpos
  for (c = 0; c < MAX_TABLES; c++)
  {
    if ((mousey >= 14) && (mousey <= 30) && (mousex >= RX + 3 + c * 10) && (mousex <= RX + 7 + c * 10))
    {
      int newpos = mousey - 15 + editorInfo.etview[editorInfo.etnum];
      if (newpos < 0) newpos = 0;
      if (newpos >= MAX_TABLELEN) newpos = MAX_TABLELEN - 1;

      editorInfo.editmode = EDIT_TABLES;

      if ((mouseb & MOUSEB_RIGHT) && (!prevmouseb))
      {
        if ((editorInfo.etmarknum != editorInfo.etnum) || (newpos != editorInfo.etmarkend))
        {
          editorInfo.etmarknum = c;
          editorInfo.etmarkstart = editorInfo.etmarkend = newpos;
        }
      }
      if (mouseb & MOUSEB_LEFT)
      {
        editorInfo.etnum = c;
        editorInfo.etpos = mousey - 15 + editorInfo.etview[editorInfo.etnum];
        editorInfo.etcolumn = mousex - RX - 3 - c * 10;
      }
      if (editorInfo.etcolumn >= 2) editorInfo.etcolumn--;
      if (editorInfo.etpos < 0) editorInfo.etpos = 0;
      if (editorInfo.etpos > MAX_TABLELEN - 1) editorInfo.etpos = MAX_TABLELEN - 1;

      if (mouseb & MOUSEB_RIGHT) editorInfo.etmarkend = newpos;
    }
  }

  // Name editpos
  if ((mousey >= 31) && (mousey <= 33) && (mousex >= RX + 7))
  {
    editorInfo.editmode = EDIT_NAMES;
    editorInfo.enpos = mousey - 31;
  }

  // Status panel
  if ((!prevmouseb) && (mousex == 7) && (mousey == 23 + 3 + 9))
  {
    if (mouseb & (MOUSEB_LEFT))
      if (editorInfo.epoctave < 7) editorInfo.epoctave++;
    if (mouseb & (MOUSEB_RIGHT))
      if (editorInfo.epoctave > 0) editorInfo.epoctave--;
  }
  if ((!prevmouseb) && (mousex <= 7) && (mousey == 24 + 3 + 9))
  {
    recordmode ^= 1;
  }
  // MIDI input: the title chooses MIDI INPUT 1, 2, 3, MIDI CURSOR (left
  // button = next, right = previous), the value sets its patterns (left
  // button = more, right = fewer)
  if ((!prevmouseb) && (mousex >= INPUTCOLUMN) && (mousex < INPUTCOLUMN + INPUTWIDTH) && (mousey == 23 + 3 + 9))
  {
    if (mouseb & MOUSEB_LEFT) setmidiinput(nextmidiinput(1));
    if (mouseb & MOUSEB_RIGHT) setmidiinput(nextmidiinput(-1));
  }
  if ((!prevmouseb) && (mousex >= INPUTCOLUMN) && (mousex < INPUTCOLUMN + INPUTWIDTH) && (mousey >= 24 + 3 + 9))
  {
    int n = midiinputcount();
    if (mouseb & MOUSEB_LEFT) setmidiinputcount(n < MAX_CHN ? n + 1 : 1);
    if (mouseb & MOUSEB_RIGHT) setmidiinputcount(n > 1 ? n - 1 : MAX_CHN);
  }
  // STEPS: left button = more, right = fewer (held down: repeats)
  if (((!prevmouseb) || (mouseheld > HOLDDELAY)) && (mousex >= STEPSCOLUMN) && (mousex < STEPSCOLUMN + STEPSWIDTH) && (mousey >= 23 + 3 + 9))
  {
    if (mouseb & MOUSEB_LEFT) seteditstep(editstep < MAX_EDITSTEP ? editstep + 1 : 0);
    if (mouseb & MOUSEB_RIGHT) seteditstep(editstep > 0 ? editstep - 1 : MAX_EDITSTEP);
  }
  // RESO: the left button goes OFF, X2, X4, X8, X16 (and round again), the
  // right one back. A song made with X3 shows X3 (between X2 and X4)
  if ((!prevmouseb) && (mouseb & (MOUSEB_LEFT | MOUSEB_RIGHT)) && (mousex >= RESOCOLUMN) && (mousex < RESOCOLUMN + RESOWIDTH) && (mousey >= 23 + 3 + 9))
  {
    setresomode(resonext(resomode, (mouseb & MOUSEB_LEFT) ? 1 : -1, 1));
  }
  // BPM: the left button one step faster, the right one slower (the tempo,
  // or the speed multiplier on the X value). In the plugin a click on the
  // title BPM (or on SYNC) switches between SYNC and BPM
  if ((!prevmouseb) && (mouseb & (MOUSEB_LEFT | MOUSEB_RIGHT)) && (overbpm()))
  {
    int d = (mouseb & MOUSEB_LEFT) ? 1 : -1;
#ifdef GT_PLUGIN
    if (overbpm() == 3) bpmswitch();
    else
#endif
    if (overbpm() == 2) multwheel(d);
    else bpmwheel(d);
  }
  // Titlebar actions
#ifdef GT_PLUGIN
  // (the menu bar: tbmenuupdate())
  if ((!tbmenuopen) && (mousey == 0) && (!prevmouseb) && (mouseb == MOUSEB_LEFT)) retro_titlebarclick(mousex);
#else
  if (!menu)
  {
    if ((mousey == 0) && (!prevmouseb) && (mouseb == MOUSEB_LEFT)) retro_titlebarclick(mousex);
  }
  else
  {
    // The menu bar (shown while the right mouse button is held on the title
    // bar): click an item with the left button
    if ((!mousey) && (mouseb & MOUSEB_LEFT) && (!(prevmouseb & MOUSEB_LEFT)))
    {
      if ((mousex >= 0) && (mousex <= 5))
        retroplay(PLAY_BEGINNING);
      if ((mousex >= 7) && (mousex <= 15))
        retroplay(PLAY_POS);
      if ((mousex >= 17) && (mousex <= 26))
        retroplay(PLAY_PATTERN);
      if ((mousex >= 28) && (mousex <= 33))
        stopplayback();
      if ((mousex >= 35) && (mousex <= 40))
        load();
      if ((mousex >= 42) && (mousex <= 47))
        save();
      if ((mousex >= 49) && (mousex <= 57))
        runcommand(GTCMD_EXPORT, NULL);
      if ((mousex >= 59) && (mousex <= 64))
        onlinehelp(0, 0);
      if ((mousex >= 66) && (mousex <= 72))
        gui_askclear();
      if ((mousex >= 74) && (mousex <= 79))
        gui_askquit();
      if ((mousex >= 81) && (mousex <= 83))
        changetextsize(-1);
      if ((mousex >= 84) && (mousex <= 87))
        changetextsize(1);
      if ((mousex >= 89) && (mousex <= 94))
        togglefullscreen();
      if (mousex >= 96)
        gui_openviewmenu();
    }
  }
#endif
}
