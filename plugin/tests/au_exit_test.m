// Opens the GoatTracker Ultimate AU in this process as a host does (Pro
// Tools through Blue Cat PatchWork, Logic ...): plays it, shows its editor in
// a window, closes the editor, then either disposes of the plugin and quits
// ("dispose", what a host does when it closes a session) or quits with the
// plugin still open ("alive", a host that just ends). A crash while the
// process ends (exit-time destructors) shows as a non-zero exit status.
//
//   clang -fobjc-arc -framework Cocoa -framework AudioToolbox -framework AudioUnit
//     au_exit_test.m -o au_exit_test
//   ./au_exit_test dispose|alive [instances]
//
// The AU must be installed (~/Library/Audio/Plug-Ins/Components).

#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLOCK 512

static void fail(const char *what, OSStatus s)
{
  fprintf(stderr, "%s failed (%d)\n", what, (int)s);
  exit(2);
}

// Runs the event loop (JUCE's messages, the editor's timers) for a while
static void pump(double seconds)
{
  NSDate *until = [NSDate dateWithTimeIntervalSinceNow:seconds];
  while ([until timeIntervalSinceNow] > 0)
  {
    @autoreleasepool
    {
      NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.01]
        inMode:NSDefaultRunLoopMode dequeue:YES];
      if (e) [NSApp sendEvent:e];
    }
  }
}

static AudioUnit openplugin(void)
{
  AudioComponentDescription d = { kAudioUnitType_MusicDevice, 'Gtk2', 'Gtul', 0, 0 };
  AudioComponent c = AudioComponentFindNext(NULL, &d);
  AudioUnit au = NULL;
  OSStatus s;

  if (!c) fail("Finding the AU", -1);
  if ((s = AudioComponentInstanceNew(c, &au))) fail("AudioComponentInstanceNew", s);
  AudioStreamBasicDescription f;
  memset(&f, 0, sizeof f);
  f.mSampleRate = 48000;
  f.mFormatID = kAudioFormatLinearPCM;
  f.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved;
  f.mBytesPerPacket = f.mBytesPerFrame = 4;
  f.mFramesPerPacket = 1;
  f.mChannelsPerFrame = 2;
  f.mBitsPerChannel = 32;
  if ((s = AudioUnitSetProperty(au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &f, sizeof f)))
    fail("Setting the stream format", s);
  UInt32 frames = BLOCK;
  AudioUnitSetProperty(au, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &frames, sizeof frames);
  if ((s = AudioUnitInitialize(au))) fail("AudioUnitInitialize", s);
  return au;
}

// A note while some blocks are rendered
static void play(AudioUnit au, int blocks)
{
  static float left[BLOCK], right[BLOCK];
  static Float64 sampletime = 0;
  struct { AudioBufferList list; AudioBuffer second; } buffers;

  for (int i = 0; i < blocks; i++)
  {
    AudioUnitRenderActionFlags flags = 0;
    AudioTimeStamp ts;
    memset(&ts, 0, sizeof ts);
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    ts.mSampleTime = sampletime;
    if (i == 0) MusicDeviceMIDIEvent(au, 0x90, 60, 100, 0);
    if (i == blocks / 2) MusicDeviceMIDIEvent(au, 0x80, 60, 0, 0);
    buffers.list.mNumberBuffers = 2;
    buffers.list.mBuffers[0].mNumberChannels = 1;
    buffers.list.mBuffers[0].mDataByteSize = sizeof left;
    buffers.list.mBuffers[0].mData = left;
    buffers.second.mNumberChannels = 1;
    buffers.second.mDataByteSize = sizeof right;
    buffers.second.mData = right;
    OSStatus s = AudioUnitRender(au, &flags, &ts, 0, BLOCK, &buffers.list);
    if (s) fail("AudioUnitRender", s);
    sampletime += BLOCK;
  }
}

// The plugin's editor in the window, as a host shows it
static NSView *openeditor(AudioUnit au, NSWindow *window)
{
  UInt32 size = 0;
  Boolean writable = false;
  OSStatus s = AudioUnitGetPropertyInfo(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &size, &writable);
  if (s || !size) fail("Asking for the editor", s);
  AudioUnitCocoaViewInfo *info = (AudioUnitCocoaViewInfo *)malloc(size);
  if ((s = AudioUnitGetProperty(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, info, &size)))
    fail("Getting the editor", s);
  NSURL *url = (__bridge_transfer NSURL *)info->mCocoaAUViewBundleLocation;
  NSString *name = (__bridge_transfer NSString *)info->mCocoaAUViewClass[0];
  free(info);
  Class factoryclass = [[NSBundle bundleWithURL:url] classNamed:name];
  id<AUCocoaUIBase> factory = [[factoryclass alloc] init];
  NSView *view = [factory uiViewForAudioUnit:au withSize:NSMakeSize(1200, 777)];
  if (!view) fail("Creating the editor", -1);
  [window.contentView addSubview:view];
  return view;
}

int main(int argc, char **argv)
{
  const char *mode = argc > 1 ? argv[1] : "dispose";
  int count = argc > 2 ? atoi(argv[2]) : 1;
  if (count < 1) count = 1;
  if (count > 4) count = 4;

  @autoreleasepool
  {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 1200, 777)
      styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    [window orderFront:nil];

    AudioUnit plugins[4];
    for (int i = 0; i < count; i++)
    {
      plugins[i] = openplugin();
      play(plugins[i], 40);
    }
    NSView *view = openeditor(plugins[0], window);
    pump(3);
    play(plugins[0], 40);
    pump(1);
    [view removeFromSuperview];
    view = nil;
    pump(1);
    [window orderOut:nil];
    if (strcmp(mode, "alive"))
    {
      for (int i = 0; i < count; i++)
      {
        AudioUnitUninitialize(plugins[i]);
        AudioComponentInstanceDispose(plugins[i]);
      }
      pump(1);
    }
    printf("%s: %d plugin(s), quitting\n", mode, count);
    fflush(stdout);
  }
  exit(0);
}
