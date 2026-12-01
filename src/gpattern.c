//
// GOATTRACKER v2 pattern editor
//

#define GPATTERN_C

#include "goattrk2.h"
#include "gui/gui.h"
#ifdef GT_PLUGIN
#include "plugin/gtplugin.h"
#endif

EDITOR_INFO editorInfo;

unsigned char notekeytbl1[] = {KEY_Z, KEY_S, KEY_X, KEY_D, KEY_C, KEY_V,
  KEY_G, KEY_B, KEY_H, KEY_N, KEY_J, KEY_M, KEY_COMMA, KEY_L, KEY_COLON};

unsigned char notekeytbl2[] = {KEY_Q, KEY_2, KEY_W, KEY_3, KEY_E, KEY_R,
  KEY_5, KEY_T, KEY_6, KEY_Y, KEY_7, KEY_U, KEY_I, KEY_9, KEY_O, KEY_0, KEY_P};

unsigned char dmckeytbl[] = {KEY_A, KEY_W, KEY_S, KEY_E, KEY_D, KEY_F,
  KEY_T, KEY_G, KEY_Y, KEY_H, KEY_U, KEY_J, KEY_K, KEY_O, KEY_L, KEY_P};

unsigned char jankokeytbl1[] = {KEY_Z, KEY_S, KEY_X, KEY_D, KEY_C, KEY_F, KEY_V,
  KEY_G, KEY_B, KEY_H, KEY_N, KEY_J, KEY_M, KEY_K, KEY_COMMA, KEY_L, KEY_COLON};

unsigned char jankokeytbl2[] = {KEY_Q, KEY_2, KEY_W, KEY_3, KEY_E, KEY_4, KEY_R,
  KEY_5, KEY_T, KEY_6, KEY_Y, KEY_7, KEY_U, KEY_8, KEY_I, KEY_9, KEY_O, KEY_0, KEY_P};

unsigned char patterncopybuffer[MAX_PATTROWS*4+4];
// The rows cut / copied last are a whole pattern (nothing was marked)
int patterncopywhole = 0;
unsigned char cmdcopybuffer[MAX_PATTROWS*4+4];
int patterncopyrows = 0;
int cmdcopyrows = 0;

//int epnum[MAX_CHN];
//int editorInfo.eppos;
//int editorInfo.epview;
//int editorInfo.epcolumn;
//int editorInfo.epchn;
//int editorInfo.epoctave = 2;
//int editorInfo.epmarkchn = -1;
//int editorInfo.epmarkstart;
//int editorInfo.epmarkend;

// CMD+SHIFT+A (CTRL+SHIFT+A): the rows of all three channels marked, from
// row 00 to the end of the longest pattern shown (patternmarkall()). It is
// the usual mark (epmarkchn, epmarkstart, epmarkend: the cursor channel's)
// plus this flag, and ends when that mark ends or changes
// (patternmarkedall()). Copy, cut, paste, DEL / BACKSPACE, ALT+DEL and the
// transposes (SHIFT+Q/A/W/S, ALT+UP/DOWN, OCTAVE) work on all three
static int markall = 0;
static int markallchn, markallstart, markallend;
// A copy of the three channels' marked rows: SHIFT+V pastes each into its
// own channel from the cursor's row. A one-channel copy ends it
static unsigned char markallcopy[MAX_CHN][MAX_PATTROWS*4];
static int markallcopyrows[MAX_CHN];
static int markallcopied = 0;

// Is the three-channel mark there?
int patternmarkedall(void)
{
  if ((markall) && (editorInfo.epmarkchn == markallchn) && (editorInfo.epmarkchn >= 0) &&
      (editorInfo.epmarkstart == markallstart) && (editorInfo.epmarkend == markallend))
    return 1;
  markall = 0;
  return 0;
}

// CMD+SHIFT+A: marks every row of the three patterns shown (again: unmarks)
void patternmarkall(void)
{
  int c, longest = 0;

  if (patternmarkedall())
  {
    editorInfo.epmarkchn = -1;
    markall = 0;
    gui_message("Unmarked");
    return;
  }
  for (c = 0; c < MAX_CHN; c++)
  {
    int len = pattlen[editorUndoInfo.editorInfo[c].epnum];
    if (len > longest) longest = len;
  }
  if (longest < 1) return;
  editorInfo.epmarkchn = editorInfo.epchn;
  editorInfo.epmarkstart = 0;
  editorInfo.epmarkend = longest - 1;
  markall = 1;
  markallchn = editorInfo.epmarkchn;
  markallstart = editorInfo.epmarkstart;
  markallend = editorInfo.epmarkend;
  gui_message("All three channels marked, rows 00-%02X (CMD+SHIFT+A again: unmark)", longest - 1);
}

// The three-channel mark's rows in channel c's pattern: first and last
// (returns 0 if it has none of them)
static int markallrows(int c, int *first, int *last)
{
  int p = editorUndoInfo.editorInfo[c].epnum;

  *first = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkstart : editorInfo.epmarkend;
  *last = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkend : editorInfo.epmarkstart;
  if (*first < 0) *first = 0;
  if (*last >= pattlen[p]) *last = pattlen[p] - 1;
  return *first <= *last;
}

static void patternclearmarked(int commands);

// A key with all three channels marked: copy, cut, clear, note-offs out and
// transposes go to every channel. Returns 1 if the key was one of them
static int markallcommand(void)
{
  int c, d, first, last;

  // ALT+DEL / ALT+BACKSPACE: the note-offs of the marked rows
  if (((rawkey == KEY_DEL) || (rawkey == KEY_BACKSPACE)) && (altpressed) && (!ctrlpressed))
  {
    int removed = 0;
    for (c = 0; c < MAX_CHN; c++)
    {
      int p = editorUndoInfo.editorInfo[c].epnum;
      if (!markallrows(c, &first, &last)) continue;
      undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
      for (d = first; d <= last; d++)
      {
        if (pattern[p][d*4] == KEYOFF)
        {
          pattern[p][d*4] = REST;
          removed++;
        }
      }
    }
    gui_message("Note-offs removed from the marked rows of all three channels: %d", removed);
    return 1;
  }
  // DEL / BACKSPACE: clears the marked rows (SHIFT: their commands too)
  if ((rawkey == KEY_DEL) || ((rawkey == KEY_BACKSPACE) && (!ctrlpressed) && (!altpressed)))
  {
    for (c = 0; c < MAX_CHN; c++)
    {
      undoAreaSetCheckForChange(UNDO_AREA_PATTERN, editorUndoInfo.editorInfo[c].epnum, UNDO_AREA_DIRTY_CHECK);
      editorInfo.epmarkchn = c;
      patternclearmarked(shiftpressed);
    }
    editorInfo.epmarkchn = markallchn;
    return 1;
  }
  if (!shiftpressed) return 0;
  switch (rawkey)
  {
    // Copy / cut: each channel's marked rows; the mark ends, as a copy's does
    case KEY_C:
    case KEY_X:
    for (c = 0; c < MAX_CHN; c++)
    {
      int p = editorUndoInfo.editorInfo[c].epnum;
      markallcopyrows[c] = 0;
      if (!markallrows(c, &first, &last)) continue;
      if (rawkey == KEY_X) undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
      for (d = first; d <= last; d++)
      {
        memcpy(&markallcopy[c][(d - first) * 4], &pattern[p][d*4], 4);
        if (rawkey == KEY_X)
        {
          pattern[p][d*4] = REST;
          pattern[p][d*4+1] = 0;
          pattern[p][d*4+2] = 0;
          pattern[p][d*4+3] = 0;
        }
      }
      markallcopyrows[c] = last - first + 1;
    }
    markallcopied = 1;
    editorInfo.epmarkchn = -1;
    markall = 0;
    gui_message("%s the marked rows of all three channels (SHIFT+V pastes them)", (rawkey == KEY_X) ? "Cut" : "Copied");
    return 1;

    // Transposes: halfstep (Q / A) or octave (W / S) up / down
    case KEY_Q:
    case KEY_A:
    case KEY_W:
    case KEY_S:
    if (ctrlpressed) return 0;
    {
      int steps = ((rawkey == KEY_W) || (rawkey == KEY_S)) ? 12 : 1;
      if ((rawkey == KEY_A) || (rawkey == KEY_S)) steps = -steps;
      patterntranspose(steps);
      gui_message("Marked rows of all three channels: %s %s", ((steps == 12) || (steps == -12)) ? "octave" : "halfstep",
        (steps > 0) ? "up" : "down");
    }
    return 1;
  }
  return 0;
}

