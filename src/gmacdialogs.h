// Native panels shared by the standalone app and the macOS plugin editor.
#import <Cocoa/Cocoa.h>

typedef NS_ENUM(NSInteger, GTPreference) {
  GTPrefDevice, GTPrefRate, GTPrefBuffer, GTPrefInput, GTPrefController
};

@interface GTSilverDialogController : NSWindowController <NSWindowDelegate>
+ (instancetype)saveQuestion:(NSString *)title warning:(NSString *)warning icon:(NSImage *)icon;
+ (instancetype)preferencesWithIcon:(NSImage *)icon devices:(NSArray *)devices device:(NSString *)device
  rate:(NSInteger)rate buffer:(NSInteger)buffer midiDevices:(NSArray *)midi input:(NSString *)input
  controller:(NSString *)controller hosted:(BOOL)hosted change:(void (^)(GTPreference, NSString *))change;
- (void)setOutputLatency:(NSString *)latency;
- (void)showOver:(NSView *)view completion:(void (^)(NSInteger))completion;
- (void)dismiss;
@end
