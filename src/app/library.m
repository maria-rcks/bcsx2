// The library's window: covers in a grid, what is dropped on them, and starting a game. Which games there are, what they
// are called and in which order they stand is decided in library.blood, on a thread of its own. This part sends it what
// somebody does, as short texts, and shows the rows that come back. It knows nothing of discs.
//
// A game runs in a second process of this same program. So whatever happens to it, the library is there afterwards.
// Nothing here has a timer while the window is just looked at.
#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <objc/runtime.h>
#include <stdatomic.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

enum { WAY_BACK = 0, QUIT = 70 };                       // how a game ends: main.blood
enum { COVER_WIDE = 360, COVER_HIGH = 504 };            // a cover's pixels, 5 to 7
static const CGFloat RING = 6, NAME = 42, LEAST = 158;  // room around a cover, room for the name, the least width of a tile
enum { SEARCH_FROM = 13 };                              // so many games need a search field

static NSString *support, *picture;                     // the folder, and where a picture of the window goes instead of the screen
static int trial;                                       // 1 starts the first game and comes back, 2 quits meanwhile: main.blood
static BOOL hushed;                                     // for a test: no focus, nothing on the screen and no questions
static CFTimeInterval began, left;

// ---- Texts to the other side

static NSMutableArray<NSString *> *said;
static dispatch_semaphore_t something, finished;
static bool over;
static void say(NSArray<NSString *> *parts) {
  @synchronized(said) { [said addObject:[parts componentsJoinedByString:@"\x1f"]]; }
  dispatch_semaphore_signal(something);
}

@interface LibraryGame : NSObject
@property uint64_t number;
@property NSString *title, *path, *cover, *own;
@property BOOL gone;
@end
@implementation LibraryGame
- (BOOL)sameAs:(LibraryGame *)g { return g && g.gone == self.gone && [g.title isEqual:self.title] && [g.path isEqual:self.path] && [g.cover isEqual:self.cover]; }
@end

static void on_window(void (^what)(void)) { dispatch_async(dispatch_get_main_queue(), what); }
// What macOS counts as this program's own memory, in MB.
static double memory(void) {
  task_vm_info_data_t x;
  mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
  return task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&x, &n) ? 0 : x.phys_footprint / 1048576.0;
}
static BOOL calm(void) { return hushed || NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion; }

// ---- Covers, made off the main thread

static NSCache<NSString *, id> *covers;
static NSOperationQueue *makers;
static int making;   // for the main thread

// Fills `where` with the mean color of a part of the picture.
static void fill_like(CGContextRef to, CGRect where, CGImageRef image, CGRect part, CGColorSpaceRef space) {
  uint8_t one[4] = { 0 };
  CGImageRef edge = CGImageCreateWithImageInRect(image, part);
  CGContextRef dot = CGBitmapContextCreate(one, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
  if (edge && dot) {
    CGContextSetInterpolationQuality(dot, kCGInterpolationHigh);
    CGContextDrawImage(dot, CGRectMake(0, 0, 1, 1), edge);
  }
  if (dot) CGContextRelease(dot);
  if (edge) CGImageRelease(edge);
  CGContextSetRGBFillColor(to, one[0] / 255.0, one[1] / 255.0, one[2] / 255.0, 1);
  CGContextFillRect(to, where);
}
// A picture of any shape in the shape of a cover. One that doesn't fit stays whole, and the room beside it goes on in the
// colors of its edges.
static CGImageRef make_cover(NSString *path) CF_RETURNS_RETAINED;
static CGImageRef make_cover(NSString *path) {
  CGImageSourceRef from = CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path], NULL);
  if (!from) return NULL;
  NSDictionary *how = @{ (id)kCGImageSourceCreateThumbnailFromImageAlways : @YES, (id)kCGImageSourceCreateThumbnailWithTransform : @YES,
                         (id)kCGImageSourceShouldCacheImmediately : @YES, (id)kCGImageSourceThumbnailMaxPixelSize : @(COVER_HIGH * 3 / 2) };
  CGImageRef image = CGImageSourceCreateThumbnailAtIndex(from, 0, (__bridge CFDictionaryRef)how);
  CFRelease(from);
  if (!image) return NULL;
  CGFloat w = CGImageGetWidth(image), h = CGImageGetHeight(image);
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef to = CGBitmapContextCreate(NULL, COVER_WIDE, COVER_HIGH, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host);
  CGImageRef done = NULL;
  if (to && w > 0 && h > 0) {
    CGFloat fill = MAX(COVER_WIDE / w, COVER_HIGH / h), fit = MIN(COVER_WIDE / w, COVER_HIGH / h);
    CGRect all = CGRectMake((COVER_WIDE - w * fill) / 2, (COVER_HIGH - h * fill) / 2, w * fill, h * fill);
    CGContextSetInterpolationQuality(to, kCGInterpolationHigh);
    if (fill / fit < 1.25) CGContextDrawImage(to, all, image);
    else {
      // The picture's own rows are counted from its top, the cover's from its bottom.
      if (w * COVER_HIGH > h * COVER_WIDE) {
        CGFloat strip = MAX(1, floor(h / 40));
        fill_like(to, CGRectMake(0, COVER_HIGH / 2, COVER_WIDE, COVER_HIGH / 2), image, CGRectMake(0, 0, w, strip), space);
        fill_like(to, CGRectMake(0, 0, COVER_WIDE, COVER_HIGH / 2), image, CGRectMake(0, h - strip, w, strip), space);
      } else {
        CGFloat strip = MAX(1, floor(w / 40));
        fill_like(to, CGRectMake(0, 0, COVER_WIDE / 2, COVER_HIGH), image, CGRectMake(0, 0, strip, h), space);
        fill_like(to, CGRectMake(COVER_WIDE / 2, 0, COVER_WIDE / 2, COVER_HIGH), image, CGRectMake(w - strip, 0, strip, h), space);
      }
      CGContextDrawImage(to, CGRectMake((COVER_WIDE - w * fit) / 2, (COVER_HIGH - h * fit) / 2, w * fit, h * fit), image);
    }
    done = CGBitmapContextCreateImage(to);
  }
  if (to) CGContextRelease(to);
  CGColorSpaceRelease(space);
  CGImageRelease(image);
  return done;
}

