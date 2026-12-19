#import "SceneHost.h"

#import <AudioToolbox/AudioToolbox.h>
#import <CommonCrypto/CommonDigest.h>
#import <CoreGraphics/CoreGraphics.h>
#import <dispatch/dispatch.h>
#import <dreamblast/dreamblast.h>
#import <fcntl.h>
#import <stdatomic.h>
#import <stdint.h>
#import <stdlib.h>
#import <string.h>
#import <sys/stat.h>
#import <unistd.h>

#ifdef DB_TESTCARD_HOST
#if !defined(DB_TESTCARD_GUEST_BYTES) || DB_TESTCARD_GUEST_BYTES < 2 || DB_TESTCARD_GUEST_BYTES > 65536
#error "The compiled test-card host requires an admitted bounded guest size"
#endif
#if !defined(DB_TESTCARD_WORK) || DB_TESTCARD_WORK < 1 || DB_TESTCARD_WORK > 1000000
#error "The compiled test-card host requires an admitted bounded workpoint"
#endif
#define DB_HOST_GUEST_BYTES DB_TESTCARD_GUEST_BYTES
#elif defined(DB_INTERACTIVE_HOST)
#if !defined(DB_INTERACTIVE_GUEST_BYTES) || DB_INTERACTIVE_GUEST_BYTES < 2 || DB_INTERACTIVE_GUEST_BYTES > 65536
#error "The compiled interactive host requires an admitted bounded guest size"
#endif
#define DB_HOST_GUEST_BYTES DB_INTERACTIVE_GUEST_BYTES
#define DB_INTERACTIVE_RUN_BUDGET UINT32_C(1)
#define DB_INTERACTIVE_RUN_ATTEMPTS 16384U
#else
#define DB_HOST_GUEST_BYTES 484U
#endif

_Static_assert(DB_API_REVISION == 10U, "The native host requires public API revision 10");
_Static_assert(DB_FRAME_WIDTH == 320U && DB_FRAME_HEIGHT == 240U && DB_FRAME_STRIDE_BYTES == 640U,
    "The native scene canvas expects the revision-8 framebuffer layout");

#ifdef DB_HOST_SELFTEST
#define DB_TEST_FAIL(point) [self consumeTestFailure:(point)]
#else
#define DB_TEST_FAIL(point) NO
#endif

enum {
    DB_RING_FRAMES = 2048,
    DB_PRODUCER_FRAMES = 512,
    DB_QUEUE_COUNT = 3,
    DB_QUEUE_FRAMES = 512,
    DB_OBSERVATION_MIN_FRAMES = 204,
    DB_FRAME_BYTES_PER_SAMPLE = 4
};

typedef struct DBAudioState {
    _Atomic uint32_t head;
    _Atomic uint32_t tail;
    uint8_t pcm[DB_RING_FRAMES * DB_FRAME_BYTES_PER_SAMPLE];
    uint64_t sample_index[DB_RING_FRAMES];
    uint8_t producer_scratch[DB_PRODUCER_FRAMES * DB_FRAME_BYTES_PER_SAMPLE];
    _Atomic uint32_t dropped_frames;
    _Atomic uint32_t callback_count;
    _Atomic uint32_t callback_exit_count;
    _Atomic uint32_t underrun_frames;
    _Atomic uint32_t consumed_frames;
    _Atomic int32_t callback_error;
#ifdef DB_HOST_SELFTEST
    _Atomic int32_t injected_callback_error;
    _Atomic uint32_t callback_enqueue_successes;
#endif
    _Atomic uint32_t stopping;
    _Atomic uint32_t observed_frames;
    _Atomic uint32_t observed_copied_frames;
    _Atomic uint32_t observed_first_nonzero_offset;
    _Atomic uint64_t observed_start_sample;
    uint8_t observed_pcm[DB_QUEUE_FRAMES * DB_FRAME_BYTES_PER_SAMPLE];
    uint64_t callback_sample_index[DB_QUEUE_FRAMES];
    uint64_t observed_sample_index[DB_QUEUE_FRAMES];
    AudioQueueRef queue;
    AudioQueueBufferRef buffers[DB_QUEUE_COUNT];
    BOOL disposed;
} DBAudioState;

@class DBSceneHost;

@interface DBSceneCanvas : NSView
@property(nonatomic, assign) DBSceneHost *owner;
@property(nonatomic) uint32_t eventCount;
@property(nonatomic) uint32_t dispatchedEventCount;
@property(nonatomic) uint32_t drawCount;
@property(nonatomic, strong) NSData *frameData;
@property(nonatomic, assign) CGImageRef guestImage;
- (void)replaceFrame:(const uint8_t *)bytes;
- (void)clearFrame;
@end

@interface DBSceneRootView : NSView
@property(nonatomic, strong) DBSceneCanvas *canvas;
@property(nonatomic, strong) NSTextField *statusField;
@property(nonatomic, strong) NSTextField *keyMapField;
@property(nonatomic, strong) NSButton *resetButton;
@end

/* This canvas has an explicit keyboard-control contract even when the system
 * preference excludes ordinary buttons from automatic key-view navigation. */
@interface DBSceneResetButton : NSButton
@end
@implementation DBSceneResetButton
- (BOOL)acceptsFirstResponder { return YES; }
@end

@interface DBSceneHost : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property(nonatomic, strong) NSWindow *window;
@property(nonatomic, strong) DBSceneRootView *rootView;
@property(nonatomic, strong) DBSceneCanvas *canvas;
@property(nonatomic, strong) NSTextField *statusField;
@property(nonatomic, strong) NSTextField *keyMapField;
@property(nonatomic, strong) NSButton *resetButton;
@property(nonatomic, strong) NSTimer *updateTimer;
@property(nonatomic, strong) dispatch_queue_t callbackQueue;
@property(nonatomic, assign) db_machine *machine;
@property(nonatomic, assign) DBAudioState *audio;
@property(nonatomic, assign) uint8_t *frameBytes;
@property(nonatomic) db_scene_input input;
@property(nonatomic) uint64_t retired;
@property(nonatomic) uint32_t interactivePoll;
@property(nonatomic) uint64_t samplePosition;
@property(nonatomic) uint64_t requestedRetired;
@property(nonatomic) uint64_t completedRetired;
@property(nonatomic) uint64_t requestedSampleFrames;
@property(nonatomic) uint64_t producedSampleFrames;
@property(nonatomic) uint64_t producedSampleBytes;
@property(nonatomic) uint64_t snapshotRequests;
@property(nonatomic) uint64_t successfulSnapshots;
@property(nonatomic) double audioFraction;
@property(nonatomic) double lastUpdateTime;
@property(nonatomic) uint32_t droppedSchedulingFrames;
@property(nonatomic) uint32_t becameKeyCount;
@property(nonatomic) uint32_t resignedKeyCount;
@property(nonatomic) uint32_t resetCount;
#ifdef DB_TESTCARD_HOST
/* Incremented only after db_reset and the full admitted re-run complete, so a
 * reset that fails before db_reset cannot be mistaken for a completed one. */
@property(nonatomic) uint32_t resetGeneration;
/* The source revision of the last successfully copied frame, so a shortened
 * fill is observable even where the expected bytes are zero. */
@property(nonatomic) uint64_t snapshotSourceRevision;
#endif
@property(nonatomic) uint32_t queueDisposalCount;
@property(nonatomic) uint32_t callbacksAtLastDispose;
@property(nonatomic) uint32_t callbackExitsAtLastDispose;
#ifdef DB_HOST_SELFTEST
@property(nonatomic) uint32_t callbackEnqueueSuccessesAtLastDispose;
@property(nonatomic) int32_t callbackErrorAtLastDispose;
#endif
@property(nonatomic) int32_t lastStopStatus;
@property(nonatomic) int32_t lastDisposeStatus;
@property(nonatomic) BOOL callbacksBalancedAtLastDispose;
@property(nonatomic) BOOL synchronousDisposeSucceeded;
@property(nonatomic) BOOL hasFrame;
@property(nonatomic) BOOL closed;
@property(nonatomic) BOOL launchFinished;
@property(nonatomic) BOOL activationPolicySet;
@property(nonatomic) BOOL activationRequested;
@property(nonatomic) BOOL backgroundSmoke;
@property(nonatomic) BOOL quietQueue;
@property(nonatomic) BOOL resetInProgress;
@property(nonatomic) int32_t hostError;
@property(nonatomic) int32_t audioError;
@property(nonatomic) int32_t audioAPIError;
#ifdef DB_HOST_SELFTEST
@property(nonatomic) DBSceneHostTestFailurePoint testFailurePoint;
@property(nonatomic) BOOL callbackErrorCleanupOnMainThread;
#endif
- (void)hostUpdate;
- (void)clearHeldInput;
- (void)resetScene;
- (void)closeScene;
- (void)announceStatus:(NSString *)status;
- (void)restartAudioForTest:(BOOL)quiet;
- (BOOL)disposeAudioQueue;
- (void)startUpdates;
- (void)timerUpdate:(NSTimer *)timer;
- (void)copyCurrentFrame;
- (BOOL)createAudioQueue:(BOOL)mute;
#ifdef DB_HOST_SELFTEST
- (BOOL)consumeTestFailure:(DBSceneHostTestFailurePoint)point;
#endif
@end

static const uint8_t DB_GUEST_SHA256[CC_SHA256_DIGEST_LENGTH] = {
    0x0cU,0x5bU,0x37U,0x78U,0x0dU,0x23U,0xa3U,0xfaU,0xcdU,0xa1U,0xe3U,0x74U,0x50U,0x85U,0x69U,0x81U,
    0x83U,0x37U,0xdbU,0x3aU,0xe1U,0x92U,0x44U,0x41U,0x9dU,0x47U,0xf5U,0x7aU,0x73U,0xb4U,0x80U,0x07U
};

static void db_saturating_add(_Atomic uint32_t *counter, uint32_t amount)
{
    uint32_t current = atomic_load_explicit(counter, memory_order_relaxed);
    while (current != UINT32_MAX) {
        uint32_t next = amount > UINT32_MAX - current ? UINT32_MAX : current + amount;
        if (atomic_compare_exchange_weak_explicit(counter, &current, next,
                memory_order_relaxed, memory_order_relaxed)) return;
    }
}

static BOOL db_audio_atomics_lock_free(DBAudioState *audio)
{
    BOOL lockFree = atomic_is_lock_free(&audio->head) && atomic_is_lock_free(&audio->tail) &&
        atomic_is_lock_free(&audio->dropped_frames) && atomic_is_lock_free(&audio->callback_count) &&
        atomic_is_lock_free(&audio->callback_exit_count) &&
        atomic_is_lock_free(&audio->underrun_frames) && atomic_is_lock_free(&audio->consumed_frames) &&
        atomic_is_lock_free(&audio->callback_error) && atomic_is_lock_free(&audio->stopping) &&
        atomic_is_lock_free(&audio->observed_frames) && atomic_is_lock_free(&audio->observed_copied_frames) &&
        atomic_is_lock_free(&audio->observed_first_nonzero_offset) &&
        atomic_is_lock_free(&audio->observed_start_sample);
#ifdef DB_HOST_SELFTEST
    lockFree = lockFree && atomic_is_lock_free(&audio->injected_callback_error) &&
        atomic_is_lock_free(&audio->callback_enqueue_successes);
#endif
    return lockFree;
}

