// The Mac around the console: a window with a picture in it, sound output, keys and controllers.
// AppKit wants the program's first thread, and calls back into classes and blocks from threads of its
// own. That is why this part is in Objective-C. It knows nothing of the console: it shows a picture
// that it is given, plays samples from a ring, and says which buttons are held.
#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <GameController/GameController.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/sysctl.h>

enum { RING = 48000 };              // frames of sound that fit, one second
static int16_t ring[RING * 2];
static _Atomic uint64_t written, played, silent;
static _Atomic uint32_t keys, closing;
static _Atomic bool sounding;
static char disc[4096];
static _Atomic bool chosen;
static NSString *title = @"bcsx2";
static bool from_library;           // the library waits behind this game
static _Atomic bool quitting;       // somebody quit, and doesn't want to go back there
static bool quiet;                  // no focus, for measuring
static id<MTLDevice> device;
static id<MTLCommandQueue> queue;
static id<MTLRenderPipelineState> draw;
static id<MTLTexture> pages[3];
static CAMetalLayer *layer;
static dispatch_queue_t presenter;   // waits for the display, so that the console doesn't
static _Atomic uint32_t presenting;
static _Atomic bool by_card, no_card, muted;   // what the menu says, and whether a card can draw at all
static _Atomic int sharpness = 1, drawn;       // what the menu says, and what the card does instead if that is too much
static _Atomic bool page_wanted;    // somebody wants to see the page about what the game didn't get
static _Atomic bool up;              // the window is there and has a size
static _Atomic bool away, resting;   // nobody can see the window, and the console waits for that reason
static id<NSObject> activity;        // held by the console's thread while a game runs, so that it gets the fast cores
static uint32_t worked, slow;        // see bcsx2_app_slow
static bool counting;
// Pictures that were left out: how many, and of the first ones which and why.
enum { BUSY, NO_PLACE, NO_PAGE, NOTED = 64 };
static _Atomic uint64_t handed, missed, left_out[NOTED];
static void leave_out(uint64_t number, uint64_t why) {
  uint64_t i = atomic_fetch_add(&missed, 1);
  if (i < NOTED) atomic_store(&left_out[i], number << 2 | why);
}

static NSString *const shader =
    @"#include <metal_stdlib>\nusing namespace metal;\n"
     "struct V { float4 at [[position]]; float2 uv; };\n"
     "vertex V v(uint i [[vertex_id]], constant float2 &size [[buffer(0)]]) {\n"
     "  float2 p = float2(i & 1, i >> 1); V o; o.at = float4((p * 2 - 1) * size * float2(1, -1), 0, 1); o.uv = p; return o; }\n"
     "fragment float4 f(V in [[stage_in]], texture2d<float> t [[texture(0)]]) {\n"
     "  return float4(t.sample(sampler(filter::linear), in.uv).rgb, 1); }\n";

// The buttons in the order in which the console's controller sends them.
enum { SELECT, L3, R3, START, UP, RIGHT, DOWN, LEFT, L2, R2, L1, R1, TRIANGLE, CIRCLE, CROSS, SQUARE };

static int button_of(unsigned short key) {
  switch (key) {
    case 126: return UP; case 125: return DOWN; case 123: return LEFT; case 124: return RIGHT;
    case 1: return CROSS; case 2: return CIRCLE; case 0: return SQUARE; case 13: return TRIANGLE;  // S D A W
    case 12: return L1; case 14: return R1; case 18: return L2; case 20: return R2;                // Q E 1 3
    case 36: return START; case 48: return SELECT;                                                 // Return Tab
    default: return -1;
  }
}

@interface Screen : NSView @end
@implementation Screen
- (BOOL)acceptsFirstResponder { return YES; }
- (CALayer *)makeBackingLayer { return layer; }
- (void)resize { CGFloat s = self.window.backingScaleFactor ?: 1; layer.contentsScale = s; layer.drawableSize = CGSizeMake(self.bounds.size.width * s, self.bounds.size.height * s); }
- (void)setFrameSize:(NSSize)size { [super setFrameSize:size]; [self resize]; }
- (void)viewDidChangeBackingProperties { [super viewDidChangeBackingProperties]; [self resize]; }
- (void)keyDown:(NSEvent *)e { int b = button_of(e.keyCode); if (b >= 0) atomic_fetch_or(&keys, 1u << b); }
- (void)keyUp:(NSEvent *)e { int b = button_of(e.keyCode); if (b >= 0) atomic_fetch_and(&keys, ~(1u << b)); }
@end

