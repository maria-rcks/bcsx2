// Stand-ins for what only src/app/library.m uses of Apple's headers, on top of apple.h. Written from Apple's documentation.
#pragma once
#include "apple.h"
#include <math.h>
#include <stdlib.h>
#include <sys/resource.h>

typedef struct { uint32_t lo; int32_t hi; } wide;   // an old one of Carbon's, which comes with AppKit
typedef double CFTimeInterval; typedef NSRect CGRect; typedef double NSTimeInterval; typedef CGPoint NSPointOnly;
#define NSIntegerMax INTPTR_MAX
#define NSIntegerMin INTPTR_MIN
enum : NSInteger { NSNotFound = INTPTR_MAX };
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#define NSEC_PER_SEC 1000000000ull
#define NSEC_PER_MSEC 1000000ull
#define CF_RETURNS_RETAINED __attribute__((cf_returns_retained))
extern const NSRect NSZeroRect;
NSRect NSInsetRect(NSRect, CGFloat, CGFloat); CGRect CGRectMake(CGFloat, CGFloat, CGFloat, CGFloat); NSSize NSMakeSize(CGFloat, CGFloat); NSPoint NSMakePoint(CGFloat, CGFloat);
CGFloat NSMidX(NSRect); CGFloat NSMidY(NSRect); CGFloat NSMaxY(NSRect); BOOL NSPointInRect(NSPoint, NSRect); void NSRectFill(NSRect); SEL NSSelectorFromString(NSString *);