// Keeps a picture that somebody chose, from a file or from what was dragged. PNG, and not larger than it is ever shown.
static BOOL keep_cover(NSURL *file, NSData *data, NSString *to) {
  CGImageSourceRef from = file ? CGImageSourceCreateWithURL((__bridge CFURLRef)file, NULL) : CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
  if (!from) return NO;
  NSDictionary *how = @{ (id)kCGImageSourceCreateThumbnailFromImageAlways : @YES, (id)kCGImageSourceCreateThumbnailWithTransform : @YES, (id)kCGImageSourceThumbnailMaxPixelSize : @1200 };
  CGImageRef image = CGImageSourceCreateThumbnailAtIndex(from, 0, (__bridge CFDictionaryRef)how);
  CFRelease(from);
  if (!image) return NO;
  NSMutableData *out = [NSMutableData data];
  CGImageDestinationRef png = CGImageDestinationCreateWithData((__bridge CFMutableDataRef)out, (__bridge CFStringRef)UTTypePNG.identifier, 1, NULL);
  BOOL good = NO;
  if (png) {
    CGImageDestinationAddImage(png, image, NULL);
    good = CGImageDestinationFinalize(png);
    CFRelease(png);
  }
  CGImageRelease(image);
  [NSFileManager.defaultManager createDirectoryAtPath:to.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
  return good && [out writeToFile:to atomically:YES];
}

// ---- A tile

@class LibraryTile;
@protocol LibraryTileKeeper
- (void)pressed:(LibraryTile *)tile;
- (void)choose:(LibraryTile *)tile;
- (NSMenu *)menuFor:(LibraryTile *)tile;
@end

@interface LibraryTile : NSView
@property (nonatomic) LibraryGame *game;
@property (nonatomic) BOOL chosen, over, down, aimed;   // chosen by keys, under the mouse, pressed, about to get a picture
@property (weak) id<LibraryTileKeeper> keeper;
@end
@implementation LibraryTile {
  id image;
  NSTrackingArea *area;
}
- (instancetype)initWithFrame:(NSRect)r {
  if ((self = [super initWithFrame:r])) { self.wantsLayer = YES; self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawOnSetNeedsDisplay; }
  return self;
}
- (BOOL)isFlipped { return YES; }
- (NSRect)coverRect { NSRect b = self.bounds; return NSMakeRect(RING, RING, b.size.width - 2 * RING, b.size.height - 2 * RING - NAME); }

- (void)setGame:(LibraryGame *)game {
  _game = game;
  self.toolTip = game.gone ? [NSString stringWithFormat:@"Not found: %@", game.path.stringByAbbreviatingWithTildeInPath] : game.title;
  image = nil;
  [self loadCover];
  self.needsDisplay = YES;
}
- (void)loadCover {
  NSString *path = self.game.cover;
  if (!path.length) return;
  image = [covers objectForKey:path];
  if (image) return;
  making++;
  __weak LibraryTile *me = self;
  [makers addOperationWithBlock:^{
    @autoreleasepool {
      id made = CFBridgingRelease(make_cover(path));
      if (made) [covers setObject:made forKey:path cost:COVER_WIDE * COVER_HIGH * 4];
      dispatch_async(dispatch_get_main_queue(), ^{
        making--;
        if (made) [me got:made for:path];
      });
    }
  }];
}
- (void)got:(id)made for:(NSString *)path {
  // The tile may show another game by now.
  if (![self.game.cover isEqual:path]) return;
  image = made;
  if (!calm()) { CATransition *t = [CATransition animation]; t.duration = 0.15; [self.layer addAnimation:t forKey:@"cover"]; }
  self.needsDisplay = YES;
}

// While a game runs, nobody looks at this.
- (void)forget { _game = nil; image = nil; self.layer.contents = nil; }

- (void)setChosen:(BOOL)x { if (_chosen != x) { _chosen = x; self.needsDisplay = YES; } }
- (void)setAimed:(BOOL)x { if (_aimed != x) { _aimed = x; self.needsDisplay = YES; } }
- (void)setOver:(BOOL)x { if (_over != x) { _over = x; self.needsDisplay = YES; [self settle]; } }
- (void)setDown:(BOOL)x { if (_down != x) { _down = x; self.needsDisplay = YES; [self settle]; } }
// A little larger under the mouse, a little smaller while pressed.
- (void)settle {
  if (calm()) return;
  CGFloat s = self.down ? 0.98 : self.over && !self.game.gone ? 1.025 : 1;
  NSRect c = self.coverRect;
  CGFloat x = NSMidX(c), y = NSMidY(c);
  if (!self.layer.geometryFlipped) y = self.bounds.size.height - y;
  CATransform3D to = CATransform3DConcat(CATransform3DConcat(CATransform3DMakeTranslation(-x, -y, 0), CATransform3DMakeScale(s, s, 1)), CATransform3DMakeTranslation(x, y, 0));
  CABasicAnimation *a = [CABasicAnimation animationWithKeyPath:@"transform"];
  a.fromValue = [NSValue valueWithCATransform3D:(self.layer.presentationLayer ?: self.layer).transform];
  a.toValue = [NSValue valueWithCATransform3D:to];
  a.duration = 0.14;
  a.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
  [self.layer addAnimation:a forKey:@"settle"];
  self.layer.transform = to;
}

// A calm color of its own for each name, the same every time.
- (void)drawMadeUpCover:(NSRect)c {
  // The name stands on the tile here, and not below it as well.
  uint32_t h = 2166136261u;
  for (const char *p = self.game.title.UTF8String; p && *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
  CGFloat hue = (h >> 8) % 360 / 360.0;
  NSColor *top = [NSColor colorWithHue:hue saturation:0.34 brightness:0.62 alpha:1], *low = [NSColor colorWithHue:fmod(hue + 0.06, 1) saturation:0.46 brightness:0.36 alpha:1];
  [[[NSGradient alloc] initWithStartingColor:top endingColor:low] drawInRect:c angle:90];
  NSMutableParagraphStyle *lines = [NSMutableParagraphStyle new];
  lines.lineBreakMode = NSLineBreakByWordWrapping;
  lines.hyphenationFactor = 0;
  // Below it is when a picture is on its way, and when the tile is too pale to read it.
  if (self.game.gone || self.game.cover.length) return;
  NSString *title = self.game.title;
  NSRect room = NSInsetRect(c, 14, 14);
  // The longest word has to fit on a line.
  CGFloat size = 20, whole = [title sizeWithAttributes:@{ NSFontAttributeName : [NSFont systemFontOfSize:20 weight:NSFontWeightSemibold] }].width;
  // Rather a little smaller than a single word on a second line.
  if (whole > room.size.width && whole * 0.8 <= room.size.width) size = floor(20 * room.size.width / whole);
  NSDictionary *look;
  for (;; size -= 1) {
    look = @{ NSFontAttributeName : [NSFont systemFontOfSize:size weight:NSFontWeightSemibold], NSForegroundColorAttributeName : [NSColor colorWithWhite:1 alpha:0.94], NSParagraphStyleAttributeName : lines };
    CGFloat widest = 0;
    for (NSString *word in [title componentsSeparatedByString:@" "]) widest = MAX(widest, [word sizeWithAttributes:look].width);
    if (size <= 12 || (widest <= room.size.width && [title boundingRectWithSize:NSMakeSize(room.size.width, 1e4) options:NSStringDrawingUsesLineFragmentOrigin attributes:look context:nil].size.height <= room.size.height * 0.7)) break;
  }
  NSStringDrawingOptions how = NSStringDrawingUsesLineFragmentOrigin | NSStringDrawingTruncatesLastVisibleLine;
  CGFloat high = MIN(room.size.height, ceil([title boundingRectWithSize:NSMakeSize(room.size.width, room.size.height) options:how attributes:look context:nil].size.height));
  [title drawWithRect:NSMakeRect(room.origin.x, NSMaxY(room) - high, room.size.width, high) options:how attributes:look context:nil];
}
- (void)drawRect:(NSRect)dirty {
  LibraryGame *g = self.game;
  if (!g) return;
  CGContextRef to = NSGraphicsContext.currentContext.CGContext;
  NSRect c = self.coverRect;
  NSBezierPath *shape = [NSBezierPath bezierPathWithRoundedRect:c xRadius:8 yRadius:8];
  CGContextSaveGState(to);
  if (g.gone) CGContextSetAlpha(to, 0.35);
  CGContextBeginTransparencyLayer(to, NULL);
  [NSGraphicsContext saveGraphicsState];
  NSShadow *shadow = [NSShadow new];
  shadow.shadowColor = [NSColor colorWithWhite:0 alpha:self.over && !self.down ? 0.38 : 0.25];
  shadow.shadowBlurRadius = 5;
  shadow.shadowOffset = NSMakeSize(0, 0);
  [shadow set];
  [NSColor.darkGrayColor setFill];
  [shape fill];
  [NSGraphicsContext restoreGraphicsState];
  [NSGraphicsContext saveGraphicsState];
  [shape addClip];
  if (image) {
    CGContextSetInterpolationQuality(to, kCGInterpolationHigh);
    CGContextTranslateCTM(to, c.origin.x, NSMaxY(c));
    CGContextScaleCTM(to, 1, -1);
    CGContextDrawImage(to, CGRectMake(0, 0, c.size.width, c.size.height), (__bridge CGImageRef)image);
  } else [self drawMadeUpCover:c];
  [NSGraphicsContext restoreGraphicsState];
  if (self.down) { [[NSColor colorWithWhite:0 alpha:0.18] setFill]; [shape fill]; }
  // A fine edge, so that a dark picture doesn't run into a dark window.
  [[NSColor colorWithWhite:1 alpha:0.14] setStroke];
  [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(c, 0.5, 0.5) xRadius:7.5 yRadius:7.5] stroke];
  CGContextEndTransparencyLayer(to);
  CGContextRestoreGState(to);
  if (self.chosen || self.aimed) {
    BOOL here = hushed || self.aimed || (self.window.isKeyWindow && self.window.firstResponder == (NSResponder *)self.keeperView);
    [here ? NSColor.controlAccentColor : NSColor.unemphasizedSelectedContentBackgroundColor setStroke];
    NSBezierPath *ring = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(c, -4, -4) xRadius:11.5 yRadius:11.5];
    ring.lineWidth = 3;
    [ring stroke];
  }
  if (!g.cover.length && !g.gone) return;
  NSMutableParagraphStyle *line = [NSMutableParagraphStyle new];
  line.lineBreakMode = NSLineBreakByWordWrapping;
  [g.title drawWithRect:NSMakeRect(c.origin.x + 1, NSMaxY(c) + 9, c.size.width - 2, NAME - 9)
                options:NSStringDrawingUsesLineFragmentOrigin | NSStringDrawingTruncatesLastVisibleLine
             attributes:@{ NSFontAttributeName : [NSFont systemFontOfSize:13], NSForegroundColorAttributeName : g.gone ? NSColor.secondaryLabelColor : NSColor.labelColor, NSParagraphStyleAttributeName : line }
                context:nil];
}
- (NSView *)keeperView { NSView *v = self.superview; while (v && ![v isKindOfClass:NSCollectionView.class]) v = v.superview; return v; }