static uint32_t db_ring_write(DBAudioState *audio, const uint8_t *pcm, uint32_t frames, uint64_t startSample)
{
    uint32_t head = atomic_load_explicit(&audio->head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&audio->tail, memory_order_acquire);
    uint32_t used = head - tail;
    uint32_t freeFrames = used < DB_RING_FRAMES ? DB_RING_FRAMES - used : 0U;
    uint32_t accepted = frames < freeFrames ? frames : freeFrames;
    for (uint32_t frame = 0U; frame < accepted; ++frame) {
        uint32_t slot = (head + frame) & (DB_RING_FRAMES - 1U);
        memcpy(&audio->pcm[(size_t)slot * DB_FRAME_BYTES_PER_SAMPLE],
            &pcm[(size_t)frame * DB_FRAME_BYTES_PER_SAMPLE], DB_FRAME_BYTES_PER_SAMPLE);
        audio->sample_index[slot] = startSample + frame;
    }
    atomic_store_explicit(&audio->head, head + accepted, memory_order_release);
    if (accepted < frames) db_saturating_add(&audio->dropped_frames, frames - accepted);
    return accepted;
}

static uint32_t db_ring_read(DBAudioState *audio, uint8_t *destination, uint32_t frames,
    uint64_t *firstSample, uint64_t *sampleIndices)
{
    uint32_t tail = atomic_load_explicit(&audio->tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&audio->head, memory_order_acquire);
    uint32_t available = head - tail;
    uint32_t copied = frames < available ? frames : available;
    if (copied != 0U && firstSample != NULL)
        *firstSample = audio->sample_index[tail & (DB_RING_FRAMES - 1U)];
    for (uint32_t frame = 0U; frame < copied; ++frame) {
        uint32_t slot = (tail + frame) & (DB_RING_FRAMES - 1U);
        memcpy(&destination[(size_t)frame * DB_FRAME_BYTES_PER_SAMPLE],
            &audio->pcm[(size_t)slot * DB_FRAME_BYTES_PER_SAMPLE], DB_FRAME_BYTES_PER_SAMPLE);
        if (sampleIndices != NULL) sampleIndices[frame] = audio->sample_index[slot];
    }
    if (copied < frames)
        memset(&destination[(size_t)copied * DB_FRAME_BYTES_PER_SAMPLE], 0,
            (size_t)(frames - copied) * DB_FRAME_BYTES_PER_SAMPLE);
    atomic_store_explicit(&audio->tail, tail + copied, memory_order_release);
    if (copied < frames) db_saturating_add(&audio->underrun_frames, frames - copied);
    db_saturating_add(&audio->consumed_frames, copied);
    return copied;
}

static void db_audio_callback(DBAudioState *audio, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
    db_saturating_add(&audio->callback_count, 1U);
    if (atomic_load_explicit(&audio->stopping, memory_order_acquire) != 0U) {
        db_saturating_add(&audio->callback_exit_count, 1U);
        return;
    }
    uint64_t firstSample = 0U;
    uint32_t copied = db_ring_read(audio, buffer->mAudioData, DB_QUEUE_FRAMES, &firstSample,
        audio->callback_sample_index);
    buffer->mAudioDataByteSize = DB_QUEUE_FRAMES * DB_FRAME_BYTES_PER_SAMPLE;
    uint32_t observed = atomic_load_explicit(&audio->observed_frames, memory_order_relaxed);
    if (observed == 0U && copied != 0U) {
        uint32_t firstNonzero = copied;
        const uint8_t *samples = buffer->mAudioData;
        for (uint32_t frame = 0U; frame < copied; ++frame) {
            const size_t offset = (size_t)frame * DB_FRAME_BYTES_PER_SAMPLE;
            if (samples[offset] != 0U || samples[offset + 1U] != 0U ||
                samples[offset + 2U] != 0U || samples[offset + 3U] != 0U) {
                firstNonzero = frame;
                break;
            }
        }
        /* A mute-to-tone boundary may leave only a few active frames in this
         * callback. Keep observing until a complete independent waveform
         * window is available; a permanently missing/short tone times out. */
        if (firstNonzero < copied && copied - firstNonzero >= DB_OBSERVATION_MIN_FRAMES) {
            memcpy(audio->observed_pcm, buffer->mAudioData, buffer->mAudioDataByteSize);
            memcpy(audio->observed_sample_index, audio->callback_sample_index,
                (size_t)copied * sizeof(audio->observed_sample_index[0]));
            atomic_store_explicit(&audio->observed_start_sample, firstSample, memory_order_relaxed);
            atomic_store_explicit(&audio->observed_copied_frames, copied, memory_order_relaxed);
            atomic_store_explicit(&audio->observed_first_nonzero_offset, firstNonzero, memory_order_relaxed);
            atomic_store_explicit(&audio->observed_frames, DB_QUEUE_FRAMES, memory_order_release);
        }
    }
    if (atomic_load_explicit(&audio->stopping, memory_order_acquire) != 0U ||
        atomic_load_explicit(&audio->callback_error, memory_order_relaxed) != 0) {
        db_saturating_add(&audio->callback_exit_count, 1U);
        return;
    }
#ifdef DB_HOST_SELFTEST
    int32_t injectedError = atomic_exchange_explicit(&audio->injected_callback_error, 0,
        memory_order_acq_rel);
    OSStatus status = injectedError != 0 ? (OSStatus)injectedError :
        AudioQueueEnqueueBuffer(queue, buffer, 0U, NULL);
#else
    OSStatus status = AudioQueueEnqueueBuffer(queue, buffer, 0U, NULL);
#endif
    if (status != noErr) {
        int32_t expected = 0;
        (void)atomic_compare_exchange_strong_explicit(&audio->callback_error, &expected, status,
            memory_order_release, memory_order_relaxed);
    }
#ifdef DB_HOST_SELFTEST
    else {
        db_saturating_add(&audio->callback_enqueue_successes, 1U);
    }
#endif
    db_saturating_add(&audio->callback_exit_count, 1U);
}