// ---- Foundation
@class NSData, NSDictionary, NSEvent, NSView, NSIndexPath, NSSet<T>;
@protocol NSCopying @end
@interface NSNumber : NSObject <NSCopying> @property (readonly) unsigned long long unsignedLongLongValue; @property (readonly) NSString *stringValue;
+ (NSNumber *)numberWithInt:(int)x; + (NSNumber *)numberWithBool:(BOOL)x; + (NSNumber *)numberWithUnsignedLong:(unsigned long)x; + (NSNumber *)numberWithUnsignedLongLong:(unsigned long long)x; + (NSNumber *)numberWithLong:(long)x; @end
@interface NSDictionary<K, V> : NSObject + (instancetype)dictionaryWithObjects:(const id [])v forKeys:(const id [])k count:(NSUInteger)n; - (V)objectForKeyedSubscript:(K)k; @end
@interface NSMutableDictionary<K, V> : NSDictionary<K, V> + (instancetype)dictionary; - (void)setObject:(V)v forKeyedSubscript:(K)k; @end
@interface NSObject (More) @property (readonly) Class class; + (Class)class; - (BOOL)isEqual:(id)x; - (BOOL)isKindOfClass:(Class)c; @end
@protocol NSObjectMore <NSObject> - (BOOL)isEqual:(id)x; @end
@interface NSCharacterSet : NSObject @property (class, readonly) NSCharacterSet *whitespaceCharacterSet; @end
typedef enum : NSUInteger { NSUTF8StringEncoding = 4 } NSStringEncoding;
@interface NSString (More) <NSCopying>
@property (readonly) NSUInteger length; @property (readonly) const char *UTF8String; @property (readonly) NSString *stringByAbbreviatingWithTildeInPath, *stringByDeletingLastPathComponent, *pathExtension, *lastPathComponent;
- (instancetype)initWithBytes:(const void *)b length:(NSUInteger)n encoding:(NSStringEncoding)e; - (NSData *)dataUsingEncoding:(NSStringEncoding)e;
- (NSArray<NSString *> *)componentsSeparatedByString:(NSString *)s; - (NSString *)stringByAppendingString:(NSString *)s; - (NSString *)stringByTrimmingCharactersInSet:(NSCharacterSet *)s; - (BOOL)localizedStandardContainsString:(NSString *)s; @end
@interface NSArray<T> (More) @property (readonly) NSUInteger count; - (T)objectAtIndexedSubscript:(NSUInteger)i; - (NSString *)componentsJoinedByString:(NSString *)s; - (NSArray<T> *)arrayByAddingObjectsFromArray:(NSArray<T> *)a; - (BOOL)containsObject:(T)x; - (NSUInteger)indexOfObject:(T)x;
- (NSUInteger)indexOfObjectPassingTest:(BOOL (^)(T x, NSUInteger i, BOOL *stop))t; @end
@interface NSMutableArray<T> (More) - (void)removeObjectAtIndex:(NSUInteger)i; @end
@interface NSSet<T> : NSObject <NSFastEnumeration> + (instancetype)set; + (instancetype)setWithObject:(T)x; @property (readonly) T anyObject; @end
@interface NSData : NSObject @property (readonly) NSUInteger length; @property (readonly) const void *bytes; - (BOOL)writeToFile:(NSString *)p atomically:(BOOL)a; @end
@interface NSMutableData : NSData + (instancetype)data; @end
@interface NSError (More) @property (readonly) NSString *localizedDescription; @end
@interface NSURL (More) @property (getter=isFileURL, readonly) BOOL fileURL; @property (readonly) NSString *pathExtension; @end
@interface NSFileManager (More) - (BOOL)createDirectoryAtPath:(NSString *)p withIntermediateDirectories:(BOOL)i attributes:(NSDictionary *)a error:(NSError **)e; @end
@interface NSBundle (More) @property (readonly) NSURL *executableURL; @end
@interface NSException : NSObject @property (readonly) NSString *name, *reason; @property (readonly) NSArray<NSString *> *callStackSymbols; @end
typedef void NSUncaughtExceptionHandler(NSException *); void NSSetUncaughtExceptionHandler(NSUncaughtExceptionHandler *);
typedef void (*IMP)(void); typedef struct objc_method *Method; Method class_getClassMethod(Class, SEL); IMP method_setImplementation(Method, IMP);
typedef NSString *NSNotificationName;
@interface NSNotification (More) @property (readonly) id object; @property (readonly) NSDictionary *userInfo; @end
@interface NSNotificationCenter : NSObject @property (class, readonly) NSNotificationCenter *defaultCenter; - (void)addObserver:(id)o selector:(SEL)s name:(NSNotificationName)n object:(id)x; @end
@interface NSCache<K, V> : NSObject @property NSUInteger totalCostLimit; - (V)objectForKey:(K)k; - (void)setObject:(V)v forKey:(K)k cost:(NSUInteger)c; - (void)removeAllObjects; - (void)removeObjectForKey:(K)k; @end
typedef enum : NSInteger { NSQualityOfServiceUserInitiated = 0x19 } NSQualityOfService;
@interface NSOperationQueue : NSObject @property NSInteger maxConcurrentOperationCount; @property NSQualityOfService qualityOfService; - (void)addOperationWithBlock:(void (^)(void))b; @end
typedef enum : NSInteger { NSTaskTerminationReasonExit = 1, NSTaskTerminationReasonUncaughtSignal = 2 } NSTaskTerminationReason;
@interface NSTask : NSObject @property (copy) NSURL *executableURL; @property (copy) NSArray<NSString *> *arguments; @property (copy) void (^terminationHandler)(NSTask *); @property (readonly) int terminationStatus, processIdentifier; @property (readonly) NSTaskTerminationReason terminationReason;
- (BOOL)launchAndReturnError:(NSError **)e; - (void)terminate; @end
@interface NSTimer : NSObject + (NSTimer *)scheduledTimerWithTimeInterval:(NSTimeInterval)t repeats:(BOOL)r block:(void (^)(NSTimer *))b; - (void)invalidate; @end
@interface NSIndexPath : NSObject + (NSIndexPath *)indexPathForItem:(NSInteger)i inSection:(NSInteger)s; @property (readonly) NSInteger item; @end
@interface NSValue : NSObject @end
typedef struct { CGFloat top, leading, bottom, trailing; } NSDirectionalEdgeInsets; NSDirectionalEdgeInsets NSDirectionalEdgeInsetsMake(CGFloat, CGFloat, CGFloat, CGFloat);

typedef struct dispatch_semaphore *dispatch_semaphore_t; typedef uint64_t dispatch_time_t; enum { DISPATCH_TIME_NOW = 0 };
#define DISPATCH_TIME_FOREVER (~0ull)
dispatch_semaphore_t dispatch_semaphore_create(long); long dispatch_semaphore_signal(dispatch_semaphore_t); long dispatch_semaphore_wait(dispatch_semaphore_t, dispatch_time_t); dispatch_time_t dispatch_time(dispatch_time_t, int64_t);
void dispatch_after(dispatch_time_t, dispatch_queue_t, void (^)(void));