static void stop(void) {
  atomic_store(&closing, 1);
  // Leaves [NSApp run], so that the console can end as it should. It takes one more event to notice.
  [NSApp stop:nil];
  [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:YES];
}
static void choose(NSString *path) {
  if (atomic_load(&chosen) || !path) return;
  strlcpy(disc, path.fileSystemRepresentation, sizeof disc);
  atomic_store(&chosen, true);
}

static NSString *const names[3] = { @"Original", @"2x", @"3x" };
@interface Host : NSObject <NSApplicationDelegate, NSWindowDelegate> @property NSWindow *window; @end
@implementation Host
- (void)applicationDidFinishLaunching:(NSNotification *)n {
  Screen *screen = [[Screen alloc] initWithFrame:NSMakeRect(0, 0, 960, 720)];
  screen.wantsLayer = YES;
  self.window = [[NSWindow alloc] initWithContentRect:screen.frame styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
  self.window.releasedWhenClosed = NO;
  self.window.title = title;
  self.window.contentView = screen;
  self.window.delegate = self;
  self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
  self.window.backgroundColor = NSColor.blackColor;
  [self.window center];
  // Before it has a size, the layer has no place for a picture.
  [screen resize];
  atomic_store(&up, true);
  if (quiet) { [self.window orderBack:nil]; return; }
  [self.window makeKeyAndOrderFront:nil];
  [self.window makeFirstResponder:screen];
  [NSApp activateIgnoringOtherApps:YES];
  if (!atomic_load(&chosen)) dispatch_async(dispatch_get_main_queue(), ^{ [self open:nil]; });
}
- (void)settle { atomic_store(&away, NSApp.hidden || self.window.miniaturized); }
- (void)windowDidMiniaturize:(NSNotification *)n { [self settle]; }
- (void)windowDidDeminiaturize:(NSNotification *)n { [self settle]; }
- (void)applicationDidHide:(NSNotification *)n { [self settle]; }
- (void)applicationDidUnhide:(NSNotification *)n { [self settle]; }
- (void)open:(id)sender {
  if (atomic_load(&chosen)) return;
  NSOpenPanel *panel = [NSOpenPanel openPanel];
  NSMutableArray *types = [NSMutableArray array];
  for (NSString *x in @[ @"iso", @"chd", @"cso", @"elf" ]) { UTType *t = [UTType typeWithFilenameExtension:x]; if (t) [types addObject:t]; }
  panel.allowedContentTypes = types;
  if ([panel runModal] == NSModalResponseOK) choose(panel.URL.path); else stop();
}
- (void)drawByCard:(id)sender { atomic_store(&by_card, !atomic_load(&by_card)); }
- (void)sharpen:(NSMenuItem *)sender { atomic_store(&drawn, 0); atomic_store(&sharpness, (int)sender.tag); }
- (void)leave:(id)sender { stop(); }
- (void)askPage:(id)sender { atomic_store(&page_wanted, true); }
- (void)mute:(id)sender { atomic_store(&muted, !atomic_load(&muted)); }
- (BOOL)validateMenuItem:(NSMenuItem *)item {
  if (item.action == @selector(drawByCard:)) { item.state = atomic_load(&by_card) ? NSControlStateValueOn : NSControlStateValueOff; return !atomic_load(&no_card); }
  if (item.action == @selector(sharpen:)) {
    int n = (int)item.tag, less = atomic_load(&drawn); bool mine = n == atomic_load(&sharpness);
    NSString *name = names[n - 1];
    item.title = mine && less ? [NSString stringWithFormat:@"%@ (too slow here, now %@)", name, names[less - 1]] : name;
    item.state = mine ? (less ? NSControlStateValueMixed : NSControlStateValueOn) : NSControlStateValueOff;
    return atomic_load(&by_card);
  }
  if (item.action == @selector(mute:)) item.state = atomic_load(&muted) ? NSControlStateValueOn : NSControlStateValueOff;
  return YES;
}
- (BOOL)application:(NSApplication *)a openFile:(NSString *)path { choose(path); return YES; }
- (BOOL)windowShouldClose:(NSWindow *)w { stop(); return NO; }
- (void)windowDidResignKey:(NSNotification *)n { atomic_store(&keys, 0); }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { atomic_store(&quitting, true); stop(); return NSTerminateCancel; }
@end

static OSStatus fill(void *ctx, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *out) {
  int16_t *to = out->mBuffers[0].mData;
  uint64_t at = atomic_load(&played), have = atomic_load(&written) - at;
  if (!atomic_load(&sounding) || atomic_load(&resting)) { memset(to, 0, n * 4); return noErr; }
  UInt32 take = have < n ? (UInt32)have : n;
  for (UInt32 i = 0; i < take; i++) memcpy(to + i * 2, ring + ((at + i) % RING) * 2, 4);
  if (take < n) { memset(to + take * 2, 0, (n - take) * 4); atomic_fetch_add(&silent, n - take); }
  // The samples are used up all the same: they are what the pictures are timed by.
  if (atomic_load(&muted)) memset(to, 0, n * 4);
  atomic_store(&played, at + take);
  return noErr;
}

// ---- What the console calls. `run` belongs to the first thread, the rest to the console's.

// Opens the window and stays until it is closed.
void bcsx2_app_run(const char *path, int32_t without_focus) {
  @autoreleasepool {
    quiet = without_focus != 0;
    if (path[0]) choose([NSFileManager.defaultManager stringWithFileSystemRepresentation:path length:strlen(path)]);
    else choose([NSBundle.mainBundle pathForResource:@"start" ofType:@"iso"]);
    device = MTLCreateSystemDefaultDevice();
    queue = [device newCommandQueue];
    presenter = dispatch_queue_create("bcsx2.present", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
    id<MTLLibrary> library = [device newLibraryWithSource:shader options:nil error:nil];
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = [library newFunctionWithName:@"v"];
    d.fragmentFunction = [library newFunctionWithName:@"f"];
    d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    draw = [device newRenderPipelineStateWithDescriptor:d error:nil];
    layer = [CAMetalLayer layer];
    layer.device = device;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.maximumDrawableCount = 3;
    layer.allowsNextDrawableTimeout = YES;

    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:quiet ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular];
    Host *host = [Host new];
    NSMenu *bar = [NSMenu new], *menu = [NSMenu new];
    NSMenuItem *item = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    [menu addItemWithTitle:@"Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    [menu addItemWithTitle:@"Draw with the Graphics Card" action:@selector(drawByCard:) keyEquivalent:@"g"].target = host;
    NSMenu *sharp = [[NSMenu alloc] initWithTitle:@"Sharpness"];
    for (int n = 1; n <= 3; n++) { NSMenuItem *i = [sharp addItemWithTitle:names[n - 1] action:@selector(sharpen:) keyEquivalent:@""]; i.tag = n; i.target = host; }
    [menu addItemWithTitle:@"Sharpness" action:nil keyEquivalent:@""].submenu = sharp;
    [menu addItemWithTitle:@"What's Missing" action:@selector(askPage:) keyEquivalent:@""].target = host;
    [menu addItemWithTitle:@"Mute" action:@selector(mute:) keyEquivalent:@"M"].target = host;
    [menu addItem:NSMenuItem.separatorItem];
    if (from_library) [menu addItemWithTitle:@"Back to Library" action:@selector(leave:) keyEquivalent:@"w"].target = host;
    [menu addItemWithTitle:@"Quit bcsx2" action:@selector(terminate:) keyEquivalent:@"q"];
    item.submenu = menu;
    NSApp.mainMenu = bar;
    NSApp.delegate = host;

    AudioComponentDescription want = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
    AudioComponent found = AudioComponentFindNext(NULL, &want);
    AudioUnit unit = NULL;
    if (found && AudioComponentInstanceNew(found, &unit) == noErr) {
      AudioStreamBasicDescription f = { 48000, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 4, 1, 4, 2, 16, 0 };
      AURenderCallbackStruct c = { fill, NULL };
      AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f);
      AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &c, sizeof c);
      if (AudioUnitInitialize(unit) == noErr) AudioOutputUnitStart(unit);
    }
    [NSApp run];
    atomic_store(&closing, 1);
    if (unit) { AudioOutputUnitStop(unit); AudioComponentInstanceDispose(unit); }
    [host.window orderOut:nil];
  }
}