// SHIFT+V after a three-channel copy: each channel's rows into its own
// pattern from the cursor's row (as far as each pattern goes)
static void markallpaste(void)
{
  int c, d, most = 0;

  for (c = 0; c < MAX_CHN; c++)
  {
    int p = editorUndoInfo.editorInfo[c].epnum;
    undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
    for (d = 0; d < markallcopyrows[c]; d++)
    {
      int row = editorInfo.eppos + d;
      if (row >= pattlen[p]) break;
      memcpy(&pattern[p][row*4], &markallcopy[c][d*4], 4);
    }
    if (markallcopyrows[c] > most) most = markallcopyrows[c];
  }
  editorInfo.eppos += most;
  if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
    editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  gui_message("Pasted on all three channels");
}

// The note a note key plays with the current key layout and octave
// (FIRSTNOTE...LASTNOTE), -1 if the key is not a note key
int notekeytonote(int key)
{
  int newnote = -1;
  unsigned c;

  switch (keypreset)
  {
    case KEY_TRACKER:
    for (c = 0; c < sizeof(notekeytbl1); c++)
    {
      if (key == notekeytbl1[c]) newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
    }
    for (c = 0; c < sizeof(notekeytbl2); c++)
    {
      if (key == notekeytbl2[c]) newnote = FIRSTNOTE+c+(editorInfo.epoctave+1)*12;
    }
    break;

    case KEY_DMC:
    for (c = 0; c < sizeof(dmckeytbl); c++)
    {
      if (key == dmckeytbl[c]) newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
    }
    break;

    case KEY_JANKO:
    for (c = 0; c < sizeof(jankokeytbl1); c++)
    {
      if (key == jankokeytbl1[c]) newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
    }
    for (c = 0; c < sizeof(jankokeytbl2); c++)
    {
      if (key == jankokeytbl2[c]) newnote = FIRSTNOTE+c+(editorInfo.epoctave+1)*12;
    }
    break;
  }
  if (newnote > LASTNOTE) newnote = -1;
  return newnote;
}

// Moves the cursor down after a note has been entered: 1 + STEPS rows,
// around to the start at the end of the pattern
static void noteadvance(void)
{
  int len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];

  editorInfo.eppos += 1 + editstep;
  if (editorInfo.eppos > len) editorInfo.eppos %= len + 1;
}

int patternrecording(void)
{
  return (recordmode) && (editorInfo.editmode == EDIT_PATTERN) && (isplaying()) && (!playstarting()) &&
    (followplay) && (!followsuspended);
}

int patternrecordpos(int c, int next, int *patt, int *row, int *trans)
{
  // The current frame's middle (when the note comes in it isn't known), or
  // the row playing / the next row
  double fraction = (next < 0) ? 0.5 : (next ? 1000.0 : -1000.0);
  int skip, r;

  if (!patternrecording()) return 0;
  r = playrecordrow(c, fraction, patt, row, trans, &skip);
  if ((r) && (skip)) playrecordskip(c, *patt, *row);
  return r;
}

// A note (or keyoff) recorded while following the playback, on the row it
// sounded in (see patternrecordpos()): as it sounded, so the pattern's
// transpose is taken off. A keyoff doesn't replace a note
static void recordnoteat(int patt, int row, int trans, int note, int ins)
{
  unsigned char *p;

  if ((patt < 0) || (patt >= MAX_PATT) || (row < 0) || (row >= pattlen[patt])) return;
  p = &pattern[patt][row * 4];
  if (note == KEYOFF)
  {
    if (p[0] == REST) p[0] = KEYOFF;
    return;
  }
  if ((note < FIRSTNOTE) || (note > LASTNOTE)) return;
  note -= (signed char)trans;
  if (note < FIRSTNOTE) note = FIRSTNOTE;
  if (note > LASTNOTE) note = LASTNOTE;
  p[0] = (unsigned char)note;
  p[1] = (unsigned char)ins;
}

// A MIDI note when the notes go to 2-3 channels (see midichord): in edit
// mode it is entered on its channel and row, and it is played on that
// channel. A note that starts a row moves the cursor down. A note struck
// together with earlier ones (a chord) isn't entered over one of them when
// two of the chord's channels show the same pattern. Keys left out of a
// chord do nothing. While following the playback the note goes on the row
// it sounded in (midirecord, see patternrecording())
static void midipolynote(int note)
{
  int c = midichordchn;
  int p, c2, row;

  if ((c < 0) || (c >= MAX_CHN)) return;
  p = midirecord ? midirecpatt : editorUndoInfo.editorInfo[c].epnum;
  row = midirecord ? midirecrow : midichordrow;
  if ((recordmode) && (row >= 0) && (row < pattlen[p]))
  {
    int shared = -1;
    for (c2 = 0; c2 < MAX_CHN; c2++)
    {
      if ((c2 != c) && (midichordmask & (1 << c2)) && (editorUndoInfo.editorInfo[c2].epnum == p)) shared = c2;
    }
    if (shared >= 0)
      gui_message("Chord note not entered: channels %d and %d show the same pattern", shared + 1, c + 1);
    else if (midirecord)
      recordnoteat(p, row, midirectrans, note, midinoteinstr());
    else
    {
      pattern[p][row*4] = note;
      pattern[p][row*4+1] = midinoteinstr();
    }
  }
  if ((recordmode) && (midichordfirst) && (autoadvance < 2) && (!midirecord)) noteadvance();
  if (!midinoteplayed) playtestnote(note, midinoteinstr(), c);
}

// The sustain pedal (MIDI CC 64) pressed: a keyoff (---) on the tracks the
// pedal's MIDI channel plays, as its notes go there (MIDI CURSOR: the
// cursor's track, or from it on 2-3 PATTERNS; MIDI INPUT 1-3: the channel's
// tracks). While recording (following the playback) on the row playing,
// else in edit mode at the cursor's row (the cursor moves on). Their notes
// are let go, also in jam mode
static void pedalkeyoff(void)
{
  int voices[MAX_CHN];
  int n = midigroupvoices(midinotechannel, voices);
  int k, atcursor = 0;

  for (k = 0; k < n; k++)
  {
    int v = voices[k];
    int patt, row, trans, skip;

    if ((v < 0) || (v >= MAX_CHN)) continue;
    if (patternrecording())
    {
      if (playrecordrow(v, 0.5, &patt, &row, &trans, &skip)) recordnoteat(patt, row, trans, KEYOFF, 0);
    }
    else if (recordmode)
    {
      int p = editorUndoInfo.editorInfo[v].epnum;

      if (editorInfo.eppos < pattlen[p])
      {
        pattern[p][editorInfo.eppos*4] = KEYOFF;
        pattern[p][editorInfo.eppos*4+1] = 0;
      }
      atcursor = 1;
    }
    playtestnote(KEYOFF, 0, v);
  }
  if ((atcursor) && (autoadvance < 2)) noteadvance();
}

// While the song plays and the editor follows it, HOME / END / PGUP / PGDN
// move the playback there (as the numpad's row jumps do), within the
// patterns shown: the cursor alone would be taken back by the playback.
// With SHIFT (marking rows) they move the cursor as always. Returns nonzero
// if the playback moved
static int playbackjump(int row)
{
  int len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];

  if ((!isplaying()) || (!followplay) || (followsuspended) || (shiftpressed) || (len < 1)) return 0;
  if (row < 0) row = 0;
  if (row > len - 1) row = len - 1;
  patternjump(row);
  return 1;
}

// MIDI CC 1 (the mod wheel) in the tracker: the pattern editor goes to a
// row of the cursor's pattern over the wheel's travel: up (127) = the first
// row, down (0) = the last. While the song plays and the editor follows it the playback
// goes there too, as with HOME / END. In the SID designer CC 1 is the PW
// slider instead (gui_designermidicc())
void patternmodwheel(int value)
{
  int len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  int row;

  if (len < 1) return;
  if (value < 0) value = 0;
  if (value > 127) value = 127;
  row = ((127 - value) * (len - 1) + 63) / 127;
  if (row == editorInfo.eppos) return;
  if (playbackjump(row)) return;
  editorInfo.eppos = row;
  editorInfo.epview = editorInfo.eppos-VISIBLEPATTROWS/2;
}