// ---- Pictures
#define REF(x) typedef struct __attribute__((objc_bridge(id))) x *x##Ref
REF(CGImage); REF(CGContext); REF(CGColorSpace); REF(CGImageSource); REF(CGImageDestination);
typedef const struct __attribute__((objc_bridge(NSString))) __CFString *CFStringRef; typedef const struct __attribute__((objc_bridge(NSURL))) __CFURL *CFURLRef; typedef const struct __attribute__((objc_bridge(NSDictionary))) __CFDictionary *CFDictionaryRef;
typedef const struct __attribute__((objc_bridge(NSData))) __CFData *CFDataRef; typedef struct __attribute__((objc_bridge_mutable(NSMutableData))) __CFData *CFMutableDataRef; typedef const void *CFTypeRef;
void CFRelease(CFTypeRef); static inline id CFBridgingRelease(CFTypeRef __attribute__((cf_consumed)) x) { return (__bridge_transfer id)x; }
typedef uint32_t CGBitmapInfo; enum { kCGImageAlphaPremultipliedLast = 1, kCGImageAlphaPremultipliedFirst = 2, kCGBitmapByteOrder32Host = 0x2000 }; typedef enum { kCGInterpolationHigh = 3 } CGInterpolationQuality;
CGColorSpaceRef CGColorSpaceCreateWithName(CFStringRef); void CGColorSpaceRelease(CGColorSpaceRef); extern const CFStringRef kCGColorSpaceSRGB;
CGContextRef CGBitmapContextCreate(void *, size_t, size_t, size_t, size_t, CGColorSpaceRef, uint32_t); CGImageRef CGBitmapContextCreateImage(CGContextRef) CF_RETURNS_RETAINED;
CGImageRef CGImageCreateWithImageInRect(CGImageRef, CGRect) CF_RETURNS_RETAINED; void CGContextRelease(CGContextRef); void CGImageRelease(CGImageRef); size_t CGImageGetWidth(CGImageRef); size_t CGImageGetHeight(CGImageRef);
void CGContextSetInterpolationQuality(CGContextRef, CGInterpolationQuality); void CGContextDrawImage(CGContextRef, CGRect, CGImageRef); void CGContextSetRGBFillColor(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat); void CGContextFillRect(CGContextRef, CGRect);
void CGContextSaveGState(CGContextRef); void CGContextRestoreGState(CGContextRef); void CGContextSetAlpha(CGContextRef, CGFloat); void CGContextBeginTransparencyLayer(CGContextRef, CFDictionaryRef); void CGContextEndTransparencyLayer(CGContextRef);
void CGContextTranslateCTM(CGContextRef, CGFloat, CGFloat); void CGContextScaleCTM(CGContextRef, CGFloat, CGFloat);
CGImageSourceRef CGImageSourceCreateWithURL(CFURLRef, CFDictionaryRef); CGImageSourceRef CGImageSourceCreateWithData(CFDataRef, CFDictionaryRef); CGImageRef CGImageSourceCreateThumbnailAtIndex(CGImageSourceRef, size_t, CFDictionaryRef) CF_RETURNS_RETAINED;
extern const CFStringRef kCGImageSourceCreateThumbnailFromImageAlways, kCGImageSourceCreateThumbnailWithTransform, kCGImageSourceShouldCacheImmediately, kCGImageSourceThumbnailMaxPixelSize;
CGImageDestinationRef CGImageDestinationCreateWithData(CFMutableDataRef, CFStringRef, size_t, CFDictionaryRef); void CGImageDestinationAddImage(CGImageDestinationRef, CGImageRef, CFDictionaryRef); bool CGImageDestinationFinalize(CGImageDestinationRef);
@interface UTType (More) @property (readonly) NSString *identifier; - (BOOL)conformsToType:(UTType *)t; @end
extern UTType *const UTTypePNG, *const UTTypeImage;

