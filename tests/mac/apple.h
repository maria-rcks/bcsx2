// Stand-ins for the parts of Apple's headers that src/app/mac.m uses, written from Apple's documentation.
// With them clang can check that file on Linux: its syntax, names that are there twice or not at all, and
// the types of arguments. They don't say how anything behaves, and only a Mac can link and run it.
// Whoever uses a new call in mac.m adds it here.
#pragma once
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef signed char BOOL; typedef long NSInteger; typedef unsigned long NSUInteger; typedef double CGFloat;
#define YES ((BOOL)1)
#define NO ((BOOL)0)
#define nil ((void *)0)
typedef struct { CGFloat x, y; } CGPoint, NSPoint; typedef struct { CGFloat width, height; } CGSize, NSSize; typedef struct { CGPoint origin; CGSize size; } NSRect;
extern const NSPoint NSZeroPoint; NSRect NSMakeRect(CGFloat, CGFloat, CGFloat, CGFloat); CGSize CGSizeMake(CGFloat, CGFloat);
#if !defined(__GLIBC__) || __GLIBC__ < 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38)
size_t strlcpy(char *, const char *, size_t);
#endif

@protocol NSObject @end
__attribute__((objc_root_class)) @interface NSObject <NSObject> + (instancetype)alloc; + (instancetype)new; - (instancetype)init; @end
@class NSURL, NSWindow, NSMenu;
@interface NSString : NSObject
@property (readonly) const char *fileSystemRepresentation;
+ (instancetype)stringWithUTF8String:(const char *)s;
+ (instancetype)stringWithFormat:(NSString *)format, ... __attribute__((format(__NSString__, 1, 2)));
@end
typedef struct { unsigned long state; id __unsafe_unretained *itemsPtr; unsigned long *mutationsPtr; unsigned long extra[5]; } NSFastEnumerationState;
@protocol NSFastEnumeration - (NSUInteger)countByEnumeratingWithState:(NSFastEnumerationState *)state objects:(id __unsafe_unretained [])buffer count:(NSUInteger)len; @end
@interface NSArray<T> : NSObject <NSFastEnumeration> + (instancetype)array; + (instancetype)arrayWithObjects:(const id [])objects count:(NSUInteger)n; @property (readonly) T firstObject; @end
@interface NSMutableArray<T> : NSArray<T> - (void)addObject:(T)x; @end
@interface NSError : NSObject @end
@interface NSURL : NSObject + (NSURL *)fileURLWithPath:(NSString *)path; @property (readonly) NSString *path; @end
@interface NSBundle : NSObject @property (class, readonly) NSBundle *mainBundle; - (NSString *)pathForResource:(NSString *)name ofType:(NSString *)type; @end
@interface NSFileManager : NSObject @property (class, readonly) NSFileManager *defaultManager; - (NSString *)stringWithFileSystemRepresentation:(const char *)s length:(NSUInteger)n; @end
typedef enum : uint64_t { NSActivityUserInitiated = 0x00FFFFFF, NSActivityLatencyCritical = 0xFF00000000 } NSActivityOptions;
@interface NSProcessInfo : NSObject @property (class, readonly) NSProcessInfo *processInfo; - (id<NSObject>)beginActivityWithOptions:(NSActivityOptions)o reason:(NSString *)why; - (void)endActivity:(id<NSObject>)x; @end
@interface NSNotification : NSObject @end

typedef struct dispatch_queue *dispatch_queue_t; typedef void *dispatch_queue_attr_t; typedef unsigned qos_class_t;
enum { QOS_CLASS_USER_INTERACTIVE = 0x21 }; int pthread_set_qos_class_self_np(qos_class_t, int);
#define DISPATCH_QUEUE_SERIAL ((dispatch_queue_attr_t)0)
dispatch_queue_t dispatch_get_main_queue(void); void dispatch_async(dispatch_queue_t, void (^)(void));
dispatch_queue_t dispatch_queue_create(const char *, dispatch_queue_attr_t); dispatch_queue_attr_t dispatch_queue_attr_make_with_qos_class(dispatch_queue_attr_t, qos_class_t, int);