void bcsx2_app_dress(const char *name, int32_t library) {
  @autoreleasepool { if (name[0]) title = [NSString stringWithUTF8String:name] ?: title; }
  from_library = library != 0;
}
int32_t bcsx2_app_quitting(void) { return atomic_load(&quitting); }
int32_t bcsx2_app_closing(void) { return (int32_t)atomic_load(&closing); }
// The image to start, with its length, or 0 while none is chosen.
uint64_t bcsx2_app_disc(uint8_t *to, uint64_t most) {
  if (!atomic_load(&chosen)) return 0;
  uint64_t n = strlen(disc); if (n > most) n = most;
  memcpy(to, disc, n);
  return n;
}
// Whether the graphics card should draw, as the menu says now.
int32_t bcsx2_app_by_card(void) { return atomic_load(&by_card); }
// Sets that: 1 or 0, or -1 when no card can draw. The menu doesn't offer it then.
void bcsx2_app_set_card(int32_t on) { if (on < 0) atomic_store(&no_card, true); atomic_store(&by_card, on > 0); }
// How fine the menu wants the card to draw, 1 to 3.
int32_t bcsx2_app_sharpness(void) { return atomic_load(&sharpness); }
// Sets that, or with 0 only says in the menu how fine the card draws for now.
void bcsx2_app_set_sharpness(int32_t chosen, int32_t now) { if (chosen) atomic_store(&sharpness, chosen); atomic_store(&drawn, now); }
// Begins without sound. The menu can turn it on.
void bcsx2_app_mute(void) { atomic_store(&muted, true); }
// Whether the menu asked for the page since the last call. The console writes it, and `open_page` shows it.
int32_t bcsx2_app_page_wanted(void) { return atomic_exchange(&page_wanted, false); }
void bcsx2_app_open_page(const char *path) {
  @autoreleasepool {
    NSURL *page = [NSURL fileURLWithPath:[NSFileManager.defaultManager stringWithFileSystemRepresentation:path length:strlen(path)]];
    dispatch_async(dispatch_get_main_queue(), ^{ [NSWorkspace.sharedWorkspace openURL:page]; });
  }
}
// The console has ended by itself.
void bcsx2_app_end(void) { dispatch_async(dispatch_get_main_queue(), ^{ stop(); }); }