static BOOL db_load_guest(NSString *path, uint8_t output[DB_HOST_GUEST_BYTES])
{
    if (path == nil || [path lengthOfBytesUsingEncoding:NSUTF8StringEncoding] > 4096U) return NO;
    int descriptor = open(path.fileSystemRepresentation, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (descriptor < 0) return NO;
    struct stat info;
 #ifdef DB_TESTCARD_HOST
    const off_t expectedLength = (off_t)DB_TESTCARD_GUEST_BYTES;
 #elif defined(DB_INTERACTIVE_HOST)
    const off_t expectedLength = (off_t)DB_INTERACTIVE_GUEST_BYTES;
 #else
    const off_t expectedLength = 484;
 #endif
    BOOL valid = fstat(descriptor, &info) == 0 && S_ISREG(info.st_mode) && info.st_size == expectedLength;
    size_t total = 0U;
    while (valid && total < (size_t)expectedLength) {
        ssize_t count = read(descriptor, &output[total], (size_t)expectedLength - total);
        if (count <= 0) { valid = NO; break; }
        total += (size_t)count;
    }
    uint8_t extra;
    if (valid && read(descriptor, &extra, 1U) != 0) valid = NO;
    (void)close(descriptor);
    if (!valid || total != (size_t)expectedLength) return NO;
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    if (CC_SHA256(output, (CC_LONG)expectedLength, digest) == NULL) return NO;
#if defined(DB_TESTCARD_HOST) || defined(DB_INTERACTIVE_HOST)
    static const char hex[] = "0123456789abcdef";
    char actual[CC_SHA256_DIGEST_LENGTH * 2U + 1U];
    for (size_t i = 0U; i < sizeof(digest); ++i) {
        actual[i * 2U] = hex[digest[i] >> 4U];
        actual[i * 2U + 1U] = hex[digest[i] & 0x0fU];
    }
    actual[sizeof(actual) - 1U] = '\0';
#ifdef DB_TESTCARD_HOST
    return strcmp(actual, DB_TESTCARD_GUEST_SHA256) == 0;
#else
    return strcmp(actual, DB_INTERACTIVE_GUEST_SHA256) == 0;
#endif
#else
    return memcmp(digest, DB_GUEST_SHA256, sizeof(digest)) == 0;
#endif
}

static void db_draw_guest_image(CGContextRef context, CGRect bounds, CGImageRef image)
{
    if (context == NULL || image == NULL) return;
    CGFloat scale = MIN(CGRectGetWidth(bounds) / (CGFloat)CGImageGetWidth(image),
        CGRectGetHeight(bounds) / (CGFloat)CGImageGetHeight(image));
    CGFloat width = (CGFloat)CGImageGetWidth(image) * scale;
    CGFloat height = (CGFloat)CGImageGetHeight(image) * scale;
    CGRect destination = CGRectMake(CGRectGetMinX(bounds) + (CGRectGetWidth(bounds) - width) / 2.0,
        CGRectGetMinY(bounds) + (CGRectGetHeight(bounds) - height) / 2.0, width, height);
    CGContextSaveGState(context);
    CGContextSetInterpolationQuality(context, kCGInterpolationNone);
    CGContextDrawImage(context, destination, image);
    CGContextRestoreGState(context);
}

static void db_draw_scene_canvas(CGContextRef context, CGRect bounds, CGImageRef image)
{
    if (context == NULL) return;
    NSColor *background = [NSColor.windowBackgroundColor colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
    if (background != nil) {
        CGContextSetFillColorWithColor(context, background.CGColor);
        CGContextFillRect(context, bounds);
    }
    if (image != NULL) db_draw_guest_image(context, bounds, image);
}

@implementation DBSceneCanvas
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)becomeFirstResponder
{
    BOOL accepted = [super becomeFirstResponder];
    if (accepted) [self noteFocusRingMaskChanged];
    return accepted;
}
- (BOOL)resignFirstResponder
{
    BOOL accepted = [super resignFirstResponder];
    if (accepted) {
        [self.owner clearHeldInput];
        [self noteFocusRingMaskChanged];
    }
    return accepted;
}
- (NSRect)focusRingMaskBounds { return self.bounds; }
- (void)drawFocusRingMask { NSRectFill(self.bounds); }
- (void)replaceFrame:(const uint8_t *)bytes
{
    [self clearFrame];
    if (bytes == NULL) return;
    self.frameData = [NSData dataWithBytes:bytes length:DB_FRAME_BYTES];
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((__bridge CFDataRef)self.frameData);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    if (provider != NULL && colorSpace != NULL) {
        CGBitmapInfo info = (CGBitmapInfo)(kCGBitmapByteOrder16Little | kCGImageAlphaNone |
            kCGImagePixelFormatRGB565);
        self.guestImage = CGImageCreate(DB_FRAME_WIDTH, DB_FRAME_HEIGHT, 5U, 16U,
            DB_FRAME_STRIDE_BYTES, colorSpace, info, provider, NULL, false, kCGRenderingIntentDefault);
    }
    if (provider != NULL) CGDataProviderRelease(provider);
    if (colorSpace != NULL) CGColorSpaceRelease(colorSpace);
    if (self.guestImage == NULL) self.frameData = nil;
    [self setNeedsDisplay:YES];
}
- (void)clearFrame
{
    if (self.guestImage != NULL) CGImageRelease(self.guestImage);
    self.guestImage = NULL;
    self.frameData = nil;
    [self setNeedsDisplay:YES];
}
- (void)dealloc
{
    if (_guestImage != NULL) CGImageRelease(_guestImage);
}
- (void)keyDown:(NSEvent *)event
{
    self.dispatchedEventCount += 1U;
    if (event.keyCode == 48U) {
        if ((event.modifierFlags & NSEventModifierFlagShift) != 0U)
            [self.window selectPreviousKeyView:self];
        else
            [self.window selectNextKeyView:self];
        return;
    }
    if (event.keyCode == 49U) {
        if (!event.isARepeat) {
            self.eventCount += 1U;
#ifdef DB_HOST_SELFTEST
            if (self.owner.testFailurePoint == DBSceneHostTestFailureSuppressInput) {
                self.owner.testFailurePoint = DBSceneHostTestFailureNone;
                return;
            }
#endif
            db_scene_input input = self.owner.input;
            input.pressed_buttons |= DB_SCENE_BUTTON_A;
            self.owner.input = input;
        }
        return;
    }
    if (event.keyCode == 15U) {
        if (!event.isARepeat) [self.owner resetScene];
        return;
    }
    [super keyDown:event];
}
- (void)keyUp:(NSEvent *)event
{
    self.dispatchedEventCount += 1U;
    if (event.keyCode == 49U) {
        self.eventCount += 1U;
        db_scene_input input = self.owner.input;
        input.pressed_buttons &= (uint16_t)~DB_SCENE_BUTTON_A;
        self.owner.input = input;
        return;
    }
    [super keyUp:event];
}
- (void)drawRect:(NSRect)dirtyRect
{
    (void)dirtyRect;
    self.drawCount += 1U;
    CGContextRef context = NSGraphicsContext.currentContext.CGContext;
    if (context == NULL) return;
    /* AppKit supplies a downward Y axis for this flipped view. The image
     * renderer uses Quartz image coordinates; compensate at the view boundary
     * rather than changing the guest's row order or bitmap renderer. */
    CGContextSaveGState(context);
    CGContextTranslateCTM(context, 0.0, NSMinY(self.bounds) + NSMaxY(self.bounds));
    CGContextScaleCTM(context, 1.0, -1.0);
    db_draw_scene_canvas(context, NSRectToCGRect(self.bounds), self.guestImage);
    CGContextRestoreGState(context);
}
@end

@implementation DBSceneRootView
- (void)layout
{
    [super layout];
    CGFloat width = NSWidth(self.bounds);
    CGFloat available = MAX(0.0, width - 32.0);
    self.canvas.frame = NSMakeRect(16.0, 96.0, available, MAX(0.0, NSHeight(self.bounds) - 112.0));
    self.statusField.frame = NSMakeRect(16.0, 52.0, available, 28.0);
    CGFloat buttonWidth = 104.0;
    self.resetButton.frame = NSMakeRect(MAX(16.0, width - 16.0 - buttonWidth), 16.0, buttonWidth, 28.0);
    self.keyMapField.frame = NSMakeRect(16.0, 16.0, MAX(0.0, available - buttonWidth - 16.0), 28.0);
}
@end

@implementation DBSceneHost
- (void)announceStatus:(NSString *)status
{
    if (self.statusField == nil || status == nil) return;
    if (![self.statusField.stringValue isEqualToString:status]) {
        self.statusField.stringValue = status;
        NSAccessibilityPostNotification(self.statusField, NSAccessibilityValueChangedNotification);
    }
}

- (void)clearHeldInput
{
    db_scene_input neutral;
    memset(&neutral, 0, sizeof(neutral));
    neutral.stick_x = 128U;
    neutral.stick_y = 128U;
    self.input = neutral;
    if (self.machine != NULL) (void)db_submit_input(self.machine, &neutral);
}

- (void)observeFocusAvailability
{
    /* Focus state is an observation; it does not gate the real queued-event oracle. */
    (void)self.window.isVisible;
    (void)self.window.isKeyWindow;
    (void)NSApp.isActive;
}

- (BOOL)createAudioQueue:(BOOL)mute
{
    DBAudioState *audio = self.audio;
    if (audio == NULL || audio->disposed || !db_audio_atomics_lock_free(audio)) return NO;
    atomic_store_explicit(&audio->stopping, 0U, memory_order_release);
    self.callbackQueue = dispatch_queue_create("org.dreamblast.scene-audio", DISPATCH_QUEUE_SERIAL);
    if (self.callbackQueue == nil) return NO;
    AudioStreamBasicDescription format;
    memset(&format, 0, sizeof(format));
    format.mSampleRate = DB_AUDIO_SAMPLE_RATE;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked | kAudioFormatFlagsNativeEndian;
    format.mBytesPerPacket = DB_FRAME_BYTES_PER_SAMPLE;
    format.mFramesPerPacket = 1U;
    format.mBytesPerFrame = DB_FRAME_BYTES_PER_SAMPLE;
    format.mChannelsPerFrame = DB_AUDIO_CHANNELS;
    format.mBitsPerChannel = 16U;
    OSStatus status = DB_TEST_FAIL(DBSceneHostTestFailureQueueCreate) ? (OSStatus)-50 :
        AudioQueueNewOutputWithDispatchQueue(&audio->queue, &format, 0U, self.callbackQueue,
            ^(AudioQueueRef queue, AudioQueueBufferRef buffer) { db_audio_callback(audio, queue, buffer); });
    if (status != noErr) { self.audioError = status; self.callbackQueue = nil; return NO; }
    if (mute) {
        status = AudioQueueSetParameter(audio->queue, kAudioQueueParam_Volume, 0.0f);
        if (status != noErr) { self.audioError = status; [self disposeAudioQueue]; return NO; }
    }
    for (uint32_t index = 0U; index < DB_QUEUE_COUNT; ++index) {
        status = index == 1U && DB_TEST_FAIL(DBSceneHostTestFailureBufferAllocate) ? (OSStatus)-50 :
            AudioQueueAllocateBuffer(audio->queue, DB_QUEUE_FRAMES * DB_FRAME_BYTES_PER_SAMPLE,
                &audio->buffers[index]);
        if (status != noErr) { self.audioError = status; [self disposeAudioQueue]; return NO; }
        memset(audio->buffers[index]->mAudioData, 0, DB_QUEUE_FRAMES * DB_FRAME_BYTES_PER_SAMPLE);
        audio->buffers[index]->mAudioDataByteSize = DB_QUEUE_FRAMES * DB_FRAME_BYTES_PER_SAMPLE;
        status = index == 1U && DB_TEST_FAIL(DBSceneHostTestFailureSetupEnqueue) ? (OSStatus)-50 :
            AudioQueueEnqueueBuffer(audio->queue, audio->buffers[index], 0U, NULL);
        if (status != noErr) { self.audioError = status; [self disposeAudioQueue]; return NO; }
    }
    status = DB_TEST_FAIL(DBSceneHostTestFailureQueueStart) ? (OSStatus)-50 :
        AudioQueueStart(audio->queue, NULL);
    if (status != noErr) { self.audioError = status; [self disposeAudioQueue]; return NO; }
    self.audioError = 0;
    return YES;
}

#ifdef DB_HOST_SELFTEST
- (BOOL)consumeTestFailure:(DBSceneHostTestFailurePoint)point
{
    if (self.testFailurePoint != point) return NO;
    self.testFailurePoint = DBSceneHostTestFailureNone;
    return YES;
}
#endif

- (BOOL)disposeAudioQueue
{
    DBAudioState *audio = self.audio;
    if (audio == NULL) return NO;
    if (audio->queue == NULL) return YES;
#ifdef DB_HOST_SELFTEST
    if (atomic_load_explicit(&audio->callback_error, memory_order_acquire) != 0)
        self.callbackErrorCleanupOnMainThread = NSThread.isMainThread;
#endif
    atomic_store_explicit(&audio->stopping, 1U, memory_order_release);
    OSStatus stopStatus = AudioQueueStop(audio->queue, true);
    OSStatus disposeStatus = AudioQueueDispose(audio->queue, true);
    uint32_t entries = atomic_load_explicit(&audio->callback_count, memory_order_acquire);
    uint32_t exits = atomic_load_explicit(&audio->callback_exit_count, memory_order_acquire);
#ifdef DB_HOST_SELFTEST
    self.callbackEnqueueSuccessesAtLastDispose = atomic_load_explicit(&audio->callback_enqueue_successes,
        memory_order_acquire);
    self.callbackErrorAtLastDispose = atomic_load_explicit(&audio->callback_error, memory_order_acquire);
#endif
    self.queueDisposalCount += 1U;
    self.callbacksAtLastDispose = entries;
    self.callbackExitsAtLastDispose = exits;
    self.lastStopStatus = stopStatus;
    self.lastDisposeStatus = disposeStatus;
    self.callbacksBalancedAtLastDispose = entries == exits;
    self.synchronousDisposeSucceeded = disposeStatus == noErr && stopStatus == noErr && entries == exits;
    if (disposeStatus != noErr) {
        self.audioError = disposeStatus;
        return NO;
    }
    audio->queue = NULL;
    memset(audio->buffers, 0, sizeof(audio->buffers));
    self.callbackQueue = nil;
    return YES;
}

- (void)restartAudioForTest:(BOOL)quiet
{
    self.quietQueue = quiet;
    (void)[self createAudioQueue:quiet];
}

- (void)copyCurrentFrame
{
    db_framebuffer_snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    BOOL missingOutput = NO;
#ifdef DB_HOST_SELFTEST
#ifdef DB_INTERACTIVE_HOST
    missingOutput = DB_TEST_FAIL(DBSceneHostTestFailureMissingOutput);
#else
    if (self.retired >= UINT64_C(2698)) missingOutput = DB_TEST_FAIL(DBSceneHostTestFailureMissingOutput);
#endif
#endif
    db_status status = DB_TEST_FAIL(DBSceneHostTestFailureMissingFrame) || missingOutput ? DB_NO_OUTPUT :
        db_copy_framebuffer(self.machine, self.frameBytes, DB_FRAME_BYTES, &snapshot);
    if (status != DB_NO_OUTPUT) self.snapshotRequests += 1U;
    if (status == DB_OK && DB_TEST_FAIL(DBSceneHostTestFailureInvalidFrame))
        snapshot.valid = 0U;
    if (status != DB_OK || snapshot.valid != 1U || snapshot.width != DB_FRAME_WIDTH ||
        snapshot.height != DB_FRAME_HEIGHT || snapshot.stride_bytes != DB_FRAME_STRIDE_BYTES ||
        snapshot.format != DB_PIXEL_FORMAT_RGB565_LE || snapshot.length_bytes != DB_FRAME_BYTES) {
        self.hasFrame = NO;
        [self.canvas clearFrame];
        if (status == DB_NO_OUTPUT) {
            [self announceStatus:@"No guest frame · Waiting for the first guest frame."];
        } else {
            self.hostError = status != DB_OK ? status : DB_INVALID_ARGUMENT;
            [self announceStatus:[NSString stringWithFormat:@"Host error · framebuffer failed (%d); press Reset.", self.hostError]];
        }
        return;
    }
#ifdef DB_HOST_SELFTEST
    if (self.retired >= UINT64_C(2698) && DB_TEST_FAIL(DBSceneHostTestFailureBlankOutput))
        memset(self.frameBytes, 0, DB_FRAME_BYTES);
#endif
    self.successfulSnapshots += 1U;
    [self.canvas replaceFrame:self.frameBytes];
    if (self.canvas.guestImage == NULL) {
        self.hasFrame = NO;
        self.hostError = DB_RESOURCE_EXHAUSTED;
        [self announceStatus:@"Host error · image failed (3); press Reset."];
        return;
    }
    self.hasFrame = YES;
    self.hostError = 0;
#ifdef DB_TESTCARD_HOST
    self.snapshotSourceRevision = snapshot.source_revision;
#endif
    if (self.audioAPIError != 0) {
        [self announceStatus:[NSString stringWithFormat:@"Host error · audio failed (%d); press Reset.", self.audioAPIError]];
        return;
    }
    [self announceStatus:self.audioError == 0 ? @"Scene running · Audio Queue running" :
        [NSString stringWithFormat:@"Audio unavailable · queue error %d; press Reset to retry.", self.audioError]];
}

- (void)produceAudioForElapsed:(double)elapsed
{
    if (self.machine == NULL || self.audio == NULL || self.audio->queue == NULL ||
        self.audioError != 0 || self.audioAPIError != 0) return;
    double admitted = elapsed > 0.1 ? 0.1 : elapsed;
    if (elapsed > admitted) {
        double excess = (elapsed - admitted) * DB_AUDIO_SAMPLE_RATE;
        uint32_t debt = excess >= UINT32_MAX ? UINT32_MAX : (uint32_t)excess;
        self.droppedSchedulingFrames = debt > UINT32_MAX - self.droppedSchedulingFrames ?
            UINT32_MAX : self.droppedSchedulingFrames + debt;
    }
    double exact = self.audioFraction + admitted * DB_AUDIO_SAMPLE_RATE;
    uint32_t due = exact >= UINT32_MAX ? UINT32_MAX : (uint32_t)exact;
    self.audioFraction = exact - (double)due;
    if (due > 2048U) {
        uint32_t discarded = due - 2048U;
        self.droppedSchedulingFrames = discarded > UINT32_MAX - self.droppedSchedulingFrames ?
            UINT32_MAX : self.droppedSchedulingFrames + discarded;
        due = 2048U;
    }
    for (uint32_t made = 0U; made < due;) {
        uint32_t request = due - made;
        if (request > DB_PRODUCER_FRAMES) request = DB_PRODUCER_FRAMES;
        db_audio_snapshot snapshot;
        memset(&snapshot, 0, sizeof(snapshot));
        BOOL injectedFailure = DB_TEST_FAIL(DBSceneHostTestFailureAPIAudio);
        db_status status = injectedFailure ? DB_INVALID_ARGUMENT :
            db_advance_audio(self.machine, request, self.audio->producer_scratch,
                sizeof(self.audio->producer_scratch), &snapshot);
        if (!injectedFailure) self.requestedSampleFrames += request;
        if (status != DB_OK || snapshot.format != DB_AUDIO_FORMAT_PCM16_LE ||
            snapshot.sample_rate != DB_AUDIO_SAMPLE_RATE || snapshot.channels != DB_AUDIO_CHANNELS ||
            snapshot.frames != request || snapshot.bytes != request * DB_FRAME_BYTES_PER_SAMPLE) {
            self.audioAPIError = status == DB_OK ? DB_INVALID_ARGUMENT : status;
            [self announceStatus:[NSString stringWithFormat:@"Host error · audio failed (%d); press Reset.", self.audioAPIError]];
            return;
        }
        self.producedSampleFrames += snapshot.frames;
        self.producedSampleBytes += snapshot.bytes;
        self.samplePosition = snapshot.end_sample;
        (void)db_ring_write(self.audio, self.audio->producer_scratch, request, snapshot.start_sample);
        made += request;
    }
}

- (void)hostUpdate
{
    NSAssert(NSThread.isMainThread, @"All Dreamblast machine calls belong to the main thread");
    if (self.closed || self.resetInProgress || self.machine == NULL) return;
    if (atomic_load_explicit(&self.audio->callback_error, memory_order_acquire) != 0 && self.audioError == 0) {
        self.audioError = atomic_load_explicit(&self.audio->callback_error, memory_order_relaxed);
        (void)[self disposeAudioQueue];
        [self announceStatus:[NSString stringWithFormat:@"Audio unavailable · queue error %d; press Reset to retry.", self.audioError]];
        return;
    }
    if (db_submit_input(self.machine, &_input) != DB_OK) {
        self.hostError = DB_INVALID_ARGUMENT;
        self.hasFrame = NO;
        [self.canvas clearFrame];
        [self announceStatus:@"Host error · input failed (1); press Reset."];
        return;
    }
    db_run_result result;
    memset(&result, 0, sizeof(result));
    db_status runStatus;
#ifdef DB_TESTCARD_HOST
    runStatus = db_run(self.machine, 0U, &result);
    self.completedRetired += result.retired;
#elif defined(DB_INTERACTIVE_HOST)
    BOOL completedPoll = NO;
    for (uint32_t attempt = 0U; attempt < DB_INTERACTIVE_RUN_ATTEMPTS && !completedPoll; ++attempt) {
        self.requestedRetired += DB_INTERACTIVE_RUN_BUDGET;
        runStatus = db_run(self.machine, DB_INTERACTIVE_RUN_BUDGET, &result);
        self.completedRetired += result.retired;
        if (runStatus != DB_OK) break;
        if (result.stop != DB_STOP_BUDGET || result.retired != DB_INTERACTIVE_RUN_BUDGET) break;
        self.retired = result.cumulative_retired;
        uint8_t pollBytes[4] = {0U}, sampledBytes[4] = {0U}, busyBytes[4] = {0U};
        if (db_read_memory(self.machine, UINT32_C(0x8c030000), pollBytes, sizeof(pollBytes)) != DB_OK ||
            db_read_memory(self.machine, UINT32_C(0x8c030004), sampledBytes, sizeof(sampledBytes)) != DB_OK ||
            db_read_memory(self.machine, UINT32_C(0x8c030008), busyBytes, sizeof(busyBytes)) != DB_OK) {
            runStatus = DB_INVALID_ARGUMENT;
            break;
        }
        const uint32_t poll = (uint32_t)pollBytes[0] | ((uint32_t)pollBytes[1] << 8U) |
            ((uint32_t)pollBytes[2] << 16U) | ((uint32_t)pollBytes[3] << 24U);
        const uint32_t sampled = (uint32_t)sampledBytes[0] | ((uint32_t)sampledBytes[1] << 8U) |
            ((uint32_t)sampledBytes[2] << 16U) | ((uint32_t)sampledBytes[3] << 24U);
        const uint32_t busy = (uint32_t)busyBytes[0] | ((uint32_t)busyBytes[1] << 8U) |
            ((uint32_t)busyBytes[2] << 16U) | ((uint32_t)busyBytes[3] << 24U);
        const uint32_t expectedSample = (uint32_t)(uint16_t)~self.input.pressed_buttons;
        completedPoll = busy == 0U && poll > self.interactivePoll && sampled == expectedSample;
        if (completedPoll) self.interactivePoll = poll;
    }
    if (runStatus == DB_OK && !completedPoll) {
        self.hostError = DB_RESOURCE_EXHAUSTED;
        self.hasFrame = NO;
        [self.canvas clearFrame];
        [self announceStatus:@"Guest stopped · no completed matching input poll. Press Reset to restart."];
        return;
    }
#else
    if (DB_TEST_FAIL(DBSceneHostTestFailureGuestStop)) {
        runStatus = DB_OK;
        result.stop = DB_STOP_UNSUPPORTED_OPCODE;
        result.retired = 0U;
    } else if (DB_TEST_FAIL(DBSceneHostTestFailureAPIRun)) {
        runStatus = DB_INVALID_ARGUMENT;
    } else {
        self.requestedRetired += UINT64_C(1101);
        runStatus = db_run(self.machine, 1101U, &result);
        self.completedRetired += result.retired;
    }
#endif
    if (runStatus != DB_OK) {
        self.hostError = runStatus;
        self.hasFrame = NO;
        [self.canvas clearFrame];
        [self announceStatus:[NSString stringWithFormat:@"Host error · run failed (%d); press Reset.", self.hostError]];
        return;
    }
 #if defined(DB_TESTCARD_HOST)
    if (result.stop != DB_STOP_BUDGET || result.retired != 0U) {
 #elif defined(DB_INTERACTIVE_HOST)
    if (result.stop != DB_STOP_BUDGET || result.retired != DB_INTERACTIVE_RUN_BUDGET) {
 #else
    if (result.stop != DB_STOP_BUDGET || result.retired != 1101U) {
 #endif
        self.hostError = (int32_t)result.stop + 100;
        self.hasFrame = NO;
        [self.canvas clearFrame];
        [self announceStatus:[NSString stringWithFormat:@"Guest stopped · status %d. Press Reset to restart.", self.hostError]];
        return;
    }
    self.retired = result.cumulative_retired;
    [self copyCurrentFrame];
    double now = NSProcessInfo.processInfo.systemUptime;
    double elapsed = self.lastUpdateTime > 0.0 ? now - self.lastUpdateTime : 0.0;
    self.lastUpdateTime = now;
    [self produceAudioForElapsed:elapsed];
    [self observeFocusAvailability];
}

- (void)startUpdates
{
    if (self.updateTimer != nil || self.closed) return;
    self.lastUpdateTime = NSProcessInfo.processInfo.systemUptime;
    self.updateTimer = [NSTimer scheduledTimerWithTimeInterval:1.0 / 60.0 target:self
        selector:@selector(timerUpdate:) userInfo:nil repeats:YES];
    [[NSRunLoop mainRunLoop] addTimer:self.updateTimer forMode:NSEventTrackingRunLoopMode];
}

- (void)timerUpdate:(NSTimer *)timer
{
    (void)timer;
    [self hostUpdate];
}

- (void)resetScene
{
    NSAssert(NSThread.isMainThread, @"Reset is serialized on the main thread");
    if (self.closed || self.resetInProgress || self.machine == NULL) return;
    self.resetCount += 1U;
    self.resetInProgress = YES;
    self.resetButton.enabled = NO;
    [self announceStatus:@"Starting scene…"];
    [self clearHeldInput];
    [self.canvas clearFrame];
    self.hasFrame = NO;
    [self.updateTimer invalidate];
    self.updateTimer = nil;
    if (![self disposeAudioQueue]) {
        self.hostError = self.audioError != 0 ? self.audioError : DB_INVALID_ARGUMENT;
        [self announceStatus:[NSString stringWithFormat:@"Audio unavailable · queue error %d; press Reset to retry.", self.hostError]];
        self.resetInProgress = NO;
        self.resetButton.enabled = YES;
        return;
    }
    if (db_reset(self.machine) != DB_OK) {
        self.hostError = DB_INVALID_ARGUMENT;
        [self announceStatus:@"Host error · reset failed (1); press Reset."];
    } else {
        atomic_store_explicit(&self.audio->head, 0U, memory_order_relaxed);
        atomic_store_explicit(&self.audio->tail, 0U, memory_order_relaxed);
        atomic_store_explicit(&self.audio->callback_error, 0, memory_order_relaxed);
        atomic_store_explicit(&self.audio->stopping, 0U, memory_order_relaxed);
        atomic_store_explicit(&self.audio->observed_frames, 0U, memory_order_relaxed);
        atomic_store_explicit(&self.audio->observed_copied_frames, 0U, memory_order_relaxed);
        atomic_store_explicit(&self.audio->observed_first_nonzero_offset, 0U, memory_order_relaxed);
        self.retired = 0U;
        self.samplePosition = 0U;
        self.audioFraction = 0.0;
        self.lastUpdateTime = 0.0;
        self.hostError = 0;
        self.audioAPIError = 0;
        db_scene_input neutral = self.input;
        neutral.pressed_buttons = 0U;
        neutral.stick_x = 128U;
        neutral.stick_y = 128U;
        self.input = neutral;
        db_status status = db_submit_input(self.machine, &neutral);
        BOOL resetReady = status == DB_OK;
#ifdef DB_TESTCARD_HOST
        db_run_result initialRun;
        memset(&initialRun, 0, sizeof(initialRun));
        if (status == DB_OK) {
            self.requestedRetired += (uint64_t)DB_TESTCARD_WORK;
            status = db_run(self.machine, (uint32_t)DB_TESTCARD_WORK, &initialRun);
            self.completedRetired += initialRun.retired;
        }
        resetReady = status == DB_OK && initialRun.stop == DB_STOP_BUDGET &&
            initialRun.retired == (uint32_t)DB_TESTCARD_WORK;
#elif defined(DB_INTERACTIVE_HOST)
        self.interactivePoll = 0U;
#else
        db_run_result initialRun;
        memset(&initialRun, 0, sizeof(initialRun));
        if (status == DB_OK) {
            self.requestedRetired += UINT64_C(496);
            status = db_run(self.machine, 496U, &initialRun);
            self.completedRetired += initialRun.retired;
        }
        resetReady = status == DB_OK && initialRun.stop == DB_STOP_BUDGET && initialRun.retired == 496U;
#endif
        if (!resetReady) {
#ifndef DB_INTERACTIVE_HOST
            self.hostError = status != DB_OK ? status : (int32_t)initialRun.stop + 100;
#else
            self.hostError = status != DB_OK ? status : DB_INVALID_ARGUMENT;
#endif
            [self announceStatus:[NSString stringWithFormat:@"Host error · reset failed (%d); press Reset.", self.hostError]];
        } else {
#ifndef DB_INTERACTIVE_HOST
            self.retired = initialRun.cumulative_retired;
#endif
            uint8_t silence[16] = {0U};
            db_audio_snapshot initialAudio;
            memset(&initialAudio, 0, sizeof(initialAudio));
            self.requestedSampleFrames += 4U;
            status = db_advance_audio(self.machine, 4U, silence, sizeof(silence), &initialAudio);
            if (status != DB_OK || initialAudio.start_sample != 0U || initialAudio.end_sample != 4U ||
                initialAudio.format != DB_AUDIO_FORMAT_PCM16_LE || initialAudio.channels != DB_AUDIO_CHANNELS ||
                initialAudio.sample_rate != DB_AUDIO_SAMPLE_RATE) {
                self.hostError = status != DB_OK ? status : DB_INVALID_ARGUMENT;
                [self announceStatus:[NSString stringWithFormat:@"Host error · reset failed (%d); press Reset.", self.hostError]];
            } else {
                self.samplePosition = initialAudio.end_sample;
                if (![self createAudioQueue:self.quietQueue] && self.audioError == 0) self.audioError = -1;
#if !defined(DB_HOST_SELFTEST) || (!defined(DB_INTERACTIVE_HOST) && !defined(DB_TESTCARD_HOST))
                [self startUpdates];
#endif
#ifdef DB_TESTCARD_HOST
                self.resetGeneration += 1U;
#endif
            }
        }
    }
    self.resetInProgress = NO;
    self.resetButton.enabled = YES;
    if (self.window.isKeyWindow) (void)[self.window makeFirstResponder:self.canvas];
}

- (void)closeScene
{
    if (self.closed) return;
    self.closed = YES;
    [self.updateTimer invalidate];
    self.updateTimer = nil;
    [self clearHeldInput];
    if (![self disposeAudioQueue]) {
        self.hostError = self.audioError != 0 ? self.audioError : DB_INVALID_ARGUMENT;
        [self announceStatus:[NSString stringWithFormat:@"Audio unavailable · queue error %d; press Reset to retry.", self.hostError]];
        return;
    }
    if (self.machine != NULL) db_destroy(self.machine);
    self.machine = NULL;
    if (self.audio != NULL) {
        self.audio->disposed = YES;
        free(self.audio);
        self.audio = NULL;
    }
    free(self.frameBytes);
    self.frameBytes = NULL;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
    (void)notification;
    self.launchFinished = YES;
    [self.window center];
    if (self.backgroundSmoke) {
        [self.window orderFront:nil];
        [self observeFocusAvailability];
        return;
    }
    [self.window makeKeyAndOrderFront:nil];
    (void)[self.window makeFirstResponder:self.canvas];
    /* setActivationPolicy: reports whether the request changed policy, not the
     * current policy. A bundled regular app can already have this policy and
     * still need a foreground activation request from LaunchServices. */
    if (!self.activationRequested && NSApp.activationPolicy == NSApplicationActivationPolicyRegular &&
        self.window.canBecomeKeyWindow) {
        self.activationRequested = YES;
        if (@available(macOS 14.0, *)) [NSApp activate];
        else [NSApp activateIgnoringOtherApps:YES];
    }
    [self observeFocusAvailability];
}

- (void)applicationDidResignActive:(NSNotification *)notification
{
    (void)notification;
    [self clearHeldInput];
}

- (void)applicationWillTerminate:(NSNotification *)notification
{
    (void)notification;
    [self closeScene];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender
{
    (void)sender;
    return YES;
}

- (void)windowDidBecomeKey:(NSNotification *)notification
{
    (void)notification;
    self.becameKeyCount += 1U;
    [self clearHeldInput];
}

- (void)windowDidResignKey:(NSNotification *)notification
{
    (void)notification;
    self.resignedKeyCount += 1U;
    [self clearHeldInput];
}

- (void)windowWillClose:(NSNotification *)notification
{
    (void)notification;
    [self closeScene];
}
@end

DBSceneHost *DBSceneHostCreate(NSString *fixturePath, NSError **error)
{
    if (!NSThread.isMainThread) return nil;
    if (error != NULL) *error = nil;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:73
            userInfo:@{NSLocalizedDescriptionKey:@"Dreamblast runtime identity mismatch"}];
        return nil;
    }
    uint8_t guest[DB_HOST_GUEST_BYTES];
    if (!db_load_guest(fixturePath, guest)) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:1
            userInfo:@{NSLocalizedDescriptionKey:@"The selected guest fixture failed its bounded identity check"}];
        return nil;
    }
    (void)[NSApplication sharedApplication];
    DBSceneHost *host = [[DBSceneHost alloc] init];
    if (host == nil) return nil;
    host.audio = calloc(1U, sizeof(*host.audio));
    host.frameBytes = calloc(1U, DB_FRAME_BYTES);
    if (host.audio == NULL || host.frameBytes == NULL || !db_audio_atomics_lock_free(host.audio)) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:2
            userInfo:@{NSLocalizedDescriptionKey:@"Host storage or lock-free audio setup failed"}];
        [host closeScene];
        return nil;
    }
    db_machine *machine = NULL;
    db_status status = db_create(DB_SCENE_PROFILE_ID, &machine);
    host.machine = machine;
    if (status != DB_OK || machine == NULL ||
        db_load(machine, guest, sizeof(guest), DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:3
            userInfo:@{NSLocalizedDescriptionKey:@"The guest could not be loaded"}];
        [host closeScene];
        return nil;
    }