- (void)updateTrackingAreas {
  [super updateTrackingAreas];
  if (area) [self removeTrackingArea:area];
  area = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect owner:self userInfo:nil];
  [self addTrackingArea:area];
  // Scrolling moves tiles away from under a mouse that rests.
  if (self.over && !NSPointInRect([self convertPoint:self.window.mouseLocationOutsideOfEventStream fromView:nil], self.bounds)) self.over = NO;
}
- (void)mouseEntered:(NSEvent *)e { self.over = YES; }
- (void)mouseExited:(NSEvent *)e { self.over = NO; }
- (void)mouseDown:(NSEvent *)e {
  // With Control it is the other button.
  if (e.modifierFlags & NSEventModifierFlagControl) { [self rightMouseDown:e]; return; }
  [self.keeper choose:self];
  self.down = YES;
}
- (void)mouseDragged:(NSEvent *)e { self.down = NSPointInRect([self convertPoint:e.locationInWindow fromView:nil], self.bounds); }
- (void)mouseUp:(NSEvent *)e { if (self.down) { self.down = NO; [self.keeper pressed:self]; } }
- (NSMenu *)menuForEvent:(NSEvent *)e { [self.keeper choose:self]; return [self.keeper menuFor:self]; }

- (BOOL)isAccessibilityElement { return YES; }
- (NSAccessibilityRole)accessibilityRole { return NSAccessibilityButtonRole; }
- (NSString *)accessibilityLabel { return self.game.gone ? [self.game.title stringByAppendingString:@", not found"] : self.game.title; }
- (BOOL)isAccessibilitySelected { return self.chosen; }
- (BOOL)accessibilityPerformPress { [self.keeper choose:self]; [self.keeper pressed:self]; return YES; }
- (BOOL)accessibilityPerformShowMenu {
  [self.keeper choose:self];
  NSRect c = self.coverRect;
  [[self.keeper menuFor:self] popUpMenuPositioningItem:nil atLocation:NSMakePoint(NSMidX(c), NSMidY(c)) inView:self];
  return YES;
}
@end

@interface LibraryItem : NSCollectionViewItem @end
@implementation LibraryItem
- (void)loadView { self.view = [[LibraryTile alloc] initWithFrame:NSMakeRect(0, 0, 170, 270)]; }
- (void)setSelected:(BOOL)x { [super setSelected:x]; ((LibraryTile *)self.view).chosen = x; }
- (void)prepareForReuse { [super prepareForReuse]; LibraryTile *t = (LibraryTile *)self.view; [t forget]; t.over = t.down = t.aimed = NO; }
@end

// ---- The grid and what lies around it

@protocol LibraryKeys
- (void)moveBy:(NSInteger)x rows:(NSInteger)y;
- (void)startChosen;
@end
@interface LibraryGrid : NSCollectionView @property (weak) id<LibraryKeys> keys; @end
@implementation LibraryGrid
- (void)keyDown:(NSEvent *)e {
  switch (e.keyCode) {
    case 123: [self.keys moveBy:-1 rows:0]; break;
    case 124: [self.keys moveBy:1 rows:0]; break;
    case 125: [self.keys moveBy:0 rows:1]; break;
    case 126: [self.keys moveBy:0 rows:-1]; break;
    case 115: [self.keys moveBy:NSIntegerMin rows:0]; break;   // Home, End
    case 119: [self.keys moveBy:NSIntegerMax rows:0]; break;
    case 36: case 76: case 49: if (!e.isARepeat) [self.keys startChosen]; break;   // Return, Enter, Space
    default: [super keyDown:e];
  }
}
- (void)redraw { for (NSCollectionViewItem *i in self.visibleItems) i.view.needsDisplay = YES; }
- (BOOL)becomeFirstResponder { BOOL x = [super becomeFirstResponder]; dispatch_async(dispatch_get_main_queue(), ^{ [self redraw]; }); return x; }
- (BOOL)resignFirstResponder { BOOL x = [super resignFirstResponder]; dispatch_async(dispatch_get_main_queue(), ^{ [self redraw]; }); return x; }
@end

// The edge that lights up while something is held over the window.
@interface LibraryEdge : NSView @end
@implementation LibraryEdge
- (NSView *)hitTest:(NSPoint)p { return nil; }
- (void)drawRect:(NSRect)r {
  NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 7, 7) xRadius:9 yRadius:9];
  p.lineWidth = 3;
  [[NSColor.controlAccentColor colorWithAlphaComponent:0.08] setFill];
  [p fill];
  [NSColor.controlAccentColor setStroke];
  [p stroke];
}
@end

@protocol LibraryDrops
- (NSDragOperation)held:(id<NSDraggingInfo>)what;
- (void)letGo;
- (BOOL)dropped:(id<NSDraggingInfo>)what;
@end
@interface LibraryRoot : NSView @property (weak) id<LibraryDrops> drops; @end
@implementation LibraryRoot
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)i { return [self.drops held:i]; }
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)i { return [self.drops held:i]; }
- (void)draggingExited:(id<NSDraggingInfo>)i { [self.drops letGo]; }
- (void)draggingEnded:(id<NSDraggingInfo>)i { [self.drops letGo]; }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)i { return [self.drops dropped:i]; }
@end

static NSArray<UTType *> *disc_types(void) {
  NSMutableArray *types = [NSMutableArray array];
  for (NSString *x in @[ @"iso", @"chd", @"cso", @"bin", @"cue", @"img" ]) { UTType *t = [UTType typeWithFilenameExtension:x]; if (t) [types addObject:t]; }
  return types;
}

// ---- The window

