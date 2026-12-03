#include "MacEditorPanel.h"
#include "gtcore_api.h"
#import "../../src/gmacdialogs.h"

std::function<void()> showMacEditorPanel(juce::Component *editor, int mode,
  const juce::String &title, const juce::String &start, const juce::String &devices,
  double rate, int blockSize, std::function<void(const char *)> reply)
{
  NSView *view = editor && editor->getPeer() ? (__bridge NSView *)editor->getPeer()->getNativeHandle() : nil;
  if (!view.window) { reply(nullptr); return {}; }

  NSBundle *bundle = [NSBundle bundleForClass:[GTSilverDialogController class]];
  NSImage *icon = [[NSImage alloc] initWithContentsOfFile:[bundle pathForResource:@"GoatTracker2" ofType:@"icns"]];
  GTSilverDialogController *dialog;
  __block NSString *controller = @(start.toRawUTF8());
  if (mode == GTDIALOG_SAVE_CHANGES)
    dialog = [GTSilverDialogController saveQuestion:@(title.toRawUTF8()) warning:@(start.toRawUTF8()) icon:icon];
  else
  {
    NSString *names = @(devices.toRawUTF8());
    NSArray *midi = names.length ? [names componentsSeparatedByString:@"\n"] : @[];
    dialog = [GTSilverDialogController preferencesWithIcon:icon devices:@[@"DAW audio output"]
      device:@"DAW audio output" rate:lround(rate) buffer:blockSize midiDevices:midi input:@"DAW MIDI track"
      controller:controller.length ? controller : @"None" hosted:YES change:^(GTPreference pref, NSString *value) {
        if (pref == GTPrefController) controller = [value isEqualToString:@"None"] ? @"" : value;
      }];
    [dialog setOutputLatency:rate > 0 ? [NSString stringWithFormat:@"%.1f ms (host buffer)", 1000 * blockSize / rate]
                                      : @"Provided by the DAW"];
  }
  [dialog showOver:view completion:^(NSInteger choice) {
    if (mode == GTDIALOG_PREFERENCES) reply([@"+" stringByAppendingString:controller].UTF8String);
    else reply(choice == 0 ? "save" : choice == 2 ? "discard" : nullptr);
  }];
  return [dialog] { [dialog dismiss]; };
}