// ---- Metal and its layer
typedef enum : NSUInteger { MTLPixelFormatRGBA8Unorm = 70, MTLPixelFormatBGRA8Unorm = 80 } MTLPixelFormat;
typedef enum : NSUInteger { MTLLoadActionClear = 2 } MTLLoadAction; typedef enum : NSUInteger { MTLStoreActionStore = 1 } MTLStoreAction;
typedef enum : NSUInteger { MTLPrimitiveTypeTriangleStrip = 4 } MTLPrimitiveType; typedef enum : NSUInteger { MTLResourceStorageModeShared = 0 } MTLResourceOptions;
typedef enum : NSUInteger { MTLStorageModeShared = 0 } MTLStorageMode; typedef enum : NSUInteger { MTLTextureUsageShaderRead = 1 } MTLTextureUsage;
typedef struct { NSUInteger o[3], s[3]; } MTLRegion; MTLRegion MTLRegionMake2D(NSUInteger, NSUInteger, NSUInteger, NSUInteger);
@interface MTLTextureDescriptor : NSObject @property MTLStorageMode storageMode; @property MTLTextureUsage usage;
+ (MTLTextureDescriptor *)texture2DDescriptorWithPixelFormat:(MTLPixelFormat)f width:(NSUInteger)w height:(NSUInteger)h mipmapped:(BOOL)m; @end
@protocol MTLTexture <NSObject> @property (readonly) NSUInteger width, height; - (void)replaceRegion:(MTLRegion)r mipmapLevel:(NSUInteger)l withBytes:(const void *)b bytesPerRow:(NSUInteger)n; @end
@protocol MTLBuffer <NSObject> - (void *)contents; - (id<MTLTexture>)newTextureWithDescriptor:(MTLTextureDescriptor *)d offset:(NSUInteger)o bytesPerRow:(NSUInteger)n; @end
@protocol MTLFunction <NSObject> @end
@protocol MTLLibrary <NSObject> - (id<MTLFunction>)newFunctionWithName:(NSString *)name; @end
@protocol MTLRenderPipelineState <NSObject> @end
@interface MTLColorTarget : NSObject @property MTLPixelFormat pixelFormat; @property id<MTLTexture> texture; @property MTLLoadAction loadAction; @property MTLStoreAction storeAction; @end
@interface MTLColorTargets : NSObject - (MTLColorTarget *)objectAtIndexedSubscript:(NSUInteger)i; @end
@interface MTLRenderPipelineDescriptor : NSObject @property id<MTLFunction> vertexFunction, fragmentFunction; @property (readonly) MTLColorTargets *colorAttachments; @end
@interface MTLRenderPassDescriptor : NSObject + (MTLRenderPassDescriptor *)renderPassDescriptor; @property (readonly) MTLColorTargets *colorAttachments; @end
@protocol MTLDrawable <NSObject> @end
@protocol MTLRenderCommandEncoder <NSObject>
- (void)setRenderPipelineState:(id<MTLRenderPipelineState>)s; - (void)setVertexBytes:(const void *)b length:(NSUInteger)n atIndex:(NSUInteger)i; - (void)setFragmentTexture:(id<MTLTexture>)t atIndex:(NSUInteger)i;
- (void)drawPrimitives:(MTLPrimitiveType)t vertexStart:(NSUInteger)s vertexCount:(NSUInteger)n; - (void)endEncoding; @end
@protocol MTLCommandBuffer <NSObject>
- (id<MTLRenderCommandEncoder>)renderCommandEncoderWithDescriptor:(MTLRenderPassDescriptor *)d; - (void)presentDrawable:(id<MTLDrawable>)d; - (void)addCompletedHandler:(void (^)(id<MTLCommandBuffer>))block; - (void)commit; @end
@protocol MTLCommandQueue <NSObject> - (id<MTLCommandBuffer>)commandBuffer; @end
@protocol MTLDevice <NSObject>
- (id<MTLCommandQueue>)newCommandQueue; - (id<MTLLibrary>)newLibraryWithSource:(NSString *)s options:(id)o error:(NSError **)e; - (id<MTLRenderPipelineState>)newRenderPipelineStateWithDescriptor:(MTLRenderPipelineDescriptor *)d error:(NSError **)e;
- (id<MTLTexture>)newTextureWithDescriptor:(MTLTextureDescriptor *)d; - (id<MTLBuffer>)newBufferWithBytesNoCopy:(void *)p length:(NSUInteger)n options:(MTLResourceOptions)o deallocator:(void (^)(void *, NSUInteger))block; @end
id<MTLDevice> MTLCreateSystemDefaultDevice(void);
@interface CALayer : NSObject @property CGFloat contentsScale; + (instancetype)layer; @end
@protocol CAMetalDrawable <MTLDrawable> @property (readonly) id<MTLTexture> texture; @end
@interface CAMetalLayer : CALayer @property id<MTLDevice> device; @property MTLPixelFormat pixelFormat; @property CGSize drawableSize; @property NSUInteger maximumDrawableCount; @property BOOL allowsNextDrawableTimeout; - (id<CAMetalDrawable>)nextDrawable; @end