static NSToolbarItemIdentifier const ADD = @"add", FIND = @"find";
@interface LibraryHost : NSObject <NSApplicationDelegate, NSWindowDelegate, NSToolbarDelegate, NSCollectionViewDelegate, NSSearchFieldDelegate, NSMenuItemValidation, LibraryTileKeeper, LibraryKeys, LibraryDrops>
@property NSWindow *window;
@end
@implementation LibraryHost {
  LibraryRoot *root;
  LibraryGrid *grid;
  LibraryEdge *edge;
  NSView *nothing;
  NSTextField *none;
  NSSearchToolbarItem *find;
  NSCollectionViewDiffableDataSource<NSNumber *, NSNumber *> *source;
  NSArray<LibraryGame *> *games;
  NSMutableDictionary<NSNumber *, LibraryGame *> *byNumber;
  NSArray<NSNumber *> *shown;
  uint64_t chosen, playing;
  NSInteger columns;
  NSTask *game;
  BOOL leaving, aside, listed;
  int32_t look;
  NSSize wanted;
  LibraryTile *aimed;
  uint32_t held;
  NSTimer *repeat;
}
- (instancetype)initWithLook:(int32_t)l size:(NSSize)s {
  if ((self = [super init])) { look = l; wanted = s; columns = 1; games = @[]; shown = @[]; byNumber = [NSMutableDictionary dictionary]; }
  return self;
}

- (void)applicationDidFinishLaunching:(NSNotification *)n {
  NSRect size = NSMakeRect(0, 0, wanted.width > 0 ? wanted.width : 920, wanted.height > 0 ? wanted.height : 640);
  self.window = [[NSWindow alloc] initWithContentRect:size styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
  self.window.releasedWhenClosed = NO;
  self.window.title = @"bcsx2";
  self.window.delegate = self;
  self.window.restorable = NO;
  self.window.tabbingMode = NSWindowTabbingModeDisallowed;
  self.window.contentMinSize = NSMakeSize(420, 340);
  self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
  if (look) self.window.appearance = [NSAppearance appearanceNamed:look == 2 ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];

  root = [[LibraryRoot alloc] initWithFrame:size];
  root.drops = self;
  [root registerForDraggedTypes:@[ NSPasteboardTypeFileURL, NSPasteboardTypePNG, NSPasteboardTypeTIFF ]];
  grid = [[LibraryGrid alloc] initWithFrame:size];
  grid.keys = self;
  grid.delegate = self;
  grid.selectable = YES;
  grid.allowsEmptySelection = YES;
  grid.backgroundColors = @[ NSColor.clearColor ];
  grid.accessibilityLabel = @"Games";
  __weak LibraryHost *me = self;
  grid.collectionViewLayout = [[NSCollectionViewCompositionalLayout alloc] initWithSectionProvider:^NSCollectionLayoutSection *(NSInteger s, id<NSCollectionLayoutEnvironment> around) { return [me sectionFor:around.container.effectiveContentSize.width]; }];
  // After the layout: with a new one, the grid forgets what was registered.
  [grid registerClass:LibraryItem.class forItemWithIdentifier:@"game"];
  source = [[NSCollectionViewDiffableDataSource alloc] initWithCollectionView:grid itemProvider:^NSCollectionViewItem *(NSCollectionView *v, NSIndexPath *at, NSNumber *number) {
    LibraryItem *item = [v makeItemWithIdentifier:@"game" forIndexPath:at];
    LibraryTile *tile = (LibraryTile *)item.view;
    tile.keeper = me;
    tile.game = [me gameFor:number];
    return item;
  }];
  NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:size];
  scroll.documentView = grid;
  scroll.hasVerticalScroller = YES;
  scroll.drawsBackground = NO;
  scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  [root addSubview:scroll];
  [self buildNothing];
  edge = [[LibraryEdge alloc] initWithFrame:size];
  edge.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  edge.hidden = YES;
  [root addSubview:edge];
  self.window.contentView = root;

  NSToolbar *bar = [[NSToolbar alloc] initWithIdentifier:@"library"];
  bar.delegate = self;
  bar.displayMode = NSToolbarDisplayModeIconOnly;
  bar.allowsUserCustomization = NO;
  self.window.toolbar = bar;
  self.window.toolbarStyle = NSWindowToolbarStyleUnified;
  [self.window setContentSize:size.size];
  [self.window center];
  self.window.initialFirstResponder = grid;

  if (listed) [self arrange:@[]];

  if (hushed) {
    // Drawn, but never seen: no focus, nothing in the Dock, and see-through.
    self.window.alphaValue = 0;
    self.window.ignoresMouseEvents = YES;
    [self.window orderBack:nil];
    if (trial) [self listenToControllers];
    return;
  }
  [self.window setFrameAutosaveName:@"library"];
  [self listenToControllers];
  [self.window makeKeyAndOrderFront:nil];
  [self.window makeFirstResponder:grid];
  [NSApp activateIgnoringOtherApps:YES];
}

- (NSCollectionLayoutSection *)sectionFor:(CGFloat)width {
  // A window that is just being built can be asked without any width, and a layout must not have negative sizes.
  CGFloat side = 22, gap = 14, room = MAX(width - 2 * side, LEAST);
  columns = MAX(1, (NSInteger)floor((room + gap) / (LEAST + 2 * RING + gap)));
  CGFloat tile = floor((room - gap * (columns - 1)) / columns), tall = round((tile - 2 * RING) * 1.4) + 2 * RING + NAME;
  NSCollectionLayoutItem *item = [NSCollectionLayoutItem itemWithLayoutSize:[NSCollectionLayoutSize sizeWithWidthDimension:[NSCollectionLayoutDimension absoluteDimension:tile] heightDimension:[NSCollectionLayoutDimension absoluteDimension:tall]]];
  NSCollectionLayoutGroup *row = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:[NSCollectionLayoutSize sizeWithWidthDimension:[NSCollectionLayoutDimension fractionalWidthDimension:1] heightDimension:[NSCollectionLayoutDimension absoluteDimension:tall]] subitem:item count:columns];
  row.interItemSpacing = [NSCollectionLayoutSpacing fixedSpacing:gap];
  NSCollectionLayoutSection *all = [NSCollectionLayoutSection sectionWithGroup:row];
  all.interGroupSpacing = 10;
  all.contentInsets = NSDirectionalEdgeInsetsMake(16, side, 20, side);
  return all;
}

- (void)buildNothing {
  NSImageView *disc = [NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:@"opticaldisc" accessibilityDescription:nil]];
  disc.symbolConfiguration = [NSImageSymbolConfiguration configurationWithPointSize:56 weight:NSFontWeightThin];
  disc.contentTintColor = NSColor.secondaryLabelColor;
  NSTextField *words = [NSTextField labelWithString:@"Drop a game here"];
  words.font = [NSFont systemFontOfSize:20 weight:NSFontWeightMedium];
  NSButton *add = [NSButton buttonWithTitle:@"Choose…" target:self action:@selector(add:)];
  add.controlSize = NSControlSizeLarge;
  NSStackView *all = [NSStackView stackViewWithViews:@[ disc, words, add ]];
  all.orientation = NSUserInterfaceLayoutOrientationVertical;
  all.spacing = 14;
  [all setCustomSpacing:18 afterView:words];
  none = [NSTextField labelWithString:@"No games with that name"];
  none.font = [NSFont systemFontOfSize:15];
  none.textColor = NSColor.secondaryLabelColor;
  for (NSView *v in @[ all, none ]) {
    v.translatesAutoresizingMaskIntoConstraints = NO;
    v.hidden = YES;
    [root addSubview:v];
    [NSLayoutConstraint activateConstraints:@[ [v.centerXAnchor constraintEqualToAnchor:root.centerXAnchor], [v.centerYAnchor constraintEqualToAnchor:root.centerYAnchor constant:-8] ]];
  }
  nothing = all;
}

// ---- What is in the window