#ifdef DB_TESTCARD_HOST
    db_run_result initial;
    memset(&initial, 0, sizeof(initial));
    host.requestedRetired += (uint64_t)DB_TESTCARD_WORK;
    db_status initialStatus = db_run(host.machine, (uint32_t)DB_TESTCARD_WORK, &initial);
    host.completedRetired += initial.retired;
    if (initialStatus != DB_OK || initial.stop != DB_STOP_BUDGET ||
        initial.retired != (uint32_t)DB_TESTCARD_WORK) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:4
            userInfo:@{NSLocalizedDescriptionKey:@"The guest setup run failed"}];
        [host closeScene];
        return nil;
    }
    host.retired = initial.cumulative_retired;
#elif !defined(DB_INTERACTIVE_HOST)
    db_run_result initial;
    memset(&initial, 0, sizeof(initial));
    host.requestedRetired += UINT64_C(496);
    db_status initialStatus = db_run(host.machine, 496U, &initial);
    host.completedRetired += initial.retired;
    if (initialStatus != DB_OK || initial.stop != DB_STOP_BUDGET || initial.retired != 496U) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:4
            userInfo:@{NSLocalizedDescriptionKey:@"The guest setup run failed"}];
        [host closeScene];
        return nil;
    }
    host.retired = initial.cumulative_retired;
