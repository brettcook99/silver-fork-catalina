//
// GOATTRACKER v2 online help
//

#define GHELP_C

#include "goattrk2.h"

#define HELP_HEADER 15
#define HELP_NORMAL 7

int printrows(int column, int row, int color, char *strings[] ) {
  int n = 0;
  while(strings[n]) {
    printtext(column, row++, color, strings[n++]);
  }
  return row;
}

void onlinehelp(int standalone,int context)
{
  char *mackeys[] = {
    "OPTION+BACKSPACE    Insert",
    "FN+SHIFT+BACKSPACE  Insert",
    "  (patterns: CTRL+BACKSP.;",
    "  OPTION+BKSP: no note-offs)",
    "FN+BACKSPACE        DEL",
    "CMD+CRSR   = CTRL+CRSR",
    "CMD+Z, CTRL+Z       Undo",
    "CMD+SHIFT+Z, CMD+Y  Redo",
    "CMD+1-9    Same as F1-F9",
    "CMD+X,C,V  Cut,copy,paste",
    "CMD+A      Mark all",
    "CMD+SHIFT+A Mark all 3 channels",
    "CMD+RET    Same as CTRL+RET",
    "CMD+F      Follow playback",
    "CMD+O,S    Load, save",
    "CMD+I      Import MIDI file",
    "SHIFT+CMD+I Import SID file",
    "(also in the menu bar)",
    NULL
  };

  char *displaykeys[] = {
    "CTRL/CMD + =  Bigger text",
    "CTRL/CMD + -  Smaller text",
    "CTRL/CMD + 0  Default size",
    "ALT/OPTION+ENTER Fullscreen",
    "Right-click top bar: A-A+,",
    "  VIEW (meter colors...)",
    "CTRL+NUMPAD 7 SID Designer",
    "  (top bar too; ESC: back)",
    "BPM (top bar): one beat =",
    "  the highlighting step",
    "  (SHIFT+M,N in patterns)",
    NULL
  };

  char *genkeys[] = {
    "F1  Play from pattern start",
    "F2  Play from current position",
    "F3  Play current pattern",
    "F4  Stop playing",
    "F5  Go to pattern editor",
    "F6  Go to orderlist editor",
    "F7  Go to instrument/table editor",
    "F8  Go to songname editor",
    "F9  Pack, relocate & save PRG,SID etc.",
    "F10 Load song/SID/MIDI/instrument",
    "F11 Save song/instrument",
    "F12 This screen",
    "SHIFT+F1-F3 Play, opposite follow mode",
    "NUMPAD 0 Play from cursor / stop",
    "NUMPAD . Switch edit / jam mode",
    "MIDDLE MOUSE BUTTON Edit / jam mode",
    "SUSTAIN PEDAL (CC 64) holds MIDI notes",
    "  until release, which enters keyoff",
    "  (---) as CTRL+SHIFT+RETURN enters",
    "ALT/OPTION+NUMPAD 1-3 MIDI INPUT's",
    "  1-3 PATTERNS",
    "SHIFT+F4 Mute current channel",
    "CTRL+[ ] \\ Mute channel 1, 2, 3",
    "SHIFT+F5-F6 Change speed multiplier",
    "SHIFT+F7 Change hardrestart ADSR",
    "SHIFT+F8 Switch between 6581/8580 SID",
    "SHIFT+F9 Toggle ReSID interpolation",
    "SHIFT+F10 Merge-load song",
    "SHIFT+, . Move song startpos & restart",
    "TAB Cycle between editing modes",
    "INS Insert row (Press on endmark to",
    "DEL Delete row change patt. length)",
    "  (patterns: CTRL+BACKSPC, BACKSPC)",
    "SHIFT+ESC Clear/optimize all musicdata",
    "ESC Switch edit / jam mode",
    "Mouse wheel over a value changes it",
    "  (instrument parameters, tables,",
    "  orderlist pattern numbers, POS",
    "  (playing: the playback goes there),",
    "  octave, MIDI INPUT, STEPS...)",
    "CTRL+SHIFT+wheel Select instrument",
    "Effects panel (middle): click a",
    "  command, the wheel (or a MIDI knob",
    "  sending CC 90) sets its value",
    "  on the playing row (stopped: the",
    "  cursor row). Click it again or",
    "  jam mode lets it go. Wheel over",
    "  OCTAVE: transpose pattern/marked",
    "  rows; LOOP: patterns looped (00",
    "  off; below 00 HIGHLIGHT: loop the",
    "  marked rows); CHNn: go to next/",
    "  previous pattern. Click CHNn: mute",
    NULL
  };

  char *patternkeys[] = {
    "Enter notes like on a piano",
    "MIDI keyboard enters notes too",
    "MIDI INPUT (bottom): click title:",
    "  MIDI INPUT 1-3 = MIDI channels",
    "  1-3 to channels 1-3 (all three",
    "  at once), MIDI CURSOR = any MIDI",
    "  channel to the cursor's channel.",
    "  2,3 PATTERNS (click the value):",
    "  notes go to 2-3 chns. in turn,",
    "  chords to 2-3 chns. on one row",
    "STEPS (bottom): rows skipped",
    "  after each note entered (0-16)",
    "RESO (bottom): X2-X16 = 2-16 times",
    "  the rows per beat (click, right-",
    "  click or wheel: OFF/X2/X4/X8/X16)",
    "BPM (under CHN3): tempo and speed",
    "  multiplier (150 X2). The wheel or",
    "  a click on the BPM sets the tempo",
    "  (F on row 00; CTRL: 2 steps), on",
    "  the X value the multiplier",
#ifdef GT_PLUGIN
    "  Plugin: SYNC = the DAW's tempo; a",
    "  click on BPM: own tempo (and back)",
#endif
    "0-9 & A-F to enter commands",
    "SPC Play from cursor pos / stop",
    "  (in all editors but song info);",
    "  stop goes back to the start point",
    "ESC, NUMPAD . or middle mouse button",
    "  Switch between jam/editmode",
    "DEL Clear field (SHIFT: +command);",
    "  marked rows: their notes (also BKSP)",
    "BACKSPC Delete row (CTRL: insert)",
    "ALT+DEL Remove the note-offs (marked",
    "  rows; none: the whole track)",
    "RET Go to song start (stops)",
    "CTRL+SHIFT+RET, CAPS Keyoff",
    "SHIFT+RET Keyon / go to instr., table",
    "ALT+SHIFT+RET Convert vibrato param.",
    "- + < > Select instrument",
    "/ * Select octave",
    "[ ] ALT+LEFT/RIGHT Select pattern",
    "BACKQUOTE Select channel",
    "SHIFT+SPC Play, don't follow",
    "NUMPAD 1-8 Go to row 0,8,16...56",
    "CTRL+NUMPAD 1-3 Go to track 1-3",
    "Mouse wheel Scroll pattern",
    "MIDI CC 1 (mod wheel) Go to a row",
    "SHIFT+CRSR Mark pattern",
    "Left mouse drag Mark rows (a click",
    "  puts the cursor on the row)",
    "Right click Menu: cut, copy, paste,",
    "  clear the marked rows (none: the",
    "  track), undo, redo",
    "CTRL+Y, CTRL+SHIFT+Z Redo",
    "CTRL+CRSR Nudge note/marked rows",
    "SHIFT+Q,W Transpose half/octave up",
    "SHIFT+A,S Transpose half/octave down",
    "ALT+UP/DN Transpose marked rows",
    "  (none: the track) a halfstep,",
    "  with SHIFT an octave",
    "SHIFT+E,R Copy,paste effects",
    "SHIFT+H Make hifi vib/portaspeed",
    "SHIFT+I Invert selection/pattern",
    "SHIFT+J,K Join/split pattern",
    "SHIFT+L Mark/unmark whole pattern",
    "SHIFT+M,N Choose highlighting step",
    "SHIFT+O,P Shrink/expand pattern",
    "SHIFT+X,C,V Cut,copy,paste pattern",
    "SHIFT+Z Cycle autoadvance-mode",
    "SHIFT+1,2,3 Mute channel",
    NULL
  };

  char *songkeys[] = {
    "0-9 & A-F to enter pattern numbers",
    "SPC Play from this position / stop",
    "CTRL+RET Set start position for F2",
    "  (/w SHIFT = all channels)",
    "BACKSPC Set end position for F2 key",
    "RET Go to pattern (/w SHIFT=all chns.)",
    "< > Select subtune",
    "- + Insert transpose down/up command",
    "SHIFT+CRSR LEFT/RIGHT Mark orderlist",
    "SHIFT+L Mark/unmark whole orderlist",
    "SHIFT+R Insert repeat command",
    "SHIFT+X,C,V Cut,copy,paste orderlist",
    "SHIFT+1,2,3 Swap orderlist with chn.",
    "Click + after POS: adds a row",
    "  of new patterns at the end",
    "  (00 01 02 -> 03 04 05)",
    "Click -: remove the last pattern",
    "  in each channel (undoable)",
    NULL
  };

  char *instkeys[] = {
    "0-9 & A-F to enter parameters",
    "CTRL+RET Play test note",
    "CTRL+SHIFT+RET Silence test note",
    "SPC Play song from cursor / stop",
    "Wheel over a value changes it",
    "MIDI keyboard plays test notes",
    "MIDI CC 60 (1/65) Next/prev. instr.",
    "RET Go to table",
    "- + < > Select instrument",
    "/ * Select octave",
    "BACKQUOTE Select table",
    "SHIFT+CRSR Mark table",
    "SHIFT+Q,W Trans. speed half/octave up",
    "SHIFT+A,S Trans. speed half/octave down",
    "SHIFT+L Convert pulse/filter limit",
    "SHIFT+N Edit name/negate value or note",
    "SHIFT+O Optimize table (remove unused)",
    "SHIFT+R Convert absolute/relative note",
    "SHIFT+S ""Smart"" instrument paste",
    "SHIFT+U Unlock/lock table view",
    "SHIFT+X,C,V Cut,copy,paste instr./table",
    "SHIFT+DEL Delete instrument+tabledata",
    "SHIFT+RET Convert vibrato parameter",
    NULL
  };

  char *pattcmds[] = {
    "                                                                               ",
    "Command 0XY: Do nothing. Databyte will always be 00.                           ",
    "                                                                               ",
    "Command 1XY: Portamento up. XY is index to a 16-bit speed in speedtable.       ",
    "                                                                               ",
    "Command 2XY: Portamento down. XY is index to a 16-bit speed in speedtable.     ",
    "                                                                               ",
    "Command 3XY: Toneportamento. Raise or lower pitch until target note has been   ",
    "             reached. XY is index to a 16-bit speed or 00 for ""tie note"".      ",
    "                                                                               ",
    "Command 4XY: Vibrato. XY is index to speedtable. Left side value determines how",
    "             long until the direction changes (speed) and right side value is  ",
    "             the amount of pitch change each tick (depth).                     ",
    "                                                                               ",
    "Command 5XY: Set attack/decay register to value XY.                            ",
    "                                                                               ",
    "Command 6XY: Set sustain/release register to value XY.                         ",
    "                                                                               ",
    "Command 7XY: Set waveform register to value XY. If a wavetable is actively     ",
    "             changing the channel's waveform at the same time, will be         ",
    "             ineffective.                                                      ",
    "                                                                               ",
    "Command 8XY: Set wavetable pointer. 00 stops wavetable execution.              ",
    "                                                                               ",
    "Command 9XY: Set pulsetable pointer. 00 stops pulsetable execution.            ",
    "                                                                               ",
    "Command AXY: Set filtertable pointer. 00 stops filtertable execution.          ",
    "                                                                               ",
    "Command BXY: Set filter control. X is resonance and Y is channel bitmask.      ",
    "             00 turns filter off and also stops filtertable execution.         ",
    "                                                                               ",
    "Command CXY: Set filter cutoff to XY. Can be ineffective if the filtertable is ",
    "             active and also changing the cutoff.                              ",
    "                                                                               ",
    "Command DXY: Set mastervolume to Y, if X is 0. If X is not 0, value XY is      ",
    "             copied to the timing mark location, which is playeraddress+$3F.   ",
    "                                                                               ",
    "Command EXY: Funktempo. XY is an index to speedtable. Will alternate left side ",
    "             and right side tempo values on each pattern step.                 ",
    "                                                                               ",
    "Command FXY: Set tempo. Values 03-7F set tempo on all channels, values 83-FF   ",
    "             only on current channel (subtract 80 to get actual tempo). Tempos ",
    "             00 and 01 recall the funktempos set by EXY command.               ",
    NULL
  };

  char *instparm[] = {
    "                                                                               ",
    "Attack/Decay          0 is fastest attack or decay, F is slowest               ",
    "                                                                               ",
    "Sustain/Release       Sustain level 0 is silent and F is the loudest. Release  ",
    "                      behaves like Attack & Decay (F slowest).                 ",
    "                                                                               ",
    "Wavetable Pos         Wavetable startposition. Value 00 stops the wavetable    ",
    "                      execution and is not very useful.                        ",
    "                                                                               ",
    "Pulsetable Pos        Pulsetable startposition. Value 00 will leave pulse      ",
    "                      execution untouched.                                     ",
    "                                                                               ",
    "Filtertable Pos       Filtertable startposition. Value 00 will leave filter    ",
    "                      execution untouched. In most cases it makes sense to have",
    "                      a filter-controlling instrument only on one channel at a ",
    "                      time.                                                    ",
    "                                                                               ",
    "Vibrato Param         Instrument vibrato parameters. An index to the speed-    ",
    "                      table, see command 4XY.                                  ",
    "                                                                               ",
    "Vibrato Delay         How many ticks until instrument vibrato starts. Value 00 ",
    "                      turns instrument vibrato off.                            ",
    "                                                                               ",
    "HR/Gate Timer         How many ticks before note start note fetch, gateoff and ",
    "                      hard restart happen. Can be at most tempo-1. So on tempo ",
    "                      4 highest acceptable value is 3. Bitvalue 80 disables    ",
    "                      hard restart and bitvalue 40 disables gateoff.           ",
    "                                                                               ",
    "1stFrame Wave         Waveform used on init frame of the note, usually 09 (gate",
    "                      + testbit). Values 00, FE and FF have special meaning:   ",
    "                      leave waveform unchanged and additionally set gate off   ",
    "                      (FE), gate on (FF), or gate unchanged (00).              ",
    NULL
  };

  char *tables[] = {
    "                                                                               ",
    "Wavetable left side:  00    Leave waveform unchanged                           ",
    "                      01-0F Delay this step by 1-15 frames                     ",
    "                      10-DF Waveform values                                    ",
    "                      E0-EF Inaudible waveform values 00-0F                    ",
    "                      F0-FE Execute command 0XY-EXY. Right side is parameter   ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Wavetable right side: 00-5F Relative notes                                     ",
    "                      60-7F Negative relative notes (lower pitch)              ",
    "                      80    Keep frequency unchanged                           ",
    "                      81-DF Absolute notes C#0 - B-7                           ",
    "                                                                               ",
    "Pulsetable left side: 01-7F Pulse modulation step. Left side indicates time and",
    "                            right side the speed (8bit signed value).          ",
    "                      8X-FX Set pulse width. X is the high 4 bits, right side  ",
    "                            tells the 8 low bits.                              ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Filt.table left side: 00    Set cutoff, indicated by right side                ",
    "                      01-7F Filter modulation step. Left side indicates time   ",
    "                            and right side the speed (signed 8bit value)       ",
    "                      80-F0 Set filter parameters. Left side high nybble tells ",
    "                            the passband (90 = lowpass, A0 = bandpass etc.) and",
    "                            right side tells resonance/channel bitmask, as in  ",
    "                            command BXY.                                       ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Speedtbl. vibrato:    XX YY Left side tells how long until vibrato direction   ",
    "                            changes (speed), right side is the value added to  ",
    "                            pitch each tick (depth).                           ",
    "                                                                               ",
    "Speedtbl. portamento: XX YY A 16-bit value added to pitch each tick. Left side ",
    "                            is the MSB and the right side the LSB.             ",
    "                                                                               ",
    "Speedtbl. funktempo:  XX YY Two 8-bit tempo values that are alternated on each ",
    "                            pattern row, starting from the left side.          ",
    "                                                                               ",
    "For both vibrato and portamento, if XX has the high bit ($80) set, note        ",
    "independent vibrato depth / portamento speed calculation is enabled, and YY    ",
    "specifies the divisor (higher value -> lower result and more rastertime taken).",
    NULL
  };

  int hview = -1;

  int lastrow=0;

  for (;;)
  {
    int left = hview + 2;
    int right = hview + 2;
    int mac = hview + 2;

    clearscreen();
    if(!context) {
      printtext(0, left++, HELP_HEADER, "GENERAL KEYS");
      left = printrows(0,left,HELP_NORMAL, genkeys);
      left++;

      printtext(40,right++, HELP_HEADER, "PATTERN EDIT MODE");
      right = printrows(40,right,HELP_NORMAL, patternkeys);
      right++;

      printtext(73, mac++, HELP_HEADER, "MAC KEYS");
      mac = printrows(73, mac, HELP_NORMAL, mackeys);
      mac++;

      printtext(73, mac++, HELP_HEADER, "DISPLAY");
      printrows(73, mac, HELP_NORMAL, displaykeys);
    
      printtext(0, left++, HELP_HEADER, "SONG EDIT MODE");
      left = printrows(0,left,HELP_NORMAL, songkeys);
      left++;

      printtext(0, left++, HELP_HEADER, "SONGNAME EDIT MODE");
      printtext(0, left++, HELP_NORMAL, "Use cursor UP/DOWN to change rows");
      left++;

      printtext(40,right++, HELP_HEADER, "INSTRUMENT/TABLE EDIT MODE");
      right = printrows(40,right,HELP_NORMAL, instkeys);
      right++;
    
      left = (left<right ? right : left);
    
      printtext(0, left++, HELP_HEADER, "PATTERN COMMANDS");
      left = printrows(0,left,HELP_NORMAL, pattcmds);
      left++;

      printtext(0, left++, HELP_HEADER, "INSTRUMENT PARAMETERS");
      left = printrows(0,left,HELP_NORMAL, instparm);
      left++;

      printtext(0, left++, HELP_HEADER,"TABLES");
      left = printrows(0,left,HELP_NORMAL, tables);
      left++;
    } else {
      switch(editorInfo.editmode) {
      case EDIT_PATTERN:      
        printtext(0,left++, HELP_HEADER, "PATTERN EDIT MODE");
        left = printrows(0,left,HELP_NORMAL, patternkeys);
        left++;
        printtext(0, left++, HELP_HEADER, "PATTERN COMMANDS");
        left = printrows(0,left,HELP_NORMAL, pattcmds);
        left++;
        break;
      case EDIT_ORDERLIST:
        printtext(0, left++, HELP_HEADER, "SONG EDIT MODE");
        left = printrows(0,left,HELP_NORMAL, songkeys);
        left++;
        break;
      case EDIT_INSTRUMENT:
        printtext(0,left++, HELP_HEADER, "INSTRUMENT/TABLE EDIT MODE");
        left = printrows(0,left,HELP_NORMAL, instkeys);
        left++;
        printtext(0, left++, HELP_HEADER, "INSTRUMENT PARAMETERS");
        left = printrows(0,left,HELP_NORMAL, instparm);
        left++;
        break;
      case EDIT_NAMES:
        printtext(0, left++, HELP_HEADER, "SONGNAME EDIT MODE");
        printtext(0, left++, HELP_NORMAL, "Use cursor UP/DOWN to change rows");
        left++;
        break;
      case EDIT_TABLES:
        printtext(0,left++, HELP_HEADER, "INSTRUMENT/TABLE EDIT MODE");
        left = printrows(0,left++,HELP_NORMAL, instkeys);
        left++;
        break;
      default:
        break;
      }

    }

    if(!lastrow) lastrow=left;

    printblank(0, 0, MAX_COLUMNS);
    sprintf(textbuffer, "%s Help", programname);
    printtext(0, 0, HELP_HEADER, textbuffer);
    if(standalone) {
      printtext(55, 0, HELP_HEADER, "Arrows/PgUp/PgDn/Home/End scroll, ESC exits");
    } else {
      printtext(34, 0, HELP_HEADER, "Arrows/PgUp/PgDn/Home/End scroll, F12 toggles context, others exit");
    }
    printbg(0, 0, 1, MAX_COLUMNS);

    fliptoscreen();
    waitkeymousenoupdate();


    if (win_quitted)
    {
      // Within the tracker the main loop asks to save the changes first
      if (standalone) exitprogram = 1;
      break;
    }

    switch(rawkey)
    {
      case KEY_LEFT:
      case KEY_UP:
        hview++;
        break;

      case KEY_RIGHT:
      case KEY_DOWN:
        hview--;
        break;

      case KEY_PGUP:
        hview+=PGUPDNREPEAT;
        break;

      case KEY_PGDN:
        hview-=PGUPDNREPEAT;
        break;

      case KEY_HOME:
      hview = -1;
      break;

      case KEY_END:
      hview = -(lastrow-MAX_ROWS+1);
      break;

      case KEY_F12:
        context = !context;
        hview = -1;
        lastrow = 0;
        continue;
        break;

    case KEY_ESC:
      goto EXITHELP;
      break;

      default:
      if (rawkey && !standalone) goto EXITHELP;

      break;
    }

    if ((mouseb) && (mousey == 1)) hview++;
    if ((mouseb) && (mousey == MAX_ROWS-1)) hview--;

    if (hview > -1) hview = -1;
    if (hview < -(lastrow-MAX_ROWS+1)) hview = -(lastrow-MAX_ROWS+1);
    if ((mouseb) && (!prevmouseb) && (!mousey)) break;
  }
  EXITHELP: ;
  if(!standalone) {
    printmainscreen();
    key = 0;
    rawkey = 0;
  }
}