// DEL (or BACKSPACE, the delete key of a Mac laptop) with rows marked:
// clears the marked rows' notes and instruments, with SHIFT their commands
// too. The rows stay marked
static void patternclearmarked(int commands)
{
  int c = editorInfo.epmarkchn;
  int p, first, last, d;

  if ((c < 0) || (c >= MAX_CHN)) return;
  p = editorUndoInfo.editorInfo[c].epnum;
  first = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkstart : editorInfo.epmarkend;
  last = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkend : editorInfo.epmarkstart;
  if (last >= pattlen[p]) last = pattlen[p] - 1;
  if (first < 0) first = 0;
  for (d = first; d <= last; d++)
  {
    pattern[p][d*4] = REST;
    pattern[p][d*4+1] = 0;
    if (commands)
    {
      pattern[p][d*4+2] = 0;
      pattern[p][d*4+3] = 0;
    }
  }
  gui_message(commands ? "Marked rows cleared" : "Marked notes cleared (SHIFT+DEL: commands too)");
}

// ALT+DEL (OPTION+DELETE on macOS; ALT+BACKSPACE too, the delete key of a
// Mac laptop): removes the note-offs (---) and leaves the notes. With rows
// marked only from those, otherwise from every pattern the cursor's track
// plays in this subtune
static void patternremovekeyoffs(void)
{
  int done[MAX_PATT];
  int removed = 0, patts = 0;
  int c, p, d, first, last;

  if (editorInfo.epmarkchn != -1)
  {
    c = editorInfo.epmarkchn;
    p = editorUndoInfo.editorInfo[c].epnum;
    first = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkstart : editorInfo.epmarkend;
    last = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkend : editorInfo.epmarkstart;
    if (last >= pattlen[p]) last = pattlen[p] - 1;
    if (first < 0) first = 0;
    undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
    for (d = first; d <= last; d++)
    {
      if (pattern[p][d*4] == KEYOFF)
      {
        pattern[p][d*4] = REST;
        removed++;
      }
    }
    gui_message("Note-offs removed from the marked rows: %d", removed);
    return;
  }

  c = editorInfo.epchn;
  memset(done, 0, sizeof done);
  // The pattern shown counts even if the orderlist doesn't play it
  done[editorUndoInfo.editorInfo[c].epnum] = 1;
  for (d = 0; d < MAX_SONGLEN; d++)
  {
    int e = songorder[editorInfo.esnum][c][d];
    if (e == LOOPSONG) break;
    if (e < MAX_PATT) done[e] = 1;
  }
  for (p = 0; p < MAX_PATT; p++)
  {
    int here = 0;

    if (!done[p]) continue;
    undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
    for (d = 0; d < pattlen[p]; d++)
    {
      if (pattern[p][d*4] == KEYOFF)
      {
        pattern[p][d*4] = REST;
        here++;
      }
    }
    if (here) patts++;
    removed += here;
  }
  if (removed)
    gui_message("Note-offs removed from track %d: %d (in %d pattern%s)", c + 1, removed, patts, (patts == 1) ? "" : "s");
  else
    gui_message("Track %d has no note-offs", c + 1);
}

// INS / CTRL+BACKSPACE: inserts an empty row at the cursor (the pattern's
// last row drops off). On the end mark the pattern gets one row longer
static void patterninsertrow(void)
{
  int p = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;

  if (editorInfo.epmarkchn == editorInfo.epchn) editorInfo.epmarkchn = -1;
  if ((pattlen[p]-editorInfo.eppos)*4-4 >= 0)
  {
    memmove(&pattern[p][editorInfo.eppos*4+4], &pattern[p][editorInfo.eppos*4], (pattlen[p]-editorInfo.eppos)*4-4);
    pattern[p][editorInfo.eppos*4] = REST;
    pattern[p][editorInfo.eppos*4+1] = 0x00;
    pattern[p][editorInfo.eppos*4+2] = 0x00;
    pattern[p][editorInfo.eppos*4+3] = 0x00;
  }
  else if ((editorInfo.eppos == pattlen[p]) && (pattlen[p] < MAX_PATTROWS))
  {
    pattern[p][editorInfo.eppos*4] = REST;
    pattern[p][editorInfo.eppos*4+1] = 0x00;
    pattern[p][editorInfo.eppos*4+2] = 0x00;
    pattern[p][editorInfo.eppos*4+3] = 0x00;
    pattern[p][editorInfo.eppos*4+4] = ENDPATT;
    pattern[p][editorInfo.eppos*4+5] = 0x00;
    pattern[p][editorInfo.eppos*4+6] = 0x00;
    pattern[p][editorInfo.eppos*4+7] = 0x00;
    countthispattern();
    editorInfo.eppos = pattlen[p];
  }
}

// CTRL+cursor keys: nudges the cursor row (note, instrument and command) one
// row up / down (drow) or to the track left / right (dchn). It trades places
// with the row it goes to, so nothing is lost (an empty row: it just moves).
// The cursor goes along. With rows marked on the cursor's track the marked
// rows go together, and the mark with them
static void patternnudge(int drow, int dchn)
{
  int c = editorInfo.epchn;
  int p = editorUndoInfo.editorInfo[c].epnum;
  int len = pattlen[p];
  int marked = (editorInfo.epmarkchn == c);
  int first = editorInfo.eppos;
  int last = editorInfo.eppos;
  int r, k;

  if (marked)
  {
    first = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkstart : editorInfo.epmarkend;
    last = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkend : editorInfo.epmarkstart;
    if (last >= len) last = len - 1;
  }
  if ((first < 0) || (first > last) || (first >= len)) return;

  if (drow)
  {
    unsigned char temp[4];

    if ((first + drow < 0) || (last + drow >= len)) return;
    if (drow < 0)
    {
      // The row above goes below the moved rows
      memcpy(temp, &pattern[p][(first-1)*4], 4);
      memmove(&pattern[p][(first-1)*4], &pattern[p][first*4], (last-first+1)*4);
      memcpy(&pattern[p][last*4], temp, 4);
    }
    else
    {
      memcpy(temp, &pattern[p][(last+1)*4], 4);
      memmove(&pattern[p][(first+1)*4], &pattern[p][first*4], (last-first+1)*4);
      memcpy(&pattern[p][first*4], temp, 4);
    }
    editorInfo.eppos += drow;
    if (marked)
    {
      editorInfo.epmarkstart += drow;
      editorInfo.epmarkend += drow;
    }
  }
  else
  {
    int c2 = c + dchn;
    int p2;

    if ((c2 < 0) || (c2 >= MAX_CHN)) return;
    p2 = editorUndoInfo.editorInfo[c2].epnum;
    if (p2 == p)
    {
      gui_message("Tracks %d and %d show the same pattern (%02X)", c + 1, c2 + 1, p);
      return;
    }
    if (last >= pattlen[p2])
    {
      gui_message("Pattern %02X of track %d is too short", p2, c2 + 1);
      return;
    }
    for (r = first; r <= last; r++)
    {
      for (k = 0; k < 4; k++)
      {
        unsigned char b = pattern[p][r*4+k];
        pattern[p][r*4+k] = pattern[p2][r*4+k];
        pattern[p2][r*4+k] = b;
      }
    }
    editorInfo.epchn = c2;
    if (marked) editorInfo.epmarkchn = c2;
  }
}

// ALT+UP/DOWN (OPTION on macOS): the marked rows, or with nothing marked the
// cursor track's pattern, a halfstep up / down (with SHIFT an octave)
static void patternalttranspose(int dir)
{
  int marked = (editorInfo.epmarkchn != -1);
  int octave = shiftonlypressed;
  int patt = patterntranspose(octave ? dir * 12 : dir);

  if (patternmarkedall())
    gui_message("Marked rows of all three channels: %s %s", octave ? "octave" : "halfstep", (dir > 0) ? "up" : "down");
  else
    gui_message("%s %02X: %s %s", marked ? "Marked rows of pattern" : "Pattern", patt,
      octave ? "octave" : "halfstep", (dir > 0) ? "up" : "down");
}