static void present(id<MTLTexture> page, uint64_t number) {
  @autoreleasepool {
    id<CAMetalDrawable> to = atomic_load(&closing) ? nil : [layer nextDrawable];
    if (!to) { if (!atomic_load(&closing)) leave_out(number, NO_PLACE); atomic_fetch_sub(&presenting, 1); return; }
    MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture = to.texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    float wide = to.texture.width, high = to.texture.height;
    float size[2] = { wide * 3 > high * 4 ? high * 4 / 3 / wide : 1, wide * 3 > high * 4 ? 1 : wide * 3 / 4 / high };
    id<MTLCommandBuffer> commands = [queue commandBuffer];
    id<MTLRenderCommandEncoder> e = [commands renderCommandEncoderWithDescriptor:pass];
    [e setRenderPipelineState:draw];
    [e setVertexBytes:size length:sizeof size atIndex:0];
    [e setFragmentTexture:page atIndex:0];
    [e drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    [e endEncoding];
    [commands presentDrawable:to];
    [commands addCompletedHandler:^(id<MTLCommandBuffer> c) { atomic_fetch_sub(&presenting, 1); }];
    [commands commit];
  }
}

// Shows a picture of 4 bytes per pixel, red first. The console's screen is 4 to 3, whatever the picture is.
void bcsx2_app_show(const uint8_t *rgba, uint32_t w, uint32_t h) {
  static uint32_t turn;
  if (!w || !h || !draw || atomic_load(&closing)) return;
  // Two may be on their way. A third means that the display doesn't take them: leave it out, and say so.
  uint64_t number = atomic_fetch_add(&handed, 1) + 1;
  if (atomic_load(&presenting) >= 2) { leave_out(number, BUSY); return; }
  @autoreleasepool {
    uint32_t n = turn++ % 3;
    if (!pages[n] || pages[n].width != w || pages[n].height != h) {
      MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:NO];
      pages[n] = [device newTextureWithDescriptor:d];
    }
    [pages[n] replaceRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0 withBytes:rgba bytesPerRow:w * 4];
    id<MTLTexture> page = pages[n];
    atomic_fetch_add(&presenting, 1);
    dispatch_async(presenter, ^{ present(page, number); });
  }
}
// The same for a picture that `commands`, a command buffer of Metal that isn't committed yet, will have
// written to `at`. That memory is shared with the graphics card, so nothing is copied. `row` pixels lie
// between the beginnings of two lines.
void bcsx2_app_show_after(uint64_t commands, uint64_t at, uint32_t w, uint32_t h, uint32_t row) {
  static id<MTLBuffer> memory[3];
  static id<MTLTexture> ready[3];
  if (!commands || !w || !h || !draw || atomic_load(&closing)) return;
  uint64_t number = atomic_fetch_add(&handed, 1) + 1;
  if (atomic_load(&presenting) >= 2) { leave_out(number, BUSY); return; }
  @autoreleasepool {
    int n = 0;
    while (n < 2 && memory[n] && (uint64_t)memory[n].contents != at) n++;
    if (!memory[n] || (uint64_t)memory[n].contents != at || ready[n].width != w || ready[n].height != h) {
      uint64_t size = ((uint64_t)row * 4 * h + 16383) & ~16383ull;
      memory[n] = [device newBufferWithBytesNoCopy:(void *)at length:size options:MTLResourceStorageModeShared deallocator:nil];
      MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:w height:h mipmapped:NO];
      d.storageMode = MTLStorageModeShared;
      d.usage = MTLTextureUsageShaderRead;
      ready[n] = [memory[n] newTextureWithDescriptor:d offset:0 bytesPerRow:row * 4];
    }
    id<MTLTexture> page = ready[n];
    if (!page) { leave_out(number, NO_PAGE); return; }
    atomic_fetch_add(&presenting, 1);
    [(__bridge id<MTLCommandBuffer>)(void *)commands addCompletedHandler:^(id<MTLCommandBuffer> c) { dispatch_async(presenter, ^{ present(page, number); }); }];
  }
}
// Adds `frames` pairs of samples. Returns how many are waiting now.
uint64_t bcsx2_app_sound(const uint8_t *samples, uint64_t frames) {
  uint64_t at = atomic_load(&written), waiting = at - atomic_load(&played);
  if (waiting + frames > RING) frames = RING - waiting;
  for (uint64_t i = 0; i < frames; i++) memcpy(ring + ((at + i) % RING) * 2, samples + i * 4, 4);
  atomic_store(&written, at + frames);
  waiting += frames;
  // Begin with some in hand.
  if (waiting >= 2400) atomic_store(&sounding, true);
  return waiting;
}
uint64_t bcsx2_app_silent(void) { return atomic_load(&silent); }
uint64_t bcsx2_app_missed(void) { return atomic_load(&missed); }
// Number `i` of them: the number of the picture, from 1 on, and in the lowest two bits why.
uint64_t bcsx2_app_left_out(uint64_t i) { return i < NOTED ? atomic_load(&left_out[i]) : 0; }
// Whether the window can take pictures.
int32_t bcsx2_app_up(void) { return atomic_load(&up); }