// ---- Layers
typedef struct { CGFloat m[16]; } CATransform3D; CATransform3D CATransform3DConcat(CATransform3D, CATransform3D); CATransform3D CATransform3DMakeTranslation(CGFloat, CGFloat, CGFloat); CATransform3D CATransform3DMakeScale(CGFloat, CGFloat, CGFloat); CFTimeInterval CACurrentMediaTime(void);
@interface NSValue (Layers) + (NSValue *)valueWithCATransform3D:(CATransform3D)t; @end
@interface CAMediaTimingFunction : NSObject + (instancetype)functionWithName:(NSString *)n; @end extern NSString *const kCAMediaTimingFunctionEaseOut;
@interface CAAnimation : NSObject @property CFTimeInterval duration; @property CAMediaTimingFunction *timingFunction; + (instancetype)animation; @end
@interface CATransition : CAAnimation @end
@interface CABasicAnimation : CAAnimation + (instancetype)animationWithKeyPath:(NSString *)k; @property id fromValue, toValue; @end
@interface CALayer (More) @property id contents; @property CATransform3D transform; @property (getter=isGeometryFlipped) BOOL geometryFlipped; - (instancetype)presentationLayer; - (void)addAnimation:(CAAnimation *)a forKey:(NSString *)k; @end

// ---- AppKit: drawing
typedef enum : NSInteger { NSLineBreakByWordWrapping = 0 } NSLineBreakMode; typedef enum : NSInteger { NSStringDrawingUsesLineFragmentOrigin = 1, NSStringDrawingTruncatesLastVisibleLine = 32 } NSStringDrawingOptions; typedef CGFloat NSFontWeight;
extern const NSFontWeight NSFontWeightSemibold, NSFontWeightMedium, NSFontWeightThin; extern NSString *const NSFontAttributeName, *const NSForegroundColorAttributeName, *const NSParagraphStyleAttributeName;
@interface NSParagraphStyle : NSObject @end
@interface NSMutableParagraphStyle : NSParagraphStyle @property NSLineBreakMode lineBreakMode; @property float hyphenationFactor; @end
@interface NSFont : NSObject + (NSFont *)systemFontOfSize:(CGFloat)s; + (NSFont *)systemFontOfSize:(CGFloat)s weight:(NSFontWeight)w; @end
@interface NSString (Drawing) - (NSSize)sizeWithAttributes:(NSDictionary *)a; - (NSRect)boundingRectWithSize:(NSSize)s options:(NSStringDrawingOptions)o attributes:(NSDictionary *)a context:(id)c; - (void)drawWithRect:(NSRect)r options:(NSStringDrawingOptions)o attributes:(NSDictionary *)a context:(id)c; @end
@interface NSColor (More) @property (class, readonly) NSColor *clearColor, *darkGrayColor, *labelColor, *secondaryLabelColor, *tertiaryLabelColor, *controlAccentColor, *unemphasizedSelectedContentBackgroundColor, *windowBackgroundColor;
+ (NSColor *)colorWithHue:(CGFloat)h saturation:(CGFloat)s brightness:(CGFloat)b alpha:(CGFloat)a; + (NSColor *)colorWithWhite:(CGFloat)w alpha:(CGFloat)a; - (NSColor *)colorWithAlphaComponent:(CGFloat)a; - (void)setFill; - (void)setStroke; @end
@interface NSGradient : NSObject - (instancetype)initWithStartingColor:(NSColor *)a endingColor:(NSColor *)b; - (void)drawInRect:(NSRect)r angle:(CGFloat)a; @end
@interface NSBezierPath : NSObject + (NSBezierPath *)bezierPathWithRoundedRect:(NSRect)r xRadius:(CGFloat)x yRadius:(CGFloat)y; @property CGFloat lineWidth; - (void)fill; - (void)stroke; - (void)addClip; @end
@interface NSShadow : NSObject @property NSColor *shadowColor; @property CGFloat shadowBlurRadius; @property NSSize shadowOffset; - (void)set; @end
@class NSBitmapImageRep;
@interface NSGraphicsContext : NSObject @property (class) NSGraphicsContext *currentContext; @property (readonly) CGContextRef CGContext; + (NSGraphicsContext *)graphicsContextWithBitmapImageRep:(NSBitmapImageRep *)r; + (void)saveGraphicsState; + (void)restoreGraphicsState; @end
typedef enum : NSUInteger { NSBitmapImageFileTypePNG = 4 } NSBitmapImageFileType; @interface NSBitmapImageRep : NSObject - (NSData *)representationUsingType:(NSBitmapImageFileType)t properties:(NSDictionary *)p; @end
@interface NSAppearance : NSObject + (NSAppearance *)appearanceNamed:(NSString *)n; - (void)performAsCurrentDrawingAppearance:(void (^)(void))b; @end extern NSString *const NSAppearanceNameAqua, *const NSAppearanceNameDarkAqua;
@interface NSImageSymbolConfiguration : NSObject + (instancetype)configurationWithPointSize:(CGFloat)s weight:(NSFontWeight)w; @end
@interface NSImage : NSObject + (instancetype)imageWithSystemSymbolName:(NSString *)n accessibilityDescription:(NSString *)d; @end
@interface NSAnimationContext : NSObject @property NSTimeInterval duration; @property BOOL allowsImplicitAnimation; + (void)runAnimationGroup:(void (^)(NSAnimationContext *))b; @end