void patterncommands(void)
{
  int c, scrrep;

  // CTRL+SHIFT+A (CMD+SHIFT+A on macOS comes as a menu command): all three
  // channels marked
  if ((rawkey == KEY_A) && (ctrlpressed) && (shiftonlypressed) && (!altpressed))
  {
    patternmarkall();
    return;
  }
  // All three channels marked: copy, cut, clear, transposes on all three
  if ((patternmarkedall()) && (markallcommand())) return;

  // ALT+DEL / ALT+BACKSPACE: no note-offs (see patternremovekeyoffs())
  if (((rawkey == KEY_DEL) || (rawkey == KEY_BACKSPACE)) && (altpressed) && (!ctrlpressed))
  {
    patternremovekeyoffs();
    return;
  }

  // DEL / BACKSPACE with rows marked clear them (see patternclearmarked())
  if (((rawkey == KEY_DEL) || ((rawkey == KEY_BACKSPACE) && (!ctrlpressed) && (!altpressed))) && (editorInfo.epmarkchn != -1))
  {
    patternclearmarked(shiftpressed);
    return;
  }

  // [ ] select the pattern. < > select the instrument here too (as in the
  // instrument editor), see generalcommands()
  switch(key)
  {
    case '[':
    prevpattern();
    break;

    case ']':
    nextpattern();
    break;
  }
  {
    int newnote = -1;
    int newinstr = editorInfo.einum;
    // A MIDI note has been played already, as it came (midinotehook())
    int midiplayed = 0;
    // While following the playback: where the note is recorded (see
    // patternrecording())
    int rec = 0, recpatt = 0, recrow = 0, rectrans = 0;
    if (key)
    {
      switch (keypreset)
      {
        case KEY_TRACKER:
        for (c = 0; c < sizeof(notekeytbl1); c++)
        {
          if ((rawkey == notekeytbl1[c]) && (!editorInfo.epcolumn) && (!shiftpressed))
          {
            newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
          }
        }
        for (c = 0; c < sizeof(notekeytbl2); c++)
        {
          if ((rawkey == notekeytbl2[c]) && (!editorInfo.epcolumn) && (!shiftpressed))
          {
            newnote = FIRSTNOTE+c+(editorInfo.epoctave+1)*12;
          }
        }
        break;

        case KEY_DMC:
        for (c = 0; c < sizeof(dmckeytbl); c++)
        {
          if ((rawkey == dmckeytbl[c]) && (!editorInfo.epcolumn) && (!shiftpressed))
          {
            newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
          }
        }
        break;
        
        case KEY_JANKO:
        for (c = 0; c < sizeof(jankokeytbl1); c++)
        {
          if ((rawkey == jankokeytbl1[c]) && (!editorInfo.epcolumn) && (!shiftpressed))
          {
            newnote = FIRSTNOTE+c+editorInfo.epoctave*12;
          }
        }
        for (c = 0; c < sizeof(jankokeytbl2); c++)
        {
          if ((rawkey == jankokeytbl2[c]) && (!editorInfo.epcolumn) && (!shiftpressed))
          {
            newnote = FIRSTNOTE+c+(editorInfo.epoctave+1)*12;
          }
        }
        break;
      }
    }

    if (newnote > LASTNOTE) newnote = -1;
    // A note from a MIDI keyboard works like a note key, in any column. With
    // MIDI INPUT 2-3 PATTERNS the notes go to 2-3 channels (see midichord)
    if (midinoteon)
    {
      if ((midichord <= 1) && (!midinoterouted))
      {
        newnote = midinoteon;
        newinstr = midinoteinstr();
        midiplayed = midinoteplayed;
        if (midirecord)
        {
          rec = 1;
          recpatt = midirecpatt;
          recrow = midirecrow;
          rectrans = midirectrans;
        }
      }
      else midipolynote(midinoteon);
    }
    // DEL clears the note (a rest; with SHIFT the command too). It used to
    // delete the row, which BACKSPACE does now (see below)
    if ((rawkey == KEY_DEL) && (!editorInfo.epcolumn)) newnote = REST;
    if ((rawkey == 0x14) && (!editorInfo.epcolumn)) newnote = KEYOFF;
    // CTRL+SHIFT+RETURN (CMD+SHIFT+RETURN too on macOS) and the sustain
    // pedal (MIDI CC 64 pressed) enter a keyoff, in any column like a MIDI
    // note. CAPSLOCK enters one too
    if (midikeyoff) pedalkeyoff();
    else if ((rawkey == KEY_ENTER) && (shiftonlypressed) && ((ctrlpressed) || (metapressed)) && (!altpressed))
      newnote = KEYOFF;
    // RETURN goes back to the start of the song without playing, as in a
    // DAW. What RETURN did in the other columns is SHIFT+RETURN's: go to the
    // instrument / table, or with an empty table pointer make a new table
    // entry. The vibrato / portamento parameter conversion (SHIFT+RETURN
    // before) is ALT+SHIFT+RETURN (OPTION+SHIFT+RETURN on macOS)
    else if ((rawkey == KEY_ENTER) && (!shiftpressed))
    {
      gotosongstart();
      return;
    }
    else if (rawkey == KEY_ENTER)
    {
      int convert = (altpressed) && (shiftonlypressed);

      switch(editorInfo.epcolumn)
      {
        case 0:
        newnote = KEYON;
        break;

        case 1:
        case 2:
        if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1])
        {
          gotoinstr(pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1]);
          return;
        }
        break;

        default:
        switch (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2])
        {
          case CMD_SETWAVEPTR:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            gototable(WTBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
            return;
          }
          else
          {
            if (shiftpressed)
            {
              int pos = gettablelen(WTBL);
              if (pos >= MAX_TABLELEN-1) pos = MAX_TABLELEN - 1;
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
              gototable(WTBL, pos);
              return;
            }
          }
          break;

          case CMD_SETPULSEPTR:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            gototable(PTBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
            return;
          }
          else
          {
            if (shiftpressed)
            {
              int pos = gettablelen(PTBL);
              if (pos >= MAX_TABLELEN-1) pos = MAX_TABLELEN - 1;
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
              gototable(PTBL, pos);
              return;
            }
          }
          break;

          case CMD_SETFILTERPTR:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            gototable(FTBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
            return;
          }
          else
          {
            if (shiftpressed)
            {
              int pos = gettablelen(FTBL);
              if (pos >= MAX_TABLELEN-1) pos = MAX_TABLELEN - 1;
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
              gototable(FTBL, pos);
              return;
            }
          }
          break;

          case CMD_FUNKTEMPO:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            if (!convert)
            {
              gototable(STBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
              return;
            }
            else
            {
              int pos = makespeedtable(pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3], MST_FUNKTEMPO, 1);
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
            }
          }
          else
          {
            if (shiftpressed)
            {
              int pos = findfreespeedtable();
              if (pos >= 0)
              {
                pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
                gototable(STBL, pos);
                return;
              }
            }
          }
          break;

          case CMD_PORTAUP:
          case CMD_PORTADOWN:
          case CMD_TONEPORTA:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            if (!convert)
            {
              gototable(STBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
              return;
            }
            else
            {
              int pos = makespeedtable(pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3], MST_PORTAMENTO, 1);
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
            }
          }
          else
          {
            if (shiftpressed)
            {
              int pos = findfreespeedtable();
              if (pos >= 0)
              {
                pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
                gototable(STBL, pos);
                return;
              }
            }
          }
          break;

          case CMD_VIBRATO:
          if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3])
          {
            if (!convert)
            {
              gototable(STBL, pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] - 1);
              return;
            }
            else
            {
              int pos = makespeedtable(pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3], editorInfo.finevibrato, 1);
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
            }
          }
          else
          {
            if (shiftpressed)
            {
              int pos = findfreespeedtable();
              if (pos >= 0)
              {
                pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
                gototable(STBL, pos);
                return;
              }
            }
          }
          break;
        }
        break;
      }
      if ((autoadvance < 2) && (editorInfo.epcolumn))
      {
        editorInfo.eppos++;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
        {
          editorInfo.eppos = 0;
        }
      }
    }

    // A note or keyoff from the keyboard while following the playback: on
    // the row it sounds in (a keyoff doesn't stop the next row's note)
    if ((!midinoteon) && (newnote >= FIRSTNOTE) && (newnote <= LASTNOTE))
      rec = patternrecordpos(editorInfo.epchn, -1, &recpatt, &recrow, &rectrans) != 0;
    if ((!midinoteon) && (newnote == KEYOFF) && (patternrecording()))
    {
      int skip;
      rec = playrecordrow(editorInfo.epchn, 0.5, &recpatt, &recrow, &rectrans, &skip) != 0;
    }

    if ((newnote >= 0) && (rec) && (recordmode) && (((newnote >= FIRSTNOTE) && (newnote <= LASTNOTE)) || (newnote == KEYOFF)))
    {
      // (The cursor follows the playback)
      recordnoteat(recpatt, recrow, rectrans, newnote, newinstr);
      if ((!midiplayed) || (newnote != midinoteon)) playtestnote(newnote, newinstr, editorInfo.epchn);
    }
    else if (newnote >= 0)
    {
      if ((recordmode) && (editorInfo.eppos < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]))
      {
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4] = newnote;
        if (newnote < REST)
        {
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] = newinstr;
        }
        else
        {
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] = 0;
        }
        if ((shiftpressed) && (newnote == REST))
        {
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] = 0;
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = 0;
        }
      }
      if (recordmode)
      {
        if (autoadvance < 2) noteadvance();
      }
      if ((!midiplayed) || (newnote != midinoteon)) playtestnote(newnote, newinstr, editorInfo.epchn);
    }
  }
  switch(rawkey)
  {
    case KEY_O:
    if (shiftpressed) shrinkpattern();
    break;

    case KEY_P:
    if (shiftpressed) expandpattern();
    break;

    case KEY_J:
    if (shiftpressed) joinpattern();
    break;

    case KEY_K:
    if (shiftpressed) splitpattern();
    break;

    case KEY_Z:
    if (shiftonlypressed)
    {
      autoadvance++;
      if (autoadvance > 2) autoadvance = 0;
      if (keypreset == KEY_TRACKER)
      {
        if (autoadvance == 1) autoadvance = 2;
      }
    }
    break;

    case KEY_E:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart < editorInfo.epmarkend)
        {
          int d = 0;
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            cmdcopybuffer[d*4+2] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2];
            cmdcopybuffer[d*4+3] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3];
            d++;
          }
          cmdcopyrows = d;
        }
        else
        {
          int d = 0;
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            cmdcopybuffer[d*4+2] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2];
            cmdcopybuffer[d*4+3] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3];
            d++;
          }
          cmdcopyrows = d;
        }
        editorInfo.epmarkchn = -1;
      }
      else
      {
        if (editorInfo.eppos < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
        {
          cmdcopybuffer[2] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2];
          cmdcopybuffer[3] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3];
          cmdcopyrows = 1;
        }
      }
    }
    break;

    case KEY_R:
    if (shiftpressed)
    {
      for (c = 0; c < cmdcopyrows; c++)
      {
        if (editorInfo.eppos >= pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) break;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] = cmdcopybuffer[c*4+2];
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = cmdcopybuffer[c*4+3];
        editorInfo.eppos++;
      }
    }
    break;

    case KEY_I:
    if (shiftpressed)
    {
      int d, e;
      char temp;
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          e = editorInfo.epmarkend;
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            for (d = 0; d < 4; d++)
            {
              temp = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+d];
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+d] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][e*4+d];
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][e*4+d] = temp;
            }
            e--;
            if (e < c) break;
          }
        }
        else
        {
          e = editorInfo.epmarkstart;
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            for (d = 0; d < 4; d++)
            {
              temp = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+d];
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+d] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][e*4+d];
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][e*4+d] = temp;
            }
            e--;
            if (e < c) break;
          }
        }
      }
      else
      {
        e = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum] - 1;
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          for (d = 0; d < 4; d++)
          {
            temp = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+d];
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+d] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][e*4+d];
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][e*4+d] = temp;
          }
          e--;
          if (e < c) break;
        }
      }
    }
    break;

    case KEY_Q:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] < LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4]++;
          }
        }
        else
        {
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] < LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4]++;
          }
        }
      }
      else
      {
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          if ((pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] < LASTNOTE) &&
              (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] >= FIRSTNOTE))
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4]++;
        }
      }
    }
    break;

    case KEY_A:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] > FIRSTNOTE))
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4]--;
          }
        }
        else
        {
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] > FIRSTNOTE))
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4]--;
          }
        }
      }
      else
      {
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          if ((pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] <= LASTNOTE) &&
              (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] > FIRSTNOTE))
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4]--;
        }
      }
    }
    break;

    case KEY_W:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] += 12;
              if (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] > LASTNOTE)
                pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = LASTNOTE;
            }
          }
        }
        else
        {
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] += 12;
              if (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] > LASTNOTE)
                pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = LASTNOTE;
            }
          }
        }
      }
      else
      {
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          if ((pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] <= LASTNOTE) &&
              (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] >= FIRSTNOTE))
          {
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] += 12;
            if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] > LASTNOTE)
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] = LASTNOTE;
          }
        }
      }
    }
    break;

    case KEY_S:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] -= 12;
              if (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] < FIRSTNOTE)
                pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = FIRSTNOTE;
            }
          }
        }
        else
        {
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            if ((pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] <= LASTNOTE) &&
                (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] >= FIRSTNOTE))
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] -= 12;
              if (pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] < FIRSTNOTE)
                pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = FIRSTNOTE;
            }
          }
        }
      }
      else
      {
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          if ((pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] <= LASTNOTE) &&
              (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] >= FIRSTNOTE))
          {
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] -= 12;
            if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] < FIRSTNOTE)
              pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] = FIRSTNOTE;
          }
        }
      }
    }
    break;

    case KEY_M:
    if (shiftpressed)
    {
      stepsize++;
      if (stepsize > MAX_PATTROWS) stepsize = MAX_PATTROWS;
    }
    break;

    case KEY_N:
    if (shiftpressed)
    {
      stepsize--;
      if (stepsize < 2) stepsize = 2;
    }
    break;

    case KEY_H:
    if (shiftpressed)
    {
      switch (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2])
      {
        case CMD_PORTAUP:
        case CMD_PORTADOWN:
        case CMD_VIBRATO:
        case CMD_TONEPORTA:
        if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] == CMD_TONEPORTA)
          c = editorInfo.eppos-1;
        else
          c = editorInfo.eppos;
        for (; c >= 0; c--)
        {
          if ((pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] >= FIRSTNOTE) &&
              (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] <= LASTNOTE))
          {
            int delta;
            int pitch1;
            int pitch2;
            int pos;
            int note = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] - FIRSTNOTE;
            int right = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] & 0xf;
            int left = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] >> 4;

            if (note > MAX_NOTES-1) note--;
            pitch1 = freqtbllo[note] | (freqtblhi[note] << 8);
            pitch2 = freqtbllo[note+1] | (freqtblhi[note+1] << 8);
            delta = pitch2 - pitch1;

            while (left--) delta <<= 1;
            while (right--) delta >>= 1;

            if (pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] == CMD_VIBRATO)
            {
              if (delta > 0xff) delta = 0xff;
            }
            pos = makespeedtable(delta, MST_RAW, 1);
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = pos + 1;
            break;
          }
        }
        break;
      }
    }
    break;

    case KEY_L:
    if (shiftpressed)
    {
      if (editorInfo.epmarkchn == -1)
      {
        editorInfo.epmarkchn = editorInfo.epchn;
        editorInfo.epmarkstart = 0;
        editorInfo.epmarkend = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]-1;
      }
      else editorInfo.epmarkchn = -1;
    }
    break;

    case KEY_C:
    case KEY_X:
    if (shiftpressed)
    {
      markallcopied = 0;
      if (editorInfo.epmarkchn != -1)
      {
        if (editorInfo.epmarkstart <= editorInfo.epmarkend)
        {
          int d = 0;
          for (c = editorInfo.epmarkstart; c <= editorInfo.epmarkend; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            patterncopybuffer[d*4] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4];
            patterncopybuffer[d*4+1] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+1];
            patterncopybuffer[d*4+2] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2];
            patterncopybuffer[d*4+3] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3];
            if (rawkey == KEY_X)
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = REST;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+1] = 0;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2] = 0;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3] = 0;
            }
            d++;
          }
          patterncopyrows = d;
          patterncopywhole = 0;
        }
        else
        {
          int d = 0;
          for (c = editorInfo.epmarkend; c <= editorInfo.epmarkstart; c++)
          {
            if (c >= pattlen[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum]) break;
            patterncopybuffer[d*4] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4];
            patterncopybuffer[d*4+1] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+1];
            patterncopybuffer[d*4+2] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2];
            patterncopybuffer[d*4+3] = pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3];
            if (rawkey == KEY_X)
            {
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4] = REST;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+1] = 0;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+2] = 0;
              pattern[editorUndoInfo.editorInfo[editorInfo.epmarkchn].epnum][c*4+3] = 0;
            }
            d++;
          }
          patterncopyrows = d;
          patterncopywhole = 0;
        }
        editorInfo.epmarkchn = -1;
      }
      else
      {
        int d = 0;
        for (c = 0; c < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]; c++)
        {
          patterncopybuffer[d*4] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4];
          patterncopybuffer[d*4+1] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+1];
          patterncopybuffer[d*4+2] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+2];
          patterncopybuffer[d*4+3] = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+3];
          if (rawkey == KEY_X)
          {
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4] = REST;
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+1] = 0;
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+2] = 0;
            pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][c*4+3] = 0;
          }
          d++;
        }
        patterncopyrows = d;
        patterncopywhole = 1;
      }
    }
    break;

    case KEY_V:
    if ((shiftpressed) && (markallcopied))
    {
      markallpaste();
      break;
    }
    if ((shiftpressed) && (patterncopyrows))
    {
      for (c = 0; c < patterncopyrows; c++)
      {
        if (editorInfo.eppos >= pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) break;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4] = patterncopybuffer[c*4];
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] = patterncopybuffer[c*4+1];
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] = patterncopybuffer[c*4+2];
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = patterncopybuffer[c*4+3];
        editorInfo.eppos++;
      }
    }
    break;

    // DEL on the instrument or command: clears it (on the note see above)
    case KEY_DEL:
    if ((recordmode) && (editorInfo.epcolumn) && (editorInfo.eppos < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]))
    {
      unsigned char *row = &pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4];
      if (editorInfo.epcolumn <= 2) row[1] = 0;
      else row[2] = row[3] = 0;
      if (autoadvance < 2)
      {
        editorInfo.eppos++;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = 0;
      }
    }
    break;

    // BACKSPACE deletes the row (DEL did before), CTRL+BACKSPACE inserts one
    // (as INS), so that the much used DEL key can't shift the pattern out of
    // step with the other channels
    case KEY_BACKSPACE:
    if (ctrlpressed)
    {
      patterninsertrow();
      break;
    }
    if (editorInfo.epmarkchn == editorInfo.epchn) editorInfo.epmarkchn = -1;
    if ((pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]-editorInfo.eppos)*4-4 >= 0)
    {
      memmove(&pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4],
        &pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+4],
        (pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]-editorInfo.eppos)*4-4);
      pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-4] = REST;
      pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-3] = 0x00;
      pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-2] = 0x00;
      pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-1] = 0x00;
    }
    else
    {
      if (editorInfo.eppos == pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
      {
        if (pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum] > 1)
        {
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-4] = ENDPATT;
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-3] = 0x00;
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-2] = 0x00;
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]*4-1] = 0x00;
          countthispattern();
          editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
        }
      }
    }
    break;

    case KEY_INS:
    patterninsertrow();
    break;

    // CTRL+cursor keys nudge the note (see patternnudge()). ALT+LEFT/RIGHT
    // select the pattern (SHIFT+LEFT/RIGHT too; CTRL did before)
    case KEY_RIGHT:
    if (ctrlpressed) patternnudge(0, 1);
    else if ((!shiftpressed) && (!altpressed))
    {
      editorInfo.epcolumn++;
      if (editorInfo.epcolumn >= 6)
      {
        editorInfo.epcolumn = 0;
        editorInfo.epchn++;
        if (editorInfo.epchn >= MAX_CHN) editorInfo.epchn = 0;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
      }
    }
    else
    {
      if (editorUndoInfo.editorInfo[editorInfo.epchn].epnum < MAX_PATT-1)
      {
        editorUndoInfo.editorInfo[editorInfo.epchn].epnum++;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
      }
      if (editorInfo.epchn == editorInfo.epmarkchn) editorInfo.epmarkchn = -1;
    }
    break;

    case KEY_LEFT:
    if (ctrlpressed) patternnudge(0, -1);
    else if ((!shiftpressed) && (!altpressed))
    {
      editorInfo.epcolumn--;
      if (editorInfo.epcolumn < 0)
      {
        editorInfo.epcolumn = 5;
        editorInfo.epchn--;
        if (editorInfo.epchn < 0) editorInfo.epchn = MAX_CHN-1;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
      }
    }
    else
    {
      if (editorUndoInfo.editorInfo[editorInfo.epchn].epnum > 0)
      {
        editorUndoInfo.editorInfo[editorInfo.epchn].epnum--;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
      }
      if (editorInfo.epchn == editorInfo.epmarkchn) editorInfo.epmarkchn = -1;
    }
    break;

    case KEY_HOME:
    if (playbackjump(0)) break;
    while (editorInfo.eppos != 0) patternup();
    break;

    case KEY_END:
    if (playbackjump(pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum] - 1)) break;
    while (editorInfo.eppos != pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) patterndown();
    break;

    case KEY_PGUP:
    if (playbackjump(editorInfo.eppos - PGUPDNREPEAT)) break;
    for (scrrep = PGUPDNREPEAT; scrrep; scrrep--)
      patternup();
    break;

    case KEY_PGDN:
    if (playbackjump(editorInfo.eppos + PGUPDNREPEAT)) break;
    for (scrrep = PGUPDNREPEAT; scrrep; scrrep--)
      patterndown();
    break;

    // CTRL+UP/DOWN nudge, ALT+UP/DOWN transpose
    case KEY_UP:
    if (ctrlpressed) patternnudge(-1, 0);
    else if (altpressed) patternalttranspose(1);
    else patternup();
    break;

    case KEY_DOWN:
    if (ctrlpressed) patternnudge(1, 0);
    else if (altpressed) patternalttranspose(-1);
    else patterndown();
    break;

    case KEY_APOST2:
    if (!shiftpressed)
    {
      editorInfo.epchn++;
      if (editorInfo.epchn >= MAX_CHN) editorInfo.epchn = 0;
      if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
    }
    else
    {
      editorInfo.epchn--;
      if (editorInfo.epchn < 0) editorInfo.epchn = MAX_CHN-1;
      if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
    }
    break;
    
    case KEY_1:
    case KEY_2:
    case KEY_3:
    if (shiftpressed)
      mutechannel(rawkey - KEY_1);
    break;
  }
  if ((keypreset == KEY_DMC) && (hexnybble >= 0) && (hexnybble <= 7) && (!editorInfo.epcolumn))
  {
    int oldbyte = pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4];
    editorInfo.epoctave = hexnybble;
    if ((oldbyte >= FIRSTNOTE) && (oldbyte <= LASTNOTE))
    {
      int newbyte;
      int oldnote = (oldbyte - FIRSTNOTE) %12;

      if (recordmode)
      {
        newbyte = oldnote+editorInfo.epoctave*12 + FIRSTNOTE;
        if (newbyte <= LASTNOTE)
        {
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4] = newbyte;
        }
      }
      if ((recordmode) && (autoadvance < 1))
      {
        editorInfo.eppos++;
        if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
        {
          editorInfo.eppos = 0;
        }
      }
    }
  }

  if ((hexnybble >= 0) && (editorInfo.epcolumn) && (recordmode))
  {
    if (editorInfo.eppos < pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
    {
      switch(editorInfo.epcolumn)
      {
        case 1:
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] &= 0x0f;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] |= hexnybble << 4;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] &= (MAX_INSTR - 1);
        break;

        case 2:
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] &= 0xf0;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] |= hexnybble;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+1] &= (MAX_INSTR - 1);
        break;

        case 3:
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2] = hexnybble;
        if (!pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2])
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = 0;
        break;

        case 4:
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] &= 0x0f;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] |= hexnybble << 4;
        if (!pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2])
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = 0;
        break;

        case 5:
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] &= 0xf0;
        pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] |= hexnybble;
        if (!pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+2])
          pattern[editorUndoInfo.editorInfo[editorInfo.epchn].epnum][editorInfo.eppos*4+3] = 0;
        break;
      }
    }
    if (autoadvance < 2)
    {
      editorInfo.eppos++;
      if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
      {
        editorInfo.eppos = 0;
      }
    }
  }
  editorInfo.epview = editorInfo.eppos-VISIBLEPATTROWS/2;
}