#endif
    db_scene_input neutral = host.input;
    neutral.stick_x = 128U;
    neutral.stick_y = 128U;
    host.input = neutral;
    (void)db_submit_input(host.machine, &neutral);
    uint8_t silence[16] = {0U};
    db_audio_snapshot initialAudio;
    host.requestedSampleFrames += 4U;
    if (db_advance_audio(host.machine, 4U, silence, sizeof(silence), &initialAudio) != DB_OK ||
        initialAudio.start_sample != 0U || initialAudio.end_sample != 4U) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:5
            userInfo:@{NSLocalizedDescriptionKey:@"The initial audio state could not be sampled"}];
        [host closeScene];
        return nil;
    }
    host.samplePosition = 4U;
    host.lastUpdateTime = NSProcessInfo.processInfo.systemUptime;
    host.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 672, 592)
        styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable)
        backing:NSBackingStoreBuffered defer:NO];
    if (host.window == nil) {
        if (error != NULL) *error = [NSError errorWithDomain:@"DreamblastHost" code:6
            userInfo:@{NSLocalizedDescriptionKey:@"The native window could not be created"}];
        [host closeScene];
        return nil;
    }
#ifdef DB_TESTCARD_HOST
    host.window.title = @"Dreamblast — PVR Test Card";
#else
    host.window.title = @"Dreamblast — Interactive Scene";
#endif
    host.window.contentMinSize = NSMakeSize(512.0, 472.0);
    host.window.delegate = host;
    host.rootView = [[DBSceneRootView alloc] initWithFrame:NSMakeRect(0, 0, 672, 592)];
    host.rootView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    host.canvas = [[DBSceneCanvas alloc] initWithFrame:NSMakeRect(16.0, 96.0, 640.0, 480.0)];
    host.canvas.owner = host;
    host.canvas.focusRingType = NSFocusRingTypeExterior;
    host.canvas.accessibilityElement = YES;
    host.canvas.accessibilityRole = NSAccessibilityImageRole;
    host.canvas.accessibilityLabel = @"Dreamblast guest image, 320 by 240 pixels";
    host.statusField = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 0, 0)];
    host.statusField.stringValue = @"Starting scene…";
    host.statusField.bezeled = NO;
    host.statusField.drawsBackground = NO;
    host.statusField.editable = NO;
    host.statusField.selectable = YES;
    host.statusField.textColor = NSColor.secondaryLabelColor;
    host.statusField.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
    host.keyMapField = [NSTextField labelWithString:@"Hold Space: A · R: Reset"];
    host.keyMapField.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
    host.keyMapField.textColor = NSColor.secondaryLabelColor;
    host.keyMapField.accessibilityLabel = @"Hold Space: A · R: Reset";
    host.resetButton = [DBSceneResetButton buttonWithTitle:@"Reset" target:host action:@selector(resetScene)];
    host.resetButton.bezelStyle = NSBezelStyleRounded;
    host.resetButton.accessibilityLabel = @"Reset";
    host.rootView.canvas = host.canvas;
    host.rootView.statusField = host.statusField;
    host.rootView.keyMapField = host.keyMapField;
    host.rootView.resetButton = host.resetButton;
    [host.rootView addSubview:host.canvas];
    [host.rootView addSubview:host.statusField];
    [host.rootView addSubview:host.keyMapField];
    [host.rootView addSubview:host.resetButton];
    host.window.contentView = host.rootView;
    host.window.autorecalculatesKeyViewLoop = NO;
    host.canvas.nextKeyView = host.resetButton;
    host.resetButton.nextKeyView = host.canvas;
    host.activationPolicySet = [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    NSApp.delegate = host;
    [host announceStatus:@"Starting scene…"];
    return host;
}

BOOL DBSceneHostStart(DBSceneHost *host, BOOL automaticUpdates, BOOL muteQueue)
{
    if (host == nil || host.closed || !NSThread.isMainThread) return NO;
    host.quietQueue = muteQueue;
    if (host.audio == NULL || host.audio->disposed) return NO;
    if (host.audio->queue == NULL && ![host createAudioQueue:muteQueue]) {
        host.audioError = host.audioError == 0 ? -1 : host.audioError;
        [host announceStatus:[NSString stringWithFormat:@"Audio unavailable · queue error %d; press Reset to retry.", host.audioError]];
    }
    if (automaticUpdates) [host startUpdates];
    return host.audio->queue != NULL;
}

