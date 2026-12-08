#import "gmacdialogs.h"

@interface GTSilverDialogController ()
@property(nonatomic, strong) NSAlert *alert;
@property(nonatomic, copy) void (^completion)(NSInteger);
@property(nonatomic, copy) void (^change)(GTPreference, NSString *);
@property(nonatomic, strong) NSArray<NSNumber *> *bufferSizes;
@property(nonatomic, strong) NSSlider *slider;
@property(nonatomic, strong) NSStepper *stepper;
@property(nonatomic, strong) NSTextField *bufferText;
@property(nonatomic, strong) NSTextField *latencyText;
@end

@implementation GTSilverDialogController

+ (instancetype)saveQuestion:(NSString *)title warning:(NSString *)warning icon:(NSImage *)icon
{
  NSAlert *alert = [[NSAlert alloc] init];
  alert.messageText = title;
  alert.informativeText = warning;
  if (icon) alert.icon = icon;
  [alert addButtonWithTitle:@"Save"];
  [alert addButtonWithTitle:@"Cancel"].keyEquivalent = [NSString stringWithFormat:@"%C", (unichar)27];
  [alert addButtonWithTitle:@"Don't Save"];
  [alert layout];
  GTSilverDialogController *panel = [[self alloc] initWithWindow:alert.window];
  panel.alert = alert;
  NSInteger choice = 0;
  for (NSButton *button in alert.buttons) {
    button.tag = choice++;
    button.target = panel;
    button.action = @selector(saveChoice:);
  }
  return panel;
}

- (void)finish:(NSInteger)choice
{
  void (^done)(NSInteger) = self.completion;
  self.completion = nil;
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [self.window.parentWindow removeChildWindow:self.window];
  [self.window orderOut:nil];
  if (done) done(choice);
}
- (void)saveChoice:(NSButton *)sender { [self finish:sender.tag]; }
- (void)dismiss { [self finish:1]; }
- (BOOL)windowShouldClose:(NSWindow *)window { [self dismiss]; return NO; }
- (void)parentClosing:(NSNotification *)note { [self dismiss]; }

- (void)showOver:(NSView *)view completion:(void (^)(NSInteger))completion
{
  NSWindow *owner = view.window;
  NSWindow *window = self.window;
  window.delegate = self;
  self.completion = completion;
  if (owner) {
    NSRect rect = [owner convertRectToScreen:[view convertRect:view.bounds toView:nil]];
    NSRect frame = window.frame;
    frame.origin = NSMakePoint(round(NSMidX(rect) - NSWidth(frame)/2),
                               round(NSMidY(rect) - NSHeight(frame)/2));
    [window setFrame:[window constrainFrameRect:frame toScreen:owner.screen] display:NO];
    [owner addChildWindow:window ordered:NSWindowAbove];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(parentClosing:)
      name:NSWindowWillCloseNotification object:owner];
  } else [window center];
  [window makeKeyAndOrderFront:nil];
}

static NSTextField *label(NSView *parent, NSString *text, CGFloat x, CGFloat y, CGFloat width)
{
  NSTextField *field = [NSTextField labelWithString:text];
  field.frame = NSMakeRect(x, y, width, 20);
  field.lineBreakMode = NSLineBreakByTruncatingTail;
  [parent addSubview:field];
  return field;
}

- (void)addPopup:(NSView *)view x:(CGFloat)x y:(CGFloat)y width:(CGFloat)w
  options:(NSArray<NSString *> *)options selected:(NSString *)selected
  preference:(GTPreference)tag enabled:(BOOL)enabled
{
  NSPopUpButton *popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(x, y, w, 26) pullsDown:NO];
  [popup addItemsWithTitles:options];
  if (selected.length && [popup indexOfItemWithTitle:selected] < 0) {
    [popup addItemWithTitle:selected];
    popup.lastItem.toolTip = @"Previously selected device";
  }
  if (selected.length) [popup selectItemWithTitle:selected];
  popup.enabled = enabled;
  popup.tag = tag;
  popup.target = self;
  popup.action = @selector(popChanged:);
  [view addSubview:popup];
}

- (void)popChanged:(NSPopUpButton *)sender
{
  if (self.change) self.change((GTPreference)sender.tag, sender.titleOfSelectedItem);
}

- (void)bufferChanged:(NSControl *)sender
{
  NSInteger index = sender.integerValue;
  self.slider.integerValue = self.stepper.integerValue = index;
  NSInteger size = self.bufferSizes[index].integerValue;
  self.bufferText.stringValue = size ? [NSString stringWithFormat:@"%ld samples", (long)size] : @"Default";
  if (self.change) self.change(GTPrefBuffer, [@(size) stringValue]);
}