void patterndown(void)
{
  if (shiftpressed)
  {
    if ((editorInfo.epmarkchn != editorInfo.epchn) || (editorInfo.eppos != editorInfo.epmarkend))
    {
      editorInfo.epmarkchn = editorInfo.epchn;
      editorInfo.epmarkstart = editorInfo.epmarkend = editorInfo.eppos;
    }
  }
  editorInfo.eppos++;
  if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
  {
    editorInfo.eppos = 0;
  }
  if (shiftpressed) editorInfo.epmarkend = editorInfo.eppos;
}

void patternup(void)
{
  if (shiftpressed)
  {
    if ((editorInfo.epmarkchn != editorInfo.epchn) || (editorInfo.eppos != editorInfo.epmarkend))
    {
      editorInfo.epmarkchn = editorInfo.epchn;
      editorInfo.epmarkstart = editorInfo.epmarkend = editorInfo.eppos;
    }
  }
  editorInfo.eppos--;
  if (editorInfo.eppos < 0)
  {
    editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  }
  if (shiftpressed) editorInfo.epmarkend = editorInfo.eppos;
}

void prevpattern(void)
{
  if (editorUndoInfo.editorInfo[editorInfo.epchn].epnum > 0)
  {
    editorUndoInfo.editorInfo[editorInfo.epchn].epnum--;
    if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  }
  if (editorInfo.epchn == editorInfo.epmarkchn) editorInfo.epmarkchn = -1;
}

