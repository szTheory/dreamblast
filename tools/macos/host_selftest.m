#import "SceneHost.h"

#import <CoreGraphics/CoreGraphics.h>
#import <CommonCrypto/CommonDigest.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <dreamblast/dreamblast.h>
#import <math.h>
#import <stdio.h>
#import <stdlib.h>
#import <string.h>
#import <sys/resource.h>
#import <time.h>
#import <unistd.h>

@interface DBHostSelfTest : NSObject
@property(nonatomic, strong) DBSceneHost *host;
@property(nonatomic, strong) NSTimer *timer;
@property(nonatomic, strong) NSMutableArray<NSString *> *failureMessages;
@property(nonatomic, strong) NSMutableDictionary<NSString *, NSDictionary *> *renderDiagnostics;
@property(nonatomic, strong) NSMutableDictionary<NSString *, NSDictionary *> *uiDiagnostics;
@property(nonatomic, strong) NSMutableDictionary<NSString *, NSDictionary *> *failureDiagnostics;
@property(nonatomic, strong) NSMutableDictionary<NSString *, id> *windowCaptureDiagnostics;
@property(nonatomic, copy) NSString *captureUnavailableReason;
@property(nonatomic, copy) NSString *captureCheckpoint;
@property(nonatomic, strong) NSWindow *focusSinkWindow;
@property(nonatomic, assign) CGImageRef neutralImage;
@property(nonatomic, strong) NSString *reportPath;
@property(nonatomic, strong) NSString *runID;
@property(nonatomic, strong) NSString *testMode;
@property(nonatomic) NSInteger step;
@property(nonatomic) NSInteger failures;
@property(nonatomic) uint32_t expectedEventCount;
@property(nonatomic) uint32_t expectedDispatchedEventCount;
@property(nonatomic) uint32_t focusResignBaseline;
@property(nonatomic) uint32_t focusBecomeBaseline;
@property(nonatomic) uint32_t resetCountBaseline;
@property(nonatomic) CFAbsoluteTime deadline;
@property(nonatomic) CFAbsoluteTime started;
@property(nonatomic) uint64_t monotonicStartNs;
@property(nonatomic) uint64_t unixStartNs;
@property(nonatomic) uint64_t processStartUnixNs;
@property(nonatomic) int exitCode;
@property(nonatomic) BOOL hostStage;
@property(nonatomic) BOOL failureChecksStarted;
@property(nonatomic) BOOL apiAudioRecoveryPending;
@property(nonatomic) BOOL ringSelfTestPassed;
@property(nonatomic) BOOL capturePending;
@property(nonatomic) NSUInteger captureGeneration;
@property(nonatomic) CFAbsoluteTime captureDeadline;
- (void)tick:(NSTimer *)timer;
- (void)checkWindowUIContract;
- (BOOL)recordFocusAvailability:(NSString *)checkpoint;
- (void)checkCanvasGeometry;
- (void)checkAppKitCanvas:(BOOL)pressed;
- (void)runFailureChecks;
- (void)checkAudioSetupFailure:(DBSceneHostTestFailurePoint)point name:(NSString *)name expectsPartialCleanup:(BOOL)partial;
- (void)checkStatusFits:(NSString *)name;
- (BOOL)beginWindowCaptureAtCheckpoint:(NSString *)checkpoint;
- (void)continueAfterNeutralCaptureAtTime:(CFAbsoluteTime)now;
- (void)continueAfterPressedCaptureAtTime:(CFAbsoluteTime)now;
- (void)expireWindowCapture;
@end

typedef struct DBHostBitmap {
    uint8_t *data;
    size_t stride;
    size_t width;
    size_t height;
} DBHostBitmap;

static uint64_t hostClockNanoseconds(clockid_t clockID)
{
    struct timespec value = {0, 0};
    if (clock_gettime(clockID, &value) != 0 || value.tv_sec < 0 || value.tv_nsec < 0) return 0U;
    return (uint64_t)value.tv_sec * UINT64_C(1000000000) + (uint64_t)value.tv_nsec;
}

static BOOL renderCanvasBitmap(DBSceneHost *host, CGFloat pointWidth, CGFloat pointHeight,
    CGFloat backingScale, DBHostBitmap *bitmap)
{
    if (pointWidth <= 0.0 || pointHeight <= 0.0 || backingScale <= 0.0) return NO;
    const size_t width = (size_t)llround(pointWidth * backingScale);
    const size_t height = (size_t)llround(pointHeight * backingScale);
    const size_t stride = width * 4U;
    if (host == nil || bitmap == NULL) return NO;
    memset(bitmap, 0, sizeof(*bitmap));
    uint8_t *data = calloc(height, stride);
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    if (data == NULL || colorSpace == NULL) { free(data); if (colorSpace != NULL) CGColorSpaceRelease(colorSpace); return NO; }
    CGContextRef context = CGBitmapContextCreate(data, width, height, 8U, stride, colorSpace,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(colorSpace);
    if (context == NULL) { free(data); return NO; }
    CGContextScaleCTM(context, backingScale, backingScale);
    BOOL rendered = DBSceneHostDrawCanvasForSelfTest(host, context, CGRectMake(0.0, 0.0, pointWidth, pointHeight));
    CGContextFlush(context);
    CGContextRelease(context);
    if (!rendered) { free(data); return NO; }
    bitmap->data = data;
    bitmap->stride = stride;
    bitmap->width = width;
    bitmap->height = height;
    return YES;
}

static BOOL readBitmapPixel(const DBHostBitmap *bitmap, size_t x, size_t y, uint8_t rgba[4])
{
    if (bitmap == NULL || bitmap->data == NULL || rgba == NULL || x >= bitmap->width || y >= bitmap->height) return NO;
    memcpy(rgba, bitmap->data + y * bitmap->stride + x * 4U, 4U);
    return YES;
}

static void releaseBitmap(DBHostBitmap *bitmap)
{
    if (bitmap != NULL) {
        free(bitmap->data);
        memset(bitmap, 0, sizeof(*bitmap));
    }
}

static void writeInitializationFailure(NSString *path, NSString *detail)
{
    NSDictionary *report = @{@"success": @NO, @"failures": @[detail]};
    NSError *error = nil;
    NSData *json = [NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingSortedKeys error:&error];
    if (json != nil && path != nil) (void)[json writeToFile:path options:NSDataWritingAtomic error:nil];
}

static NSString *nativeExecutableSHA256(void)
{
    NSString *path = NSBundle.mainBundle.executablePath;
    NSInputStream *stream = path != nil ? [NSInputStream inputStreamWithFileAtPath:path] : nil;
    if (stream == nil) return @"";
    [stream open];
    CC_SHA256_CTX context;
    CC_SHA256_Init(&context);
    uint8_t buffer[16384];
    NSInteger count = 0;
    while ((count = [stream read:buffer maxLength:sizeof(buffer)]) > 0)
        CC_SHA256_Update(&context, buffer, (CC_LONG)count);
    [stream close];
    if (count < 0) return @"";
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digest, &context);
    NSMutableString *hex = [NSMutableString stringWithCapacity:CC_SHA256_DIGEST_LENGTH * 2U];
    for (size_t i = 0U; i < CC_SHA256_DIGEST_LENGTH; ++i) [hex appendFormat:@"%02x", digest[i]];
    return hex;
}

static void writeNativeHandshake(NSString *path, NSString *runID)
{
    NSDictionary *handshake = @{ @"status": @"running", @"run_id": runID ?: @"",
        @"pid": @(getpid()), @"executable_sha256": nativeExecutableSHA256() };
    NSData *data = [NSJSONSerialization dataWithJSONObject:handshake options:NSJSONWritingSortedKeys error:nil];
    if (data != nil && path != nil) (void)[data writeToFile:path options:NSDataWritingAtomic error:nil];
}

static NSString *captureRGBAHex(const uint8_t rgba[4])
{
    return [NSString stringWithFormat:@"%02x%02x%02x%02x", rgba[0], rgba[1], rgba[2], rgba[3]];
}

static BOOL capturePixel(CFDataRef data, size_t stride, size_t width, size_t height,
    size_t x, size_t y, uint8_t rgba[4])
{
    if (data == NULL || rgba == NULL || x >= width || y >= height || stride < width * 4U) return NO;
    const size_t offset = y * stride + x * 4U;
    if (offset > (size_t)CFDataGetLength(data) || (size_t)CFDataGetLength(data) - offset < 4U) return NO;
    const uint8_t *bytes = CFDataGetBytePtr(data) + offset;
    rgba[0] = bytes[2]; rgba[1] = bytes[1]; rgba[2] = bytes[0]; rgba[3] = bytes[3];
    return YES;
}

static BOOL captureIsOpaqueBlack(const uint8_t rgba[4])
{
    return rgba[0] <= 32U && rgba[1] <= 32U && rgba[2] <= 32U && rgba[3] >= 240U;
}

static BOOL captureTileMatches(const uint8_t rgba[4], BOOL pressed)
{
    return rgba[3] >= 240U && (pressed
        ? (rgba[0] >= 192U && rgba[0] >= rgba[1] + 64U && rgba[0] >= rgba[2] + 64U)
        : (rgba[1] >= 192U && rgba[1] >= rgba[0] + 64U && rgba[1] >= rgba[2] + 64U));
}

@implementation DBHostSelfTest
- (void)storeCaptureUnavailable:(NSString *)checkpoint reason:(NSString *)reason
{
    self.windowCaptureDiagnostics[checkpoint] = @{ @"status": @"unavailable", @"reason": reason };
}

- (void)recordCaptureFailure:(NSString *)checkpoint reason:(NSString *)reason
    windowID:(CGWindowID)windowID geometry:(NSDictionary *)geometry samples:(NSDictionary *)samples digest:(NSString *)digest
{
    NSMutableDictionary *result = [@{ @"status": @"executed_fail", @"reason": reason ?: @"capture_failed",
        @"pid": @(getpid()) } mutableCopy];
    if (windowID != 0U) result[@"window_id"] = @(windowID);
    if (geometry != nil) result[@"geometry"] = geometry;
    if (samples != nil) result[@"samples"] = samples;
    if (digest != nil) result[@"sha256"] = digest;
    self.windowCaptureDiagnostics[checkpoint] = result;
    const char *name = [checkpoint isEqualToString:@"neutral"] ? "OWN_WINDOW_CAPTURE_NEUTRAL" :
        "OWN_WINDOW_CAPTURE_PRESSED";
    NSString *detail = [result[@"reason"] isKindOfClass:NSString.class] ? result[@"reason"] : @"capture_failed";
    [self check:NO name:name expected:"independent captured own-window tile/background pixels before the bounded deadline"
        actual:detail.UTF8String];
}