- (LibraryGame *)gameFor:(NSNumber *)n { return byNumber[n]; }
- (void)rows:(NSString *)text choose:(uint64_t)number {
  NSMutableArray *all = [NSMutableArray array], *changed = [NSMutableArray array];
  NSMutableDictionary *now = [NSMutableDictionary dictionary];
  for (NSString *row in text.length ? [text componentsSeparatedByString:@"\x1e"] : @[]) {
    NSArray<NSString *> *p = [row componentsSeparatedByString:@"\x1f"];
    if (p.count != 6) continue;
    LibraryGame *g = [LibraryGame new];
    g.number = strtoull(p[0].UTF8String, NULL, 10);
    g.title = p[1]; g.path = p[2]; g.cover = p[3]; g.own = p[4]; g.gone = [p[5] isEqual:@"1"];
    LibraryGame *before = byNumber[@(g.number)];
    if (before && ![before sameAs:g]) [changed addObject:@(g.number)];
    now[@(g.number)] = g;
    [all addObject:g];
  }
  games = all;
  byNumber = now;
  if (number && now[@(number)]) {
    chosen = number;
    // Something that was just put in has to be seen, whatever was looked for.
    if (find.searchField.stringValue.length) find.searchField.stringValue = @"";
  }
  [self arrange:changed];
  listed = YES;
}
- (void)arrange:(NSArray<NSNumber *> *)changed {
  // The rows were faster than the window, or a game runs. Both ask for them later.
  if (!source || aside) return;
  NSString *want = [find.searchField.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
  NSMutableArray<NSNumber *> *list = [NSMutableArray array];
  for (LibraryGame *g in games) if (!want.length || [g.title localizedStandardContainsString:want]) [list addObject:@(g.number)];
  NSDiffableDataSourceSnapshot<NSNumber *, NSNumber *> *next = [NSDiffableDataSourceSnapshot new];
  [next appendSectionsWithIdentifiers:@[ @0 ]];
  [next appendItemsWithIdentifiers:list];
  NSMutableArray *again = [NSMutableArray array];
  for (NSNumber *n in changed) if ([list containsObject:n] && [shown containsObject:n]) [again addObject:n];
  if (again.count) [next reloadItemsWithIdentifiers:again];
  shown = list;
  [source applySnapshot:next animatingDifferences:listed && !calm() && self.window.visible];
  on_window(^{ [self ring:NO]; });
  if (![list containsObject:@(chosen)]) chosen = list.firstObject.unsignedLongLongValue;
  [self ring:NO];
  nothing.hidden = games.count > 0;
  none.hidden = games.count == 0 || list.count > 0;
  [self settleSearch];
}
// A search field only where there is something to search in.
- (void)settleSearch {
  NSToolbar *bar = self.window.toolbar;
  NSUInteger at = [bar.items indexOfObjectPassingTest:^BOOL(NSToolbarItem *i, NSUInteger k, BOOL *stop) { return [i.itemIdentifier isEqual:FIND]; }];
  BOOL want = games.count >= SEARCH_FROM || find.searchField.stringValue.length;
  if (want && at == NSNotFound) [bar insertItemWithItemIdentifier:FIND atIndex:bar.items.count];
  if (!want && at != NSNotFound) { [bar removeItemAtIndex:(NSInteger)at]; find = nil; }
}
// Puts the ring around the chosen game, and brings it into sight if wanted.
- (void)ring:(BOOL)see {
  NSUInteger i = [shown indexOfObject:@(chosen)];
  if (i == NSNotFound) { grid.selectionIndexPaths = [NSSet set]; return; }
  // The grid may not have the newest list yet. It is asked again when it does.
  if (grid.numberOfSections < 1 || (NSInteger)i >= [grid numberOfItemsInSection:0]) return;
  NSIndexPath *at = [NSIndexPath indexPathForItem:(NSInteger)i inSection:0];
  grid.selectionIndexPaths = [NSSet setWithObject:at];
  if (!see) return;
  NSCollectionViewLayoutAttributes *place = [grid.collectionViewLayout layoutAttributesForItemAtIndexPath:at];
  if (!place) return;
  [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) {
    c.duration = calm() ? 0 : 0.16;
    c.allowsImplicitAnimation = !calm();
    [self->grid scrollRectToVisible:NSInsetRect(place.frame, 0, -16)];
  }];
}
- (void)collectionView:(NSCollectionView *)v didSelectItemsAtIndexPaths:(NSSet<NSIndexPath *> *)at { NSInteger i = at.anyObject.item; if (i < (NSInteger)shown.count) chosen = shown[i].unsignedLongLongValue; }
// A click beside the tiles leaves the choice as it is.
- (NSSet<NSIndexPath *> *)collectionView:(NSCollectionView *)v shouldDeselectItemsAtIndexPaths:(NSSet<NSIndexPath *> *)at { return [NSSet set]; }
- (void)moveBy:(NSInteger)x rows:(NSInteger)y {
  NSInteger count = (NSInteger)shown.count, i = (NSInteger)[shown indexOfObject:@(chosen)];
  if (!count) return;
  if (i == NSNotFound) i = 0;
  if (x == NSIntegerMin) i = 0; else if (x == NSIntegerMax) i = count - 1; else {
    NSInteger to = i + x + y * columns;
    // Down from the last full row goes to the last game, although nothing is right below.
    if (y > 0 && to >= count && i / columns < (count - 1) / columns) to = count - 1;
    if (to < 0 || to >= count) return;
    i = to;
  }
  chosen = shown[i].unsignedLongLongValue;
  [self ring:YES];
  NSAccessibilityPostNotification(grid, NSAccessibilitySelectedChildrenChangedNotification);
}
- (void)choose:(LibraryTile *)tile { chosen = tile.game.number; [self ring:NO]; [self.window makeFirstResponder:grid]; }

// ---- Starting a game, and coming back