// ---- AppKit
typedef enum : NSUInteger { NSWindowStyleMaskTitled = 1, NSWindowStyleMaskClosable = 2, NSWindowStyleMaskMiniaturizable = 4, NSWindowStyleMaskResizable = 8 } NSWindowStyleMask;
typedef enum : NSUInteger { NSBackingStoreBuffered = 2 } NSBackingStoreType; typedef enum : NSUInteger { NSWindowCollectionBehaviorFullScreenPrimary = 128 } NSWindowCollectionBehavior;
typedef enum : NSUInteger { NSEventTypeApplicationDefined = 15 } NSEventType; typedef NSInteger NSControlStateValue; typedef NSInteger NSModalResponse;
extern const NSControlStateValue NSControlStateValueOn, NSControlStateValueOff, NSControlStateValueMixed; extern const NSModalResponse NSModalResponseOK;
typedef enum : NSUInteger { NSTerminateCancel = 0 } NSApplicationTerminateReply; typedef enum : NSInteger { NSApplicationActivationPolicyRegular, NSApplicationActivationPolicyAccessory } NSApplicationActivationPolicy;
@interface NSColor : NSObject @property (class, readonly) NSColor *blackColor; @end
@interface NSResponder : NSObject @property (readonly) BOOL acceptsFirstResponder; @end
@interface NSEvent : NSObject @property (readonly) unsigned short keyCode;
+ (NSEvent *)otherEventWithType:(NSEventType)t location:(NSPoint)p modifierFlags:(NSUInteger)f timestamp:(double)s windowNumber:(NSInteger)w context:(id)c subtype:(short)y data1:(NSInteger)a data2:(NSInteger)b; @end
@interface NSView : NSResponder @property (readonly) NSWindow *window; @property (readonly) NSRect bounds; @property NSRect frame; @property BOOL wantsLayer;
- (instancetype)initWithFrame:(NSRect)r; - (void)setFrameSize:(NSSize)s; - (void)viewDidChangeBackingProperties; - (CALayer *)makeBackingLayer; - (void)keyDown:(NSEvent *)e; - (void)keyUp:(NSEvent *)e; @end
@protocol NSWindowDelegate <NSObject> @end
@interface NSWindow : NSResponder @property (readonly) CGFloat backingScaleFactor; @property BOOL releasedWhenClosed; @property (getter=isMiniaturized, readonly) BOOL miniaturized; @property NSString *title; @property NSView *contentView; @property (weak) id<NSWindowDelegate> delegate; @property NSWindowCollectionBehavior collectionBehavior; @property NSColor *backgroundColor;
- (instancetype)initWithContentRect:(NSRect)r styleMask:(NSWindowStyleMask)m backing:(NSBackingStoreType)b defer:(BOOL)d; - (void)center; - (void)orderBack:(id)s; - (void)orderOut:(id)s; - (void)makeKeyAndOrderFront:(id)s; - (BOOL)makeFirstResponder:(NSResponder *)r; - (void)toggleFullScreen:(id)s; @end
@interface NSMenuItem : NSObject @property (class, readonly) NSMenuItem *separatorItem; @property (readonly) SEL action; @property NSString *title; @property NSControlStateValue state; @property (weak) id target; @property NSInteger tag; @property NSMenu *submenu; @end
@interface NSMenu : NSObject - (instancetype)initWithTitle:(NSString *)t; - (NSMenuItem *)addItemWithTitle:(NSString *)t action:(SEL)a keyEquivalent:(NSString *)k; - (void)addItem:(NSMenuItem *)i; @end
@protocol NSApplicationDelegate <NSObject> @end
@interface NSApplication : NSResponder + (NSApplication *)sharedApplication; @property (getter=isHidden, readonly) BOOL hidden; @property NSMenu *mainMenu; @property (weak) id<NSApplicationDelegate> delegate;
- (void)stop:(id)s; - (void)run; - (void)terminate:(id)s; - (void)postEvent:(NSEvent *)e atStart:(BOOL)b; - (void)activateIgnoringOtherApps:(BOOL)b; - (BOOL)setActivationPolicy:(NSApplicationActivationPolicy)p; @end
extern NSApplication *NSApp;
@interface NSWorkspace : NSObject @property (class, readonly) NSWorkspace *sharedWorkspace; - (BOOL)openURL:(NSURL *)url; @end
@interface UTType : NSObject + (UTType *)typeWithFilenameExtension:(NSString *)x; @end
@interface NSOpenPanel : NSObject + (NSOpenPanel *)openPanel; @property NSArray<UTType *> *allowedContentTypes; @property (readonly) NSURL *URL; - (NSModalResponse)runModal; @end