- (BOOL)inspectCapturedImage:(CGImageRef)image checkpoint:(NSString *)checkpoint
    window:(NSWindow *)window windowID:(CGWindowID)windowID
{
    if (image == NULL || window == nil) {
        [self recordCaptureFailure:checkpoint reason:@"capture_image_missing" windowID:windowID geometry:nil samples:nil digest:nil];
        return NO;
    }
    const size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
    const size_t stride = CGImageGetBytesPerRow(image);
    if (width == 0U || height == 0U || width > 2048U || height > 2048U || stride < width * 4U ||
        height > SIZE_MAX / stride || stride * height > 16U * 1024U * 1024U ||
        CGImageGetBitsPerComponent(image) != 8U || CGImageGetBitsPerPixel(image) != 32U ||
        (CGImageGetBitmapInfo(image) & kCGBitmapByteOrderMask) != kCGBitmapByteOrder32Little) {
        [self recordCaptureFailure:checkpoint reason:@"capture_geometry_invalid" windowID:windowID geometry:nil samples:nil digest:nil];
        return NO;
    }
    CGDataProviderRef provider = CGImageGetDataProvider(image);
    CFDataRef data = provider != NULL ? CGDataProviderCopyData(provider) : NULL;
    if (data == NULL || (size_t)CFDataGetLength(data) != stride * height) {
        if (data != NULL) CFRelease(data);
        [self recordCaptureFailure:checkpoint reason:@"capture_bitmap_bytes_invalid" windowID:windowID geometry:nil samples:nil digest:nil];
        return NO;
    }

    NSView *canvas = DBSceneHostCanvas(self.host);
    const NSRect frame = window.frame;
    const NSRect content = [NSWindow contentRectForFrameRect:frame styleMask:window.styleMask];
    const CGFloat scaleX = (CGFloat)width / NSWidth(frame);
    const CGFloat scaleY = (CGFloat)height / NSHeight(frame);
    const CGFloat contentTop = NSMaxY(frame) - NSMaxY(content);
    const CGFloat canvasLeft = NSMinX(content) - NSMinX(frame) + NSMinX(canvas.frame);
    const CGFloat canvasTop = contentTop + NSHeight(content) - NSMaxY(canvas.frame);
    const CGFloat tileX = canvasLeft + 144.0;
    const CGFloat tileYTop = canvasTop + NSHeight(canvas.frame) - 144.0;
    const CGFloat backgroundX = canvasLeft + 64.0;
    const CGFloat backgroundYTop = canvasTop + NSHeight(canvas.frame) - 64.0;
    BOOL geometryValid = isfinite(scaleX) && isfinite(scaleY) && scaleX >= 0.5 && scaleX <= 4.0 &&
        scaleY >= 0.5 && scaleY <= 4.0 && fabs(scaleX - scaleY) <= MAX(0.01, MAX(scaleX, scaleY) * 0.02) &&
        NSWidth(content) > 0.0 && NSHeight(content) > 0.0 && NSWidth(canvas.frame) == 640.0 &&
        NSHeight(canvas.frame) == 480.0 && tileX >= 0.0 && tileYTop >= 0.0 &&
        backgroundX >= 0.0 && backgroundYTop >= 0.0;
    size_t tilePixelX = geometryValid ? (size_t)floor(tileX * scaleX) : width;
    size_t tilePixelY = geometryValid ? (size_t)floor(tileYTop * scaleY) : height;
    size_t backgroundPixelX = geometryValid ? (size_t)floor(backgroundX * scaleX) : width;
    size_t backgroundPixelY = geometryValid ? (size_t)floor(backgroundYTop * scaleY) : height;
    uint8_t tile[4] = {0U, 0U, 0U, 0U}, background[4] = {0U, 0U, 0U, 0U};
    BOOL samplesValid = geometryValid && capturePixel(data, stride, width, height, tilePixelX, tilePixelY, tile) &&
        capturePixel(data, stride, width, height, backgroundPixelX, backgroundPixelY, background);
    NSDictionary *samples = @{ @"tile_rgba": captureRGBAHex(tile), @"background_rgba": captureRGBAHex(background) };
    CC_SHA256_CTX hashContext;
    CC_SHA256_Init(&hashContext);
    CC_SHA256_Update(&hashContext, CFDataGetBytePtr(data), (CC_LONG)CFDataGetLength(data));
    uint8_t digestBytes[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256_Final(digestBytes, &hashContext);
    NSMutableString *digest = [NSMutableString stringWithCapacity:CC_SHA256_DIGEST_LENGTH * 2U];
    for (size_t index = 0U; index < CC_SHA256_DIGEST_LENGTH; ++index) [digest appendFormat:@"%02x", digestBytes[index]];
    CFRelease(data);
    NSDictionary *geometry = @{ @"image_width": @(width), @"image_height": @(height),
        @"scale_x": @(scaleX), @"scale_y": @(scaleY), @"window_width_points": @(NSWidth(frame)),
        @"window_height_points": @(NSHeight(frame)), @"content_top_points": @(contentTop),
        @"canvas_left_points": @(canvasLeft), @"canvas_top_points": @(canvasTop),
        @"canvas_width_points": @(NSWidth(canvas.frame)), @"canvas_height_points": @(NSHeight(canvas.frame)) };
    BOOL pressed = [checkpoint isEqualToString:@"pressed"];
    BOOL passed = samplesValid && captureTileMatches(tile, pressed) && captureIsOpaqueBlack(background);
    if (!geometryValid) {
        [self recordCaptureFailure:checkpoint reason:@"capture_geometry_invalid" windowID:windowID geometry:geometry samples:samples digest:digest];
        return NO;
    }
    if (!samplesValid) {
        [self recordCaptureFailure:checkpoint reason:@"capture_sample_outside_image" windowID:windowID geometry:geometry samples:samples digest:digest];
        return NO;
    }
    if (!passed) {
        [self recordCaptureFailure:checkpoint reason:@"capture_wrong_pixels" windowID:windowID geometry:geometry samples:samples digest:digest];
        return NO;
    }
    self.windowCaptureDiagnostics[checkpoint] = @{ @"status": @"executed_pass", @"pid": @(getpid()),
        @"window_id": @(windowID), @"geometry": geometry, @"samples": samples, @"sha256": digest };
    return YES;
}

- (void)completeWindowCapture:(CGImageRef)image error:(NSError *)error windowID:(CGWindowID)windowID
    checkpoint:(NSString *)checkpoint token:(NSUInteger)token
{
    if (!self.capturePending || token != self.captureGeneration) return;
    self.capturePending = NO;
    if (error != nil || image == NULL) {
        [self recordCaptureFailure:checkpoint reason:@"screenshot_callback_error" windowID:windowID geometry:nil samples:nil digest:nil];
        return;
    }
    (void)[self inspectCapturedImage:image checkpoint:checkpoint window:DBSceneHostWindow(self.host) windowID:windowID];
}

- (BOOL)beginWindowCaptureAtCheckpoint:(NSString *)checkpoint
{
    if (!self.hostStage) return NO;
    if (self.captureUnavailableReason != nil) {
        [self storeCaptureUnavailable:checkpoint reason:self.captureUnavailableReason];
        return NO;
    }
    if (@available(macOS 14.0, *)) {
        if (!CGPreflightScreenCaptureAccess()) {
            self.captureUnavailableReason = @"screen_capture_access_denied";
            [self storeCaptureUnavailable:checkpoint reason:self.captureUnavailableReason];
            return NO;
        }
        NSWindow *window = DBSceneHostWindow(self.host);
        const CGWindowID expectedWindowID = (CGWindowID)window.windowNumber;
        if (expectedWindowID == 0U || !window.isVisible) {
            self.captureUnavailableReason = @"own_window_not_found";
            [self storeCaptureUnavailable:checkpoint reason:self.captureUnavailableReason];
            return NO;
        }
        self.capturePending = YES;
        self.captureCheckpoint = checkpoint;
        self.captureGeneration += 1U;
        const NSUInteger token = self.captureGeneration;
        self.captureDeadline = CFAbsoluteTimeGetCurrent() + 2.0;
        [SCShareableContent getShareableContentExcludingDesktopWindows:YES onScreenWindowsOnly:YES
            completionHandler:^(SCShareableContent *content, NSError *lookupError) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    if (!self.capturePending || token != self.captureGeneration) return;
                    if (lookupError != nil || content == nil) {
                        self.capturePending = NO;
                        [self recordCaptureFailure:checkpoint reason:@"own_window_lookup_failed"
                            windowID:expectedWindowID geometry:nil samples:nil digest:nil];
                        return;
                    }
                    SCWindow *matched = nil;
                    for (SCWindow *candidate in content.windows) {
                        if (candidate.windowID == expectedWindowID && candidate.owningApplication.processID == getpid()) {
                            matched = candidate;
                            break;
                        }
                    }
                    if (matched == nil) {
                        self.capturePending = NO;
                        self.captureUnavailableReason = @"own_window_not_found";
                        [self storeCaptureUnavailable:checkpoint reason:self.captureUnavailableReason];
                        return;
                    }
                    SCContentFilter *filter = [[SCContentFilter alloc] initWithDesktopIndependentWindow:matched];
                    SCStreamConfiguration *configuration = [[SCStreamConfiguration alloc] init];
                    const double pixelScale = filter.pointPixelScale;
                    const double requestedWidth = ceil(NSWidth(matched.frame) * pixelScale);
                    const double requestedHeight = ceil(NSHeight(matched.frame) * pixelScale);
                    if (filter == nil || !isfinite(pixelScale) || pixelScale <= 0.0 ||
                        requestedWidth <= 0.0 || requestedHeight <= 0.0 || requestedWidth > 2048.0 ||
                        requestedHeight > 2048.0 || requestedWidth * requestedHeight > 4.0 * 1024.0 * 1024.0) {
                        self.capturePending = NO;
                        [self recordCaptureFailure:checkpoint reason:@"capture_geometry_invalid"
                            windowID:expectedWindowID geometry:nil samples:nil digest:nil];
                        return;
                    }
                    configuration.width = (size_t)requestedWidth;
                    configuration.height = (size_t)requestedHeight;
                    configuration.pixelFormat = kCVPixelFormatType_32BGRA;
                    configuration.showsCursor = NO;
                    configuration.scalesToFit = YES;
                    configuration.preservesAspectRatio = YES;
                    configuration.ignoreShadowsSingleWindow = YES;
                    [SCScreenshotManager captureImageWithFilter:filter configuration:configuration
                        completionHandler:^(CGImageRef image, NSError *captureError) {
                            CGImageRef retained = image != NULL ? CGImageRetain(image) : NULL;
                            dispatch_async(dispatch_get_main_queue(), ^{
                                [self completeWindowCapture:retained error:captureError windowID:expectedWindowID
                                    checkpoint:checkpoint token:token];
                                if (retained != NULL) CGImageRelease(retained);
                            });
                        }];
                    if ([self.testMode isEqualToString:@"capture-timeout"])
                        self.captureDeadline = CFAbsoluteTimeGetCurrent();
                });
            }];
        return YES;
    }
    self.captureUnavailableReason = @"screencapturekit_unsupported";
    [self storeCaptureUnavailable:checkpoint reason:self.captureUnavailableReason];
    return NO;
}