- (void)pressed:(LibraryTile *)tile { [self start:tile.game]; }
- (void)startChosen { [self start:byNumber[@(chosen)]]; }
- (void)start:(LibraryGame *)g { if (g && !playing && !self.window.attachedSheet) say(@[ @"start", @(g.number).stringValue ]); }
- (void)play:(uint64_t)number path:(NSString *)path title:(NSString *)title {
  if (playing || leaving) return;
  NSTask *t = [NSTask new];
  t.executableURL = NSBundle.mainBundle.executableURL;
  t.arguments = @[ @"--window", @"--from-library", @"--support", support, @"--title", title, @"--disc", path ];
  t.terminationHandler = ^(NSTask *ended) {
    int how = ended.terminationReason == NSTaskTerminationReasonExit ? ended.terminationStatus : -1;
    // Not on the main queue: that one stands still when quitting began on it and waits for this.
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{ [self ended:how title:title]; });
    CFRunLoopWakeUp(CFRunLoopGetMain());
  };
  if (trial) t.arguments = [t.arguments arrayByAddingObjectsFromArray:@[ @"--background", @"--mute", @"--seconds", trial == 2 ? @"60" : @"6" ]];
  left = CACurrentMediaTime();
  NSError *why = nil;
  playing = number;
  chosen = number;
  if (![t launchAndReturnError:&why]) { playing = 0; [self tell:[NSString stringWithFormat:@"“%@” can’t be started", title] more:why.localizedDescription ?: @""]; return; }
  game = t;
  if (trial == 2) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ [NSApp terminate:nil]; });
  // The library stays until the game's window is there, so that something is on the screen all the time.
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ if (self->game == t) [self stepAside:nil]; });
}
- (void)someAppLaunched:(NSNotification *)n {
  NSRunningApplication *app = n.userInfo[NSWorkspaceApplicationKey];
  if (game && app.processIdentifier == game.processIdentifier) [self stepAside:app];
}
- (void)stepAside:(NSRunningApplication *)app {
  if (aside || !playing) return;
  aside = YES;
  if (app) { [NSApp yieldActivationToApplication:app]; [app activateFromApplication:NSRunningApplication.currentApplication options:0]; }
  [self.window orderOut:nil];
  // One icon in the Dock is enough, and that is the game's.
  if (!hushed) [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
  [self.window makeFirstResponder:grid];
  // The covers are made again afterwards. The memory is better used by the game.
  double before = memory();
  for (NSCollectionViewItem *i in grid.visibleItems) [(LibraryTile *)i.view forget];
  NSDiffableDataSourceSnapshot<NSNumber *, NSNumber *> *empty = [NSDiffableDataSourceSnapshot new];
  [source applySnapshot:empty animatingDifferences:NO];
  shown = @[];
  [covers removeAllObjects];
  dispatch_async(dispatch_get_main_queue(), ^{
    malloc_zone_pressure_relief(NULL, 0);
    if (trial) { printf("the library takes %.0f MB beside the game, %.0f before\n", memory(), before); fflush(stdout); }
  });
}
- (void)ended:(int)how title:(NSString *)title {
  game = nil;
  playing = 0;
  if (trial) { printf("the game ended with %d after %.1f s, the library was %s\n", how, CACurrentMediaTime() - left, leaving ? "about to quit" : aside ? "aside" : "still there"); fflush(stdout); }
  if (leaving) { [NSApp replyToApplicationShouldTerminate:YES]; return; }
  if (how == QUIT) { [NSApp terminate:nil]; return; }
  if (aside) {
    aside = NO;
    [self arrange:@[]];
    if (hushed) [self.window orderBack:nil];
    else {
      [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
      [self.window makeKeyAndOrderFront:nil];
      [NSApp activateIgnoringOtherApps:YES];
    }
  }
  [self ring:YES];
  say(@[ @"look" ]);
  if (how == 1) [self tell:[NSString stringWithFormat:@"“%@” can’t be started", title] more:@"Its disc image is damaged or of a kind that bcsx2 can’t read."];
  else if (how != WAY_BACK) [self tell:[NSString stringWithFormat:@"“%@” ended unexpectedly", title] more:@"What was saved on the memory card is still there."];
  if (trial) { printf("the library is %s, first now: %s\n", self.window.visible ? "back" : "NOT THERE", games.firstObject.title.UTF8String); fflush(stdout); [NSApp terminate:nil]; }
}
- (void)tryIt { if (games.count) [self start:games.firstObject]; else [NSApp terminate:nil]; }

- (void)gone:(uint64_t)number {
  LibraryGame *g = byNumber[@(number)];
  if (!g || hushed) return;
  NSAlert *a = [NSAlert new];
  a.messageText = [NSString stringWithFormat:@"“%@” isn’t where it was", g.title];
  a.informativeText = g.path.stringByDeletingLastPathComponent.stringByAbbreviatingWithTildeInPath;
  [a addButtonWithTitle:@"Locate…"];
  [a addButtonWithTitle:@"Cancel"];
  [a beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) { if (r == NSAlertFirstButtonReturn) dispatch_async(dispatch_get_main_queue(), ^{ [self locateGame:g]; }); }];
}
- (void)tell:(NSString *)text more:(NSString *)more {
  if (hushed) { fprintf(stderr, "bcsx2: %s. %s\n", text.UTF8String, more.UTF8String); return; }
  NSAlert *a = [NSAlert new];
  a.messageText = text;
  a.informativeText = more;
  [a beginSheetModalForWindow:self.window completionHandler:nil];
}

// ---- The menus

- (NSMenu *)menuFor:(LibraryTile *)tile {
  LibraryGame *g = tile.game;
  NSMenu *m = [NSMenu new];
  void (^put)(NSString *, SEL) = ^(NSString *name, SEL what) { NSMenuItem *i = [m addItemWithTitle:name action:what keyEquivalent:@""]; i.target = self; i.representedObject = g; };
  if (g.gone) put(@"Locate…", @selector(locate:)); else put(@"Play", @selector(playItem:));
  [m addItem:NSMenuItem.separatorItem];
  put(@"Rename…", @selector(rename:));
  put(@"Choose Cover…", @selector(cover:));
  if ([g.cover isEqual:g.own]) put(@"Remove Cover", @selector(uncover:));
  if (!g.gone) put(@"Show in Finder", @selector(reveal:));
  [m addItem:NSMenuItem.separatorItem];
  put(@"Remove from Library", @selector(removeGame:));
  return m;
}
- (void)playItem:(NSMenuItem *)i { [self start:i.representedObject]; }
- (void)locate:(NSMenuItem *)i { [self locateGame:i.representedObject]; }
- (void)locateGame:(LibraryGame *)g {
  NSOpenPanel *p = [NSOpenPanel openPanel];
  p.allowedContentTypes = disc_types();
  p.message = [NSString stringWithFormat:@"Where is “%@”?", g.title];
  p.prompt = @"Choose";
  [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) { if (r == NSModalResponseOK && p.URL) say(@[ @"locate", @(g.number).stringValue, p.URL.path ]); }];
}
- (void)rename:(NSMenuItem *)i {
  LibraryGame *g = i.representedObject;
  NSAlert *a = [NSAlert new];
  a.messageText = @"Rename";
  NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 230, 24)];
  field.stringValue = g.title;
  field.accessibilityLabel = @"Name";
  a.accessoryView = field;
  [a addButtonWithTitle:@"Rename"];
  [a addButtonWithTitle:@"Cancel"];
  a.window.initialFirstResponder = field;
  [a beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) { if (r == NSAlertFirstButtonReturn) say(@[ @"rename", @(g.number).stringValue, field.stringValue ]); }];
}
- (void)cover:(NSMenuItem *)i {
  LibraryGame *g = i.representedObject;
  NSOpenPanel *p = [NSOpenPanel openPanel];
  p.allowedContentTypes = @[ UTTypeImage ];
  [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) { if (r == NSModalResponseOK && p.URL) [self give:g file:p.URL data:nil]; }];
}
- (void)uncover:(NSMenuItem *)i { LibraryGame *g = i.representedObject; [covers removeObjectForKey:g.own]; say(@[ @"uncover", @(g.number).stringValue ]); }
- (void)reveal:(NSMenuItem *)i { [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:((LibraryGame *)i.representedObject).path] ]]; }
- (void)removeGame:(NSMenuItem *)i { say(@[ @"remove", @(((LibraryGame *)i.representedObject).number).stringValue ]); }
- (void)add:(id)sender {
  if (self.window.attachedSheet || playing) return;
  NSOpenPanel *p = [NSOpenPanel openPanel];
  p.canChooseDirectories = YES;
  p.allowsMultipleSelection = YES;
  p.allowedContentTypes = disc_types();
  p.prompt = @"Add";
  p.message = @"Choose disc images, or a folder with some.";
  [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse r) { if (r == NSModalResponseOK) [self take:p.URLs then:@"add"]; }];
}
- (void)take:(NSArray<NSURL *> *)files then:(NSString *)what {
  for (NSURL *u in files) if (u.isFileURL) say(@[ @"path", u.path ]);
  say(@[ what ]);
}
- (void)find:(id)sender { if (find) [find beginSearchInteraction]; }
- (BOOL)validateMenuItem:(NSMenuItem *)i { return i.action == @selector(find:) ? find != nil : YES; }

// A picture for a game. It is read and written on the side.
- (void)give:(LibraryGame *)g file:(NSURL *)file data:(NSData *)data {
  [makers addOperationWithBlock:^{
    BOOL good = keep_cover(file, data, g.own);
    dispatch_async(dispatch_get_main_queue(), ^{
      if (!good) { [self tell:@"This picture can’t be used" more:@""]; return; }
      [covers removeObjectForKey:g.own];
      say(@[ @"look" ]);
      // When it had one already, its row stays the same, and only the picture is new.
      if ([g.cover isEqual:g.own]) for (NSCollectionViewItem *i in self->grid.visibleItems) { LibraryTile *t = (LibraryTile *)i.view; if (t.game.number == g.number) t.game = t.game; }
    });
  }];
}

// ---- The search field