void nextpattern(void)
{
  if (editorUndoInfo.editorInfo[editorInfo.epchn].epnum < MAX_PATT-1)
  {
    editorUndoInfo.editorInfo[editorInfo.epchn].epnum++;
    if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum]) editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  }
  if (editorInfo.epchn == editorInfo.epmarkchn) editorInfo.epmarkchn = -1;
}

void shrinkpattern(void)
{
  int c = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
  int l = pattlen[c];
  int nl = l/2;
  int d;

  if (pattlen[c] < 2) return;

  stopsong();

  for (d = 0; d < nl; d++)
  {
    pattern[c][d*4] = pattern[c][d*2*4];
    pattern[c][d*4+1] = pattern[c][d*2*4+1];
    pattern[c][d*4+2] = pattern[c][d*2*4+2];
    pattern[c][d*4+3] = pattern[c][d*2*4+3];
  }

  pattern[c][nl*4] = ENDPATT;
  pattern[c][nl*4+1] = 0;
  pattern[c][nl*4+2] = 0;
  pattern[c][nl*4+3] = 0;

  editorInfo.eppos /= 2;

  countthispattern();
}

void expandpattern(void)
{
  int c = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
  int l = pattlen[c];
  int nl = l*2;
  int d;
  unsigned char temp[MAX_PATTROWS*4+4];

  if (nl > MAX_PATTROWS) return;
  memset(temp, 0, sizeof temp);

  stopsong();

  for (d = 0; d <= nl; d++)
  {
    if (d & 1)
    {
      temp[d*4] = REST;
      temp[d*4+1] = 0;
      temp[d*4+2] = 0;
      temp[d*4+3] = 0;
    }
    else
    {
      temp[d*4] = pattern[c][d*2];
      temp[d*4+1] = pattern[c][d*2+1];
      temp[d*4+2] = pattern[c][d*2+2];
      temp[d*4+3] = pattern[c][d*2+3];
    }
  }

  memcpy(pattern[c], temp, (nl+1)*4);

  editorInfo.eppos *= 2;

  countthispattern();
}