void DBSceneHostUpdate(DBSceneHost *host) { [host hostUpdate]; }
void DBSceneHostClose(DBSceneHost *host) { [host closeScene]; }
NSWindow *DBSceneHostWindow(DBSceneHost *host) { return host != nil ? host.window : nil; }
NSView *DBSceneHostCanvas(DBSceneHost *host) { return host != nil ? host.canvas : nil; }
uint32_t DBSceneHostEventCount(DBSceneHost *host) { return host != nil ? host.canvas.eventCount : 0U; }
uint32_t DBSceneHostDispatchedEventCount(DBSceneHost *host) { return host != nil ? host.canvas.dispatchedEventCount : 0U; }
uint32_t DBSceneHostResetCount(DBSceneHost *host) { return host != nil ? host.resetCount : 0U; }
uint32_t DBSceneHostCanvasDrawCount(DBSceneHost *host) { return host != nil ? host.canvas.drawCount : 0U; }
BOOL DBSceneHostHasAudioCallback(DBSceneHost *host)
{
    return host != nil && host.audio != NULL && atomic_load_explicit(&host.audio->callback_count, memory_order_acquire) != 0U;
}
BOOL DBSceneHostHasNonzeroConsumedPCM(DBSceneHost *host)
{
    return host != nil && host.audio != NULL && atomic_load_explicit(&host.audio->observed_frames, memory_order_acquire) != 0U;
}
BOOL DBSceneHostVerifyConsumedPCM(DBSceneHost *host)
{
    DBSceneHostPCMObservation observation;
    if (!DBSceneHostGetPCMObservation(host, &observation)) return NO;
    return observation.first_mismatch_frame == UINT32_MAX &&
        observation.guest_frames_checked >= DB_OBSERVATION_MIN_FRAMES &&
        observation.captured_frames == DB_QUEUE_FRAMES &&
        observation.ring_copied_frames <= observation.captured_frames;
}
BOOL DBSceneHostGetPCMObservation(DBSceneHost *host, DBSceneHostPCMObservation *out)
{
    if (host == nil || host.audio == NULL || out == NULL ||
        atomic_load_explicit(&host.audio->observed_frames, memory_order_acquire) == 0U) return NO;
    DBAudioState *audio = host.audio;
    uint64_t start = atomic_load_explicit(&audio->observed_start_sample, memory_order_relaxed);
    memset(out, 0, sizeof(*out));
    out->start_sample = start;
    out->first_mismatch_sample = UINT64_MAX;
    out->first_mismatch_frame = UINT32_MAX;
    out->captured_frames = atomic_load_explicit(&audio->observed_frames, memory_order_acquire);
    if (out->captured_frames > DB_QUEUE_FRAMES) return NO;
    out->ring_copied_frames = atomic_load_explicit(&audio->observed_copied_frames, memory_order_relaxed);
    out->first_nonzero_offset = atomic_load_explicit(&audio->observed_first_nonzero_offset, memory_order_relaxed);
    if (out->ring_copied_frames > out->captured_frames || out->first_nonzero_offset >= out->ring_copied_frames)
        return NO;
    for (uint32_t frame = 0U; frame < out->captured_frames; ++frame) {
        uint64_t sample = frame < out->ring_copied_frames ? audio->observed_sample_index[frame] : UINT64_MAX;
        BOOL guestFrame = frame >= out->first_nonzero_offset && frame < out->ring_copied_frames;
        int16_t expected = guestFrame ?
            (sample % 100U < 50U ? INT16_C(2048) : INT16_C(-2048)) : INT16_C(0);
        int16_t left = (int16_t)((uint16_t)audio->observed_pcm[frame * 4U] |
            ((uint16_t)audio->observed_pcm[frame * 4U + 1U] << 8U));
        int16_t right = (int16_t)((uint16_t)audio->observed_pcm[frame * 4U + 2U] |
            ((uint16_t)audio->observed_pcm[frame * 4U + 3U] << 8U));
        if (guestFrame) out->guest_frames_checked += 1U;
        else out->silent_frames_checked += 1U;
        if (left != expected || right != expected) {
            if (out->first_mismatch_frame == UINT32_MAX) {
                out->first_mismatch_frame = frame;
                out->first_mismatch_sample = sample;
                out->observed_left = left;
                out->observed_right = right;
                out->expected_sample = expected;
            }
        }
    }
    return YES;
}
BOOL DBSceneHostReadRawPixel(DBSceneHost *host, uint32_t x, uint32_t y, uint16_t *pixel)
{
    if (host == nil || !host.hasFrame || pixel == NULL || x >= DB_FRAME_WIDTH || y >= DB_FRAME_HEIGHT) return NO;
    size_t offset = (size_t)y * DB_FRAME_STRIDE_BYTES + (size_t)x * 2U;
    *pixel = (uint16_t)host.frameBytes[offset] | ((uint16_t)host.frameBytes[offset + 1U] << 8U);
    return YES;
}
BOOL DBSceneHostDrawCanvasForSelfTest(DBSceneHost *host, CGContextRef context, CGRect bounds)
{
    if (host == nil || context == NULL ||
        CGRectIsEmpty(bounds) || CGRectIsInfinite(bounds)) return NO;
    db_draw_scene_canvas(context, bounds, host.canvas.guestImage);
    return YES;
}
CGImageRef DBSceneHostCopyCanvasImage(DBSceneHost *host)
{
    CGImageRef image = host != nil ? host.canvas.guestImage : NULL;
    return image != NULL ? CGImageRetain(image) : NULL;
}
BOOL DBSceneHostReadImageProviderPixel(CGImageRef image, uint32_t x, uint32_t y, uint16_t *pixel)
{
    if (image == NULL || pixel == NULL || x >= CGImageGetWidth(image) || y >= CGImageGetHeight(image) ||
        CGImageGetBitsPerPixel(image) != 16U) return NO;
    CGDataProviderRef provider = CGImageGetDataProvider(image);
    CFDataRef data = provider != NULL ? CGDataProviderCopyData(provider) : NULL;
    if (data == NULL) return NO;
    size_t offset = (size_t)y * CGImageGetBytesPerRow(image) + (size_t)x * 2U;
    BOOL valid = offset + 2U <= (size_t)CFDataGetLength(data);
    if (valid) {
        const UInt8 *bytes = CFDataGetBytePtr(data);
        *pixel = (uint16_t)bytes[offset] | ((uint16_t)bytes[offset + 1U] << 8U);
    }
    CFRelease(data);
    return valid;
}
#ifdef DB_TESTCARD_HOST
BOOL DBSceneHostCopyProviderFrame(CGImageRef image, uint8_t *bytes, size_t capacity, size_t *length)
{
    if (image == NULL || bytes == NULL || length == NULL) return NO;
    CGDataProviderRef provider = CGImageGetDataProvider(image);
    CFDataRef data = provider != NULL ? CGDataProviderCopyData(provider) : NULL;
    if (data == NULL) return NO;
    const size_t dataLength = (size_t)CFDataGetLength(data);
    const BOOL valid = dataLength == DB_FRAME_BYTES && capacity >= DB_FRAME_BYTES;
    if (valid) {
        memcpy(bytes, CFDataGetBytePtr(data), DB_FRAME_BYTES);
        *length = DB_FRAME_BYTES;
    }
    CFRelease(data);
    return valid;
}
#endif
BOOL DBSceneHostGetCanvasObservation(DBSceneHost *host, uint32_t x, uint32_t y,
    DBSceneHostCanvasObservation *out)
{
    if (host == nil || out == NULL || x >= DB_FRAME_WIDTH || y >= DB_FRAME_HEIGHT) return NO;
    memset(out, 0, sizeof(*out));
    CGImageRef image = host.canvas.guestImage;
    if (image == NULL) return NO;
    out->has_image = 1U;
    out->image_width = (uint32_t)CGImageGetWidth(image);
    out->image_height = (uint32_t)CGImageGetHeight(image);
    out->image_bits_per_component = (uint32_t)CGImageGetBitsPerComponent(image);
    out->image_bits_per_pixel = (uint32_t)CGImageGetBitsPerPixel(image);
    out->image_bytes_per_row = (uint32_t)CGImageGetBytesPerRow(image);
    size_t offset = (size_t)y * DB_FRAME_STRIDE_BYTES + (size_t)x * 2U;
    NSData *frameData = host.canvas.frameData;
    if (frameData.length == DB_FRAME_BYTES) {
        const uint8_t *bytes = frameData.bytes;
        out->frame_data_pixel = (uint16_t)bytes[offset] | ((uint16_t)bytes[offset + 1U] << 8U);
        out->frame_data_valid = 1U;
    }
    CGDataProviderRef provider = CGImageGetDataProvider(image);
    CFDataRef providerData = provider != NULL ? CGDataProviderCopyData(provider) : NULL;
    if (providerData != NULL) {
        if ((size_t)CFDataGetLength(providerData) == DB_FRAME_BYTES) {
            const UInt8 *bytes = CFDataGetBytePtr(providerData);
            out->provider_data_pixel = (uint16_t)bytes[offset] | ((uint16_t)bytes[offset + 1U] << 8U);
            out->provider_data_valid = 1U;
        }
        CFRelease(providerData);
    }
    return YES;
}
BOOL DBSceneHostGetLifecycleObservation(DBSceneHost *host, DBSceneHostLifecycleObservation *out)
{
    if (host == nil || out == NULL) return NO;
    DBAudioState *audio = host.audio;
    out->callback_entries = audio != NULL ? atomic_load_explicit(&audio->callback_count, memory_order_acquire) :
        host.callbacksAtLastDispose;
    out->callback_exits = audio != NULL ? atomic_load_explicit(&audio->callback_exit_count, memory_order_acquire) :
        host.callbackExitsAtLastDispose;
    out->queue_disposals = host.queueDisposalCount;
    out->stop_status = host.lastStopStatus;
    out->dispose_status = host.lastDisposeStatus;
    out->callbacks_balanced_at_dispose = host.callbacksBalancedAtLastDispose ? 1U : 0U;
    out->synchronous_dispose_succeeded = host.synchronousDisposeSucceeded ? 1U : 0U;
#ifdef DB_HOST_SELFTEST
    out->callback_error_cleanup_on_main_thread = host.callbackErrorCleanupOnMainThread ? 1U : 0U;
    out->callback_enqueue_successes = audio != NULL ?
        atomic_load_explicit(&audio->callback_enqueue_successes, memory_order_acquire) :
        host.callbackEnqueueSuccessesAtLastDispose;
    out->callback_error = audio != NULL ? atomic_load_explicit(&audio->callback_error, memory_order_acquire) :
        host.callbackErrorAtLastDispose;
#endif
    return YES;
}
uint64_t DBSceneHostRetired(DBSceneHost *host) { return host != nil ? host.retired : 0U; }
BOOL DBSceneHostGetInteractiveObservation(DBSceneHost *host, DBSceneHostInteractiveObservation *out)
{
    if (host == nil || out == NULL || host.machine == NULL) return NO;
#ifndef DB_INTERACTIVE_HOST
    return NO;
#else
    uint8_t pollBytes[4] = {0U}, sampledBytes[4] = {0U}, busyBytes[4] = {0U};
    if (db_read_memory(host.machine, UINT32_C(0x8c030000), pollBytes, sizeof(pollBytes)) != DB_OK ||
        db_read_memory(host.machine, UINT32_C(0x8c030004), sampledBytes, sizeof(sampledBytes)) != DB_OK ||
        db_read_memory(host.machine, UINT32_C(0x8c030008), busyBytes, sizeof(busyBytes)) != DB_OK) return NO;
    out->poll = (uint32_t)pollBytes[0] | ((uint32_t)pollBytes[1] << 8U) |
        ((uint32_t)pollBytes[2] << 16U) | ((uint32_t)pollBytes[3] << 24U);
    out->sampled = (uint32_t)sampledBytes[0] | ((uint32_t)sampledBytes[1] << 8U) |
        ((uint32_t)sampledBytes[2] << 16U) | ((uint32_t)sampledBytes[3] << 24U);
    out->busy = (uint32_t)busyBytes[0] | ((uint32_t)busyBytes[1] << 8U) |
        ((uint32_t)busyBytes[2] << 16U) | ((uint32_t)busyBytes[3] << 24U);
    out->retired = host.retired;
    return YES;
#endif
}
uint64_t DBSceneHostAudioPosition(DBSceneHost *host) { return host != nil ? host.samplePosition : 0U; }
BOOL DBSceneHostGetTelemetryObservation(DBSceneHost *host, DBSceneHostTelemetryObservation *out)
{
    if (host == nil || out == NULL || !NSThread.isMainThread) return NO;
    DBAudioState *audio = host.audio;
    out->requested_retired = host.requestedRetired;
    out->completed_retired = host.completedRetired;
    out->requested_sample_frames = host.requestedSampleFrames;
    out->produced_sample_frames = host.producedSampleFrames;
    out->produced_sample_bytes = host.producedSampleBytes;
    out->snapshot_requests = host.snapshotRequests;
    out->successful_snapshots = host.successfulSnapshots;
    out->callback_entries = audio != NULL ? atomic_load_explicit(&audio->callback_count, memory_order_acquire) : 0U;
    out->callback_consumed_frames = audio != NULL ?
        atomic_load_explicit(&audio->consumed_frames, memory_order_acquire) : 0U;
    out->callback_zero_fill_frames = audio != NULL ?
        atomic_load_explicit(&audio->underrun_frames, memory_order_acquire) : 0U;
    out->reset_count = host.resetCount;
    return YES;
}
#ifdef DB_HOST_SELFTEST
void DBSceneHostSetBackgroundSmoke(DBSceneHost *host, BOOL enabled)
{
    if (host != nil && NSThread.isMainThread) host.backgroundSmoke = enabled;
}
void DBSceneHostSetTestFailure(DBSceneHost *host, DBSceneHostTestFailurePoint point)
{
    if (host == nil || !NSThread.isMainThread) return;
    if (point == DBSceneHostTestFailureCallbackEnqueue) {
        if (host.audio != NULL)
            atomic_store_explicit(&host.audio->injected_callback_error, -50, memory_order_release);
        return;
    }
    host.testFailurePoint = point;
}
BOOL DBSceneHostDisposeAudioForTest(DBSceneHost *host)
{
    return host != nil && NSThread.isMainThread && [host disposeAudioQueue];
}
BOOL DBSceneHostResetForSelfTest(DBSceneHost *host)
{
    if (host == nil || !NSThread.isMainThread) return NO;
#ifdef DB_TESTCARD_HOST
    const uint32_t before = host.resetGeneration;
#endif
    [host resetScene];
#ifdef DB_TESTCARD_HOST
    return host.resetGeneration == before + 1U;
#else
    return YES;
#endif
}
#ifdef DB_TESTCARD_HOST
uint32_t DBSceneHostResetGeneration(DBSceneHost *host)
{
    return host != nil ? host.resetGeneration : 0U;
}
uint64_t DBSceneHostSnapshotSourceRevision(DBSceneHost *host)
{
    return host != nil ? host.snapshotSourceRevision : 0U;
}
#endif
BOOL DBSceneHostHasAudioQueue(DBSceneHost *host) { return host != nil && host.audio != NULL && host.audio->queue != NULL; }
BOOL DBSceneHostHasGuestImage(DBSceneHost *host) { return host != nil && host.hasFrame && host.canvas.guestImage != NULL; }
BOOL DBSceneHostResetEnabled(DBSceneHost *host) { return host != nil && host.resetButton.enabled; }
NSString *DBSceneHostStatusText(DBSceneHost *host) { return host != nil ? host.statusField.stringValue : @""; }
void DBSceneHostProduceAudioForTest(DBSceneHost *host, double elapsed)
{
    if (host != nil && NSThread.isMainThread) [host produceAudioForElapsed:elapsed];
}
int32_t DBSceneHostCallbackEnqueueError(DBSceneHost *host)
{
    return host != nil && host.audio != NULL ? atomic_load_explicit(&host.audio->callback_error, memory_order_acquire) : 0;
}
uint32_t DBSceneHostCallbackEnqueueSuccesses(DBSceneHost *host)
{
    return host != nil && host.audio != NULL ?
        atomic_load_explicit(&host.audio->callback_enqueue_successes, memory_order_acquire) : 0U;
}
#endif
BOOL DBSceneHostGetFocusObservation(DBSceneHost *host, DBSceneHostFocusObservation *out)
{
    if (host == nil || out == NULL) return NO;
    out->window_visible = host.window.isVisible ? 1U : 0U;
    out->window_key = host.window.isKeyWindow ? 1U : 0U;
    out->window_can_be_key = host.window.canBecomeKeyWindow ? 1U : 0U;
    out->application_active = NSApp.isActive ? 1U : 0U;
    out->application_running = NSApp.isRunning ? 1U : 0U;
    out->activation_policy_set = host.activationPolicySet ? 1U : 0U;
    out->activation_requested = host.activationRequested ? 1U : 0U;
    out->became_key_count = host.becameKeyCount;
    out->resigned_key_count = host.resignedKeyCount;
    return YES;
}