- (NSArray<NSToolbarItemIdentifier> *)toolbarAllowedItemIdentifiers:(NSToolbar *)t { return @[ NSToolbarFlexibleSpaceItemIdentifier, ADD, FIND ]; }
- (NSArray<NSToolbarItemIdentifier> *)toolbarDefaultItemIdentifiers:(NSToolbar *)t { return @[ NSToolbarFlexibleSpaceItemIdentifier, ADD ]; }
- (NSToolbarItem *)toolbar:(NSToolbar *)t itemForItemIdentifier:(NSToolbarItemIdentifier)x willBeInsertedIntoToolbar:(BOOL)now {
  if ([x isEqual:FIND]) {
    find = [[NSSearchToolbarItem alloc] initWithItemIdentifier:FIND];
    find.searchField.delegate = self;
    find.preferredWidthForSearchField = 180;
    return find;
  }
  NSToolbarItem *i = [[NSToolbarItem alloc] initWithItemIdentifier:x];
  i.image = [NSImage imageWithSystemSymbolName:@"plus" accessibilityDescription:@"Add Games"];
  i.label = i.toolTip = @"Add Games";
  i.bordered = YES;
  i.target = self;
  i.action = @selector(add:);
  return i;
}
- (void)controlTextDidChange:(NSNotification *)n { if (n.object == find.searchField) [self arrange:@[]]; }
- (BOOL)control:(NSControl *)c textView:(NSTextView *)v doCommandBySelector:(SEL)what {
  if (c != find.searchField || (what != @selector(moveDown:) && what != @selector(insertNewline:)) || !shown.count) return NO;
  chosen = shown.firstObject.unsignedLongLongValue;
  [self.window makeFirstResponder:grid];
  [self ring:YES];
  return YES;
}

// ---- Things that are dropped

static NSArray<NSURL *> *files_of(id<NSDraggingInfo> what) { return [what.draggingPasteboard readObjectsForClasses:@[ NSURL.class ] options:@{ NSPasteboardURLReadingFileURLsOnlyKey : @YES }]; }
static BOOL is_picture(id<NSDraggingInfo> what) {
  NSArray<NSURL *> *files = files_of(what);
  if (files.count == 0) return [what.draggingPasteboard availableTypeFromArray:@[ NSPasteboardTypePNG, NSPasteboardTypeTIFF ]] != nil;
  return files.count == 1 && [[UTType typeWithFilenameExtension:files[0].pathExtension] conformsToType:UTTypeImage];
}
- (LibraryTile *)tileUnder:(id<NSDraggingInfo>)what {
  NSIndexPath *at = [grid indexPathForItemAtPoint:[grid convertPoint:what.draggingLocation fromView:nil]];
  return at ? (LibraryTile *)[grid itemAtIndexPath:at].view : nil;
}
- (NSDragOperation)held:(id<NSDraggingInfo>)what {
  if (playing || self.window.attachedSheet) return NSDragOperationNone;
  BOOL pic = is_picture(what);
  LibraryTile *t = pic ? [self tileUnder:what] : nil;
  if (t != aimed) { aimed.aimed = NO; aimed = t; t.aimed = YES; }
  edge.hidden = pic;
  return pic && !t ? NSDragOperationNone : NSDragOperationCopy;
}
- (void)letGo { aimed.aimed = NO; aimed = nil; edge.hidden = YES; }
- (BOOL)dropped:(id<NSDraggingInfo>)what {
  LibraryTile *t = aimed;
  BOOL pic = is_picture(what);
  NSArray<NSURL *> *files = files_of(what);
  [self letGo];
  if (!pic) { if (files.count) [self take:files then:@"add"]; return files.count > 0; }
  if (!t) return NO;
  NSPasteboard *b = what.draggingPasteboard;
  [self give:t.game file:files.firstObject data:files.count ? nil : [b dataForType:NSPasteboardTypePNG] ?: [b dataForType:NSPasteboardTypeTIFF]];
  return YES;
}

// ---- Controllers. Nothing is asked again and again: they say when something changes, and only a held direction repeats.

- (void)listenToControllers {
  NSNotificationCenter *c = NSNotificationCenter.defaultCenter;
  [c addObserver:self selector:@selector(controllerCame:) name:GCControllerDidConnectNotification object:nil];
  [c addObserver:self selector:@selector(controllerWent:) name:GCControllerDidDisconnectNotification object:nil];
  for (GCController *x in GCController.controllers) [self listenTo:x];
  [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(someAppLaunched:) name:NSWorkspaceDidLaunchApplicationNotification object:nil];
}
- (void)controllerCame:(NSNotification *)n { [self listenTo:n.object]; }
- (void)controllerWent:(NSNotification *)n { [self holds:0]; }
- (void)listenTo:(GCController *)x {
  __weak LibraryHost *me = self;
  x.extendedGamepad.valueChangedHandler = ^(GCExtendedGamepad *g, GCControllerElement *e) {
    float h = g.leftThumbstick.xAxis.value, v = g.leftThumbstick.yAxis.value;
    uint32_t now = 0;
    if (g.dpad.left.isPressed || (h < -0.6f && fabsf(h) > fabsf(v))) now = 1;
    else if (g.dpad.right.isPressed || (h > 0.6f && fabsf(h) > fabsf(v))) now = 2;
    else if (g.dpad.up.isPressed || v > 0.6f) now = 3;
    else if (g.dpad.down.isPressed || v < -0.6f) now = 4;
    if (g.buttonA.isPressed) now |= 16;
    [me holds:now];
  };
}
- (void)holds:(uint32_t)now {
  uint32_t before = held;
  held = now;
  if ((now & 15) != (before & 15)) { [repeat invalidate]; repeat = nil; }
  if (playing || !self.window.isKeyWindow || self.window.attachedSheet) return;
  if ((now & 16) && !(before & 16)) [self startChosen];
  if (!(now & 15) || (now & 15) == (before & 15)) return;
  [self step];
  repeat = [NSTimer scheduledTimerWithTimeInterval:0.4 repeats:NO block:^(NSTimer *t) { self->repeat = [NSTimer scheduledTimerWithTimeInterval:0.11 repeats:YES block:^(NSTimer *u) { [self step]; }]; }];
}
- (void)step {
  if (playing || !self.window.isKeyWindow) { [repeat invalidate]; repeat = nil; return; }
  uint32_t d = held & 15;
  [self moveBy:d == 1 ? -1 : d == 2 ? 1 : 0 rows:d == 3 ? -1 : d == 4 ? 1 : 0];
}

// ---- The program

- (void)windowDidBecomeKey:(NSNotification *)n { [grid redraw]; }
- (void)windowDidResignKey:(NSNotification *)n { [grid redraw]; }
- (BOOL)windowShouldClose:(NSWindow *)w { [NSApp terminate:nil]; return NO; }
- (void)applicationDidBecomeActive:(NSNotification *)n { if (listed && !playing) say(@[ @"look" ]); }
- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)a { return YES; }
- (void)application:(NSApplication *)a openURLs:(NSArray<NSURL *> *)files { if (!leaving) [self take:files then:playing || files.count > 1 ? @"add" : @"open"]; }
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a {
  if (!game) return NSTerminateNow;
  // The game ends as it should first, so that its memory card is whole.
  leaving = YES;
  NSRunningApplication *app = [NSRunningApplication runningApplicationWithProcessIdentifier:game.processIdentifier];
  if (![app terminate]) [game terminate];
  return NSTerminateLater;
}
- (void)applicationWillTerminate:(NSNotification *)n {
  // What was said last is still written down.
  @synchronized(said) { over = true; }
  dispatch_semaphore_signal(something);
  dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
}

// ---- A picture of the window, for tests. It is never on the screen.

