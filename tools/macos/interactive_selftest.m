#import "SceneHost.h"

#import <CommonCrypto/CommonDigest.h>
#import <dreamblast/dreamblast.h>
#import <math.h>
#import <stdio.h>
#import <string.h>
#import <unistd.h>

@interface DBInteractiveSelfTest : NSObject
@property(nonatomic, strong) DBSceneHost *host;
@property(nonatomic, copy) NSString *reportPath;
@property(nonatomic, copy) NSString *runID;
@property(nonatomic, copy) NSString *mode;
@property(nonatomic, strong) NSMutableArray<NSDictionary *> *observations;
@property(nonatomic, strong) NSMutableArray<NSString *> *failures;
@property(nonatomic, strong) NSMutableArray<NSDictionary *> *foregroundChecks;
@property(nonatomic) NSUInteger step;
@property(nonatomic) uint32_t lastPoll;
@property(nonatomic) uint32_t expectedDispatched;
@property(nonatomic) int exitCode;
@property(nonatomic) double deadline;
@property(nonatomic) BOOL unavailable;
- (void)tick:(NSTimer *)timer;
@end

static NSString *db_file_sha256(NSString *path)
{
    NSData *data = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    if (data == nil || data.length > 256U * 1024U * 1024U) return @"";
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    if (CC_SHA256(data.bytes, (CC_LONG)data.length, digest) == NULL) return @"";
    NSMutableString *value = [NSMutableString stringWithCapacity:64U];
    for (size_t index = 0U; index < sizeof(digest); ++index) [value appendFormat:@"%02x", digest[index]];
    return value;
}

static uint16_t db_expected_tile_color(uint32_t sampled)
{
    return (sampled & 4U) != 0U ? UINT16_C(0x07e0) : UINT16_C(0xf800);
}

@implementation DBInteractiveSelfTest
- (BOOL)preflightBeforeEvent:(NSString *)eventName
{
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSWindow *window = DBSceneHostWindow(self.host);
    const BOOL ownForeground = focus.window_visible != 0U && focus.window_can_be_key != 0U &&
        focus.window_key != 0U && focus.application_active != 0U && window.firstResponder == DBSceneHostCanvas(self.host);
    [self.foregroundChecks addObject:@{@"event": eventName,
        @"visible": @(focus.window_visible), @"active": @(focus.application_active),
        @"key": @(focus.window_key), @"can_be_key": @(focus.window_can_be_key),
        @"events_before": @(DBSceneHostEventCount(self.host)), @"passed": @(ownForeground)}];
    if (!ownForeground) {
        self.unavailable = YES;
        self.exitCode = 77;
        return NO;
    }
    return YES;
}

- (void)postKeyDown:(BOOL)down keyCode:(unsigned short)keyCode characters:(NSString *)characters
{
    NSWindow *window = DBSceneHostWindow(self.host);
    NSEvent *event = [NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp
        location:NSZeroPoint modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:window.windowNumber context:nil characters:characters
        charactersIgnoringModifiers:characters isARepeat:NO keyCode:keyCode];
    if (event != nil) [NSApp postEvent:event atStart:NO];
}

