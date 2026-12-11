#
# Linux / macOS makefile (SDL2)
#
# SDLCONFIG can point to another sdl2-config, e.g. the one build_catalina.sh
# writes for the bundled SDL2 framework

SDLCONFIG?=sdl2-config
CFLAGS+=`$(SDLCONFIG) --cflags`
PREFIX=../linux/
SUFFIX=
LIBS+=`$(SDLCONFIG) --libs`

# MIDI input uses CoreMIDI on macOS; the menu bar and file panels Cocoa; the
# sound output Core Audio
ifeq ($(shell uname -s),Darwin)
LIBS+=-framework CoreMIDI -framework CoreFoundation -framework Cocoa
LIBS+=-framework CoreAudio -framework AudioUnit -framework AudioToolbox
MACOBJ=gmacmenu.o gmacfile.o gmacdialogs.o
endif

include makefile.common

ifeq ($(shell uname -s),Darwin)
gmacmenu.o: gmacmenu.m gmacmenu.h gcommand.h
	$(CC) $(CFLAGS) -c -o $@ $<

gmacdialogs.o: gmacdialogs.m gmacdialogs.h
	$(CC) $(CFLAGS) -fobjc-arc -c -o $@ $<

gmacfile.o: gmacfile.m gmacfile.h gmacdialogs.h
	$(CC) $(CFLAGS) -c -o $@ $<
endif