// The buttons that are held, one bit each, and the four sticks from bit 32 on: right x, right y, left
// x, left y, a byte each with 128 for the middle.
uint64_t bcsx2_app_buttons(void) {
  uint32_t held = atomic_load(&keys);
  uint8_t stick[4] = { 128, 128, 128, 128 };
  @autoreleasepool {
    GCExtendedGamepad *g = GCController.controllers.firstObject.extendedGamepad;
    if (g && !quiet) {
      GCControllerButtonInput *all[16] = { g.buttonOptions, g.leftThumbstickButton, g.rightThumbstickButton, g.buttonMenu,
        g.dpad.up, g.dpad.right, g.dpad.down, g.dpad.left, g.leftTrigger, g.rightTrigger, g.leftShoulder, g.rightShoulder,
        g.buttonY, g.buttonB, g.buttonA, g.buttonX };
      for (int i = 0; i < 16; i++) if (all[i].isPressed) held |= 1u << i;
      float v[4] = { g.rightThumbstick.xAxis.value, -g.rightThumbstick.yAxis.value, g.leftThumbstick.xAxis.value, -g.leftThumbstick.yAxis.value };
      for (int i = 0; i < 4; i++) stick[i] = (uint8_t)(v[i] * 127.0f + 128.0f);
    }
  }
  uint64_t out = held;
  for (int i = 0; i < 4; i++) out |= (uint64_t)stick[i] << (32 + i * 8);
  return out;
}