// ---- Sound
typedef int32_t OSStatus; typedef uint32_t UInt32, AudioUnitRenderActionFlags, AudioUnitPropertyID, AudioUnitScope; typedef struct AudioTimeStamp AudioTimeStamp; typedef double Float64;
typedef struct { UInt32 mNumberChannels, mDataByteSize; void *mData; } AudioBuffer; typedef struct { UInt32 mNumberBuffers; AudioBuffer mBuffers[1]; } AudioBufferList;
typedef struct { UInt32 componentType, componentSubType, componentManufacturer, componentFlags, componentFlagsMask; } AudioComponentDescription;
typedef struct { Float64 mSampleRate; UInt32 mFormatID, mFormatFlags, mBytesPerPacket, mFramesPerPacket, mBytesPerFrame, mChannelsPerFrame, mBitsPerChannel, mReserved; } AudioStreamBasicDescription;
typedef struct OpaqueComponent *AudioComponent; typedef struct OpaqueUnit *AudioUnit; typedef OSStatus (*AURenderCallback)(void *, AudioUnitRenderActionFlags *, const AudioTimeStamp *, UInt32, UInt32, AudioBufferList *);
typedef struct { AURenderCallback inputProc; void *inputProcRefCon; } AURenderCallbackStruct;
enum { noErr = 0, kAudioUnitType_Output = 1, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger = 4, kAudioFormatFlagIsPacked = 8, kAudioUnitProperty_StreamFormat = 8, kAudioUnitProperty_SetRenderCallback = 23, kAudioUnitScope_Input = 1 };
AudioComponent AudioComponentFindNext(AudioComponent, const AudioComponentDescription *); OSStatus AudioComponentInstanceNew(AudioComponent, AudioUnit *); OSStatus AudioComponentInstanceDispose(AudioUnit); OSStatus AudioUnitSetProperty(AudioUnit, AudioUnitPropertyID, AudioUnitScope, UInt32, const void *, UInt32);
OSStatus AudioUnitInitialize(AudioUnit); OSStatus AudioOutputUnitStart(AudioUnit); OSStatus AudioOutputUnitStop(AudioUnit);

// ---- Controllers
@interface GCControllerButtonInput : NSObject @property (readonly) BOOL isPressed; @end
@interface GCControllerAxisInput : NSObject @property (readonly) float value; @end
@interface GCControllerDirectionPad : NSObject @property (readonly) GCControllerButtonInput *up, *down, *left, *right; @property (readonly) GCControllerAxisInput *xAxis, *yAxis; @end
@interface GCExtendedGamepad : NSObject @property (readonly) GCControllerButtonInput *buttonA, *buttonB, *buttonX, *buttonY, *buttonOptions, *buttonMenu, *leftShoulder, *rightShoulder, *leftTrigger, *rightTrigger, *leftThumbstickButton, *rightThumbstickButton; @property (readonly) GCControllerDirectionPad *dpad, *leftThumbstick, *rightThumbstick; @end
@interface GCController : NSObject @property (class, readonly) NSArray<GCController *> *controllers; @property (readonly) GCExtendedGamepad *extendedGamepad; @end