// ---- AppKit: views
typedef enum : NSUInteger { NSTrackingMouseEnteredAndExited = 1, NSTrackingActiveInKeyWindow = 0x20, NSTrackingInVisibleRect = 0x200 } NSTrackingAreaOptions; @interface NSTrackingArea : NSObject - (instancetype)initWithRect:(NSRect)r options:(NSTrackingAreaOptions)o owner:(id)w userInfo:(NSDictionary *)i; @end
typedef enum : NSUInteger { NSEventModifierFlagControl = 1 << 18, NSEventModifierFlagOption = 1 << 19, NSEventModifierFlagCommand = 1 << 20 } NSEventModifierFlags;
@interface NSEvent (More) @property (readonly) NSEventModifierFlags modifierFlags; @property (readonly) NSPoint locationInWindow; @property (getter=isARepeat, readonly) BOOL ARepeat; @end
@interface NSResponder (More) - (void)mouseDown:(NSEvent *)e; - (void)rightMouseDown:(NSEvent *)e; - (void)mouseUp:(NSEvent *)e; - (void)mouseDragged:(NSEvent *)e; - (void)mouseEntered:(NSEvent *)e; - (void)mouseExited:(NSEvent *)e; - (BOOL)becomeFirstResponder; - (BOOL)resignFirstResponder;
- (void)moveDown:(id)s; - (void)insertNewline:(id)s; - (void)selectAll:(id)s; @end
typedef enum : NSInteger { NSViewLayerContentsRedrawOnSetNeedsDisplay = 1 } NSViewLayerContentsRedrawPolicy; typedef enum : NSUInteger { NSViewWidthSizable = 2, NSViewHeightSizable = 16 } NSAutoresizingMaskOptions; typedef NSString *NSAccessibilityRole;
extern const NSAccessibilityRole NSAccessibilityButtonRole; extern NSString *const NSAccessibilitySelectedChildrenChangedNotification; void NSAccessibilityPostNotification(id, NSString *); typedef NSString *NSPasteboardType; extern const NSPasteboardType NSPasteboardTypeFileURL, NSPasteboardTypePNG, NSPasteboardTypeTIFF;
@interface NSLayoutConstraint : NSObject + (void)activateConstraints:(NSArray<NSLayoutConstraint *> *)c; @end
@interface NSLayoutAnchor : NSObject - (NSLayoutConstraint *)constraintEqualToAnchor:(NSLayoutAnchor *)a; - (NSLayoutConstraint *)constraintEqualToAnchor:(NSLayoutAnchor *)a constant:(CGFloat)c; @end
@interface NSView (More) @property (readonly) NSView *superview; @property (readonly) CALayer *layer; @property NSViewLayerContentsRedrawPolicy layerContentsRedrawPolicy; @property BOOL needsDisplay; @property (copy) NSString *toolTip; @property (getter=isHidden) BOOL hidden; @property NSAutoresizingMaskOptions autoresizingMask;
@property (getter=isFlipped, readonly) BOOL flipped; @property BOOL translatesAutoresizingMaskIntoConstraints; @property (readonly) NSLayoutAnchor *centerXAnchor, *centerYAnchor; @property (readonly) NSAppearance *effectiveAppearance; @property (copy) NSString *accessibilityLabel;
- (void)drawRect:(NSRect)r; - (void)addSubview:(NSView *)v; - (NSView *)hitTest:(NSPoint)p; - (void)updateTrackingAreas; - (void)addTrackingArea:(NSTrackingArea *)a; - (void)removeTrackingArea:(NSTrackingArea *)a; - (NSPoint)convertPoint:(NSPoint)p fromView:(NSView *)v; - (NSMenu *)menuForEvent:(NSEvent *)e;
- (void)registerForDraggedTypes:(NSArray<NSPasteboardType> *)t; - (BOOL)scrollRectToVisible:(NSRect)r; - (void)layoutSubtreeIfNeeded; - (NSBitmapImageRep *)bitmapImageRepForCachingDisplayInRect:(NSRect)r; - (void)cacheDisplayInRect:(NSRect)r toBitmapImageRep:(NSBitmapImageRep *)b;
- (BOOL)isAccessibilityElement; - (NSAccessibilityRole)accessibilityRole; - (BOOL)isAccessibilitySelected; - (BOOL)accessibilityPerformPress; - (BOOL)accessibilityPerformShowMenu; @end
typedef enum : NSUInteger { NSControlSizeLarge = 3 } NSControlSize;
@interface NSControl : NSView @property (copy) NSString *stringValue; @property NSFont *font; @property NSControlSize controlSize; @end
@interface NSTextField : NSControl + (instancetype)labelWithString:(NSString *)s; @property (copy) NSColor *textColor; @end
@interface NSButton : NSControl + (instancetype)buttonWithTitle:(NSString *)t target:(id)x action:(SEL)a; @end
@interface NSImageView : NSControl + (instancetype)imageViewWithImage:(NSImage *)i; @property (copy) NSImageSymbolConfiguration *symbolConfiguration; @property (copy) NSColor *contentTintColor; @end
@interface NSTextView : NSView @end
@protocol NSSearchFieldDelegate <NSObject> @end
@interface NSSearchField : NSTextField @property (weak) id<NSSearchFieldDelegate> delegate; @end
typedef enum : NSInteger { NSUserInterfaceLayoutOrientationVertical = 1 } NSUserInterfaceLayoutOrientation;
@interface NSStackView : NSView + (instancetype)stackViewWithViews:(NSArray<NSView *> *)v; @property NSUserInterfaceLayoutOrientation orientation; @property CGFloat spacing; - (void)setCustomSpacing:(CGFloat)s afterView:(NSView *)v; @end
@interface NSScrollView : NSView @property NSView *documentView; @property BOOL hasVerticalScroller, drawsBackground; @end