// The game waits while its window is minimised or the app is hidden.
int32_t bcsx2_app_away(void) { return atomic_load(&away); }

// How much of each picture's time the calling thread needs.
static int32_t promise(uint64_t period_ns, double work_ns, double within_ns) {
  mach_timebase_info_data_t b;
  mach_timebase_info(&b);
  double ticks = (double)b.denom / b.numer;
  thread_time_constraint_policy_data_t p = { (uint32_t)(period_ns * ticks), (uint32_t)(work_ns * ticks), (uint32_t)(within_ns * ticks), 1 };
  return thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
}

// Threads that work on the same picture can say so: a workgroup with a deadline, as programs for sound use it. Then macOS
// gives all of them what they need until then, and nobody has to stay awake for it. The calls are looked up, because they
// are only there since macOS 11.
static void *group;
static pthread_t console;   // the thread that `punctual` was for, and what it asks for
static int asked;
void bcsx2_app_ask_for(int32_t how) { asked = how; }
static _Thread_local bool member;
static _Thread_local uint64_t token[8];   // os_workgroup_join_token_s has 40 bytes
static void leave_group(void) {
  void (*leave)(void *, void *) = (void (*)(void *, void *))dlsym(RTLD_DEFAULT, "os_workgroup_leave");
  if (member && leave) leave(group, token);
  member = false;
}
// For each thread that works with the console's, itself included: 1 only promises its share of a picture, 2 also joins the
// group. 0 when that worked.
int32_t bcsx2_app_join(uint64_t period_ns, int32_t how) {
  int32_t refused = pthread_self() == console && asked > 1 ? 0 : promise(period_ns, 8e6, 14e6);
  if (how < 2 || member) return refused;
  if (!group) {   // the console's thread comes first
    void *(*create)(const char *, uint32_t, void *) = (void *(*)(const char *, uint32_t, void *))dlsym(RTLD_DEFAULT, "AudioWorkIntervalCreate");
    if (create) group = create("bcsx2.picture", 32, NULL);   // OS_CLOCK_MACH_ABSOLUTE_TIME
  }
  int (*join)(void *, void *) = (int (*)(void *, void *))dlsym(RTLD_DEFAULT, "os_workgroup_join");
  if (!group || !join) return -1;
  int error = join(group, token);
  member = error == 0;
  return error;
}
// The work for a picture begins and has to be done in so many nanoseconds, or it is done, with 0. For the console's thread.
void bcsx2_app_interval(uint64_t ns) {
  static int (*start)(void *, uint64_t, uint64_t, void *), (*finish)(void *, void *);
  static bool open;
  if (!member) return;
  if (!start) {
    start = (int (*)(void *, uint64_t, uint64_t, void *))dlsym(RTLD_DEFAULT, "os_workgroup_interval_start");
    finish = (int (*)(void *, void *))dlsym(RTLD_DEFAULT, "os_workgroup_interval_finish");
    if (!start || !finish) { member = false; return; }
  }
  if (open) finish(group, NULL);
  open = false;
  if (ns == 0) return;
  mach_timebase_info_data_t b;
  mach_timebase_info(&b);
  uint64_t now = mach_absolute_time();
  open = start(group, now, now + ns * b.denom / b.numer, NULL) == 0;
}