- (NSDictionary<NSString *, NSArray<NSNumber *> *> *)renderDrawSamplesForExpected:(NSDictionary<NSString *, NSNumber *> *)expected
    passed:(BOOL *)passed
{
    NSView *canvas = DBSceneHostCanvas(self.host);
    const uint32_t before = DBSceneHostCanvasDrawCount(self.host);
    NSBitmapImageRep *bitmap = [canvas bitmapImageRepForCachingDisplayInRect:canvas.bounds];
    if (bitmap == nil || bitmap.pixelsWide == 0 || bitmap.pixelsHigh == 0) {
        if (passed != NULL) *passed = NO;
        return @{};
    }
    [canvas cacheDisplayInRect:canvas.bounds toBitmapImageRep:bitmap];
    if (DBSceneHostCanvasDrawCount(self.host) <= before) {
        if (passed != NULL) *passed = NO;
        return @{};
    }
    const CGFloat sx = (CGFloat)bitmap.pixelsWide / NSWidth(canvas.bounds);
    const CGFloat sy = (CGFloat)bitmap.pixelsHigh / NSHeight(canvas.bounds);
    static const struct { __unsafe_unretained NSString *name; uint32_t x, y; } points[] = {
        {@"tile_top_left", 64U, 64U}, {@"tile_bottom_right", 79U, 79U},
        {@"tile_center", 72U, 72U}, {@"before_x", 63U, 64U}, {@"after_x", 80U, 64U},
        {@"before_y", 64U, 63U}, {@"after_y", 64U, 80U}
    };
    NSMutableDictionary<NSString *, NSArray<NSNumber *> *> *samples = [NSMutableDictionary dictionary];
    BOOL allMatch = YES;
    for (size_t index = 0U; index < sizeof(points) / sizeof(points[0]); ++index) {
        const NSInteger x = (NSInteger)floor(((CGFloat)points[index].x * 2.0 + 1.0) * sx);
        const NSInteger y = (NSInteger)floor(((CGFloat)points[index].y * 2.0 + 1.0) * sy);
        NSColor *color = [[bitmap colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
        if (color == nil) { allMatch = NO; continue; }
        CGFloat red = 0.0, green = 0.0, blue = 0.0, alpha = 0.0;
        [color getRed:&red green:&green blue:&blue alpha:&alpha];
        samples[points[index].name] = @[@(red), @(green), @(blue), @(alpha)];
        const uint16_t rgb565 = [expected[points[index].name] unsignedShortValue];
        BOOL matches = alpha >= 0.999;
        if (rgb565 == UINT16_C(0x07e0)) matches = matches && green >= 0.75 && green >= red + 0.3 && green >= blue + 0.3;
        else if (rgb565 == UINT16_C(0xf800)) matches = matches && red >= 0.75 && red >= green + 0.3 && red >= blue + 0.3;
        else matches = matches && red <= 0.02 && green <= 0.02 && blue <= 0.02;
        allMatch = allMatch && matches;
    }
    if (passed != NULL) *passed = allMatch && samples.count == sizeof(points) / sizeof(points[0]);
    return samples;
}

- (BOOL)observeScene:(NSString *)name expectedSample:(uint32_t)expectedSample
    expectedColor:(uint16_t)expectedColor deliberateWrongPixel:(BOOL)wrongPixel
{
    const uint32_t previousPoll = self.lastPoll;
    DBSceneHostUpdate(self.host);
    DBSceneHostInteractiveObservation progress = {0};
    CGImageRef image = DBSceneHostCopyCanvasImage(self.host);
    const BOOL progressAvailable = DBSceneHostGetInteractiveObservation(self.host, &progress);
    const uint16_t oracleColor = wrongPixel ? UINT16_C(0xf800) : expectedColor;
    NSMutableDictionary<NSString *, NSNumber *> *expectedPixels = [NSMutableDictionary dictionary];
    expectedPixels[@"tile_top_left"] = @(expectedColor);
    expectedPixels[@"tile_bottom_right"] = @(expectedColor);
    expectedPixels[@"tile_center"] = @(oracleColor);
    expectedPixels[@"before_x"] = @0;
    expectedPixels[@"after_x"] = @0;
    expectedPixels[@"before_y"] = @0;
    expectedPixels[@"after_y"] = @0;
    BOOL drawPass = NO;
    NSDictionary<NSString *, NSArray<NSNumber *> *> *drawSamples =
        [self renderDrawSamplesForExpected:expectedPixels passed:&drawPass];
    static const struct { __unsafe_unretained NSString *name; uint32_t x, y; } points[] = {
        {@"tile_top_left", 64U, 64U}, {@"tile_bottom_right", 79U, 79U},
        {@"tile_center", 72U, 72U}, {@"before_x", 63U, 64U}, {@"after_x", 80U, 64U},
        {@"before_y", 64U, 63U}, {@"after_y", 64U, 80U}
    };
    NSMutableDictionary<NSString *, NSDictionary *> *pixelSamples = [NSMutableDictionary dictionary];
    BOOL pixelsPass = YES;
    for (size_t index = 0U; index < sizeof(points) / sizeof(points[0]); ++index) {
        uint16_t raw = 0U, provider = 0U;
        const BOOL rawAvailable = DBSceneHostReadRawPixel(self.host, points[index].x, points[index].y, &raw);
        const BOOL providerAvailable = DBSceneHostReadImageProviderPixel(image, points[index].x, points[index].y, &provider);
        const uint16_t expected = [expectedPixels[points[index].name] unsignedShortValue];
        NSArray<NSNumber *> *draw = drawSamples[points[index].name] ?: @[@0.0, @0.0, @0.0, @0.0];
        const BOOL pixelMatch = rawAvailable && providerAvailable && raw == expected && provider == expected;
        pixelSamples[points[index].name] = @{@"raw_pixel": @(raw), @"provider_pixel": @(provider),
            @"expected_pixel": @(expected), @"raw_available": @(rawAvailable),
            @"provider_available": @(providerAvailable), @"draw_rgba": draw};
        pixelsPass = pixelsPass && pixelMatch;
    }
    uint16_t rawCenter = 0U, providerCenter = 0U;
    const BOOL rawCenterAvailable = DBSceneHostReadRawPixel(self.host, 72U, 72U, &rawCenter);
    const BOOL providerCenterAvailable = DBSceneHostReadImageProviderPixel(image, 72U, 72U, &providerCenter);
    if (image != NULL) CGImageRelease(image);
    const BOOL progressPass = progressAvailable && progress.busy == 0U &&
        progress.poll > previousPoll && progress.sampled == expectedSample;
    const BOOL pass = progressPass && pixelsPass && drawPass;
    NSDictionary *record = @{@"name": name, @"poll": @(progress.poll), @"sampled": @(progress.sampled),
        @"busy": @(progress.busy), @"retired": @(progress.retired), @"expected_sample": @(expectedSample),
        @"raw_pixel": @(rawCenter), @"provider_pixel": @(providerCenter), @"expected_pixel": @(oracleColor),
        @"raw_available": @(rawCenterAvailable), @"provider_available": @(providerCenterAvailable),
        @"production_draw": @(drawPass), @"pixel_samples": pixelSamples, @"passed": @(pass)};
    [self.observations addObject:record];
    self.lastPoll = progress.poll;
    if (!pass) {
        NSString *reason = @"INTERACTIVE_ORACLE";
        if (wrongPixel && progressPass && rawCenterAvailable && providerCenterAvailable &&
            rawCenter == expectedColor && providerCenter == expectedColor && !drawPass)
            reason = @"WRONG_EXPECTED_PIXEL";
        else if ([self.mode isEqualToString:@"suppress-input"] && [name isEqualToString:@"pressed"] &&
            progressAvailable && progress.poll > previousPoll && progress.busy == 0U &&
            progress.sampled == UINT32_C(0xffff) && rawCenterAvailable && providerCenterAvailable &&
            rawCenter == UINT16_C(0x07e0) && providerCenter == UINT16_C(0x07e0) && !drawPass)
            reason = @"SUPPRESSED_INPUT";
        [self.failures addObject:reason];
        self.exitCode = 1;
    }
    return pass;
}

- (void)finish
{
    NSWindow *window = DBSceneHostWindow(self.host);
    DBSceneHostInteractiveObservation progress = {0};
    (void)DBSceneHostGetInteractiveObservation(self.host, &progress);
    const char *executablePath = NSBundle.mainBundle.executablePath.fileSystemRepresentation;
    NSString *executableSHA = executablePath != NULL ? db_file_sha256([NSString stringWithUTF8String:executablePath]) : @"";
    NSDictionary *record = @{
        @"schema": @1, @"run_id": self.runID, @"pid": @(getpid()),
        @"build_id": @EXPECTED_BUILD_ID, @"api_revision": @(DB_API_REVISION),
        @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256, @"executable_sha256": executableSHA,
        @"mode": self.mode, @"status": self.unavailable ? @"unavailable" :
            (self.exitCode == 0 ? @"passed" : @"expected_failure"),
        @"exit_code": @(self.exitCode),
        @"window_visible": @(window.isVisible), @"window_key": @(window.isKeyWindow),
        @"application_active": @(NSApp.isActive), @"canvas_first_responder": @(window.firstResponder == DBSceneHostCanvas(self.host)),
        @"events": @(DBSceneHostEventCount(self.host)),
        @"dispatched_events": @(DBSceneHostDispatchedEventCount(self.host)),
        @"reset_count": @(DBSceneHostResetCount(self.host)), @"preflight": self.foregroundChecks,
        @"observations": self.observations, @"failures": self.failures,
        @"final_poll": @(progress.poll), @"final_sampled": @(progress.sampled), @"final_busy": @(progress.busy)
    };
    NSError *error = nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingSortedKeys error:&error];
    if (data == nil || ![data writeToFile:self.reportPath options:NSDataWritingAtomic error:&error]) {
        (void)fprintf(stderr, "INTERACTIVE_REPORT: could not write native result\n");
        self.exitCode = 70;
    }
    if (self.unavailable) (void)fprintf(stderr, "INTERACTIVE_UNAVAILABLE: own app window did not remain visible, active and key\n");
    else if (self.failures.count != 0U) (void)fprintf(stderr, "INTERACTIVE_EXPECTED_FAILURE: %s\n", self.failures.firstObject.UTF8String);
    [NSApp stop:nil];
    NSEvent *wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0
        context:nil subtype:0 data1:0 data2:0];
    if (wake != nil) [NSApp postEvent:wake atStart:YES];
    DBSceneHostClose(self.host);
    self.host = nil;
}

