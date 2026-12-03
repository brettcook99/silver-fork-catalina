// Regression tests for instrument graphs and non-destructive SID extraction.
// cc -I../.. instruments.c ../../gsidimport.c ../../gsngwrite.c ../../cpu6502.c -lm
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gsidimport.h"

static void relocation(void)
{
  unsigned char l[4][255] = {{0}}, r[4][255] = {{0}};
  unsigned char dl[4][255] = {{0}}, dr[4][255] = {{0}};
  INSTR source = {0}, dest = {0};
  SIDINSTRUMENT item;
  source.ad = 0x12; source.sr = 0x83; source.firstwave = 9;
  source.ptr[WTBL] = 10;
  // A wave command references a pulse program not directly owned by the
  // instrument, then a speed command; a loop jumps back to the wave row.
  l[WTBL][9] = WAVECMD + CMD_SETPULSEPTR; r[WTBL][9] = 20;
  l[WTBL][10] = WAVECMD + CMD_VIBRATO; r[WTBL][10] = 30;
  l[WTBL][11] = 0x41;
  l[WTBL][12] = 0xff; r[WTBL][12] = 12;
  l[PTBL][19] = 0x84; r[PTBL][19] = 0x57;
  l[PTBL][20] = 0xff; r[PTBL][20] = 20;
  l[STBL][29] = 3; r[STBL][29] = 7;
  CHECK(sid_instrument_pack(&source, l, r, &item));
  CHECK(item.tablelen[WTBL] == 4 && item.tablelen[PTBL] == 2 && item.tablelen[STBL] == 1);
  CHECK(item.right[WTBL][0] == 1 && item.right[WTBL][1] == 1 && item.right[WTBL][3] == 3);
  dl[WTBL][4] = dl[PTBL][7] = dl[STBL][2] = 0xff;
  CHECK(sid_instrument_merge(&item, &dest, dl, dr, -1));
  CHECK(dest.ptr[WTBL] == 6 && dr[WTBL][5] == 9 && dr[WTBL][6] == 4 && dr[WTBL][8] == 8);
  CHECK(dr[PTBL][9] == 9 && dl[STBL][3] == 3 && dr[STBL][3] == 7);
  // Capacity failure must be atomic, including the destination instrument.
  dl[WTBL][254] = 1;
  INSTR before = dest;
  unsigned char beforel[4][255], beforer[4][255];
  memcpy(beforel, dl, sizeof dl); memcpy(beforer, dr, sizeof dr);
  CHECK(!sid_instrument_merge(&item, &dest, dl, dr, 0));
  CHECK(!memcmp(&before, &dest, sizeof dest) && !memcmp(dl, beforel, sizeof dl) && !memcmp(dr, beforer, sizeof dr));
  // Bad references fail instead of reading beyond the table.
  source.ptr[WTBL] = 255; l[WTBL][254] = 0x41;
  CHECK(!sid_instrument_pack(&source, l, r, &item));
  puts("PASS table graphs, cross-table commands, loops, relocation, atomic capacity failure and invalid pointers");
}

static int cancel(void *unused) { (void)unused; return 1; }

int main(int argc, char **argv)
{
  SIDINSTRUMENTS bank = {0};
  char report[512];
  relocation();
  CHECK(!sid_instruments_read("__missing__.sid", 2, &bank, report, sizeof report, NULL, NULL));
  CHECK(!bank.items && !bank.count);
  for (int i = 1; i < argc; i++)
  {
    if (strstr(argv[i], "invalid"))
    {
      CHECK(!sid_instruments_read(argv[i], 5, &bank, report, sizeof report, NULL, NULL));
      CHECK(!bank.count && !bank.items);
      puts("PASS truncated SID rejection without a partial bank");
      continue;
    }
    int expected = strstr(argv[i], "captured") == NULL;
    CHECK(sid_instruments_read(argv[i], 5, &bank, report, sizeof report, NULL, NULL));
    printf("%s: %s\n", argv[i], report);
    CHECK(bank.count > 0 && bank.exact == expected);
    if (strstr(argv[i], "ntsc")) CHECK(bank.playback.ntsc == 1);
    for (int n = 0; n < bank.count; n++)
    {
      unsigned char l[4][255] = {{0}}, r[4][255] = {{0}};
      INSTR instrument;
      CHECK(sid_instrument_merge(&bank.items[n], &instrument, l, r, 0));
      CHECK(instrument.ptr[WTBL] > 0);
    }
    if (!expected)
    {
      int pulse = 0, filter = 0, longwave = 0;
      for (int n = 0; n < bank.count; n++)
      {
        SIDINSTRUMENT *item = &bank.items[n];
        if (item->tablelen[WTBL] > 32) longwave++;
        if (item->instrument.ptr[PTBL])
        {
          pulse++;
          // The start pulse is retained at all twelve bits (not rounded).
          CHECK((item->left[PTBL][0] & 0x0f) == 4);
        }
        if (item->instrument.ptr[FTBL]) filter++;
      }
      CHECK(pulse && filter && longwave);
      CHECK(!sid_instruments_read(argv[i], 1800, &bank, report, sizeof report, cancel, NULL));
      CHECK(!bank.items && !bank.count);
      puts("PASS captured full-precision pulse, filter, >32-frame wave program and scan cancellation");
    }
    sid_instruments_free(&bank);
  }
  puts("PASS instrument extraction regression checks");
  return 0;
}