// The game begins, or goes on after a rest. For the console's own thread, and the order counts: first the activity, then
// how much of each picture's time this thread needs. The other way round, or with the activity asked for on another
// thread, macOS put this one on slow cores in about 130 of the first 200 pictures.
int32_t bcsx2_app_punctual(uint64_t period_ns) {
  @autoreleasepool {
    if (!activity) activity = [NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated | NSActivityLatencyCritical reason:@"A game runs"];
  }
  console = pthread_self();
  int32_t refused = 0;
  if (asked == 0) refused = promise(period_ns, 8e6, 14e6);
  if (asked == 1) refused = promise(period_ns, 14e6, 16e6);
  if (asked == 2) refused = pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
  if (asked == 3) {
    thread_extended_policy_data_t whole = { 0 };   // no share of time like others, but all it wants
    thread_precedence_policy_data_t first = { 63 };
    refused = thread_policy_set(pthread_mach_thread_np(console), THREAD_EXTENDED_POLICY, (thread_policy_t)&whole, THREAD_EXTENDED_POLICY_COUNT);
    if (!refused) refused = thread_policy_set(pthread_mach_thread_np(console), THREAD_PRECEDENCE_POLICY, (thread_policy_t)&first, THREAD_PRECEDENCE_POLICY_COUNT);
  }
  worked = slow = 0;
  atomic_store(&resting, false);
  return refused;
}
// The game waits or has ended. Gives back what `punctual` asked for, on the same thread.
void bcsx2_app_rest(void) {
  atomic_store(&resting, true);
  bcsx2_app_interval(0);
  leave_group();
  thread_standard_policy_data_t p = { 0 };
  // A thread with a class keeps it: after this call macOS would refuse to give it one again.
  if (asked != 2) thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_STANDARD_POLICY, (thread_policy_t)&p, THREAD_STANDARD_POLICY_COUNT);
  @autoreleasepool {
    if (activity) [NSProcessInfo.processInfo endActivity:activity];
    activity = nil;
  }
}

// Whether the console's thread gets fast cores: a check for the scripts, so only without focus. `thread_selfcounts` isn't
// in Apple's public headers, and where it is missing nothing is said.
struct counts { uint64_t instructions, cycles, user, system; };   // for each kind of core, the fast ones first
enum { KINDS = 4, FIRST = 200 };
static struct counts before[KINDS];
static int count_now(struct counts *to) {
  static int (*ask)(uint32_t, void *, size_t);
  static int kinds;
  if (!kinds) {
    size_t n = sizeof kinds;
    ask = (int (*)(uint32_t, void *, size_t))dlsym(RTLD_DEFAULT, "thread_selfcounts");
    if (!ask || sysctlbyname("hw.nperflevels", &kinds, &n, NULL, 0) || kinds < 2 || kinds > KINDS) kinds = -1;
  }
  return kinds > 0 && !ask(4, to, sizeof *to * (size_t)kinds) ? kinds : 0;
}
// The calling thread's priority now, from bit 8 on the one without what macOS adds or takes away for a while, and in bit 16
// whether its promise of time still stands. Threads with one have 97, and macOS takes it from those that break it.
uint32_t bcsx2_app_level(void) {
  thread_extended_info_data_t x;
  mach_msg_type_number_t n = THREAD_EXTENDED_INFO_COUNT;
  thread_act_t me = pthread_mach_thread_np(pthread_self());
  if (thread_info(me, THREAD_EXTENDED_INFO, (thread_info_t)&x, &n)) return 0;
  thread_time_constraint_policy_data_t p;
  mach_msg_type_number_t m = THREAD_TIME_CONSTRAINT_POLICY_COUNT;
  boolean_t none = 0;
  int unknown = thread_policy_get(me, THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, &m, &none);
  return (uint32_t)(x.pth_curpri & 255) | (uint32_t)(x.pth_priority & 255) << 8 | (uint32_t)(!unknown && !none) << 16;
}
// What the calling thread has worked since it last asked: microseconds on slow cores from bit 32 on, and on all of them below.
uint64_t bcsx2_app_cores(void) {
  static _Thread_local struct counts last[KINDS];
  struct counts here[KINDS] = { 0 };
  int kinds = count_now(here);
  mach_timebase_info_data_t b;
  mach_timebase_info(&b);
  uint64_t part[2] = { 0, 0 };
  for (int i = 0; i < kinds; i++) part[i > 0] += here[i].user + here[i].system - last[i].user - last[i].system;
  memcpy(last, here, sizeof last);
  uint64_t us = b.denom * 1000ull;
  return (part[1] * b.numer / us) << 32 | ((part[0] + part[1]) * b.numer / us & 0xffffffff);
}
// Around the work for one picture.
void bcsx2_app_work_begins(void) { if (quiet && worked < FIRST) counting = count_now(before) > 0; }
void bcsx2_app_work_ends(void) {
  struct counts now[KINDS];
  if (!quiet || worked >= FIRST || !counting || !count_now(now)) return;
  mach_timebase_info_data_t b;
  mach_timebase_info(&b);
  uint64_t ticks = now[1].user - before[1].user + now[1].system - before[1].system;
  if (ticks * b.numer / b.denom > 200000) slow++;
  worked++;
}
// How many of the first pictures since the last beginning, `FIRST` at most, had more than 0.2 ms of their work done on slow
// cores, and from bit 32 on how many were looked at. 0 when nobody can say.
uint64_t bcsx2_app_slow(void) { return (uint64_t)worked << 32 | slow; }
void bcsx2_app_sleep(uint64_t ns) {
  mach_timebase_info_data_t b;
  mach_timebase_info(&b);
  mach_wait_until(mach_absolute_time() + ns * b.denom / b.numer);
}