void splitpattern(void)
{
  int c = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
  int l = pattlen[c];
  int d;

  if (editorInfo.eppos == 0) return;
  if (editorInfo.eppos == l) return;
  
  stopsong();

  updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
  undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);

  if (insertpattern(c))
  {
    int oldesnum = editorInfo.esnum;
    int oldeschn = editorInfo.eschn;
    int oldeseditpos = editorInfo.eseditpos;

    for (d = editorInfo.eppos; d <= l; d++)
    {
      pattern[c+1][(d-editorInfo.eppos)*4] = pattern[c][d*4];
      pattern[c+1][(d-editorInfo.eppos)*4+1] = pattern[c][d*4+1];
      pattern[c+1][(d-editorInfo.eppos)*4+2] = pattern[c][d*4+2];
      pattern[c+1][(d-editorInfo.eppos)*4+3] = pattern[c][d*4+3];
    }
    pattern[c][editorInfo.eppos*4] = ENDPATT;
    pattern[c][editorInfo.eppos*4+1] = 0;
    pattern[c][editorInfo.eppos*4+2] = 0;
    pattern[c][editorInfo.eppos*4+3] = 0;

    countpatternlengths();

    for (editorInfo.esnum = 0; editorInfo.esnum < MAX_SONGS; editorInfo.esnum++)
    {
      for (editorInfo.eschn = 0; editorInfo.eschn < MAX_CHN; editorInfo.eschn++)
      {
        for (editorInfo.eseditpos = 0; editorInfo.eseditpos < songlen[editorInfo.esnum][editorInfo.eschn]; editorInfo.eseditpos++)
        {
          if (songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos] == c)
          {
            songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos] = c+1;
            insertorder(c);
          }
        }
      }
    }
    editorInfo.eschn = oldeschn;
    editorInfo.eseditpos = oldeseditpos;
    editorInfo.esnum = oldesnum;
  }
}

void joinpattern(void)
{
  int c = editorUndoInfo.editorInfo[editorInfo.epchn].epnum;
  int d;

  if (editorInfo.eschn != editorInfo.epchn) return;
  if (songorder[editorInfo.esnum][editorInfo.epchn][editorInfo.eseditpos] != c) return;
  d = songorder[editorInfo.esnum][editorInfo.epchn][editorInfo.eseditpos + 1];
  if (d >= MAX_PATT) return;
  if (pattlen[c] + pattlen[d] > MAX_PATTROWS) return;

  stopsong();

  updateUndoBuffer(UNDO_AREA_CHANNEL_EDITOR_INFO);
  undoAreaSetCheckForChange(UNDO_AREA_CHANNEL_EDITOR_INFO, 0, UNDO_AREA_DIRTY_CHECK);

  if (insertpattern(c))
  {
    int oldesnum = editorInfo.esnum;
    int oldeschn = editorInfo.eschn;
    int oldeseditpos = editorInfo.eseditpos;
    int e, f;
    d++;

    for (e = 0; e < pattlen[c]; e++)
    {
      pattern[c+1][e*4] = pattern[c][e*4];
      pattern[c+1][e*4+1] = pattern[c][e*4+1];
      pattern[c+1][e*4+2] = pattern[c][e*4+2];
      pattern[c+1][e*4+3] = pattern[c][e*4+3];
    }
    for (f = 0; f < pattlen[d]; f++)
    {
      pattern[c+1][e*4] = pattern[d][f*4];
      pattern[c+1][e*4+1] = pattern[d][f*4+1];
       pattern[c+1][e*4+2] = pattern[d][f*4+2];
       pattern[c+1][e*4+3] = pattern[d][f*4+3];
       e++;
    }
    pattern[c+1][e*4] = ENDPATT;
    pattern[c+1][e*4+1] = 0;
    pattern[c+1][e*4+2] = 0;
    pattern[c+1][e*4+3] = 0;

    countpatternlengths();

    for (editorInfo.esnum = 0; editorInfo.esnum < MAX_SONGS; editorInfo.esnum++)
    {
      for (editorInfo.eschn = 0; editorInfo.eschn < MAX_CHN; editorInfo.eschn++)
      {
        for (editorInfo.eseditpos = 0; editorInfo.eseditpos < songlen[editorInfo.esnum][editorInfo.eschn]; editorInfo.eseditpos++)
        {
          if ((songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos] == c) && (songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos+1] == d))
          {
            deleteorder();
            songorder[editorInfo.esnum][editorInfo.eschn][editorInfo.eseditpos] = c+1;
          }
        }
      }
    }
    editorInfo.eschn = oldeschn;
    editorInfo.eseditpos = oldeseditpos;
    editorInfo.esnum = oldesnum;

    findusedpatterns();
    {
      int del1 = pattused[c];
      int del2 = pattused[d];

      if (!del1)
      {
        deletepattern(c);
        if (d > c) d--;
      }
      if (!del2) 
        deletepattern(d);
    }
  }
}



// Starts playing from the pattern editor cursor row. follow = the pattern
// editor follows the playback
void playfromcursor(int follow)
{
  int row = editorInfo.eppos;
  int first, last;

  // LOOP HIGHLIGHT: from the first marked row, unless the cursor is on one
  // of the marked rows
  if ((playloop == PLAYLOOP_HIGHLIGHT) && (playhighlightrows(&first, &last)) && ((row < first) || (row > last)))
    row = first;
  playfromrow(row, follow);
}