typedef enum : NSUInteger { NSDragOperationNone = 0, NSDragOperationCopy = 1 } NSDragOperation; extern NSString *const NSPasteboardURLReadingFileURLsOnlyKey;
@interface NSPasteboard : NSObject - (NSArray *)readObjectsForClasses:(NSArray<Class> *)c options:(NSDictionary *)o; - (NSPasteboardType)availableTypeFromArray:(NSArray<NSPasteboardType> *)t; - (NSData *)dataForType:(NSPasteboardType)t; @end
@protocol NSDraggingInfo <NSObject> @property (readonly) NSPasteboard *draggingPasteboard; @property (readonly) NSPoint draggingLocation; @end

// ---- AppKit: the grid
@interface NSCollectionViewLayoutAttributes : NSObject @property NSRect frame; @end
@interface NSCollectionViewLayout : NSObject - (NSCollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)p; @end
@interface NSViewController : NSResponder @property NSView *view; - (void)loadView; @end
@interface NSCollectionViewItem : NSViewController @property (getter=isSelected) BOOL selected; - (void)prepareForReuse; @end
@protocol NSCollectionViewDelegate <NSObject> @end
@interface NSCollectionView : NSView @property (weak) id<NSCollectionViewDelegate> delegate; @property (getter=isSelectable) BOOL selectable; @property BOOL allowsEmptySelection; @property (copy) NSArray<NSColor *> *backgroundColors; @property NSCollectionViewLayout *collectionViewLayout; @property (copy) NSSet<NSIndexPath *> *selectionIndexPaths;
@property (readonly) NSInteger numberOfSections; - (NSInteger)numberOfItemsInSection:(NSInteger)s;
- (void)registerClass:(Class)c forItemWithIdentifier:(NSString *)i; - (__kindof NSCollectionViewItem *)makeItemWithIdentifier:(NSString *)i forIndexPath:(NSIndexPath *)p; - (NSArray<NSCollectionViewItem *> *)visibleItems; - (NSCollectionViewItem *)itemAtIndexPath:(NSIndexPath *)p; - (NSIndexPath *)indexPathForItemAtPoint:(NSPoint)p; @end
@interface NSDiffableDataSourceSnapshot<S, I> : NSObject - (void)appendSectionsWithIdentifiers:(NSArray *)s; - (void)appendItemsWithIdentifiers:(NSArray<I> *)i; - (void)reloadItemsWithIdentifiers:(NSArray<I> *)i; @end
@interface NSCollectionViewDiffableDataSource<S, I> : NSObject - (instancetype)initWithCollectionView:(NSCollectionView *)v itemProvider:(NSCollectionViewItem * (^)(NSCollectionView *, NSIndexPath *, I))p; - (void)applySnapshot:(NSDiffableDataSourceSnapshot<S, I> *)s animatingDifferences:(BOOL)a; @end
@interface NSCollectionLayoutDimension : NSObject + (instancetype)absoluteDimension:(CGFloat)d; + (instancetype)fractionalWidthDimension:(CGFloat)d; @end
@interface NSCollectionLayoutSize : NSObject + (instancetype)sizeWithWidthDimension:(NSCollectionLayoutDimension *)w heightDimension:(NSCollectionLayoutDimension *)h; @end
@interface NSCollectionLayoutItem : NSObject + (instancetype)itemWithLayoutSize:(NSCollectionLayoutSize *)s; @end
@interface NSCollectionLayoutSpacing : NSObject + (instancetype)fixedSpacing:(CGFloat)s; @end
@interface NSCollectionLayoutGroup : NSCollectionLayoutItem + (instancetype)horizontalGroupWithLayoutSize:(NSCollectionLayoutSize *)s subitem:(NSCollectionLayoutItem *)i count:(NSInteger)n; @property (copy) NSCollectionLayoutSpacing *interItemSpacing; @end
@interface NSCollectionLayoutSection : NSObject + (instancetype)sectionWithGroup:(NSCollectionLayoutGroup *)g; @property CGFloat interGroupSpacing; @property NSDirectionalEdgeInsets contentInsets; @end
@protocol NSCollectionLayoutContainer <NSObject> @property (readonly) NSSize effectiveContentSize; @end @protocol NSCollectionLayoutEnvironment <NSObject> @property (readonly) id<NSCollectionLayoutContainer> container; @end
@interface NSCollectionViewCompositionalLayout : NSCollectionViewLayout - (instancetype)initWithSectionProvider:(NSCollectionLayoutSection * (^)(NSInteger, id<NSCollectionLayoutEnvironment>))p; @end