BOOL DBSceneHostRingSelfTest(void)
{
    DBAudioState *audio = calloc(1U, sizeof(*audio));
    if (audio == NULL || !db_audio_atomics_lock_free(audio)) { free(audio); return NO; }
    uint8_t source[(DB_RING_FRAMES + 1U) * DB_FRAME_BYTES_PER_SAMPLE];
    uint8_t output[DB_RING_FRAMES * DB_FRAME_BYTES_PER_SAMPLE];
    for (uint32_t i = 0U; i < DB_RING_FRAMES + 1U; ++i) {
        source[i * 4U] = (uint8_t)i;
        source[i * 4U + 1U] = (uint8_t)(i >> 8U);
        source[i * 4U + 2U] = source[i * 4U];
        source[i * 4U + 3U] = source[i * 4U + 1U];
    }
    uint8_t emptyOut[2U * DB_FRAME_BYTES_PER_SAMPLE] = {0xa5U,0xa5U,0xa5U,0xa5U,0xa5U,0xa5U,0xa5U,0xa5U};
    uint64_t first = UINT64_MAX;
    BOOL ok = db_ring_read(audio, emptyOut, 2U, &first, NULL) == 0U && first == UINT64_MAX &&
        memcmp(emptyOut, (uint8_t[8U]){0U}, sizeof(emptyOut)) == 0 &&
        atomic_load_explicit(&audio->underrun_frames, memory_order_relaxed) == 2U &&
        db_ring_write(audio, source, DB_RING_FRAMES, 0U) == DB_RING_FRAMES &&
        db_ring_write(audio, &source[DB_RING_FRAMES * 4U], 1U, DB_RING_FRAMES) == 0U &&
        atomic_load_explicit(&audio->dropped_frames, memory_order_relaxed) == 1U;
    memset(source, 0xff, sizeof(source));
    ok = ok && db_ring_read(audio, output, 1024U, &first, NULL) == 1024U && first == 0U &&
        output[0] == 0U && output[1] == 0U && output[2] == 0U && output[3] == 0U;
    for (uint32_t frame = 0U; ok && frame < 1024U; ++frame) {
        uint8_t low = (uint8_t)frame;
        uint8_t high = (uint8_t)(frame >> 8U);
        const uint8_t *sample = &output[(size_t)frame * DB_FRAME_BYTES_PER_SAMPLE];
        ok = sample[0] == low && sample[1] == high && sample[2] == low && sample[3] == high;
    }
    uint8_t wrap[1024U * 4U];
    for (uint32_t i = 0U; i < 1024U; ++i) {
        wrap[i * 4U] = (uint8_t)(i + 11U);
        wrap[i * 4U + 1U] = (uint8_t)((i + 11U) >> 8U);
        wrap[i * 4U + 2U] = wrap[i * 4U];
        wrap[i * 4U + 3U] = wrap[i * 4U + 1U];
    }
    ok = ok && db_ring_write(audio, wrap, 1024U, 2048U) == 1024U;
    ok = ok && db_ring_read(audio, output, 2048U, &first, NULL) == 2048U && first == 1024U;
    ok = ok && output[1024U * 4U] == 11U && output[1024U * 4U + 1U] == 0U;
    uint8_t partial[2U * 4U] = {1U,2U,3U,4U,5U,6U,7U,8U};
    uint8_t partialOut[4U * 4U];
    ok = ok && db_ring_write(audio, partial, 2U, 3000U) == 2U;
    memset(partial, 0xee, sizeof(partial));
    memset(partialOut, 0xa5, sizeof(partialOut));
    ok = ok && db_ring_read(audio, partialOut, 4U, &first, NULL) == 2U && first == 3000U &&
        memcmp(partialOut, (uint8_t[]){1U,2U,3U,4U,5U,6U,7U,8U}, 8U) == 0 &&
        memcmp(&partialOut[8], (uint8_t[8]){0U}, 8U) == 0;
    ok = ok && atomic_load_explicit(&audio->underrun_frames, memory_order_relaxed) == 4U;
    atomic_store_explicit(&audio->head, UINT32_MAX - 3U, memory_order_relaxed);
    atomic_store_explicit(&audio->tail, UINT32_MAX - 3U, memory_order_relaxed);
    ok = ok && db_ring_write(audio, wrap, 8U, 7000U) == 8U &&
        db_ring_read(audio, output, 8U, &first, NULL) == 8U && first == 7000U &&
        memcmp(output, wrap, 8U * DB_FRAME_BYTES_PER_SAMPLE) == 0;
    /* Fill, drop one producer frame, drain part, then accept newer data. The
     * next read crosses the resulting sample-index gap without losing tags. */
    atomic_store_explicit(&audio->head, 0U, memory_order_relaxed);
    atomic_store_explicit(&audio->tail, 0U, memory_order_relaxed);
    uint64_t indices[DB_RING_FRAMES];
    ok = ok && db_ring_write(audio, source, DB_RING_FRAMES, 0U) == DB_RING_FRAMES &&
        db_ring_write(audio, wrap, 1U, 2048U) == 0U &&
        db_ring_read(audio, output, 1024U, &first, NULL) == 1024U &&
        db_ring_write(audio, wrap, 1024U, 2049U) == 1024U &&
        db_ring_read(audio, output, DB_RING_FRAMES, &first, indices) == DB_RING_FRAMES;
    for (uint32_t i = 0U; ok && i < DB_RING_FRAMES; ++i)
        ok = indices[i] == (i < 1024U ? UINT64_C(1024) + i : UINT64_C(2049) + i - 1024U);
    free(audio);
    return ok;
}

#ifndef DB_HOST_SELFTEST
static NSString *db_sha256_file(NSString *path)
{
    NSInputStream *stream = [NSInputStream inputStreamWithFileAtPath:path];
    if (stream == nil) return nil;
    [stream open];
    CC_SHA256_CTX context;
    CC_SHA256_Init(&context);
    uint8_t buffer[16384];
    NSInteger count = 0;
    while ((count = [stream read:buffer maxLength:sizeof(buffer)]) > 0)
        CC_SHA256_Update(&context, buffer, (CC_LONG)count);
    [stream close];
    if (count < 0) return nil;
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digest, &context);
    NSMutableString *hex = [NSMutableString stringWithCapacity:CC_SHA256_DIGEST_LENGTH * 2U];
    for (size_t i = 0U; i < CC_SHA256_DIGEST_LENGTH; ++i)
        [hex appendFormat:@"%02x", digest[i]];
    return hex;
}

static void db_show_startup_error(NSError *error)
{
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"Dreamblast could not start";
    alert.informativeText = error.localizedDescription ?: @"The selected guest image could not be loaded.";
    alert.alertStyle = NSAlertStyleCritical;
    [alert runModal];
}

@interface DBHostSmokeRun : NSObject
@property(nonatomic, strong) DBSceneHost *host;
@property(nonatomic, copy) NSString *reportPath;
@property(nonatomic, copy) NSString *runID;
@property(nonatomic, copy) NSString *fixturePath;
@property(nonatomic, copy) NSString *fixtureMode;
@property(nonatomic, assign) double deadline;
@end