- (void)expireWindowCapture
{
    if (!self.capturePending) return;
    NSString *checkpoint = self.captureCheckpoint ?: @"neutral";
    self.capturePending = NO;
    self.captureGeneration += 1U;
    [self recordCaptureFailure:checkpoint reason:@"capture_deadline_expired" windowID:0U geometry:nil samples:nil digest:nil];
}

- (void)continueAfterNeutralCaptureAtTime:(CFAbsoluteTime)now
{
    self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
    self.expectedDispatchedEventCount = DBSceneHostDispatchedEventCount(self.host) + 1U;
    [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
    self.step = 1;
    self.deadline = now + 0.5;
}

- (void)continueAfterPressedCaptureAtTime:(CFAbsoluteTime)now
{
    uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
    self.expectedDispatchedEventCount = dispatched + 1U;
    [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:YES];
    self.step = 3;
    self.deadline = now + 0.5;
}

- (void)checkAppKitCanvas:(BOOL)pressed
{
    NSView *canvas = DBSceneHostCanvas(self.host);
    const uint64_t work = DBSceneHostRetired(self.host);
    const uint32_t draws = DBSceneHostCanvasDrawCount(self.host);
    NSBitmapImageRep *bitmap = [canvas bitmapImageRepForCachingDisplayInRect:canvas.bounds];
    if (bitmap != nil) [canvas cacheDisplayInRect:canvas.bounds toBitmapImageRep:bitmap];
    BOOL valid = bitmap != nil && bitmap.pixelsWide > 0 && bitmap.pixelsHigh > 0 &&
        NSWidth(canvas.bounds) > 0.0 && NSHeight(canvas.bounds) > 0.0;
    CGFloat colors[2][4] = {{0}};
    if (valid) {
        const CGFloat sx = (CGFloat)bitmap.pixelsWide / NSWidth(canvas.bounds);
        const CGFloat sy = (CGFloat)bitmap.pixelsHigh / NSHeight(canvas.bounds);
        /* Independent guest tile center and its vertical mirror, in the
         * initial 640x480 canvas. AppKit supplies the real view CTM. */
        const NSInteger x = (NSInteger)floor(144.0 * sx);
        const NSInteger ys[2] = {(NSInteger)floor(144.0 * sy), (NSInteger)floor(336.0 * sy)};
        for (size_t i = 0U; i < 2U; ++i) {
            NSColor *color = [[bitmap colorAtX:x y:ys[i]] colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
            if (color == nil) { valid = NO; break; }
            [color getRed:&colors[i][0] green:&colors[i][1] blue:&colors[i][2] alpha:&colors[i][3]];
        }
        NSData *png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        NSString *name = pressed ? @"appkit-pressed.png" : @"appkit-neutral.png";
        NSString *path = [[self.reportPath stringByDeletingLastPathComponent] stringByAppendingPathComponent:name];
        if (png != nil) (void)[png writeToFile:path atomically:YES];
    }
    NSString *name = pressed ? @"appkit_pressed" : @"appkit_neutral";
    self.renderDiagnostics[name] = @{@"bitmap_available": @(valid),
        @"pixels_wide": @(bitmap.pixelsWide), @"pixels_high": @(bitmap.pixelsHigh),
        @"tile": @[@(colors[0][0]), @(colors[0][1]), @(colors[0][2]), @(colors[0][3])],
        @"mirror": @[@(colors[1][0]), @(colors[1][1]), @(colors[1][2]), @(colors[1][3])]};
    /* AppKit's compatible cache uses the display color profile, so numeric RGB
     * may differ after ColorSync conversion. Exact source/renderer bytes are
     * asserted separately; here require the independent hue and row position. */
    const size_t channel = pressed ? 0U : 1U;
    const size_t other = pressed ? 1U : 0U;
    BOOL tile = colors[0][channel] >= 0.8 &&
        colors[0][channel] >= colors[0][other] + 0.3 &&
        colors[0][channel] >= colors[0][2] + 0.3 && colors[0][3] >= 0.999;
    BOOL mirror = colors[1][0] <= 0.001 && colors[1][1] <= 0.001 &&
        colors[1][2] <= 0.001 && colors[1][3] >= 0.999;
    [self check:valid && tile && mirror && DBSceneHostCanvasDrawCount(self.host) > draws &&
        DBSceneHostRetired(self.host) == work
        name:pressed ? "APPKIT_DRAW_PRESSED" : "APPKIT_DRAW_NEUTRAL"
        expected:"real AppKit drawRect cache keeps the guest tile at its top-origin position"
        actual:"view pixels, invocation or guest-work postcondition differs; see render diagnostics"];
}

- (void)check:(BOOL)condition name:(const char *)name expected:(const char *)expected actual:(const char *)actual
{
    if (!condition) {
        (void)fprintf(stderr, "%s: expected %s; observed %s\n", name, expected, actual);
        self.failures += 1;
        [self.failureMessages addObject:[NSString stringWithFormat:@"%s: expected %s; observed %s", name, expected, actual]];
    }
}

- (void)postKey:(NSEventType)type characters:(NSString *)characters keyCode:(unsigned short)keyCode repeat:(BOOL)repeat
{
    NSWindow *window = DBSceneHostWindow(self.host);
    NSEvent *event = [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0U
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber
        context:nil characters:characters charactersIgnoringModifiers:characters isARepeat:repeat keyCode:keyCode];
    if (event != nil) [NSApp postEvent:event atStart:NO];
}

- (void)postResetButtonClick
{
    NSWindow *window = DBSceneHostWindow(self.host);
    NSButton *button = nil;
    for (NSView *view in window.contentView.subviews)
        if ([view isKindOfClass:NSButton.class]) button = (NSButton *)view;
    if (button == nil) return;
    NSPoint point = [button convertPoint:NSMakePoint(NSMidX(button.bounds), NSMidY(button.bounds)) toView:nil];
    const NSEventType types[2] = {NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp};
    for (size_t index = 0U; index < 2U; ++index) {
        NSEvent *event = [NSEvent mouseEventWithType:types[index] location:point modifierFlags:0U
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:window.windowNumber context:nil
            eventNumber:1 clickCount:1 pressure:1.0f];
        if (event != nil) [NSApp postEvent:event atStart:NO];
    }
}

- (BOOL)recordFocusAvailability:(NSString *)checkpoint
{
    NSWindow *window = DBSceneHostWindow(self.host);
    DBSceneHostFocusObservation focus = {0U};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSMutableDictionary *states = self.uiDiagnostics[@"focus_transitions"];
    if (states == nil) {
        states = [NSMutableDictionary dictionary];
        self.uiDiagnostics[@"focus_transitions"] = states;
    }
    states[checkpoint] = @{@"application_active": @(NSApp.isActive),
        @"window_key": @(window.isKeyWindow), @"window_visible": @(window.isVisible),
        @"canvas_first_responder": @(window.firstResponder == DBSceneHostCanvas(self.host)),
        @"became_key_count": @(focus.became_key_count), @"resigned_key_count": @(focus.resigned_key_count),
        @"sink_key": @(self.focusSinkWindow.isKeyWindow),
        @"sink_can_be_key": @(self.focusSinkWindow.canBecomeKeyWindow)};
    return NSApp.isActive && window.isKeyWindow && window.isVisible &&
        window.firstResponder == DBSceneHostCanvas(self.host);
}

- (void)checkWindowUIContract
{
    NSWindow *window = DBSceneHostWindow(self.host);
    NSView *canvas = DBSceneHostCanvas(self.host);
    NSView *root = window.contentView;
    [root layoutSubtreeIfNeeded];
    NSTextField *status = nil;
    NSTextField *keyMap = nil;
    NSButton *reset = nil;
    for (NSView *view in root.subviews) {
        if ([view isKindOfClass:NSTextField.class]) {
            NSTextField *field = (NSTextField *)view;
            if ([field.stringValue isEqualToString:@"Hold Space: A · R: Reset"]) keyMap = field;
            else status = field;
        } else if ([view isKindOfClass:NSButton.class]) {
            reset = (NSButton *)view;
        }
    }
    NSSize content = root.bounds.size;
    NSSize minimum = window.contentMinSize;
    NSRect canvasFrame = canvas.frame;
    NSUInteger requiredMask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable;
    [self check:[window.title isEqualToString:@"Dreamblast — Interactive Scene"] &&
        (window.styleMask & requiredMask) == requiredMask
        name:"UI_WINDOW" expected:"fixed title and standard titled/closable/resizable chrome" actual:"window title/style differs"];
    [self check:fabs(content.width - 672.0) < 0.5 && fabs(content.height - 592.0) < 0.5 &&
        fabs(minimum.width - 512.0) < 0.5 && fabs(minimum.height - 472.0) < 0.5 &&
        fabs(canvasFrame.origin.x - 16.0) < 0.5 && fabs(canvasFrame.origin.y - 96.0) < 0.5 &&
        fabs(canvasFrame.size.width - 640.0) < 0.5 && fabs(canvasFrame.size.height - 480.0) < 0.5
        name:"UI_INITIAL_GEOMETRY" expected:"672x592 content, 512x472 minimum, 16pt inset and 640x480 canvas"
        actual:"initial window geometry differs"];
    [self check:keyMap != nil && status != nil && reset != nil && keyMap != status &&
        [reset.title isEqualToString:@"Reset"] && [[reset accessibilityLabel] isEqualToString:@"Reset"] &&
        [keyMap.accessibilityLabel isEqualToString:@"Hold Space: A · R: Reset"] &&
        [canvas.accessibilityRole isEqualToString:NSAccessibilityImageRole] &&
        [canvas.accessibilityLabel isEqualToString:@"Dreamblast guest image, 320 by 240 pixels"] &&
        !status.isEditable && status.isSelectable
        name:"UI_ACCESSIBILITY" expected:"separate accessible status/map, named image and Reset control"
        actual:"accessibility values or text-field semantics differ"];
    if (status == nil || keyMap == nil || reset == nil) return;
    [self check:fabs(NSHeight(status.frame) - 28.0) < 0.5 &&
        fabs(NSHeight(keyMap.frame) - 28.0) < 0.5 && fabs(NSHeight(reset.frame) - 28.0) < 0.5 &&
        fabs(NSMinX(status.frame) - 16.0) < 0.5 && fabs(NSMinX(keyMap.frame) - 16.0) < 0.5 &&
        fabs(NSMaxX(reset.frame) - content.width + 16.0) < 0.5 &&
        NSMaxX(keyMap.frame) + 15.5 <= NSMinX(reset.frame)
        name:"UI_CONTROL_STRIP" expected:"28pt status/map/button, 8pt row gap and 16pt insets"
        actual:"control rows overlap or have wrong dimensions"];
    NSSize initialContent = content;
    uint64_t workBeforeResize = DBSceneHostRetired(self.host);
    [window setContentSize:NSMakeSize(512.0, 472.0)];
    [root layoutSubtreeIfNeeded];
    NSRect minimumCanvas = canvas.frame;
    [self check:fabs(NSWidth(minimumCanvas) - 480.0) < 0.5 &&
        fabs(NSHeight(minimumCanvas) - 360.0) < 0.5 &&
        NSMaxX(keyMap.frame) + 15.5 <= NSMinX(reset.frame) &&
        NSMaxX(status.frame) <= 496.5 && DBSceneHostRetired(self.host) == workBeforeResize
        name:"UI_MINIMUM_LAYOUT" expected:"480x360 canvas, complete controls and no guest work on resize"
        actual:"minimum layout overlaps, clips or advances the guest"];
    [window setContentSize:initialContent];
    [root layoutSubtreeIfNeeded];
    NSFont *font = status.font ?: [NSFont systemFontOfSize:13.0];
    NSArray<NSString *> *statusSamples = @[
        @"Starting scene…", @"No guest frame · Waiting for the first guest frame.",
        @"Guest stopped · status -2147483648. Press Reset to restart.",
        @"Host error · run failed (-2147483648); press Reset.",
        @"Host error · framebuffer failed (-2147483648); press Reset.",
        @"Host error · input failed (-2147483648); press Reset.",
        @"Host error · reset failed (-2147483648); press Reset.",
        @"Audio unavailable · queue error -2147483648; press Reset to retry.",
        @"Scene running · Audio Queue running"
    ];
    BOOL allFit = YES;
    for (NSString *copy in statusSamples)
        allFit = allFit && [copy sizeWithAttributes:@{NSFontAttributeName:font}].width <= 480.0;
    [self check:allFit name:"UI_STATUS_COPY" expected:"all finite status templates fit 480pt row"
        actual:"bounded status text exceeds the minimum row width"];
    self.uiDiagnostics[@"initial"] = @{
        @"content_width": @(content.width), @"content_height": @(content.height),
        @"minimum_width": @(minimum.width), @"minimum_height": @(minimum.height),
        @"canvas_width": @(canvasFrame.size.width), @"canvas_height": @(canvasFrame.size.height),
        @"minimum_canvas_width": @(NSWidth(minimumCanvas)), @"minimum_canvas_height": @(NSHeight(minimumCanvas)),
        @"status_selectable": @(status.isSelectable), @"key_map": keyMap.stringValue,
        @"canvas_accessibility": canvas.accessibilityLabel, @"reset_accessibility": reset.accessibilityLabel,
        @"status_font_points": @(font.pointSize), @"status_templates_fit_480pt": @(allFit)
    };
}

- (void)checkCanvasGeometry
{
    typedef struct DBGeometryCase {
        const char *name;
        CGFloat width;
        CGFloat height;
        CGFloat backingScale;
    } DBGeometryCase;
    const DBGeometryCase cases[] = {
        {"minimum", 480.0, 360.0, 1.0},
        {"wide", 800.0, 480.0, 1.0},
        {"tall", 480.0, 640.0, 1.0},
        {"fractional", 713.0, 521.0, 1.0},
        {"hidpi", 640.0, 480.0, 2.0}
    };
    uint64_t workBefore = DBSceneHostRetired(self.host);
    for (size_t index = 0U; index < sizeof(cases) / sizeof(cases[0]); ++index) {
        const DBGeometryCase geometry = cases[index];
        DBHostBitmap bitmap = {0};
        BOOL rendered = renderCanvasBitmap(self.host, geometry.width, geometry.height,
            geometry.backingScale, &bitmap);
        CGFloat scale = MIN(geometry.width / 320.0, geometry.height / 240.0);
        CGFloat originX = (geometry.width - 320.0 * scale) / 2.0;
        CGFloat originY = (geometry.height - 240.0 * scale) / 2.0;
        size_t centerX = (size_t)floor((originX + 72.0 * scale) * geometry.backingScale);
        size_t centerY = (size_t)floor((originY + 72.0 * scale) * geometry.backingScale);
        size_t blackX = (size_t)floor((originX + 32.0 * scale) * geometry.backingScale);
        size_t blackY = (size_t)floor((originY + 32.0 * scale) * geometry.backingScale);
        size_t edgeX = (size_t)ceil((originX + 81.0 * scale) * geometry.backingScale);
        size_t edgeY = (size_t)ceil((originY + 81.0 * scale) * geometry.backingScale);
        uint8_t tile[4] = {0U,0U,0U,0U}, background[4] = {0U,0U,0U,0U};
        uint8_t outsideX[4] = {0U,0U,0U,0U}, outsideY[4] = {0U,0U,0U,0U};
        BOOL pixels = rendered && readBitmapPixel(&bitmap, centerX, centerY, tile) &&
            readBitmapPixel(&bitmap, blackX, blackY, background) &&
            readBitmapPixel(&bitmap, edgeX, centerY, outsideX) &&
            readBitmapPixel(&bitmap, centerX, edgeY, outsideY);
        BOOL marginsOpaque = YES;
        if (pixels && originX > 1.0) {
            uint8_t margin[4] = {0U,0U,0U,0U};
            marginsOpaque = readBitmapPixel(&bitmap, 1U, bitmap.height / 2U, margin) && margin[3] == 255U;
        }
        if (pixels && originY > 1.0) {
            uint8_t margin[4] = {0U,0U,0U,0U};
            marginsOpaque = marginsOpaque && readBitmapPixel(&bitmap, bitmap.width / 2U, 1U, margin) && margin[3] == 255U;
        }
        char actual[128];
        (void)snprintf(actual, sizeof(actual), "tile=%02x%02x%02x%02x black=%02x%02x%02x%02x edgeX=%02x%02x%02x%02x edgeY=%02x%02x%02x%02x",
            tile[0],tile[1],tile[2],tile[3],background[0],background[1],background[2],background[3],
            outsideX[0],outsideX[1],outsideX[2],outsideX[3],outsideY[0],outsideY[1],outsideY[2],outsideY[3]);
        char name[64];
        (void)snprintf(name, sizeof(name), "DRAW_GEOMETRY_%s", geometry.name);
        [self check:pixels && tile[0] == 0U && tile[1] == 255U && tile[2] == 0U && tile[3] == 255U &&
            background[0] == 0U && background[1] == 0U && background[2] == 0U && background[3] == 255U &&
            outsideX[0] == 0U && outsideX[1] == 0U && outsideX[2] == 0U && outsideX[3] == 255U &&
            outsideY[0] == 0U && outsideY[1] == 0U && outsideY[2] == 0U && outsideY[3] == 255U && marginsOpaque &&
            DBSceneHostRetired(self.host) == workBefore
            name:name expected:"centered nearest 4:3 draw preserves tile/background/edges without guest work" actual:actual];
        releaseBitmap(&bitmap);
    }
}

- (void)checkStatusFits:(NSString *)name
{
    NSString *status = DBSceneHostStatusText(self.host);
    NSFont *font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
    CGFloat width = [status sizeWithAttributes:@{NSFontAttributeName:font}].width;
    BOOL fit = status.length != 0U && width <= 480.0;
    [self check:fit name:"FAILURE_STATUS_BOUNDED" expected:"visible finite recovery status fits the minimum 480pt row"
        actual:status.UTF8String];
    self.failureDiagnostics[name] = @{ @"status": status, @"status_width": @(width), @"status_fits": @(fit) };
}

- (void)checkAudioSetupFailure:(DBSceneHostTestFailurePoint)point name:(NSString *)name
    expectsPartialCleanup:(BOOL)partial
{
    DBSceneHostLifecycleObservation before = {0U};
    (void)DBSceneHostGetLifecycleObservation(self.host, &before);
    DBSceneHostSetTestFailure(self.host, point);
    BOOL started = DBSceneHostStart(self.host, NO, YES);
    DBSceneHostLifecycleObservation after = {0U};
    BOOL lifecycleAvailable = DBSceneHostGetLifecycleObservation(self.host, &after);
    NSString *status = DBSceneHostStatusText(self.host);
    BOOL cleanup = !DBSceneHostHasAudioQueue(self.host) && after.queue_disposals ==
        before.queue_disposals + (partial ? 1U : 0U) &&
        (!partial || (after.synchronous_dispose_succeeded && after.callbacks_balanced_at_dispose &&
            after.stop_status == 0 && after.dispose_status == 0));
    BOOL visible = [status hasPrefix:@"Audio unavailable · queue error -50"] &&
        DBSceneHostResetEnabled(self.host) && DBSceneHostHasGuestImage(self.host);
    char nameBuffer[96];
    (void)snprintf(nameBuffer, sizeof(nameBuffer), "%s", name.UTF8String);
    [self check:!started && cleanup && visible && lifecycleAvailable
        name:nameBuffer expected:"injected queue setup failure is visible, recoverable and synchronously cleaned"
        actual:status.UTF8String];
    [self checkStatusFits:name];
    NSMutableDictionary *record = [self.failureDiagnostics[name] mutableCopy];
    record[@"queue_disposals_before"] = @(before.queue_disposals);
    record[@"queue_disposals_after"] = @(after.queue_disposals);
    record[@"partial_cleanup"] = @(partial);
    record[@"callbacks_balanced_at_dispose"] = @(after.callbacks_balanced_at_dispose);
    self.failureDiagnostics[name] = record;

    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureNone);
    BOOL recovered = DBSceneHostStart(self.host, NO, YES) && DBSceneHostHasAudioQueue(self.host);
    DBSceneHostUpdate(self.host);
    recovered = recovered && DBSceneHostHasGuestImage(self.host) &&
        [DBSceneHostStatusText(self.host) hasPrefix:@"Scene running"];
    [self check:recovered name:"AUDIO_SETUP_RECOVERY" expected:"a later native retry starts audio and refreshes current video"
        actual:DBSceneHostStatusText(self.host).UTF8String];
    [self check:DBSceneHostDisposeAudioForTest(self.host) && !DBSceneHostHasAudioQueue(self.host)
        name:"AUDIO_SETUP_RECOVERY_DISPOSE" expected:"recovered queue synchronously disposes before the next failpoint"
        actual:"retry queue remained live"];
}

- (void)runFailureChecks
{
    if (self.failureChecksStarted) return;
    self.failureChecksStarted = YES;
    BOOL initiallyDisposed = DBSceneHostDisposeAudioForTest(self.host) && !DBSceneHostHasAudioQueue(self.host);
    [self check:initiallyDisposed name:"FAILURE_MATRIX_BASELINE" expected:"prior positive queue ends synchronously"
        actual:"queue still running before injected failures"];
    [self checkAudioSetupFailure:DBSceneHostTestFailureQueueCreate name:@"queue_create" expectsPartialCleanup:NO];
    [self checkAudioSetupFailure:DBSceneHostTestFailureBufferAllocate name:@"buffer_allocate" expectsPartialCleanup:YES];
    [self checkAudioSetupFailure:DBSceneHostTestFailureSetupEnqueue name:@"setup_enqueue" expectsPartialCleanup:YES];
    [self checkAudioSetupFailure:DBSceneHostTestFailureQueueStart name:@"queue_start" expectsPartialCleanup:YES];

    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureMissingFrame);
    DBSceneHostUpdate(self.host);
    NSString *status = DBSceneHostStatusText(self.host);
    BOOL missing = !DBSceneHostHasGuestImage(self.host) &&
        [status isEqualToString:@"No guest frame · Waiting for the first guest frame."] &&
        DBSceneHostResetEnabled(self.host);
    [self check:missing name:"MISSING_FRAME_CLEARS_IMAGE" expected:"missing output clears the previous image and shows bounded wait status"
        actual:status.UTF8String];
    [self checkStatusFits:@"missing_frame"];
    DBSceneHostUpdate(self.host);
    [self check:DBSceneHostHasGuestImage(self.host) name:"MISSING_FRAME_RECOVERY"
        expected:"next valid guest snapshot restores the image" actual:"image remained absent"];

    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureInvalidFrame);
    DBSceneHostUpdate(self.host);
    status = DBSceneHostStatusText(self.host);
    BOOL invalid = !DBSceneHostHasGuestImage(self.host) &&
        [status hasPrefix:@"Host error · framebuffer failed (1)"] && DBSceneHostResetEnabled(self.host);
    [self check:invalid name:"INVALID_FRAME_CLEARS_IMAGE" expected:"invalid descriptor clears stale pixels and exposes retry"
        actual:status.UTF8String];
    [self checkStatusFits:@"invalid_frame"];
    DBSceneHostUpdate(self.host);
    [self check:DBSceneHostHasGuestImage(self.host) name:"INVALID_FRAME_RECOVERY"
        expected:"next valid guest snapshot restores the image" actual:"image remained absent"];

    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureGuestStop);
    DBSceneHostUpdate(self.host);
    status = DBSceneHostStatusText(self.host);
    BOOL stopped = !DBSceneHostHasGuestImage(self.host) && [status hasPrefix:@"Guest stopped · status 101"] &&
        DBSceneHostResetEnabled(self.host);
    [self check:stopped name:"GUEST_STOP_CLEARS_IMAGE" expected:"guest stop clears stale frame and shows reset recovery"
        actual:status.UTF8String];
    [self checkStatusFits:@"guest_stop"];
    DBSceneHostUpdate(self.host);
    [self check:DBSceneHostHasGuestImage(self.host) name:"GUEST_STOP_RECOVERY"
        expected:"next bounded guest run recovers the current image" actual:"image remained absent"];

    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureAPIRun);
    DBSceneHostUpdate(self.host);
    status = DBSceneHostStatusText(self.host);
    BOOL apiFailure = !DBSceneHostHasGuestImage(self.host) && [status hasPrefix:@"Host error · run failed (1)"] &&
        DBSceneHostResetEnabled(self.host);
    [self check:apiFailure name:"API_RUN_FAILURE_CLEARS_IMAGE" expected:"API failure is distinct from guest stop and clears stale output"
        actual:status.UTF8String];
    [self checkStatusFits:@"api_run_failure"];
    DBSceneHostUpdate(self.host);
    [self check:DBSceneHostHasGuestImage(self.host) name:"API_RUN_RECOVERY"
        expected:"next valid API run recovers the current image" actual:"image remained absent"];

    [self check:DBSceneHostStart(self.host, NO, YES) name:"API_AUDIO_QUEUE_READY"
        expected:"real queue is available for the API audio error seam" actual:"queue did not start"];
    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureAPIAudio);
    DBSceneHostProduceAudioForTest(self.host, 0.01);
    status = DBSceneHostStatusText(self.host);
    [self check:[status hasPrefix:@"Host error · audio failed (1)"] && DBSceneHostHasGuestImage(self.host)
        name:"API_AUDIO_ERROR_CATEGORY" expected:"core sampling error retains video and is not an Audio Queue OSStatus"
        actual:status.UTF8String];
    DBSceneHostUpdate(self.host);
    [self check:[DBSceneHostStatusText(self.host) hasPrefix:@"Host error · audio failed (1)"]
        name:"API_AUDIO_ERROR_PERSISTS" expected:"next video tick does not hide the audio API error"
        actual:DBSceneHostStatusText(self.host).UTF8String];
    self.failureDiagnostics[@"api_audio"] = @{ @"status": status, @"video_retained": @YES };
    NSButton *reset = (NSButton *)DBSceneHostCanvas(self.host).nextKeyView;
    [reset performClick:nil];
    DBSceneHostUpdate(self.host);
    [self check:[DBSceneHostStatusText(self.host) hasPrefix:@"Scene running"]
        name:"API_AUDIO_RESET_RECOVERY" expected:"Reset clears the API audio error and restarts the scene"
        actual:DBSceneHostStatusText(self.host).UTF8String];
    self.apiAudioRecoveryPending = YES;
    self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
    self.expectedDispatchedEventCount = DBSceneHostDispatchedEventCount(self.host) + 1U;
    [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
    self.step = 12;
    self.deadline = CFAbsoluteTimeGetCurrent() + 0.5;
}

