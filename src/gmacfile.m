// macOS native open & save panels for GoatTracker

#import <Cocoa/Cocoa.h>
#include <string.h>
#include "gmacfile.h"
#import "gmacdialogs.h"
#include "goattrk2.h"

// "sng;sid" -> @[@"sng", @"sid"], or nil for any file
static NSArray *extensionlist(const char *exts)
{
  NSMutableArray *list;
  NSArray *parts;

  if ((!exts) || (!exts[0])) return nil;
  list = [NSMutableArray array];
  parts = [[NSString stringWithUTF8String:exts] componentsSeparatedByString:@";"];
  for (NSString *part in parts)
  {
    if ([part length]) [list addObject:part];
  }
  return [list count] ? list : nil;
}

static int copypath(NSURL *url, char *path, int pathsize)
{
  const char *p;

  if ((!url) || (pathsize <= 0)) return 0;
  p = [[url path] fileSystemRepresentation];
  if ((!p) || ((int)strlen(p) >= pathsize)) return 0;
  strcpy(path, p);
  return 1;
}

static void restorewindow(NSWindow *window)
{
  // Give the keyboard back to the tracker window
  if (window) [window makeKeyAndOrderFront:nil];
}

int macfile_open(const char *title, const char *exts, const char *startdir, char *path, int pathsize)
{
  @autoreleasepool
  {
    NSWindow *window = [NSApp keyWindow];
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    NSArray *types = extensionlist(exts);
    NSModalResponse result;

    if (title) [panel setMessage:[NSString stringWithUTF8String:title]];
    [panel setCanChooseFiles:YES];
    [panel setCanChooseDirectories:NO];
    [panel setAllowsMultipleSelection:NO];
    [panel setResolvesAliases:YES];
    if (types) [panel setAllowedFileTypes:types];
    if ((startdir) && (startdir[0]))
      [panel setDirectoryURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:startdir] isDirectory:YES]];

    result = [panel runModal];
    restorewindow(window);
    if (result != NSModalResponseOK) return 0;
    return copypath([panel URL], path, pathsize);
  }
}

int macfile_folder(const char *title, const char *startdir, char *path, int pathsize)
{
  @autoreleasepool
  {
    NSWindow *window = [NSApp keyWindow];
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    NSModalResponse result;

    if (title) [panel setMessage:[NSString stringWithUTF8String:title]];
    [panel setCanChooseFiles:NO];
    [panel setCanChooseDirectories:YES];
    [panel setCanCreateDirectories:YES];
    [panel setAllowsMultipleSelection:NO];
    [panel setResolvesAliases:YES];
    [panel setPrompt:@"Choose"];
    if ((startdir) && (startdir[0]))
      [panel setDirectoryURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:startdir] isDirectory:YES]];

    result = [panel runModal];
    restorewindow(window);
    if (result != NSModalResponseOK) return 0;
    return copypath([panel URL], path, pathsize);
  }
}

int macfile_modifiersheld(void)
{
  NSEventModifierFlags flags = [NSEvent modifierFlags];
  return (flags & (NSEventModifierFlagShift | NSEventModifierFlagOption)) ? 1 : 0;
}

int macfile_save(const char *title, const char *ext, const char *suggestedname, const char *startdir, char *path, int pathsize)
{
  @autoreleasepool
  {
    NSWindow *window = [NSApp keyWindow];
    NSSavePanel *panel = [NSSavePanel savePanel];
    NSModalResponse result;

    if (title) [panel setMessage:[NSString stringWithUTF8String:title]];
    [panel setCanCreateDirectories:YES];
    [panel setExtensionHidden:NO];
    if ((ext) && (ext[0]))
      [panel setAllowedFileTypes:@[[NSString stringWithUTF8String:ext]]];
    if ((suggestedname) && (suggestedname[0]))
    {
      // Just the name: a full path would put the folders into the name field
      NSString *name = [[NSString stringWithUTF8String:suggestedname] lastPathComponent];
      [panel setNameFieldStringValue:name];
    }
    if ((startdir) && (startdir[0]))
      [panel setDirectoryURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:startdir] isDirectory:YES]];

    result = [panel runModal];
    restorewindow(window);
    if (result != NSModalResponseOK) return 0;
    return copypath([panel URL], path, pathsize);
  }
}

static NSInteger runtrackerpanel(GTSilverDialogController *panel)
{
  NSWindow *owner = NSApp.mainWindow ?: NSApp.keyWindow;
  __block NSInteger result = 1;
  [panel showOver:owner.contentView completion:^(NSInteger choice) {
    result = choice;
    [NSApp stopModal];
  }];
  [NSApp runModalForWindow:panel.window];
  restorewindow(owner);
  return result;
}

int mac_centeredsave(const char *title, const char *message)
{
  @autoreleasepool {
    return (int)runtrackerpanel([GTSilverDialogController
      saveQuestion:[NSString stringWithUTF8String:title] warning:[NSString stringWithUTF8String:message]
      icon:NSApp.applicationIconImage]);
  }
}

static NSString *outputlatency(BOOL opened)
{
  if (!snd_sndinitted || !snd_mixrate) return @"No audio output";
  return [NSString stringWithFormat:@"%.1f ms (buffer)%@", 1000.0 * snd_obtainedsamples / snd_mixrate,
          opened ? @"" : @" - fallback output"];
}

void mac_generalpreferences(void)
{
  @autoreleasepool {
    NSMutableArray *audio = [NSMutableArray arrayWithObject:@"System default"];
    NSMutableArray *midi = [NSMutableArray array];
    for (int i = 0; i < SDL_GetNumAudioDevices(0); i++) {
      const char *name = SDL_GetAudioDeviceName(i, 0);
      if (name) [audio addObject:[NSString stringWithUTF8String:name]];
    }
    char names[32][MIDI_DEVICENAMELEN];
    int count = midi_listdevices(names, 32);
    for (int i = 0; i < count; i++) [midi addObject:[NSString stringWithUTF8String:names[i]]];

    __block GTSilverDialogController *panel = nil;
    panel = [GTSilverDialogController preferencesWithIcon:NSApp.applicationIconImage
      devices:audio device:audiodevice[0] ? [NSString stringWithUTF8String:audiodevice] : @"System default"
      rate:mr buffer:audiobuffer midiDevices:midi
      input:midi_inputdevice[0] ? [NSString stringWithUTF8String:midi_inputdevice] : @"All devices"
      controller:midi_controllerdevice[0] ? [NSString stringWithUTF8String:midi_controllerdevice] : @"None"
      hosted:NO change:^(GTPreference pref, NSString *value) {
        switch (pref) {
          case GTPrefDevice:
            SDL_strlcpy(audiodevice, [value isEqualToString:@"System default"] ? "" : value.UTF8String, MAX_PATHNAME);
            break;
          case GTPrefRate: mr = (unsigned)value.integerValue; break;
          case GTPrefBuffer: audiobuffer = (unsigned)value.integerValue; break;
          case GTPrefInput:
            SDL_strlcpy(midi_inputdevice, [value isEqualToString:@"All devices"] ? "" : value.UTF8String, MIDI_DEVICENAMELEN);
            midi_setdevices();
            savemididevices();
            return;
          case GTPrefController:
            SDL_strlcpy(midi_controllerdevice, [value isEqualToString:@"None"] ? "" : value.UTF8String, MIDI_DEVICENAMELEN);
            midi_setdevices();
            savemididevices();
            return;
        }
        [panel setOutputLatency:outputlatency(reopenaudio() != 0)];
      }];
    [panel setOutputLatency:outputlatency(YES)];
    runtrackerpanel(panel);
  }
}