// Memory that several threads read and write. A plain read in a waiting loop may be moved out of it: with an acquire fence behind it
// LLVM 18 did that for x86-64, and the loop never ended. So these are real atomic reads and writes.
uint32_t bcsx2_see32(uint64_t at) { return atomic_load_explicit((_Atomic uint32_t *)at, memory_order_acquire); }
uint64_t bcsx2_see64(uint64_t at) { return atomic_load_explicit((_Atomic uint64_t *)at, memory_order_acquire); }
void bcsx2_tell32(uint64_t at, uint32_t x) { atomic_store_explicit((_Atomic uint32_t *)at, x, memory_order_release); }
void bcsx2_tell64(uint64_t at, uint64_t x) { atomic_store_explicit((_Atomic uint64_t *)at, x, memory_order_release); }

// Where the console's thread is, a thousand times in a second, for `--sample`. Only addresses are kept.
enum { SAMPLES = 1 << 20 };
static uint64_t *sampled;
static _Atomic uint64_t sample_count, samples_missed;
static _Atomic int sampling;   // 1 while somebody wants samples, 2 when the thread that takes them should end
static pthread_t sampler;
// A thread of one's own program may be stopped for a moment without asking anybody. Nothing may be locked meanwhile.
static uint64_t place_of(void *of) {
  thread_act_t t = (thread_act_t)(uintptr_t)of;
  arm_thread_state64_t s;
  mach_msg_type_number_t n = ARM_THREAD_STATE64_COUNT;
  if (thread_suspend(t)) return 0;
  int no = thread_get_state(t, ARM_THREAD_STATE64, (thread_state_t)&s, &n);
  thread_resume(t);
  return no ? 0 : (uint64_t)arm_thread_state64_get_pc(s);
}
static void *take_samples(void *of) {
  while (atomic_load(&sampling) == 1 && atomic_load(&sample_count) < SAMPLES) {
    usleep(1000);
    uint64_t pc = place_of(of);
    if (pc) sampled[atomic_fetch_add(&sample_count, 1)] = pc; else atomic_fetch_add(&samples_missed, 1);
  }
  return NULL;
}
// For the thread that is to be watched.
void bcsx2_sample_begins(void) {
  if (sampled || !(sampled = calloc(SAMPLES, sizeof *sampled))) return;
  atomic_store(&sampling, 1);
  if (pthread_create(&sampler, NULL, take_samples, (void *)(uintptr_t)pthread_mach_thread_np(pthread_self()))) atomic_store(&sampling, 0);
}
uint64_t bcsx2_sample_ends(void) {
  if (atomic_load(&sampling) == 1) { atomic_store(&sampling, 2); pthread_join(sampler, NULL); }
  return atomic_load(&sample_count);
}
uint64_t bcsx2_samples_missed(void) { return atomic_load(&samples_missed); }
uint64_t bcsx2_sample(uint64_t i) { return i < SAMPLES && sampled ? sampled[i] : 0; }
// The function that an address of this program or the system is in, and how far from its start. Returns the name's length.
uint64_t bcsx2_name_of(uint64_t at, uint8_t *to, uint64_t most, uint64_t *offset) {
  Dl_info i;
  *offset = 0;
  if (!dladdr((void *)at, &i)) return 0;
  // Without a name there is still the file, and how far into it.
  const char *name = i.dli_sname ? i.dli_sname : i.dli_fname;
  if (!name) return 0;
  if (!i.dli_sname && strrchr(name, '/')) name = strrchr(name, '/') + 1;
  *offset = at - (uint64_t)(i.dli_sname ? i.dli_saddr : i.dli_fbase);
  uint64_t n = strlen(name);
  if (n > most) n = most;
  memcpy(to, name, n);
  return n;
}