static int db_smoke_exit_status = 1;

@implementation DBHostSmokeRun
- (void)finish:(NSTimer *)timer
{
    (void)timer;
    DBSceneHostUpdate(self.host);
    DBSceneHostFocusObservation focus = {0};
    DBSceneHostLifecycleObservation life = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    (void)DBSceneHostGetLifecycleObservation(self.host, &life);
    const char *executable = NSBundle.mainBundle.executablePath.fileSystemRepresentation;
    NSDictionary *interactiveGuestEvidence = @{};
#ifdef DB_INTERACTIVE_HOST
    DBSceneHostInteractiveObservation interactive = {0};
    uint16_t rawPixel = 0U;
    const BOOL hasInteractive = DBSceneHostGetInteractiveObservation(self.host, &interactive);
    const BOOL rawPixelAvailable = DBSceneHostReadRawPixel(self.host, 72U, 72U, &rawPixel);
    interactiveGuestEvidence = @{
        @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256,
        @"poll": @(interactive.poll), @"sampled": @(interactive.sampled), @"busy": @(interactive.busy),
        @"retired": @(interactive.retired), @"has_progress": @(hasInteractive),
        @"raw_pixel_available": @(rawPixelAvailable), @"raw_pixel": @(rawPixel)
    };
#endif
    AudioQueueParameterValue volume = -1.0f;
    OSStatus volumeStatus = self.host.audio != NULL && self.host.audio->queue != NULL ?
        AudioQueueGetParameter(self.host.audio->queue, kAudioQueueParam_Volume, &volume) : (OSStatus)-1;
    DBSceneHostClose(self.host);
    DBSceneHostLifecycleObservation afterClose = {0};
    (void)DBSceneHostGetLifecycleObservation(self.host, &afterClose);
    NSMutableDictionary *record = [@{
        @"run_id": self.runID,
        @"pid": @(getpid()),
        @"build_id": @EXPECTED_BUILD_ID,
        @"api_revision": @(DB_API_REVISION),
        @"fixture_mode": self.fixtureMode,
        @"fixture_sha256": db_sha256_file(self.fixturePath) ?: @"",
        @"executable_sha256": executable != NULL ? (db_sha256_file([NSString stringWithUTF8String:executable]) ?: @"") : @"",
        @"window_visible": @(focus.window_visible),
        @"window_key": @(focus.window_key),
        @"application_active": @(focus.application_active),
        @"quiet_requested": @(self.host.quietQueue),
        @"queue_volume_status": @(volumeStatus),
        @"queue_volume": @(volume),
        @"callback_entries": @(afterClose.callback_entries),
        @"callback_exits": @(afterClose.callback_exits),
        @"callbacks_balanced_at_dispose": @(afterClose.callbacks_balanced_at_dispose),
        @"synchronous_dispose_succeeded": @(afterClose.synchronous_dispose_succeeded),
        @"queue_disposals": @(afterClose.queue_disposals),
        @"stop_status": @(afterClose.stop_status),
        @"dispose_status": @(afterClose.dispose_status)
    } mutableCopy];
#ifdef DB_INTERACTIVE_HOST
    record[@"interactive_guest"] = interactiveGuestEvidence;
#endif
    NSError *error = nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingPrettyPrinted error:&error];
    BOOL wrote = data != nil && [data writeToFile:self.reportPath options:NSDataWritingAtomic error:&error];
    if (!wrote) {
        (void)fprintf(stderr, "SMOKE_REPORT: %s\n", error.localizedDescription.UTF8String ?: "could not write report");
    } else {
        (void)printf("SMOKE_REPORT: %s\n", self.reportPath.fileSystemRepresentation);
    }
#ifdef DB_TESTCARD_HOST
    /* The silent test-card queue may never enter the audio callback; callback
     * entries are recorded as an observation rather than required for validity. */
    (void)life;
    BOOL valid = wrote && focus.window_visible != 0U &&
        [record[@"fixture_sha256"] length] == 64U && [record[@"executable_sha256"] length] == 64U &&
        afterClose.synchronous_dispose_succeeded != 0U && afterClose.callbacks_balanced_at_dispose != 0U;
#else
    BOOL valid = wrote && focus.window_visible != 0U && life.callback_entries != 0U &&
        [record[@"fixture_sha256"] length] == 64U && [record[@"executable_sha256"] length] == 64U &&
        afterClose.synchronous_dispose_succeeded != 0U && afterClose.callbacks_balanced_at_dispose != 0U;
#endif
#ifdef DB_INTERACTIVE_HOST
    NSDictionary *interactiveRecord = record[@"interactive_guest"];
    valid = valid && [interactiveRecord[@"image_sha256"] isEqualToString:@DB_INTERACTIVE_GUEST_SHA256] &&
        [interactiveRecord[@"has_progress"] boolValue] && [interactiveRecord[@"poll"] unsignedIntValue] != 0U &&
        [interactiveRecord[@"sampled"] unsignedIntValue] == UINT32_C(0xffff) &&
        [interactiveRecord[@"busy"] unsignedIntValue] == 0U && [interactiveRecord[@"raw_pixel_available"] boolValue] &&
        [interactiveRecord[@"raw_pixel"] unsignedShortValue] == UINT16_C(0x07e0);
#endif
    [NSApp stop:nil];
    db_smoke_exit_status = valid ? 0 : 1;
    NSEvent *wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0
        context:nil subtype:0 data1:0 data2:0];
    if (wake != nil) [NSApp postEvent:wake atStart:YES];
}
@end

int main(int argc, const char *argv[])
{
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n");
        return 73;
    }
    @autoreleasepool {
        NSString *fixtureOverride = nil;
        NSString *smokeReport = nil;
        NSString *runID = nil;
        BOOL quietSmoke = NO;
        unsigned long smokeMS = 0UL;
        BOOL seenFixture = NO, seenReport = NO, seenRunID = NO, seenSmokeMS = NO, seenQuiet = NO;
        for (int i = 1; i < argc; ++i) {
            if (strcmp(argv[i], "--fixture") == 0 && i + 1 < argc) {
                const char *value = argv[++i];
                if (seenFixture || value == NULL || strlen(value) == 0U || strlen(value) > 4096U) {
                    (void)fprintf(stderr, "USAGE: --fixture requires one path of 1..4096 bytes\n"); return 64;
                }
                seenFixture = YES;
                fixtureOverride = [NSString stringWithUTF8String:value];
                if (fixtureOverride == nil) { (void)fprintf(stderr, "USAGE: --fixture path is not UTF-8\n"); return 64; }
            }
            else if (strcmp(argv[i], "--smoke-report") == 0 && i + 1 < argc) {
                const char *value = argv[++i];
                if (seenReport || value == NULL || strlen(value) == 0U || strlen(value) > 4096U) {
                    (void)fprintf(stderr, "USAGE: --smoke-report requires one bounded path\n"); return 64;
                }
                seenReport = YES;
                smokeReport = [NSString stringWithUTF8String:value];
                if (smokeReport == nil) { (void)fprintf(stderr, "USAGE: smoke report path is not UTF-8\n"); return 64; }
            }
            else if (strcmp(argv[i], "--report-run-id") == 0 && i + 1 < argc) {
                const char *value = argv[++i];
                if (seenRunID || value == NULL || strlen(value) != 32U) {
                    (void)fprintf(stderr, "USAGE: --report-run-id requires one 32-character ID\n"); return 64;
                }
                for (size_t j = 0U; j < 32U; ++j)
                    if (!((value[j] >= '0' && value[j] <= '9') || (value[j] >= 'a' && value[j] <= 'f'))) {
                        (void)fprintf(stderr, "USAGE: report run ID must be lowercase hexadecimal\n"); return 64;
                    }
                seenRunID = YES;
                runID = [NSString stringWithUTF8String:value];
            }
            else if (strcmp(argv[i], "--smoke-ms") == 0 && i + 1 < argc) {
                if (seenSmokeMS) { (void)fprintf(stderr, "USAGE: --smoke-ms may be specified once\n"); return 64; }
                char *end = NULL;
                unsigned long parsed = strtoul(argv[++i], &end, 10);
                if (end == argv[i] || *end != '\0' || parsed < 500UL || parsed > 5000UL) {
                    (void)fprintf(stderr, "USAGE: --smoke-ms must be 500..5000\n"); return 64;
                }
                seenSmokeMS = YES;
                smokeMS = parsed;
            } else if (strcmp(argv[i], "--quiet-smoke") == 0) {
                if (seenQuiet) { (void)fprintf(stderr, "USAGE: --quiet-smoke may be specified once\n"); return 64; }
                seenQuiet = YES;
                quietSmoke = YES;
            }
            else if (strcmp(argv[i], "--help") == 0) {
                (void)puts("Dreamblast local host [--fixture PATH] [--quiet-smoke --smoke-ms 500..5000 --smoke-report PATH --report-run-id ID]");
                return 0;
            } else { (void)fprintf(stderr, "USAGE: unknown or incomplete argument\n"); return 64; }
        }
        if ((smokeReport != nil) != (runID != nil) || (smokeReport != nil && smokeMS == 0UL) ||
            (quietSmoke && smokeReport == nil) || (smokeReport != nil && runID.length != 32U) ||
            (seenSmokeMS && smokeReport == nil)) {
            (void)fprintf(stderr, "USAGE: incomplete smoke report options\n"); return 64;
        }
        (void)[NSApplication sharedApplication];
        NSError *error = nil;
#if defined(DB_TESTCARD_HOST)
        NSString *fixture = fixtureOverride ?: [[NSBundle mainBundle] pathForResource:@"guest" ofType:@"bin"];
#elif defined(DB_INTERACTIVE_HOST)
        NSString *fixture = fixtureOverride ?: [[NSBundle mainBundle] pathForResource:@"guest" ofType:@"bin"];
#else
        NSString *fixture = fixtureOverride ?: [[NSBundle mainBundle] pathForResource:@"interactive" ofType:@"bin"];
#endif
        DBSceneHost *host = DBSceneHostCreate(fixture, &error);
        if (host == nil || error != nil) {
            if (error == nil) error = [NSError errorWithDomain:@"DreamblastSceneHost" code:1
                userInfo:@{NSLocalizedDescriptionKey: @"The bundled guest fixture is missing or invalid."}];
            (void)fprintf(stderr, "INITIALIZATION: %s\n", error.localizedDescription.UTF8String);
            if (!quietSmoke) db_show_startup_error(error);
            return 1;
        }
        (void)DBSceneHostStart(host, YES, quietSmoke);
        if (smokeReport != nil) {
            host.backgroundSmoke = YES;
            DBHostSmokeRun *smoke = [[DBHostSmokeRun alloc] init];
            smoke.host = host;
            smoke.reportPath = smokeReport;
            smoke.runID = runID;
            smoke.fixturePath = fixture;
            smoke.fixtureMode = fixtureOverride != nil ? @"override" : @"bundle_default";
            [NSTimer scheduledTimerWithTimeInterval:(NSTimeInterval)smokeMS / 1000.0 target:smoke
                selector:@selector(finish:) userInfo:nil repeats:NO];
            NSString *executable = NSBundle.mainBundle.executablePath;
            NSDictionary *handshake = @{ @"status": @"running", @"run_id": runID,
                @"pid": @(getpid()), @"executable_sha256": executable != nil ?
                    (db_sha256_file(executable) ?: @"") : @"" };
            NSData *handshakeData = [NSJSONSerialization dataWithJSONObject:handshake
                options:NSJSONWritingSortedKeys error:nil];
            if (handshakeData != nil) (void)[handshakeData writeToFile:smokeReport
                options:NSDataWritingAtomic error:nil];
        }
        [NSApp run];
        if (smokeReport == nil) DBSceneHostClose(host);
        else if (db_smoke_exit_status != 0) return db_smoke_exit_status;
    }
    return 0;
}
#endif
