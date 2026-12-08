#import "../../gmacdialogs.h"
#include <assert.h>

static NSControl *control(NSView *view, Class type, NSInteger tag)
{
  for (NSView *child in view.subviews) {
    if ([child isKindOfClass:type] && (tag == -1 || child.tag == tag)) return (NSControl *)child;
    NSControl *found = control(child, type, tag);
    if (found) return found;
  }
  return nil;
}

int main(void)
{
  @autoreleasepool {
    [NSApplication sharedApplication];
    NSRect screen = NSScreen.mainScreen.visibleFrame;
    NSRect box = NSMakeRect(NSMidX(screen)-350, NSMidY(screen)-240, 700, 480);
    NSWindow *host = [[NSWindow alloc] initWithContentRect:box styleMask:NSWindowStyleMaskTitled
      backing:NSBackingStoreBuffered defer:NO];
    // An editor can be off-centre inside a larger DAW window.
    NSView *editor = [[NSView alloc] initWithFrame:NSMakeRect(80, 60, 490, 370)];
    [host.contentView addSubview:editor];
    [host orderFront:nil];
    for (NSInteger i = 0; i < 3; ++i) {
      GTSilverDialogController *dialog = [GTSilverDialogController saveQuestion:@"Save this song?"
        warning:@"Unsaved edits will be lost." icon:nil];
      __block NSInteger response = -1;
      [dialog showOver:editor completion:^(NSInteger answer) { response = answer; [NSApp stopModal]; }];
      NSRect owner = [host convertRectToScreen:[editor convertRect:editor.bounds toView:nil]];
      assert(dialog.window.parentWindow == host);
      assert(fabs(NSMidX(dialog.window.frame) - NSMidX(owner)) <= 1);
      assert(fabs(NSMidY(dialog.window.frame) - NSMidY(owner)) <= 1);
      NSButton *button = (NSButton *)control(dialog.window.contentView, NSButton.class, i);
      assert(button && [button.title isEqualToString:(@[@"Save", @"Cancel", @"Don't Save"])[i]]);
      NSTimer *click = [NSTimer timerWithTimeInterval:0.05 repeats:NO block:^(NSTimer *t) { [button performClick:nil]; }];
      [NSRunLoop.currentRunLoop addTimer:click forMode:NSModalPanelRunLoopMode];
      [NSApp runModalForWindow:dialog.window];
      assert(response == i && !dialog.window.visible);
    }
    for (int hosted = 0; hosted <= 1; ++hosted) {
      __block NSInteger changed = -1;
      __block NSString *value = nil;
      GTSilverDialogController *prefs = [GTSilverDialogController preferencesWithIcon:nil
        devices:@[@"Output"] device:@"Output" rate:48000 buffer:512 midiDevices:@[@"Keys"]
        input:@"Keys" controller:@"None" hosted:hosted change:^(GTPreference pref, NSString *v) {
          changed = pref; value = v;
        }];
      __block BOOL closed = NO;
      [prefs showOver:editor completion:^(NSInteger r) { closed = YES; }];
      NSView *view = prefs.window.contentView;
      NSImageView *icon = (NSImageView *)control(view, NSImageView.class, -1);
      NSTextField *heading = (NSTextField *)control(icon.superview, NSTextField.class, -1);
      assert([heading.stringValue isEqualToString:@"Audio / MIDI Preferences"]);
      assert(NSMinX(heading.frame) > NSMaxX(icon.frame) && NSContainsRect(icon.superview.bounds, heading.frame));
      assert(fabs(NSMidY(heading.frame) - NSMidY(icon.frame)) <= 1);
      NSSlider *slider = (NSSlider *)control(view, NSSlider.class, -1);
      NSPopUpButton *midi = (NSPopUpButton *)control(view, NSPopUpButton.class, GTPrefController);
      assert([prefs.window.title isEqualToString:@"General"] && slider && midi);
      assert(slider.enabled == !hosted && midi.enabled);
      if (!hosted) {
        slider.integerValue = 1;
        [slider sendAction:slider.action to:slider.target];
        assert(changed == GTPrefBuffer && [value isEqualToString:@"16"]);
        slider.integerValue = 2;
        [slider sendAction:slider.action to:slider.target];
        assert(changed == GTPrefBuffer && [value isEqualToString:@"32"]);
      }
      [midi selectItemWithTitle:@"Keys"];
      [midi sendAction:midi.action to:midi.target];
      assert(changed == GTPrefController && [value isEqualToString:@"Keys"]);
      [prefs.window performClose:nil];
      assert(closed && !prefs.window.visible);
    }
    puts("Centered Save/Cancel/Discard and standalone/hosted General preferences passed");
  }
  return 0;
}