- (void)takePicture { [self takePictureAfter:0]; }
- (void)takePictureAfter:(int)turns {
  // Covers come one after the other. When none is on its way for a while, all are there.
  if (making > 0) turns = 0;
  if (turns < 10) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{ [self takePictureAfter:turns + 1]; }); return; }
  double took = CACurrentMediaTime() - began - 0.2, own = memory();
  NSView *all = root.superview;
  [all layoutSubtreeIfNeeded];
  NSBitmapImageRep *to = [all bitmapImageRepForCachingDisplayInRect:all.bounds];
  [all.effectiveAppearance performAsCurrentDrawingAppearance:^{
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:to];
    [NSColor.windowBackgroundColor setFill];
    NSRectFill(all.bounds);
    NSGraphicsContext.currentContext = nil;
  }];
  [all cacheDisplayInRect:all.bounds toBitmapImageRep:to];
  BOOL good = [[to representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:picture atomically:YES];
  // And what it costs when nobody does anything.
  struct rusage a;
  getrusage(RUSAGE_SELF, &a);
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
    struct rusage b;
    getrusage(RUSAGE_SELF, &b);
    double busy = (b.ru_utime.tv_sec - a.ru_utime.tv_sec + b.ru_stime.tv_sec - a.ru_stime.tv_sec) * 1e3 + (b.ru_utime.tv_usec - a.ru_utime.tv_usec + b.ru_stime.tv_usec - a.ru_stime.tv_usec) / 1e3;
    printf("%s: %lu games, %lu tiles in sight, %s, all there after %.0f ms, %.1f ms of work in 2 s of rest, %.0f MB of its own, %ld MB at most with what is shared%s\n", picture.lastPathComponent.UTF8String, (unsigned long)self->games.count, (unsigned long)self->grid.visibleItems.count, self->nothing.hidden ? "not called empty" : "called empty", took * 1e3, busy, own, b.ru_maxrss >> 20, good ? "" : ", NOT WRITTEN");
    fflush(stdout);
    [NSApp terminate:nil];
  });
}
@end

static LibraryHost *host;
static NSMenu *menu_in(NSMenu *bar, NSString *title) {
  NSMenu *m = [[NSMenu alloc] initWithTitle:title];
  [bar addItemWithTitle:title action:nil keyEquivalent:@""].submenu = m;
  return m;
}
static void build_menus(void) {
  NSMenu *bar = [NSMenu new], *m = menu_in(bar, @"bcsx2");
  [m addItemWithTitle:@"About bcsx2" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
  [m addItem:NSMenuItem.separatorItem];
  [m addItemWithTitle:@"Hide bcsx2" action:@selector(hide:) keyEquivalent:@"h"];
  [m addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"].keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
  [m addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];
  [m addItem:NSMenuItem.separatorItem];
  [m addItemWithTitle:@"Quit bcsx2" action:@selector(terminate:) keyEquivalent:@"q"];
  m = menu_in(bar, @"File");
  [m addItemWithTitle:@"Add Games…" action:@selector(add:) keyEquivalent:@"o"].target = host;
  [m addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
  m = menu_in(bar, @"Edit");
  [m addItemWithTitle:@"Undo" action:NSSelectorFromString(@"undo:") keyEquivalent:@"z"];
  [m addItemWithTitle:@"Redo" action:NSSelectorFromString(@"redo:") keyEquivalent:@"Z"];
  [m addItem:NSMenuItem.separatorItem];
  [m addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
  [m addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
  [m addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
  [m addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
  [m addItem:NSMenuItem.separatorItem];
  [m addItemWithTitle:@"Find" action:@selector(find:) keyEquivalent:@"f"].target = host;
  m = menu_in(bar, @"Window");
  [m addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
  [m addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];
  [m addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"].keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagControl;
  NSApp.mainMenu = bar;
  NSApp.windowsMenu = m;
}

// ---- What library.blood calls. `run` belongs to the first thread, the rest to its own.

__attribute__((constructor)) static void prepare(void) {
  // The other thread may be first.
  said = [NSMutableArray array];
  something = dispatch_semaphore_create(0);
  finished = dispatch_semaphore_create(0);
}
static NSString *text_of(const uint8_t *text, uint64_t len) { return [[NSString alloc] initWithBytes:text length:len encoding:NSUTF8StringEncoding] ?: @""; }

// For a test: what went wrong, in words.
static void say_why(NSException *x) {
  fprintf(stderr, "EXCEPTION %s: %s\n%s\n", x.name.UTF8String, x.reason.UTF8String, [x.callStackSymbols componentsJoinedByString:@"\n"].UTF8String);
  _exit(3);
}
// What is thrown while AppKit lays out or draws never gets that far: it catches it and stops the program without a word.
static void say_why_instead(id me, SEL what, NSException *x) { say_why(x); }
static void name_exceptions(void) {
  NSSetUncaughtExceptionHandler(say_why);
  Method m = class_getClassMethod(NSApplication.class, NSSelectorFromString(@"_crashOnException:"));
  if (m) method_setImplementation(m, (IMP)say_why_instead);
}

int32_t bcsx2_library_disc_inside(void) { @autoreleasepool { return [NSBundle.mainBundle pathForResource:@"start" ofType:@"iso"] != nil; } }

void bcsx2_library_run(const char *folder, const char *png, int32_t look, int32_t width, int32_t height, int32_t tried) {
  @autoreleasepool {
    began = CACurrentMediaTime();
    support = [NSString stringWithUTF8String:folder];
    if (png[0]) picture = [NSURL fileURLWithPath:[NSString stringWithUTF8String:png]].path;
    trial = tried;
    hushed = picture || trial;
    if (hushed) name_exceptions();
    covers = [NSCache new];
    covers.totalCostLimit = 32 << 20;
    makers = [NSOperationQueue new];
    makers.maxConcurrentOperationCount = 3;
    makers.qualityOfService = NSQualityOfServiceUserInitiated;
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:hushed ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular];
    host = [[LibraryHost alloc] initWithLook:look size:NSMakeSize(width, height)];
    build_menus();
    NSApp.delegate = host;
    // Ends the program by itself, after `applicationWillTerminate`.
    [NSApp run];
  }
}
uint64_t bcsx2_library_next(uint8_t *to, uint64_t most) {
  for (;;) {
    dispatch_semaphore_wait(something, DISPATCH_TIME_FOREVER);
    @autoreleasepool {
      NSData *d = nil;
      @synchronized(said) {
        if (said.count) { d = [said[0] dataUsingEncoding:NSUTF8StringEncoding]; [said removeObjectAtIndex:0]; }
        else if (over) return 0;
      }
      if (!d.length || d.length > most) continue;
      memcpy(to, d.bytes, d.length);
      return d.length;
    }
  }
}
void bcsx2_library_done(void) { dispatch_semaphore_signal(finished); }
void bcsx2_library_show(const uint8_t *rows, uint64_t len, uint64_t choose) { @autoreleasepool { NSString *t = text_of(rows, len); on_window(^{ [host rows:t choose:choose]; }); } }
void bcsx2_library_tell(const uint8_t *text, uint64_t len) {
  @autoreleasepool { NSArray<NSString *> *p = [text_of(text, len) componentsSeparatedByString:@"\x1f"]; on_window(^{ [host tell:p[0] more:p.count > 1 ? p[1] : @""]; }); }
}
void bcsx2_library_busy(int32_t on) { on_window(^{ host.window.subtitle = on ? @"Adding…" : @""; }); }
void bcsx2_library_play(uint64_t number, const uint8_t *text, uint64_t len) {
  @autoreleasepool { NSArray<NSString *> *p = [text_of(text, len) componentsSeparatedByString:@"\x1f"]; if (p.count == 2) on_window(^{ [host play:number path:p[0] title:p[1]]; }); }
}
void bcsx2_library_gone(uint64_t number) { on_window(^{ [host gone:number]; }); }
void bcsx2_library_settled(void) { on_window(^{ if (picture) [host takePicture]; else if (trial) [host tryIt]; }); }
