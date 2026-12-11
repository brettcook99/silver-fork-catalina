#include <assert.h>
#include <stdio.h>
#include "../../gmidi.h"

static int sounded;

static int notehook(int type, int channel, int note, unsigned time)
{
  (void)type;
  (void)channel;
  (void)note;
  (void)time;
  return ++sounded;
}

static void expect(int event, int channel, int note)
{
  int actual;

  assert(midi_getevent(&actual) == event);
  assert(midi_eventchannel() == channel);
  assert(actual == note);
}

int main(void)
{
  int note;

  midi_setnotehook(notehook);
  midi_inputmessage(0x90, 60, 100);
  midi_inputmessage(0x90, 62, 100);
  midi_inputmessage(0xb0, 64, 127);
  midi_inputmessage(0x80, 60, 0);
  midi_inputmessage(0x90, 62, 0);
  expect(MIDI_NOTEON, 0, 60);
  expect(MIDI_NOTEON, 0, 62);
  assert(!midi_getevent(&note) && sounded == 2);

  midi_inputmessage(0xb1, 64, 0);
  midi_inputmessage(0x90, 60, 100);
  midi_inputmessage(0x91, 62, 100);
  midi_inputmessage(0x81, 62, 0);
  expect(MIDI_NOTEON, 0, 60);
  expect(MIDI_NOTEON, 1, 62);
  expect(MIDI_NOTEOFF, 1, 62);
  assert(!midi_getevent(&note) && sounded == 5);

  midi_inputmessage(0xb0, 64, 64);
  midi_inputmessage(0xb0, 64, 0);
  midi_inputmessage(0xb0, 64, 0);
  expect(MIDI_NOTEOFF, 0, 62);
  expect(MIDI_PEDALUP, 0, 64);
  assert(!midi_getevent(&note) && sounded == 6);

  midi_inputmessage(0x80, 60, 0);
  expect(MIDI_NOTEOFF, 0, 60);
  assert(!midi_getevent(&note) && sounded == 7);
  puts("MIDI sustain and pedal-up keyoff event passed");
  return 0;
}