// ---- AppKit: windows, menus, the program
typedef NSString *NSToolbarIdentifier, *NSToolbarItemIdentifier; extern const NSToolbarItemIdentifier NSToolbarFlexibleSpaceItemIdentifier; typedef enum : NSUInteger { NSToolbarDisplayModeIconOnly = 2 } NSToolbarDisplayMode; @protocol NSToolbarDelegate <NSObject> @end
@interface NSToolbarItem : NSObject - (instancetype)initWithItemIdentifier:(NSToolbarItemIdentifier)i; @property (readonly) NSToolbarItemIdentifier itemIdentifier; @property NSImage *image; @property (copy) NSString *label, *toolTip; @property (getter=isBordered) BOOL bordered; @property (weak) id target; @property SEL action; @end
@interface NSSearchToolbarItem : NSToolbarItem @property NSSearchField *searchField; @property CGFloat preferredWidthForSearchField; - (void)beginSearchInteraction; @end
@interface NSToolbar : NSObject - (instancetype)initWithIdentifier:(NSToolbarIdentifier)i; @property (weak) id<NSToolbarDelegate> delegate; @property NSToolbarDisplayMode displayMode; @property BOOL allowsUserCustomization; @property (readonly, copy) NSArray<NSToolbarItem *> *items;
- (void)insertItemWithItemIdentifier:(NSToolbarItemIdentifier)i atIndex:(NSInteger)n; - (void)removeItemAtIndex:(NSInteger)n; @end
typedef enum : NSInteger { NSWindowToolbarStyleUnified = 3 } NSWindowToolbarStyle; typedef enum : NSInteger { NSWindowTabbingModeDisallowed = 2 } NSWindowTabbingMode;
@interface NSWindow (More) @property (getter=isRestorable) BOOL restorable; @property NSWindowTabbingMode tabbingMode; @property NSSize contentMinSize; @property NSAppearance *appearance; @property NSToolbar *toolbar; @property NSWindowToolbarStyle toolbarStyle; @property (weak) NSView *initialFirstResponder; @property CGFloat alphaValue;
@property BOOL ignoresMouseEvents; @property (getter=isVisible, readonly) BOOL visible; @property (getter=isKeyWindow, readonly) BOOL keyWindow; @property (readonly) NSResponder *firstResponder; @property (readonly) NSWindow *attachedSheet; @property (readonly) NSPoint mouseLocationOutsideOfEventStream; @property (copy) NSString *subtitle;
- (void)setContentSize:(NSSize)s; - (BOOL)setFrameAutosaveName:(NSString *)n; - (void)performClose:(id)s; - (void)performMiniaturize:(id)s; - (void)performZoom:(id)s; - (void)toggleFullScreen:(id)s; @end
@interface NSMenuItem (More) @property id representedObject; @property NSEventModifierFlags keyEquivalentModifierMask; @end @protocol NSMenuItemValidation <NSObject> @end
@interface NSMenu (More) - (BOOL)popUpMenuPositioningItem:(NSMenuItem *)i atLocation:(NSPoint)p inView:(NSView *)v; @end
extern const NSModalResponse NSAlertFirstButtonReturn;
@interface NSAlert : NSObject @property (copy) NSString *messageText, *informativeText; @property NSView *accessoryView; @property (readonly) NSWindow *window; - (NSButton *)addButtonWithTitle:(NSString *)t; - (void)beginSheetModalForWindow:(NSWindow *)w completionHandler:(void (^)(NSModalResponse))h; @end
@interface NSOpenPanel (More) @property BOOL canChooseDirectories, allowsMultipleSelection; @property (copy) NSString *message, *prompt; @property (readonly) NSArray<NSURL *> *URLs; - (void)beginSheetModalForWindow:(NSWindow *)w completionHandler:(void (^)(NSModalResponse))h; @end
@interface NSRunningApplication : NSObject @property (class, readonly) NSRunningApplication *currentApplication; @property (readonly) int processIdentifier; + (instancetype)runningApplicationWithProcessIdentifier:(int)p; - (BOOL)activateFromApplication:(NSRunningApplication *)a options:(NSUInteger)o; - (BOOL)terminate; @end
extern NSString *const NSWorkspaceApplicationKey; extern const NSNotificationName NSWorkspaceDidLaunchApplicationNotification;
@interface NSWorkspace (More) @property (readonly) BOOL accessibilityDisplayShouldReduceMotion; @property (readonly) NSNotificationCenter *notificationCenter; - (void)activateFileViewerSelectingURLs:(NSArray<NSURL *> *)u; @end
enum : NSUInteger { NSTerminateNow = 1, NSTerminateLater = 2 };
@interface NSApplication (More) @property NSMenu *windowsMenu; - (void)yieldActivationToApplication:(NSRunningApplication *)a; - (void)replyToApplicationShouldTerminate:(BOOL)y; - (void)orderFrontStandardAboutPanel:(id)s; - (void)hide:(id)s; - (void)hideOtherApplications:(id)s; - (void)unhideAllApplications:(id)s; @end
@interface NSText : NSView - (void)cut:(id)s; - (void)copy:(id)s; - (void)paste:(id)s; @end

// ---- Controllers
@class GCControllerElement; extern const NSNotificationName GCControllerDidConnectNotification, GCControllerDidDisconnectNotification;
@interface GCExtendedGamepad (More) @property (copy) void (^valueChangedHandler)(GCExtendedGamepad *, GCControllerElement *); @end

// ---- Run loops and memory
typedef struct __CFRunLoop *CFRunLoopRef; extern const CFStringRef kCFRunLoopCommonModes; CFRunLoopRef CFRunLoopGetMain(void); void CFRunLoopWakeUp(CFRunLoopRef); void CFRunLoopPerformBlock(CFRunLoopRef, CFTypeRef, void (^)(void));
typedef struct { uint64_t phys_footprint; } task_vm_info_data_t; typedef int *task_info_t; enum { TASK_VM_INFO = 22, TASK_VM_INFO_COUNT = 93 }; int task_info(unsigned, unsigned, task_info_t, mach_msg_type_number_t *); unsigned mach_task_self(void);
size_t malloc_zone_pressure_relief(void *, size_t);