- (void)tick:(NSTimer *)timer
{
    (void)timer;
    if (self.step == 0U) {
        if (CFAbsoluteTimeGetCurrent() > self.deadline) {
            DBSceneHostFocusObservation focus = {0};
            (void)DBSceneHostGetFocusObservation(self.host, &focus);
            [self.foregroundChecks addObject:@{@"event": @"startup", @"visible": @(focus.window_visible),
                @"active": @(focus.application_active), @"key": @(focus.window_key),
                @"can_be_key": @(focus.window_can_be_key), @"events_before": @(DBSceneHostEventCount(self.host)),
                @"passed": @NO}];
            self.unavailable = YES;
            self.exitCode = 77;
            [self finish];
            return;
        }
        DBSceneHostFocusObservation focus = {0};
        (void)DBSceneHostGetFocusObservation(self.host, &focus);
        NSWindow *window = DBSceneHostWindow(self.host);
        const BOOL needsEvents = [self.mode isEqualToString:@"positive"] ||
            [self.mode isEqualToString:@"suppress-input"];
        if (!focus.window_visible || (needsEvents && (!focus.application_active || !focus.window_key ||
            window.firstResponder != DBSceneHostCanvas(self.host)))) return;
        self.lastPoll = 0U;
        if ([self.mode isEqualToString:@"missing-output"]) {
            DBSceneHostUpdate(self.host);
            if (!DBSceneHostHasGuestImage(self.host)) {
                [self.failures addObject:@"INITIAL_OUTPUT_MISSING"];
                self.exitCode = 1;
                [self finish];
                return;
            }
            DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureMissingOutput);
            DBSceneHostUpdate(self.host);
            const BOOL missing = !DBSceneHostHasGuestImage(self.host);
            DBSceneHostInteractiveObservation progress = {0};
            (void)DBSceneHostGetInteractiveObservation(self.host, &progress);
            uint16_t stale = 0U;
            const BOOL staleReadable = DBSceneHostReadRawPixel(self.host, 72U, 72U, &stale);
            [self.observations addObject:@{@"name": @"missing_output", @"poll": @(progress.poll),
                @"sampled": @(progress.sampled), @"busy": @(progress.busy),
                @"has_image": [NSNumber numberWithBool:!missing],
                @"stale_raw_readable": [NSNumber numberWithBool:staleReadable]}];
            [self.failures addObject:missing && !staleReadable && progress.busy == 0U && progress.sampled == UINT32_C(0xffff) ?
                @"MISSING_OUTPUT" : @"MISSING_OUTPUT_NOT_SUPPRESSED"];
            self.exitCode = 1;
            [self finish];
            return;
        }
        const BOOL neutralPassed = [self observeScene:@"neutral" expectedSample:UINT32_C(0xffff)
            expectedColor:UINT16_C(0x07e0) deliberateWrongPixel:[self.mode isEqualToString:@"wrong-pixel"]];
        if ([self.mode isEqualToString:@"wrong-pixel"]) {
            if (neutralPassed) {
                [self.failures addObject:@"UNEXPECTED_CONTROL_PASS"];
                self.exitCode = 1;
            }
            [self finish];
            return;
        }
        if (!neutralPassed) { [self finish]; return; }
        if (![self preflightBeforeEvent:@"space-down"]) { [self finish]; return; }
        if ([self.mode isEqualToString:@"suppress-input"])
            DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureSuppressInput);
        self.expectedDispatched = DBSceneHostDispatchedEventCount(self.host) + 1U;
        [self postKeyDown:YES keyCode:49U characters:@" "];
        self.step = 1U;
        self.deadline = CFAbsoluteTimeGetCurrent() + 3.0;
        return;
    }
    if (self.step == 1U) {
        if (CFAbsoluteTimeGetCurrent() > self.deadline) {
            [self.failures addObject:@"EVENT_DISPATCH"];
            self.exitCode = 1;
            [self finish];
            return;
        }
        if (DBSceneHostDispatchedEventCount(self.host) < self.expectedDispatched) return;
        const BOOL pressedPassed = [self observeScene:@"pressed" expectedSample:UINT32_C(0xfffb)
            expectedColor:UINT16_C(0xf800) deliberateWrongPixel:NO];
        if ([self.mode isEqualToString:@"suppress-input"]) {
            if (pressedPassed) {
                [self.failures addObject:@"UNEXPECTED_CONTROL_PASS"];
                self.exitCode = 1;
            }
            [self finish];
            return;
        }
        if (!pressedPassed) { [self finish]; return; }
        if (![self preflightBeforeEvent:@"space-up"]) { [self finish]; return; }
        self.expectedDispatched = DBSceneHostDispatchedEventCount(self.host) + 1U;
        [self postKeyDown:NO keyCode:49U characters:@" "];
        self.step = 2U;
        self.deadline = CFAbsoluteTimeGetCurrent() + 3.0;
        return;
    }
    if (self.step == 2U) {
        if (CFAbsoluteTimeGetCurrent() > self.deadline) {
            [self.failures addObject:@"EVENT_DISPATCH"];
            self.exitCode = 1;
            [self finish];
            return;
        }
        if (DBSceneHostDispatchedEventCount(self.host) < self.expectedDispatched) return;
        if (![self observeScene:@"released" expectedSample:UINT32_C(0xffff)
            expectedColor:UINT16_C(0x07e0) deliberateWrongPixel:NO]) { [self finish]; return; }
        if (![self preflightBeforeEvent:@"r-reset"]) { [self finish]; return; }
        self.expectedDispatched = DBSceneHostDispatchedEventCount(self.host) + 1U;
        [self postKeyDown:YES keyCode:15U characters:@"r"];
        self.step = 3U;
        self.deadline = CFAbsoluteTimeGetCurrent() + 3.0;
        return;
    }
    if (self.step == 3U) {
        if (CFAbsoluteTimeGetCurrent() > self.deadline) {
            [self.failures addObject:@"RESET_EVENT"];
            self.exitCode = 1;
            [self finish];
            return;
        }
        if (DBSceneHostDispatchedEventCount(self.host) < self.expectedDispatched) return;
        if (DBSceneHostResetCount(self.host) != 1U || DBSceneHostHasGuestImage(self.host)) {
            [self.failures addObject:@"RESET_CLEAR"];
            self.exitCode = 1;
            [self finish];
            return;
        }
        self.lastPoll = 0U;
        if (![self observeScene:@"reset_replay" expectedSample:UINT32_C(0xffff)
            expectedColor:UINT16_C(0x07e0) deliberateWrongPixel:NO]) { [self finish]; return; }
        self.exitCode = 0;
        [self finish];
    }
}
@end