// ---- Time and threads
typedef struct { uint32_t numer, denom; } mach_timebase_info_data_t; int mach_timebase_info(mach_timebase_info_data_t *); uint64_t mach_absolute_time(void); int mach_wait_until(uint64_t);
typedef struct { uint32_t period, computation, constraint; int preemptible; } thread_time_constraint_policy_data_t; typedef int *thread_policy_t; typedef unsigned thread_act_t;
enum { THREAD_TIME_CONSTRAINT_POLICY = 2, THREAD_TIME_CONSTRAINT_POLICY_COUNT = 4, THREAD_STANDARD_POLICY = 1, THREAD_STANDARD_POLICY_COUNT = 0 }; typedef struct { unsigned no_data; } thread_standard_policy_data_t; int thread_policy_set(thread_act_t, unsigned, thread_policy_t, unsigned); thread_act_t pthread_mach_thread_np(pthread_t);
typedef int boolean_t; typedef unsigned mach_msg_type_number_t; typedef int *thread_info_t; typedef struct { boolean_t timeshare; } thread_extended_policy_data_t; typedef struct { int importance; } thread_precedence_policy_data_t;
typedef struct { uint64_t pth_user_time, pth_system_time; int pth_cpu_usage, pth_policy, pth_run_state, pth_flags, pth_sleep_time, pth_curpri, pth_priority, pth_maxpriority; char pth_name[64]; } thread_extended_info_data_t;
typedef struct { uint64_t pc; } arm_thread_state64_t; typedef unsigned *thread_state_t; enum { ARM_THREAD_STATE64 = 6, ARM_THREAD_STATE64_COUNT = 68 };
#define arm_thread_state64_get_pc(s) ((s).pc)
int thread_suspend(thread_act_t); int thread_resume(thread_act_t); int thread_get_state(thread_act_t, int, thread_state_t, mach_msg_type_number_t *);
enum { THREAD_EXTENDED_POLICY = 1, THREAD_EXTENDED_POLICY_COUNT = 1, THREAD_PRECEDENCE_POLICY = 3, THREAD_PRECEDENCE_POLICY_COUNT = 1, THREAD_EXTENDED_INFO = 5, THREAD_EXTENDED_INFO_COUNT = 28 };
int thread_policy_get(thread_act_t, unsigned, thread_policy_t, mach_msg_type_number_t *, boolean_t *); int thread_info(thread_act_t, unsigned, thread_info_t, mach_msg_type_number_t *);
@protocol OS_os_workgroup <NSObject> @end
typedef NSObject<OS_os_workgroup> *os_workgroup_t, *os_workgroup_interval_t; typedef struct { uint32_t sig; char opaque[36]; } os_workgroup_join_token_s, *os_workgroup_join_token_t;
typedef enum { OS_CLOCK_MACH_ABSOLUTE_TIME = 32 } os_clockid_t; typedef struct os_workgroup_attr *os_workgroup_attr_t; typedef struct os_workgroup_interval_data *os_workgroup_interval_data_t;
os_workgroup_interval_t AudioWorkIntervalCreate(const char *, os_clockid_t, os_workgroup_attr_t) __attribute__((ns_returns_retained)); int os_workgroup_join(os_workgroup_t, os_workgroup_join_token_t); void os_workgroup_leave(os_workgroup_t, os_workgroup_join_token_t);
int os_workgroup_interval_start(os_workgroup_interval_t, uint64_t, uint64_t, os_workgroup_interval_data_t); int os_workgroup_interval_finish(os_workgroup_interval_t, os_workgroup_interval_data_t);
int sysctlbyname(const char *, void *, size_t *, void *, size_t);
#include <dlfcn.h>
#ifndef RTLD_DEFAULT
#define RTLD_DEFAULT ((void *)-2)
#endif