// Starts playing from a row of the patterns in the pattern editor
void playfromrow(int row, int follow)
{
  if (lastsonginit != PLAY_PATTERN)
  {
    if (editorInfo.eseditpos != editorUndoInfo.editorInfo[editorInfo.eschn].espos)
    {
      int c;

      for (c = 0; c < MAX_CHN; c++)
      {
        if (editorInfo.eseditpos < songlen[editorInfo.esnum][c]) editorUndoInfo.editorInfo[c].espos = editorInfo.eseditpos;
        if (editorUndoInfo.editorInfo[c].esend <= editorUndoInfo.editorInfo[c].espos) editorUndoInfo.editorInfo[c].esend = 0;
      }
    }
    initsongpos(editorInfo.esnum, PLAY_POS, row);
  }
  else initsongpos(editorInfo.esnum, PLAY_PATTERN, row);
  followplay = follow;
}

// Where SPACE / numpad 0 started the playback: the song position, the
// patterns shown and the row. When that playback is stopped the editor goes
// back there, as in a DAW (playreturnpoint, gplay.c, is cleared by every
// other start of playback)
static int retesnum, reteseditpos, retesview, reteppos;
static int retepnum[MAX_CHN];

// Remembers where the playback starts: row of the patterns shown, or with
// frompos row 0 of the patterns at the orderlist cursor's position
static void setreturnpoint(int row, int frompos)
{
  int c, d;

  retesnum = editorInfo.esnum;
  reteseditpos = editorInfo.eseditpos;
  retesview = editorInfo.esview;
  reteppos = row;
  for (c = 0; c < MAX_CHN; c++)
  {
    retepnum[c] = editorUndoInfo.editorInfo[c].epnum;
    if (!frompos) continue;
    for (d = editorInfo.eseditpos; d < songlen[editorInfo.esnum][c]; d++)
    {
      if (songorder[editorInfo.esnum][c][d] < MAX_PATT)
      {
        retepnum[c] = songorder[editorInfo.esnum][c][d];
        break;
      }
    }
  }
  playreturnpoint = 1;
}

// Stops the playback (SPACE, numpad 0, F4, the stop buttons). If SPACE or
// numpad 0 started it and the editor has been following it, the editor goes
// back to where it started
void stopplayback(void)
{
  int back = (playreturnpoint) && (isplaying()) && (followplay) && (!followsuspended) && (retesnum == editorInfo.esnum);
  int c;

#ifdef GT_PLUGIN
  // Following the DAW: stopsong() tells to stop the DAW instead
  if (gtsync_uiblocked())
  {
    stopsong();
    return;
  }
#endif
  playreturnpoint = 0;
  stopsong();
  if (!back) return;

  // The view doesn't follow the last frames before the player stops
  followplay = 0;
  for (c = 0; c < MAX_CHN; c++)
  {
    if ((retepnum[c] >= 0) && (retepnum[c] < MAX_PATT)) editorUndoInfo.editorInfo[c].epnum = retepnum[c];
  }
  editorInfo.eseditpos = reteseditpos;
  editorInfo.esview = retesview;
  if (editorInfo.eseditpos > songlen[editorInfo.esnum][editorInfo.eschn]) editorInfo.eseditpos = songlen[editorInfo.esnum][editorInfo.eschn];
  editorInfo.eppos = reteppos;
  if (editorInfo.eppos > pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum])
    editorInfo.eppos = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  if (editorInfo.eppos < 0) editorInfo.eppos = 0;
  editorInfo.epview = editorInfo.eppos-VISIBLEPATTROWS/2;
}

// SPACE (and numpad 0): starts playing from the pattern editor cursor (with
// frompos from row 0 of the orderlist cursor's position), or stops if
// playing. follow = the editor follows the playback. On stop the editor goes
// back to where the playback started
void playstopreturn(int follow, int frompos)
{
  int row = frompos ? 0 : editorInfo.eppos;

  if (isplaying())
  {
    stopplayback();
    return;
  }
  if (frompos) playfromrow(0, follow);
  else playfromcursor(follow);
  if (isplaying()) setreturnpoint(row, frompos);
}

// Starts playing from the pattern editor cursor, or stops if playing (and
// goes back to where it started, see playstopreturn())
void playstop(void)
{
  playstopreturn(followmode, 0);
}

// F1: starts playing from the start of the patterns in the pattern editor
// (the current pattern), whether playing or not
void playpatternstart(int follow)
{
  playfromrow(0, follow);
  followsuspended = 0;
}

// RETURN: back to the start of the song without playing, as in a DAW. The
// playback stops; the orderlist and the pattern editor go to the subtune's
// first position, row 0 (the F2 start positions stay)
void gotosongstart(void)
{
  int c, d;

#ifdef GT_PLUGIN
  if (gtsync_uiblocked())
  {
    stopsong();
    return;
  }
#endif
  playreturnpoint = 0;
  if (isplaying())
  {
    stopsong();
    followplay = 0;
  }
  for (c = 0; c < MAX_CHN; c++)
  {
    for (d = 0; d < songlen[editorInfo.esnum][c]; d++)
    {
      if (songorder[editorInfo.esnum][c][d] < MAX_PATT)
      {
        editorUndoInfo.editorInfo[c].epnum = songorder[editorInfo.esnum][c][d];
        break;
      }
    }
  }
  editorInfo.eseditpos = 0;
  editorInfo.esview = 0;
  editorInfo.eppos = 0;
  editorInfo.epview = -VISIBLEPATTROWS/2;
  followsuspended = 0;
  gui_message("Song start");
}

// Moves the pattern editor cursor to a row (limited to the pattern length).
// While playing with follow on, the playback jumps to the row as well
void patternjump(int row)
{
  int len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];

  if (row > len) row = len;
  if (row < 0) row = 0;
  editorInfo.eppos = row;
  editorInfo.epview = editorInfo.eppos-VISIBLEPATTROWS/2;

  if ((isplaying()) && (followplay))
    playfromrow(row, 1);
}

// Scrolls the pattern editor by mouse wheel steps (negative = up). Stops at
// the first and last row instead of wrapping around
void patternscroll(int steps)
{
  int len = pattlen[editorUndoInfo.editorInfo[editorInfo.epchn].epnum];
  int row = editorInfo.eppos + steps * WHEELSCROLLROWS;

  if (row > len) row = len;
  if (row < 0) row = 0;
  editorInfo.eppos = row;
  editorInfo.epview = editorInfo.eppos-VISIBLEPATTROWS/2;
}

// Transposes the notes of the marked rows (or, with nothing marked, of the
// cursor channel's pattern) by steps halfsteps, as SHIFT+W / SHIFT+S do by
// an octave: notes that would go past the highest or lowest note stop there.
// Returns the pattern changed
int patterntranspose(int steps)
{
  int chn = (editorInfo.epmarkchn != -1) ? editorInfo.epmarkchn : editorInfo.epchn;
  int patt = editorUndoInfo.editorInfo[chn].epnum;
  int first = 0;
  int last = pattlen[patt] - 1;
  int c;

  // All three channels marked: each one's marked rows (their patterns
  // marked for undo here)
  if (patternmarkedall())
  {
    int k;
    for (k = 0; k < MAX_CHN; k++)
    {
      int p = editorUndoInfo.editorInfo[k].epnum;
      if (!markallrows(k, &first, &last)) continue;
      undoAreaSetCheckForChange(UNDO_AREA_PATTERN, p, UNDO_AREA_DIRTY_CHECK);
      for (c = first; c <= last; c++)
      {
        int note = pattern[p][c * 4];
        if ((note < FIRSTNOTE) || (note > LASTNOTE)) continue;
        note += steps;
        if (note > LASTNOTE) note = LASTNOTE;
        if (note < FIRSTNOTE) note = FIRSTNOTE;
        pattern[p][c * 4] = (unsigned char)note;
      }
    }
    return patt;
  }

  if (editorInfo.epmarkchn != -1)
  {
    first = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkstart : editorInfo.epmarkend;
    last = (editorInfo.epmarkstart <= editorInfo.epmarkend) ? editorInfo.epmarkend : editorInfo.epmarkstart;
    if (last >= pattlen[patt]) last = pattlen[patt] - 1;
  }
  for (c = first; c <= last; c++)
  {
    int note = pattern[patt][c * 4];

    if ((note < FIRSTNOTE) || (note > LASTNOTE)) continue;
    note += steps;
    if (note > LASTNOTE) note = LASTNOTE;
    if (note < FIRSTNOTE) note = FIRSTNOTE;
    pattern[patt][c * 4] = (unsigned char)note;
  }
  return patt;
}