static BOOL db_parse_arguments(int argc, const char *argv[], NSString **report, NSString **runID, NSString **mode)
{
    BOOL seenReport = NO, seenRunID = NO, seenMode = NO;
    *mode = @"positive";
    for (int index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--report") == 0 && index + 1 < argc && !seenReport) {
            *report = [NSString stringWithUTF8String:argv[++index]]; seenReport = *report != nil;
        } else if (strcmp(argv[index], "--run-id") == 0 && index + 1 < argc && !seenRunID) {
            *runID = [NSString stringWithUTF8String:argv[++index]]; seenRunID = *runID != nil;
        } else if (strcmp(argv[index], "--mode") == 0 && index + 1 < argc && !seenMode) {
            *mode = [NSString stringWithUTF8String:argv[++index]]; seenMode = *mode != nil;
        } else {
            return NO;
        }
    }
    BOOL validRunID = (*runID).length == 32U;
    for (NSUInteger index = 0U; validRunID && index < (*runID).length; ++index) {
        unichar c = [*runID characterAtIndex:index];
        validRunID = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    }
    return seenReport && seenRunID && validRunID &&
        ([(NSString *)*mode isEqualToString:@"positive"] || [(NSString *)*mode isEqualToString:@"suppress-input"] ||
            [(NSString *)*mode isEqualToString:@"wrong-pixel"] || [(NSString *)*mode isEqualToString:@"missing-output"]);
}

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        NSString *reportPath = nil, *runID = nil, *mode = nil;
        if (!db_parse_arguments(argc, argv, &reportPath, &runID, &mode)) {
            (void)fprintf(stderr, "USAGE: --report PATH --run-id 32hex [--mode positive|suppress-input|wrong-pixel|missing-output]\n");
            return 64;
        }
        NSString *executablePath = NSBundle.mainBundle.executablePath;
        NSDictionary *handshake = @{@"status": @"running", @"run_id": runID, @"pid": @(getpid()),
            @"build_id": @EXPECTED_BUILD_ID, @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256,
            @"executable_sha256": executablePath != nil ? db_file_sha256(executablePath) : @""};
        NSData *handshakeData = [NSJSONSerialization dataWithJSONObject:handshake options:NSJSONWritingSortedKeys error:nil];
        if (handshakeData == nil || ![handshakeData writeToFile:reportPath options:NSDataWritingAtomic error:nil]) {
            (void)fprintf(stderr, "INTERACTIVE_REPORT: could not write startup handshake\n");
            return 70;
        }
        NSError *error = nil;
        NSString *guest = [[NSBundle mainBundle] pathForResource:@"guest" ofType:@"bin"];
        DBSceneHost *host = DBSceneHostCreate(guest, &error);
        if (host == nil || error != nil) {
            (void)fprintf(stderr, "INITIALIZATION: compiled guest host rejected its bundled image\n");
            return 1;
        }
        (void)DBSceneHostStart(host, NO, YES);
        DBInteractiveSelfTest *test = [[DBInteractiveSelfTest alloc] init];
        test.host = host;
        if ([mode isEqualToString:@"wrong-pixel"] || [mode isEqualToString:@"missing-output"])
            DBSceneHostSetBackgroundSmoke(host, YES);
        test.reportPath = reportPath;
        test.runID = runID;
        test.mode = mode;
        test.observations = [NSMutableArray array];
        test.failures = [NSMutableArray array];
        test.foregroundChecks = [NSMutableArray array];
        test.deadline = CFAbsoluteTimeGetCurrent() + 5.0;
        test.exitCode = 1;
        [NSTimer scheduledTimerWithTimeInterval:0.01 target:test selector:@selector(tick:) userInfo:nil repeats:YES];
        [NSApp run];
        return test.exitCode;
    }
}