- (void)finish
{
    [self.timer invalidate];
    self.timer = nil;
    BOOL callback = DBSceneHostHasAudioCallback(self.host);
    BOOL nonzeroPCM = DBSceneHostHasNonzeroConsumedPCM(self.host);
    uint32_t events = DBSceneHostEventCount(self.host);
    NSWindow *window = DBSceneHostWindow(self.host);
    BOOL windowWasKey = window.isKeyWindow;
    BOOL windowWasVisible = window.isVisible;
    BOOL responderWasCanvas = window.firstResponder == DBSceneHostCanvas(self.host);
    DBSceneHostFocusObservation focus = {0U};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    DBSceneHostPCMObservation pcm = {0U};
    BOOL hasPCM = DBSceneHostGetPCMObservation(self.host, &pcm);
    uint64_t producerSamplePosition = DBSceneHostAudioPosition(self.host);
    uint64_t monotonicEndNs = hostClockNanoseconds(CLOCK_MONOTONIC);
    uint64_t unixEndNs = hostClockNanoseconds(CLOCK_REALTIME);
    DBSceneHostTelemetryObservation telemetry = {0U};
    BOOL hasTelemetry = DBSceneHostGetTelemetryObservation(self.host, &telemetry);
    struct rusage usage = {0};
    NSDictionary *peakRSS = nil;
    if (getrusage(RUSAGE_SELF, &usage) == 0 && usage.ru_maxrss > 0) {
        peakRSS = @{ @"available": @YES, @"raw_value": @((int64_t)usage.ru_maxrss), @"native_unit": @"bytes",
            @"bytes": @((uint64_t)usage.ru_maxrss), @"source": @"getrusage(RUSAGE_SELF).ru_maxrss" };
    } else {
        peakRSS = @{ @"available": @NO, @"raw_value": [NSNull null], @"bytes": [NSNull null],
            @"reason": @"getrusage(RUSAGE_SELF) returned no positive ru_maxrss value" };
    }
    DBSceneHostClose(self.host);
    DBSceneHostLifecycleObservation lifecycle = {0U};
    BOOL hasLifecycle = DBSceneHostGetLifecycleObservation(self.host, &lifecycle);
    [self check:hasLifecycle && lifecycle.queue_disposals >= 1U &&
        lifecycle.callbacks_balanced_at_dispose && lifecycle.synchronous_dispose_succeeded &&
        lifecycle.stop_status == 0 && lifecycle.dispose_status == 0
        name:"AUDIO_DISPOSE_ORDER" expected:"callback entries/exits balanced at successful synchronous stop/dispose"
        actual:"queue disposal or callback-lifetime observation failed"];
    NSInteger finalExitCode = self.failures == 0 ? 0 : 1;
    NSDictionary *report = @{
        @"run_id": self.runID ?: @"",
        @"pid": @(getpid()),
        @"executable_sha256": nativeExecutableSHA256(),
        @"success": [NSNumber numberWithBool:(self.failures == 0)],
        @"exit_code": @(finalExitCode),
        @"test_mode": self.testMode ?: @"positive",
        @"started_unix_ns": @(self.processStartUnixNs),
        @"run_finished_unix_ns": @(unixEndNs),
        @"native_interval": @{
            @"start_unix_ns": @(self.unixStartNs),
            @"clock": @"CLOCK_MONOTONIC", @"start_ns": @(self.monotonicStartNs),
            @"end_ns": @(monotonicEndNs), @"duration_ns": @(monotonicEndNs > self.monotonicStartNs ? monotonicEndNs - self.monotonicStartNs : 0U)
        },
        @"peak_rss": peakRSS,
        @"telemetry": @{
            @"available": @(hasTelemetry), @"counter_lifetime": @"DBSceneHost instance and audio state; producer and ring callback totals span resets; run totals include setup/reset calls",
            @"requested_retired": @(telemetry.requested_retired), @"completed_retired": @(telemetry.completed_retired),
            @"requested_sample_frames": @(telemetry.requested_sample_frames),
            @"produced_sample_frames": @(telemetry.produced_sample_frames),
            @"produced_sample_bytes": @(telemetry.produced_sample_bytes),
            @"snapshot_requests": @(telemetry.snapshot_requests), @"snapshot_count": @(telemetry.successful_snapshots),
            @"callback_entries": @(telemetry.callback_entries),
            @"callback_consumed_frames": @(telemetry.callback_consumed_frames),
            @"callback_zero_fill_frames": @(telemetry.callback_zero_fill_frames),
            @"reset_count": @(telemetry.reset_count)
        },
        @"ring_self_test": @(self.ringSelfTestPassed),
        @"failures": self.failureMessages ?: [NSMutableArray array],
        @"window_key": @(windowWasKey),
        @"window_visible": @(windowWasVisible),
        @"canvas_first_responder": @(responderWasCanvas),
        @"window_can_be_key": @(focus.window_can_be_key),
        @"application_active": @(focus.application_active),
        @"application_running": @(focus.application_running),
        @"application_activation_policy_set": @(focus.activation_policy_set),
        @"application_activation_requested": @(focus.activation_requested),
        @"became_key_count": @(focus.became_key_count),
        @"resigned_key_count": @(focus.resigned_key_count),
        @"event_count": @(events),
        @"dispatched_event_count": @(DBSceneHostDispatchedEventCount(self.host)),
        @"reset_count": @(DBSceneHostResetCount(self.host)),
        @"lifecycle": @{
            @"available": @(hasLifecycle), @"callback_entries": @(lifecycle.callback_entries),
            @"callback_exits": @(lifecycle.callback_exits), @"queue_disposals": @(lifecycle.queue_disposals),
            @"stop_status": @(lifecycle.stop_status), @"dispose_status": @(lifecycle.dispose_status),
            @"callbacks_balanced_at_dispose": @(lifecycle.callbacks_balanced_at_dispose),
            @"synchronous_dispose_succeeded": @(lifecycle.synchronous_dispose_succeeded),
            @"callback_error_cleanup_on_main_thread": @(lifecycle.callback_error_cleanup_on_main_thread),
            @"callback_enqueue_successes": @(lifecycle.callback_enqueue_successes),
            @"callback_error": @(lifecycle.callback_error)
        },
        @"canvas_draw_count": @(DBSceneHostCanvasDrawCount(self.host)),
        @"render_diagnostics": self.renderDiagnostics ?: @{},
        @"ui_diagnostics": self.uiDiagnostics ?: @{},
        @"failure_diagnostics": self.failureDiagnostics ?: @{},
        @"pcm_diagnostics": @{
            @"available": @(hasPCM), @"start_sample": @(pcm.start_sample),
            @"producer_end_sample": @(producerSamplePosition),
            @"captured_frames": @(pcm.captured_frames), @"guest_frames_checked": @(pcm.guest_frames_checked),
            @"ring_copied_frames": @(pcm.ring_copied_frames),
            @"first_nonzero_offset": @(pcm.first_nonzero_offset),
            @"silent_frames_checked": @(pcm.silent_frames_checked),
            @"first_mismatch_sample": @(pcm.first_mismatch_sample),
            @"first_mismatch_frame": @(pcm.first_mismatch_frame),
            @"observed_left": @(pcm.observed_left), @"observed_right": @(pcm.observed_right),
            @"expected_sample": @(pcm.expected_sample)
        },
        @"window_capture": self.windowCaptureDiagnostics ?: @{},
        @"audio_callback": @(callback),
        @"nonzero_pcm": @(nonzeroPCM),
        @"duration_seconds": @(CFAbsoluteTimeGetCurrent() - self.started)
    };
    NSError *jsonError = nil;
    NSData *json = [NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingSortedKeys error:&jsonError];
    if (json != nil && self.reportPath != nil)
        (void)[json writeToFile:self.reportPath options:NSDataWritingAtomic error:nil];
    if (jsonError != nil) (void)fprintf(stderr, "HARNESS_REPORT: could not encode native result\n");
    self.host = nil;
    self.exitCode = finalExitCode;
    [NSApp stop:nil];
    NSEvent *wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0
        context:nil subtype:0 data1:0 data2:0];
    if (wake != nil) [NSApp postEvent:wake atStart:YES];
}