- (void)setOutputLatency:(NSString *)latency { self.latencyText.stringValue = latency; }

+ (instancetype)preferencesWithIcon:(NSImage *)icon devices:(NSArray *)devices device:(NSString *)device
  rate:(NSInteger)rate buffer:(NSInteger)buffer midiDevices:(NSArray *)midi input:(NSString *)input
  controller:(NSString *)controller hosted:(BOOL)hosted change:(void (^)(GTPreference, NSString *))change
{
  NSWindow *window = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 504, 412)
    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
  window.title = @"General";
  window.releasedWhenClosed = NO;
  GTSilverDialogController *panel = [[self alloc] initWithWindow:window];
  panel.change = change;
  NSView *view = window.contentView;
  NSVisualEffectView *band = [[NSVisualEffectView alloc] initWithFrame:NSMakeRect(0, 356, 504, 56)];
  band.material = NSVisualEffectMaterialTitlebar;
  [view addSubview:band];
  NSImageView *badge = [[NSImageView alloc] initWithFrame:NSMakeRect(12, 6, 44, 44)];
  badge.image = icon;
  badge.imageScaling = NSImageScaleProportionallyUpOrDown;
  [band addSubview:badge];
  NSTextField *heading = label(band, @"Audio / MIDI Preferences", NSMaxX(badge.frame) + 8, 0, 240);
  [heading sizeToFit];
  [heading setFrameOrigin:NSMakePoint(NSMinX(heading.frame), round(NSMidY(badge.frame) - NSHeight(heading.frame)/2))];
  label(view, @"Audio Device:", 10, 310, 100);
  [panel addPopup:view x:112 y:306 width:270 options:devices selected:device preference:GTPrefDevice enabled:!hosted];

  NSBox *group = [[NSBox alloc] initWithFrame:NSMakeRect(7, 24, 490, 264)];
  group.titlePosition = NSNoTitle;
  [view addSubview:group];
  NSView *g = group.contentView;
  label(g, @"Sample Rate:", 12, 216, 100);
  NSString *rateText = [NSString stringWithFormat:@"%ld", (long)rate];
  [panel addPopup:g x:112 y:212 width:150 options:@[@"44100", @"48000"] selected:rateText
    preference:GTPrefRate enabled:!hosted];
  label(g, @"Buffer Size:", 12, 186, 130);
  NSMutableArray *sizes = [@[@0, @16, @32, @64, @128, @256, @512] mutableCopy];
  if (![sizes containsObject:@(buffer)]) {
    [sizes addObject:@(buffer)];
    [sizes sortUsingSelector:@selector(compare:)];
  }
  panel.bufferSizes = sizes;
  NSInteger index = [sizes indexOfObject:@(buffer)];
  NSSlider *slider = [NSSlider sliderWithValue:index minValue:0 maxValue:sizes.count - 1
    target:panel action:@selector(bufferChanged:)];
  slider.numberOfTickMarks = sizes.count;
  slider.allowsTickMarkValuesOnly = YES;
  slider.continuous = NO;
  slider.frame = NSMakeRect(12, 160, 306, 24);
  slider.enabled = !hosted;
  [g addSubview:slider];
  panel.slider = slider;
  panel.bufferText = label(g, buffer ? [NSString stringWithFormat:@"%ld samples", (long)buffer] : @"Default", 329, 164, 101);
  NSStepper *stepper = [[NSStepper alloc] initWithFrame:NSMakeRect(436, 162, 20, 26)];
  stepper.minValue = 0;
  stepper.maxValue = sizes.count - 1;
  stepper.integerValue = index;
  stepper.valueWraps = NO;
  stepper.enabled = !hosted;
  stepper.target = panel;
  stepper.action = @selector(bufferChanged:);
  [g addSubview:stepper];
  panel.stepper = stepper;
  label(g, @"Input Latency:", 12, 131, 145);
  label(g, @"No audio input", 310, 131, 155);
  label(g, @"Output Latency:", 12, 105, 145);
  panel.latencyText = label(g, @"", 264, 105, 201);
  label(g, @"MIDI Input:", 44, 56, 110);
  [panel addPopup:g x:150 y:52 width:263 options:hosted ? @[input] : [@[@"All devices"] arrayByAddingObjectsFromArray:midi]
    selected:input preference:GTPrefInput enabled:!hosted];
  label(g, @"MIDI Controller:", 20, 16, 130);
  [panel addPopup:g x:150 y:12 width:263 options:[@[@"None"] arrayByAddingObjectsFromArray:midi]
    selected:controller preference:GTPrefController enabled:YES];
  return panel;
}
@end