- (void)tick:(NSTimer *)timer
{
    (void)timer;
    NSWindow *window = DBSceneHostWindow(self.host);
    NSView *canvas = DBSceneHostCanvas(self.host);
    CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
    if (self.step == 22 || self.step == 23) {
        if (self.capturePending && now >= self.captureDeadline) [self expireWindowCapture];
        if (self.capturePending) return;
        if (self.step == 22) [self continueAfterNeutralCaptureAtTime:now];
        else [self continueAfterPressedCaptureAtTime:now];
        return;
    }
    if (self.step == 0) {
        BOOL ready = window.isVisible && window.canBecomeKeyWindow && window.firstResponder == canvas;
        BOOL foreground = !self.hostStage || (window.isKeyWindow && NSApp.isActive);
        if ((!ready || !foreground) && now < self.deadline) return;
        if (self.hostStage && !foreground) {
            [self check:NO name:"NATIVE_FOREGROUND_UNAVAILABLE"
                expected:"active key window before the real focus-transition checks"
                actual:"cooperative activation did not complete before the bounded deadline"];
            [self finish];
            return;
        }
        [self check:ready
            name:"HOST_WINDOW" expected:"visible key-eligible window with canvas first responder" actual:"missing/ineligible"];
        if (self.hostStage) {
            (void)[self recordFocusAvailability:@"initial_preflight"];
            [self checkWindowUIContract];
        }
        DBSceneHostUpdate(self.host);
        DBSceneHostCanvasObservation observation = {0U};
        BOOL hasObservation = DBSceneHostGetCanvasObservation(self.host, 64U, 64U, &observation);
        self.renderDiagnostics[@"neutral"] = @{
            @"available": @(hasObservation), @"has_image": @(observation.has_image),
            @"frame_data_valid": @(observation.frame_data_valid),
            @"provider_data_valid": @(observation.provider_data_valid),
            @"frame_data_pixel": @(observation.frame_data_pixel),
            @"provider_data_pixel": @(observation.provider_data_pixel),
            @"width": @(observation.image_width), @"height": @(observation.image_height),
            @"bits_per_component": @(observation.image_bits_per_component),
            @"bits_per_pixel": @(observation.image_bits_per_pixel),
            @"bytes_per_row": @(observation.image_bytes_per_row)
        };
        self.neutralImage = DBSceneHostCopyCanvasImage(self.host);
        if (self.hostStage) [self checkCanvasGeometry];
        uint16_t pixel = 0U;
        BOOL raw = DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel);
        [self check:raw && pixel == UINT16_C(0x07e0) && DBSceneHostRetired(self.host) == UINT64_C(1597)
            name:"GUEST_NEUTRAL" expected:"RGB565 0x07e0 at work 1597" actual:"no admitted guest frame"];
        [self checkAppKitCanvas:NO];
        uint64_t workBeforeDraw = DBSceneHostRetired(self.host);
        uint32_t drawCountBefore = DBSceneHostCanvasDrawCount(self.host);
        canvas.needsDisplay = YES;
        [canvas display];
        uint32_t drawCountAfter = DBSceneHostCanvasDrawCount(self.host);
        [self check:drawCountAfter > drawCountBefore && DBSceneHostRetired(self.host) == workBeforeDraw
            name:"EXPOSE_NO_GUEST_WORK" expected:"production draw runs without advancing guest work" actual:"draw missing or guest advanced"];
        DBHostBitmap bitmap = {0};
        BOOL drawn = renderCanvasBitmap(self.host, 640.0, 480.0, 1.0, &bitmap);
        uint8_t rgba[4] = {0U, 0U, 0U, 0U};
        uint8_t background[4] = {0U, 0U, 0U, 0U};
        uint8_t mirrored[4] = {0U, 0U, 0U, 0U};
        uint8_t tileEdge[4] = {0U, 0U, 0U, 0U};
        BOOL samples = drawn && readBitmapPixel(&bitmap, 128U, 128U, rgba) &&
            readBitmapPixel(&bitmap, 32U, 32U, background) &&
            readBitmapPixel(&bitmap, 128U, 352U, mirrored) &&
            readBitmapPixel(&bitmap, 160U, 128U, tileEdge);
        char observed[200];
        (void)snprintf(observed, sizeof(observed), "tile=%02x%02x%02x%02x background=%02x%02x%02x%02x mirrored=%02x%02x%02x%02x edge=%02x%02x%02x%02x",
            rgba[0], rgba[1], rgba[2], rgba[3], background[0], background[1], background[2], background[3],
            mirrored[0], mirrored[1], mirrored[2], mirrored[3], tileEdge[0], tileEdge[1], tileEdge[2], tileEdge[3]);
        [self check:samples && rgba[0] == 0U && rgba[1] == 255U && rgba[2] == 0U && rgba[3] == 255U
            name:"PRODUCTION_DRAW_NEUTRAL" expected:"opaque green guest pixel" actual:observed];
        [self check:samples && background[0] == 0U && background[1] == 0U && background[2] == 0U && background[3] == 255U &&
            mirrored[0] == 0U && mirrored[1] == 0U && mirrored[2] == 0U && mirrored[3] == 255U &&
            tileEdge[0] == 0U && tileEdge[1] == 0U && tileEdge[2] == 0U && tileEdge[3] == 255U
            name:"PRODUCTION_DRAW_BACKGROUND_ORIENTATION" expected:"opaque black background and non-mirrored tile edge"
            actual:"background/orientation pixel differs"];
        releaseBitmap(&bitmap);
        self.monotonicStartNs = hostClockNanoseconds(CLOCK_MONOTONIC);
        self.unixStartNs = hostClockNanoseconds(CLOCK_REALTIME);
        if ([self beginWindowCaptureAtCheckpoint:@"neutral"]) {
            self.step = 22;
        } else {
            [self continueAfterNeutralCaptureAtTime:now];
        }
        return;
    }
    if (self.step == 1) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount name:"RESPONDER_KEY_DOWN"
            expected:"one ordinary queued Space key-down" actual:"event did not reach the canvas"];
        DBSceneHostUpdate(self.host);
        if (self.testMode != nil && ![self.testMode isEqualToString:@"positive"]) {
            uint16_t pixel = 0U;
            BOOL raw = DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel);
            BOOL progressed = DBSceneHostRetired(self.host) == UINT64_C(2698);
            [self check:progressed name:"NEGATIVE_GUEST_PROGRESS"
                expected:"the guest reaches the pressed workpoint after a real queued Space event"
                actual:"guest did not reach work 2698"];
            const char *actual = !raw ? "no fresh frame at pressed checkpoint" :
                (pixel == 0U ? "pixel=0x0000; blank output" :
                    (pixel == UINT16_C(0x07e0) ? "pixel=0x07e0; guest input response absent" : "pressed pixel differs"));
            [self check:raw && pixel == UINT16_C(0xf800) && progressed
                name:"GUEST_PRESSED" expected:"RGB565 0xf800 at work 2698" actual:actual];
            [self finish];
            return;
        }
        DBSceneHostCanvasObservation observation = {0U};
        BOOL hasObservation = DBSceneHostGetCanvasObservation(self.host, 64U, 64U, &observation);
        self.renderDiagnostics[@"pressed"] = @{
            @"available": @(hasObservation), @"has_image": @(observation.has_image),
            @"frame_data_valid": @(observation.frame_data_valid),
            @"provider_data_valid": @(observation.provider_data_valid),
            @"frame_data_pixel": @(observation.frame_data_pixel),
            @"provider_data_pixel": @(observation.provider_data_pixel),
            @"width": @(observation.image_width), @"height": @(observation.image_height),
            @"bits_per_component": @(observation.image_bits_per_component),
            @"bits_per_pixel": @(observation.image_bits_per_pixel),
            @"bytes_per_row": @(observation.image_bytes_per_row)
        };
        uint16_t retainedPixel = 0U;
        BOOL retainedFrame = DBSceneHostReadImageProviderPixel(self.neutralImage, 64U, 64U, &retainedPixel);
        [self check:retainedFrame && retainedPixel == UINT16_C(0x07e0)
            name:"IMMUTABLE_FRAME_REPLACEMENT" expected:"retained neutral image provider remains green after pressed replacement"
            actual:"old snapshot changed or provider lifetime ended"];
        if (self.neutralImage != NULL) { CGImageRelease(self.neutralImage); self.neutralImage = NULL; }
        uint16_t pixel = 0U;
        BOOL raw = DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel);
        [self check:raw && pixel == UINT16_C(0xf800) && DBSceneHostRetired(self.host) == UINT64_C(2698)
            name:"GUEST_PRESSED" expected:"RGB565 0xf800 at work 2698" actual:"guest did not observe A"];
        [self checkAppKitCanvas:YES];
        DBHostBitmap bitmap = {0};
        BOOL drawn = renderCanvasBitmap(self.host, 640.0, 480.0, 1.0, &bitmap);
        uint8_t rgba[4] = {0U, 0U, 0U, 0U};
        uint8_t mirrored[4] = {0U, 0U, 0U, 0U};
        BOOL samples = drawn && readBitmapPixel(&bitmap, 128U, 128U, rgba) &&
            readBitmapPixel(&bitmap, 128U, 352U, mirrored);
        char observed[128];
        (void)snprintf(observed, sizeof(observed), "tile=%02x%02x%02x%02x mirrored=%02x%02x%02x%02x",
            rgba[0], rgba[1], rgba[2], rgba[3], mirrored[0], mirrored[1], mirrored[2], mirrored[3]);
        [self check:samples && rgba[0] == 255U && rgba[1] == 0U && rgba[2] == 0U && rgba[3] == 255U
            name:"PRODUCTION_DRAW_PRESSED" expected:"opaque red guest pixel" actual:observed];
        [self check:samples && mirrored[0] == 0U && mirrored[1] == 0U && mirrored[2] == 0U && mirrored[3] == 255U
            name:"PRODUCTION_DRAW_PRESSED_ORIENTATION" expected:"red tile retains source row position"
            actual:"pressed tile appears mirrored"];
        releaseBitmap(&bitmap);
        if (self.hostStage) {
            if ([self beginWindowCaptureAtCheckpoint:@"pressed"]) {
                self.step = 23;
            } else {
                [self continueAfterPressedCaptureAtTime:now];
            }
        } else {
            (void)DBSceneHostStart(self.host, YES, YES);
            self.expectedEventCount = events + 1U;
            self.expectedDispatchedEventCount = dispatched + 1U;
            [self postKey:NSEventTypeKeyUp characters:@" " keyCode:49U repeat:NO];
            self.step = 2;
            self.deadline = now + 0.5;
        }
        return;
    }
    if (self.step == 3) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if (dispatched < self.expectedDispatchedEventCount && now < self.deadline) return;
        [self check:dispatched == self.expectedDispatchedEventCount && events == self.expectedEventCount
            name:"RESPONDER_REPEAT" expected:"queued repeat reaches canvas without changing held-state count"
            actual:"repeat event lost or counted as a new press"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"REPEAT_HELD_STATE" expected:"A remains held after repeat" actual:"repeat changed guest input"];
        self.expectedDispatchedEventCount = dispatched + 1U;
        [self postKey:NSEventTypeKeyDown characters:@"z" keyCode:6U repeat:NO];
        self.step = 4;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 4) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if (dispatched < self.expectedDispatchedEventCount && now < self.deadline) return;
        [self check:dispatched == self.expectedDispatchedEventCount && events == self.expectedEventCount
            name:"RESPONDER_UNKNOWN_KEY" expected:"queued unknown key reaches canvas without changing input"
            actual:"unknown event lost or altered accepted-key count"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"UNKNOWN_KEY_HELD_STATE" expected:"A remains held after unknown key" actual:"unknown key changed guest input"];
        self.expectedEventCount = events + 1U;
        self.expectedDispatchedEventCount = dispatched + 1U;
        [self postKey:NSEventTypeKeyUp characters:@" " keyCode:49U repeat:NO];
        self.step = 2;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 2) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount name:"RESPONDER_KEY_UP"
            expected:"ordinary queued Space key-up" actual:"event did not reach the canvas"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"RESPONDER_RELEASE" expected:"guest returns to neutral tile after key-up" actual:"guest retained held A"];
        if (self.hostStage) {
            if (![self recordFocusAvailability:@"before_focus_keydown"]) {
                [self check:NO name:"NATIVE_FOREGROUND_UNAVAILABLE"
                    expected:"own active key canvas before the real focus-transition test"
                    actual:"foreground availability was lost after initial preflight; no reactivation attempted"];
                [self finish];
                return;
            }
            self.expectedEventCount = events + 1U;
            self.expectedDispatchedEventCount = dispatched + 1U;
            [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
            self.step = 5;
            self.deadline = now + 0.5;
        } else {
            (void)DBSceneHostStart(self.host, YES, YES);
            self.step = 20;
            self.deadline = now + 5.0;
        }
        return;
    }
    if (self.step == 5) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount
            name:"FOCUS_TEST_KEY_DOWN" expected:"ordinary queued Space press before key loss" actual:"event did not reach the canvas"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"FOCUS_TEST_PRESSED" expected:"A held before actual key-window loss" actual:"guest is not pressed"];
        DBSceneHostFocusObservation focus = {0U};
        (void)DBSceneHostGetFocusObservation(self.host, &focus);
        if (![self recordFocusAvailability:@"before_sink_window"]) {
            [self check:NO name:"NATIVE_FOREGROUND_UNAVAILABLE"
                expected:"own active key canvas before same-app window transition"
                actual:"foreground availability was lost; no reactivation attempted"];
            [self finish];
            return;
        }
        self.focusResignBaseline = focus.resigned_key_count;
        self.focusBecomeBaseline = focus.became_key_count;
        self.focusSinkWindow = [[NSWindow alloc] initWithContentRect:NSMakeRect(80, 80, 240, 120)
            styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
            backing:NSBackingStoreBuffered defer:NO];
        [self.focusSinkWindow makeKeyAndOrderFront:nil];
        self.step = 6;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 6) {
        DBSceneHostFocusObservation focus = {0U};
        (void)DBSceneHostGetFocusObservation(self.host, &focus);
        if ((window.isKeyWindow || focus.resigned_key_count == self.focusResignBaseline) && now < self.deadline) return;
        (void)[self recordFocusAvailability:@"sink_window_result"];
        BOOL resigned = !window.isKeyWindow && focus.resigned_key_count > self.focusResignBaseline;
        [self check:resigned name:"FOCUS_LOST_KEY_WINDOW" expected:"temporary same-app window causes a real resign-key notification"
            actual:"original window did not resign key"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"FOCUS_LOSS_NEUTRAL" expected:"lost key-up is neutral before next guest work" actual:"A remained held after resignation"];
        [self.focusSinkWindow orderOut:nil];
        [self.focusSinkWindow close];
        self.focusSinkWindow = nil;
        [window makeKeyAndOrderFront:nil];
        self.step = 7;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 7) {
        DBSceneHostFocusObservation focus = {0U};
        (void)DBSceneHostGetFocusObservation(self.host, &focus);
        BOOL regained = window.isKeyWindow && window.firstResponder == canvas &&
            focus.became_key_count > self.focusBecomeBaseline;
        if (!regained && now < self.deadline) return;
        (void)[self recordFocusAvailability:@"regain_result"];
        [self check:regained name:"FOCUS_REGAIN_NEUTRAL" expected:"canvas resumes first responder with a real become-key notification"
            actual:"original window did not regain canvas focus"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"FOCUS_REGAIN_INPUT" expected:"neutral input persists on regain" actual:"A became held on regain"];
        self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
        self.expectedDispatchedEventCount = DBSceneHostDispatchedEventCount(self.host) + 1U;
        [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
        self.step = 8;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 8) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount &&
            DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"RESET_HELD_A" expected:"ordinary Space press is held before R reset" actual:"press missing"];
        self.resetCountBaseline = DBSceneHostResetCount(self.host);
        self.expectedDispatchedEventCount = dispatched + 1U;
        [self postKey:NSEventTypeKeyDown characters:@"r" keyCode:15U repeat:NO];
        self.step = 9;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 9) {
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((dispatched < self.expectedDispatchedEventCount || DBSceneHostRetired(self.host) < UINT64_C(1597)) && now < self.deadline) return;
        [self check:dispatched == self.expectedDispatchedEventCount && DBSceneHostResetCount(self.host) == self.resetCountBaseline + 1U
            name:"RESET_R_EVENT" expected:"queued R invokes exactly one reset transaction" actual:"R reset was not observed"];
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"RESET_R_NEUTRAL" expected:"R reset returns the guest to neutral output" actual:"stale or pressed frame remains"];
        self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
        self.expectedDispatchedEventCount = dispatched + 1U;
        [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
        self.step = 10;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 10) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount &&
            DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"RESET_BUTTON_HELD_A" expected:"A held before native Reset button click" actual:"press missing"];
        self.resetCountBaseline = DBSceneHostResetCount(self.host);
        [self postResetButtonClick];
        self.step = 11;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 11) {
        if ((DBSceneHostResetCount(self.host) == self.resetCountBaseline ||
            DBSceneHostRetired(self.host) < UINT64_C(1597)) && now < self.deadline) return;
        [self check:DBSceneHostResetCount(self.host) == self.resetCountBaseline + 1U
            name:"RESET_BUTTON_EVENT" expected:"ordinary queued mouse click invokes one reset transaction"
            actual:"Reset button action did not arrive"];
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"RESET_BUTTON_NEUTRAL" expected:"button reset returns the guest to neutral output"
            actual:"stale or pressed frame remains"];
        [self check:canvas.focusRingType == NSFocusRingTypeExterior &&
            NSEqualRects(canvas.focusRingMaskBounds, canvas.bounds)
            name:"CANVAS_NATIVE_FOCUS_RING" expected:"canvas supplies a native exterior focus mask"
            actual:"focus ring type or mask is absent"];
        self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
        [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
        self.step = 29;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 29) {
        if (DBSceneHostEventCount(self.host) < self.expectedEventCount && now < self.deadline) return;
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"TAB_TEST_HELD_A" expected:"A is held before changing the keyboard responder"
            actual:"queued A did not reach the guest"];
        [self postKey:NSEventTypeKeyDown characters:@"\t" keyCode:48U repeat:NO];
        [self postKey:NSEventTypeKeyUp characters:@"\t" keyCode:48U repeat:NO];
        self.step = 30;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 30) {
        NSResponder *responder = window.firstResponder;
        BOOL resetFocused = [responder isKindOfClass:NSButton.class] &&
            [[(NSButton *)responder title] isEqualToString:@"Reset"];
        if (!resetFocused && now < self.deadline) return;
        [self check:resetFocused name:"TAB_TO_RESET" expected:"ordinary queued Tab focuses the native Reset button"
            actual:"Reset did not receive keyboard focus"];
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"TAB_FOCUS_LOSS_NEUTRAL" expected:"changing responder clears A even when its key-up is lost"
            actual:"A stayed held after the canvas lost focus"];
        self.resetCountBaseline = DBSceneHostResetCount(self.host);
        self.expectedEventCount = DBSceneHostEventCount(self.host);
        [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
        [self postKey:NSEventTypeKeyUp characters:@" " keyCode:49U repeat:NO];
        self.step = 31;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 31) {
        if (DBSceneHostResetCount(self.host) == self.resetCountBaseline && now < self.deadline) return;
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:DBSceneHostResetCount(self.host) == self.resetCountBaseline + 1U &&
            DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0x07e0)
            name:"SPACE_ACTIVATES_FOCUSED_RESET" expected:"Space activates Reset once without pressing guest A"
            actual:"focused Reset did not activate or Space leaked to guest input"];
        self.uiDiagnostics[@"keyboard_reset"] = @{ @"tab_focus": @YES, @"space_reset": @YES };
        self.expectedEventCount = DBSceneHostEventCount(self.host) + 1U;
        self.expectedDispatchedEventCount = DBSceneHostDispatchedEventCount(self.host) + 1U;
        [self postKey:NSEventTypeKeyDown characters:@" " keyCode:49U repeat:NO];
        self.step = 12;
        self.deadline = now + 0.5;
        return;
    }
    if (self.step == 12) {
        uint32_t events = DBSceneHostEventCount(self.host);
        uint32_t dispatched = DBSceneHostDispatchedEventCount(self.host);
        if ((events < self.expectedEventCount || dispatched < self.expectedDispatchedEventCount) && now < self.deadline) return;
        DBSceneHostUpdate(self.host);
        uint16_t pixel = 0U;
        [self check:events == self.expectedEventCount && dispatched == self.expectedDispatchedEventCount &&
            DBSceneHostReadRawPixel(self.host, 64U, 64U, &pixel) && pixel == UINT16_C(0xf800)
            name:"RESET_AUDIO_PRESSED" expected:"post-reset queued A produces the pressed frame and guest PCM"
            actual:"pressed input did not reach the reset guest"];
        (void)DBSceneHostStart(self.host, YES, YES);
        self.step = 20;
        self.deadline = now + 5.0;
        return;
    }
    if (self.step == 21) {
        int32_t callbackError = DBSceneHostCallbackEnqueueError(self.host);
        if (callbackError == 0 && now < self.deadline) return;
        [self check:callbackError == -50 name:"CALLBACK_ENQUEUE_ERROR_CAPTURED"
            expected:"real queue callback records the injected enqueue error" actual:"callback error was not observed"];
        uint32_t successesAtError = DBSceneHostCallbackEnqueueSuccesses(self.host);
        DBSceneHostUpdate(self.host);
        DBSceneHostLifecycleObservation lifecycle = {0U};
        BOOL lifecycleAvailable = DBSceneHostGetLifecycleObservation(self.host, &lifecycle);
        NSString *status = DBSceneHostStatusText(self.host);
        BOOL cleanedOnMain = lifecycleAvailable && !DBSceneHostHasAudioQueue(self.host) &&
            lifecycle.callback_error_cleanup_on_main_thread && lifecycle.callback_error == -50 &&
            lifecycle.callback_entries == lifecycle.callback_exits &&
            lifecycle.callback_enqueue_successes == successesAtError &&
            lifecycle.synchronous_dispose_succeeded;
        [self check:cleanedOnMain name:"CALLBACK_ERROR_MAIN_CLEANUP"
            expected:"main thread synchronously disposes after callback error without a later enqueue"
            actual:"queue remained live, re-enqueued, or callback state did not quiesce"];
        BOOL audioOnly = DBSceneHostHasGuestImage(self.host) && DBSceneHostResetEnabled(self.host) &&
            [status hasPrefix:@"Audio unavailable · queue error -50"];
        [self check:audioOnly name:"CALLBACK_ERROR_PRESERVES_VIDEO"
            expected:"audio-only failure keeps current frame and exposes retry status" actual:status.UTF8String];
        [self checkStatusFits:@"callback_enqueue"];
        NSMutableDictionary *record = [self.failureDiagnostics[@"callback_enqueue"] mutableCopy];
        record[@"callback_error"] = @(callbackError);
        record[@"enqueue_successes_at_error"] = @(successesAtError);
        record[@"enqueue_successes_after_cleanup"] = @(lifecycle.callback_enqueue_successes);
        record[@"callbacks_balanced_at_dispose"] = @(lifecycle.callbacks_balanced_at_dispose);
        record[@"cleanup_on_main_thread"] = @(lifecycle.callback_error_cleanup_on_main_thread);
        self.failureDiagnostics[@"callback_enqueue"] = record;
        [self finish];
        return;
    }
    if (DBSceneHostHasAudioCallback(self.host) && DBSceneHostHasNonzeroConsumedPCM(self.host)) {
        [self check:YES name:"AUDIO_QUEUE_CALLBACK" expected:"actual system callback" actual:"callback received"];
        [self check:DBSceneHostVerifyConsumedPCM(self.host) name:"AUDIO_GUEST_PCM"
            expected:"independent signed stereo 100-frame PCM oracle" actual:"callback samples differ from guest oracle"];
        if (self.apiAudioRecoveryPending) {
            self.apiAudioRecoveryPending = NO;
            DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureCallbackEnqueue);
            self.failureDiagnostics[@"callback_enqueue"] = @{ @"injected": @YES, @"queue_real": @YES };
            self.step = 21;
            self.deadline = now + 1.5;
            return;
        }
        if (self.hostStage && !self.failureChecksStarted) {
            [self runFailureChecks];
            return;
        }
        [self finish];
        return;
    }
    if (now >= self.deadline) {
        [self check:DBSceneHostHasAudioCallback(self.host) name:"AUDIO_QUEUE_CALLBACK"
            expected:"actual system Audio Queue callback" actual:"no callback before 5 seconds"];
        [self check:DBSceneHostHasNonzeroConsumedPCM(self.host) name:"AUDIO_GUEST_PCM"
            expected:"nonzero guest PCM observed in callback" actual:"no nonzero guest PCM consumed"];
        [self finish];
    }
}
@end

int main(int argc, const char *argv[])
{
    const uint64_t processStartUnixNs = hostClockNanoseconds(CLOCK_REALTIME);
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "PACKAGE_RUNTIME_IDENTITY: Dreamblast runtime identity mismatch\n");
        return 73;
    }
    @autoreleasepool {
        DBHostSelfTest *test = [[DBHostSelfTest alloc] init];
        test.processStartUnixNs = processStartUnixNs;
        test.reportPath = argc >= 3 && argv[2] != NULL ? [NSString stringWithUTF8String:argv[2]] :
            [NSTemporaryDirectory() stringByAppendingPathComponent:@"dreamblast-host-selftest-result.json"];
        test.hostStage = argc >= 4 && strcmp(argv[3], "host") == 0;
        test.runID = argc >= 5 && argv[4] != NULL ? [NSString stringWithUTF8String:argv[4]] : @"";
        test.testMode = argc >= 6 && argv[5] != NULL ? [NSString stringWithUTF8String:argv[5]] : @"positive";
        writeNativeHandshake(test.reportPath, test.runID);
        (void)[NSApplication sharedApplication];
        test.failureMessages = [NSMutableArray array];
        test.renderDiagnostics = [NSMutableDictionary dictionary];
        test.uiDiagnostics = [NSMutableDictionary dictionary];
        test.failureDiagnostics = [NSMutableDictionary dictionary];
        test.windowCaptureDiagnostics = [@{
            @"method": @"ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter",
            @"pid": @(getpid()),
            @"neutral": @{ @"status": @"unavailable", @"reason": @"capture_not_started" },
            @"pressed": @{ @"status": @"unavailable", @"reason": @"capture_not_started" }
        } mutableCopy];
        test.failures = 0;
        NSError *error = nil;
        NSString *fixture = argc >= 2 && argv[1] != NULL ? [NSString stringWithUTF8String:argv[1]] :
            [[NSBundle mainBundle] pathForResource:@"interactive" ofType:@"bin"];
        if (fixture == nil) {
            (void)fprintf(stderr, "HARNESS_FIXTURE: bundled fixture is missing\n");
            return 2;
        }
        test.host = DBSceneHostCreate(fixture, &error);
        if (test.host == nil || error != nil) {
            NSString *detail = error.localizedDescription;
            if (detail == nil) detail = @"DBSceneHostCreate returned nil without an NSError";
            NSString *failure = [@"NATIVE_INITIALIZATION: " stringByAppendingString:detail];
            (void)fprintf(stderr, "%s\n", failure.UTF8String);
            writeInitializationFailure(test.reportPath, failure);
            return 1;
        }
        if ([test.testMode isEqualToString:@"suppress-input"])
            DBSceneHostSetTestFailure(test.host, DBSceneHostTestFailureSuppressInput);
        else if ([test.testMode isEqualToString:@"blank-output"])
            DBSceneHostSetTestFailure(test.host, DBSceneHostTestFailureBlankOutput);
        else if ([test.testMode isEqualToString:@"missing-output"])
            DBSceneHostSetTestFailure(test.host, DBSceneHostTestFailureMissingOutput);
        test.ringSelfTestPassed = DBSceneHostRingSelfTest();
        [test check:test.ringSelfTestPassed name:"SPSC_RING" expected:"bounded copy, wrap, drop and silence semantics"
            actual:"ring contract failed"];
        [test check:DBSceneHostStart(test.host, NO, YES) name:"AUDIO_QUEUE_START"
            expected:"real muted Audio Queue startup" actual:"queue setup/start failed"];
        test.step = 0;
        test.deadline = CFAbsoluteTimeGetCurrent() + (test.hostStage ? 5.0 : 0.5);
        test.started = CFAbsoluteTimeGetCurrent();
        test.timer = [NSTimer scheduledTimerWithTimeInterval:0.01 target:test
            selector:@selector(tick:) userInfo:nil repeats:YES];
        [NSApp run];
        if (test.exitCode == 0) (void)puts("PASS: native event, guest frame, production drawing, real audio callback, close");
        return test.exitCode;
    }
}
