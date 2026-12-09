#import "SceneHost.h"

#import <CommonCrypto/CommonDigest.h>
#import <dreamblast/dreamblast.h>
#import <math.h>
#import <stdio.h>
#import <string.h>
#import <unistd.h>

/* Native self-test for the timer-paced guest. Every constant below is a hand-written literal: the tile
 * geometry, the two colours, the mailbox words and the journey do not come from the guest source.
 *
 * Tick t (counted from 1 after every reset) completes one 16 by 16 tile at index (t - 1) mod 16, drawn at
 * x = 64 + 16 * index, y = 64 to 79, in green when the controller word observed by the handler has bit 2
 * set (A released) and red otherwise. Every other pixel stays black until its tile is first drawn.
 *
 * Background modes never ask for activation or key status: keyboard input is delivered by calling the
 * production canvas responder methods directly, so no event is queued with the operating system.
 * The own-window mode needs the app active with its window key and is only run when the driver was told
 * the owner authorised a bounded foreground run. */

#define PACED_GREEN UINT16_C(0x07e0)
#define PACED_RED UINT16_C(0xf800)
#define PACED_ROW_X 64U
#define PACED_ROW_Y 64U
#define PACED_TILE 16U
#define PACED_TILES 16U
#define PACED_NEUTRAL UINT32_C(0xffff)
#define PACED_PRESSED UINT32_C(0xfffb)
#define PACED_PRESS_BEFORE_TICK 4U
#define PACED_RELEASE_BEFORE_TICK 6U
#define PACED_LAST_TICK 18U
#define PACED_POINT_CAPACITY 96U

typedef struct DBPacedPoint {
    uint32_t x, y;
    uint16_t expected;
} DBPacedPoint;

typedef struct DBPacedSample {
    BOOL available, tickOK, sampleOK, rawOK, providerOK, drawOK, drawTrueOK, drawn;
    uint32_t tick, sampled, busy;
    uint64_t retired;
    uint16_t centerRaw, centerProvider;
} DBPacedSample;

@interface DBPacedSelfTest : NSObject {
    uint16_t _tiles[PACED_TILES];
}
@property(nonatomic, strong) DBSceneHost *host;
@property(nonatomic, copy) NSString *reportPath;
@property(nonatomic, copy) NSString *runID;
@property(nonatomic, copy) NSString *mode;
@property(nonatomic, strong) NSMutableArray<NSDictionary *> *observations;
@property(nonatomic, strong) NSMutableArray<NSString *> *failures;
@property(nonatomic, strong) NSMutableArray<NSArray<NSNumber *> *> *ticks;
@property(nonatomic, strong) NSMutableArray<NSDictionary *> *preflights;
@property(nonatomic, strong) NSMutableDictionary<NSString *, NSDictionary *> *marks;
@property(nonatomic, copy) NSString *unavailableReason;
@property(nonatomic) NSUInteger step;
@property(nonatomic) uint32_t lastTick;
@property(nonatomic) uint64_t lastRetired;
@property(nonatomic) uint32_t expectedDispatched;
@property(nonatomic) uint32_t responderCalls;
@property(nonatomic) uint32_t queuedEvents;
@property(nonatomic) uint32_t drawChecks;
@property(nonatomic) BOOL allDrawn;
@property(nonatomic) BOOL finished;
@property(nonatomic) int exitCode;
@property(nonatomic) double deadline;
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

static uint16_t db_colour_for_sample(uint32_t sampled)
{
    return (sampled & 4U) != 0U ? PACED_GREEN : PACED_RED;
}

static uint16_t db_flipped(uint16_t colour)
{
    return colour == PACED_GREEN ? PACED_RED : PACED_GREEN;
}

/* Probe points: three per tile, plus one pixel above and one below each tile, the column left of the row
 * and two far corners. Undrawn tiles are probed too, so a stray write anywhere on the row is caught. */
static size_t db_points(const uint16_t tiles[PACED_TILES], uint32_t current, BOOL wrong,
    DBPacedPoint out[PACED_POINT_CAPACITY])
{
    size_t count = 0U;
    for (uint32_t tile = 0U; tile < PACED_TILES; ++tile) {
        const uint32_t x0 = PACED_ROW_X + PACED_TILE * tile;
        const uint16_t colour = tiles[tile];
        const uint16_t centre = wrong && tile == current ? db_flipped(colour) : colour;
        out[count++] = (DBPacedPoint){x0, PACED_ROW_Y, colour};
        out[count++] = (DBPacedPoint){x0 + PACED_TILE - 1U, PACED_ROW_Y + PACED_TILE - 1U, colour};
        out[count++] = (DBPacedPoint){x0 + PACED_TILE / 2U, PACED_ROW_Y + PACED_TILE / 2U, centre};
        out[count++] = (DBPacedPoint){x0 + PACED_TILE / 2U, PACED_ROW_Y - 1U, 0U};
        out[count++] = (DBPacedPoint){x0 + PACED_TILE / 2U, PACED_ROW_Y + PACED_TILE, 0U};
    }
    out[count++] = (DBPacedPoint){PACED_ROW_X - 1U, PACED_ROW_Y, 0U};
    out[count++] = (DBPacedPoint){PACED_ROW_X - 1U, PACED_ROW_Y + PACED_TILE - 1U, 0U};
    out[count++] = (DBPacedPoint){0U, 0U, 0U};
    out[count++] = (DBPacedPoint){DB_FRAME_WIDTH - 1U, DB_FRAME_HEIGHT - 1U, 0U};
    return count;
}

static BOOL db_draw_matches(NSBitmapImageRep *bitmap, CGFloat sx, CGFloat sy, DBPacedPoint point)
{
    const NSInteger x = (NSInteger)floor(((CGFloat)point.x * 2.0 + 1.0) * sx);
    const NSInteger y = (NSInteger)floor(((CGFloat)point.y * 2.0 + 1.0) * sy);
    NSColor *color = [[bitmap colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
    if (color == nil) return NO;
    CGFloat red = 0.0, green = 0.0, blue = 0.0, alpha = 0.0;
    [color getRed:&red green:&green blue:&blue alpha:&alpha];
    BOOL matches = alpha >= 0.999;
    if (point.expected == PACED_GREEN) matches = matches && green >= 0.75 && green >= red + 0.3 && green >= blue + 0.3;
    else if (point.expected == PACED_RED) matches = matches && red >= 0.75 && red >= green + 0.3 && red >= blue + 0.3;
    else matches = matches && red <= 0.02 && green <= 0.02 && blue <= 0.02;
    return matches;
}

static NSNumber *db_bool(BOOL value) { return [NSNumber numberWithBool:value]; }

@implementation DBPacedSelfTest
- (BOOL)isOwnWindow { return [self.mode isEqualToString:@"own-window"]; }

- (BOOL)isControl
{
    return [self.mode isEqualToString:@"wrong-pixel"] || [self.mode isEqualToString:@"missing-output"] ||
        [self.mode isEqualToString:@"suppress-input"];
}

- (NSDictionary *)recordName:(NSString *)name status:(NSString *)status reason:(NSString *)reason
    sample:(DBPacedSample)sample
{
    return @{@"name": name, @"status": status, @"reason": reason, @"tick": @(sample.tick),
        @"sampled": @(sample.sampled), @"busy": @(sample.busy), @"retired": @(sample.retired),
        @"pixel": @(sample.centerRaw)};
}

- (void)resetModel
{
    memset(_tiles, 0, sizeof(_tiles));
    self.lastTick = 0U;
    self.lastRetired = 0U;
}

/* One host update, then every check of the resulting frame: mailbox progress, the raw frame pixel, the
 * pixel read back from the image provider and the production cached-bitmap draw. The model tile for the
 * observed tick takes the colour implied by the controller word the oracle expects. */
- (DBPacedSample)observeExpectedSample:(uint32_t)expectedSample wrong:(BOOL)wrong
{
    DBPacedSample sample;
    memset(&sample, 0, sizeof(sample));
    DBSceneHostUpdate(self.host);
    DBSceneHostInteractiveObservation progress = {0};
    sample.available = DBSceneHostGetInteractiveObservation(self.host, &progress);
    sample.tick = progress.poll;
    sample.sampled = progress.sampled;
    sample.busy = progress.busy;
    sample.retired = progress.retired;
    sample.tickOK = sample.available && progress.busy == 0U && progress.poll == self.lastTick + 1U &&
        progress.retired > self.lastRetired;
    sample.sampleOK = sample.available && progress.sampled == expectedSample;
    const uint32_t index = (progress.poll + PACED_TILES - 1U) % PACED_TILES;
    if (progress.poll >= 1U) _tiles[index] = db_colour_for_sample(expectedSample);
    DBPacedPoint points[PACED_POINT_CAPACITY];
    const size_t count = db_points(_tiles, index, wrong, points);
    /* The same probe points with the true expectation. Only the wrong-pixel control differs from `points`,
     * and only at one centre pixel, so the draw is matched against both and the two results are compared. */
    DBPacedPoint truePoints[PACED_POINT_CAPACITY];
    const size_t trueCount = db_points(_tiles, index, NO, truePoints);

    CGImageRef image = DBSceneHostCopyCanvasImage(self.host);
    sample.rawOK = YES;
    sample.providerOK = image != NULL;
    for (size_t at = 0U; at < count; ++at) {
        uint16_t raw = 0U, provider = 0U;
        const BOOL rawAvailable = DBSceneHostReadRawPixel(self.host, points[at].x, points[at].y, &raw);
        const BOOL providerAvailable = DBSceneHostReadImageProviderPixel(image, points[at].x, points[at].y, &provider);
        sample.rawOK = sample.rawOK && rawAvailable && raw == points[at].expected;
        sample.providerOK = sample.providerOK && providerAvailable && provider == points[at].expected;
    }
    (void)DBSceneHostReadRawPixel(self.host, PACED_ROW_X + PACED_TILE * index + PACED_TILE / 2U,
        PACED_ROW_Y + PACED_TILE / 2U, &sample.centerRaw);
    (void)DBSceneHostReadImageProviderPixel(image, PACED_ROW_X + PACED_TILE * index + PACED_TILE / 2U,
        PACED_ROW_Y + PACED_TILE / 2U, &sample.centerProvider);
    if (image != NULL) CGImageRelease(image);

    NSView *canvas = DBSceneHostCanvas(self.host);
    const uint32_t before = DBSceneHostCanvasDrawCount(self.host);
    NSBitmapImageRep *bitmap = [canvas bitmapImageRepForCachingDisplayInRect:canvas.bounds];
    sample.drawOK = NO;
    sample.drawTrueOK = NO;
    if (bitmap != nil && bitmap.pixelsWide != 0 && bitmap.pixelsHigh != 0) {
        [canvas cacheDisplayInRect:canvas.bounds toBitmapImageRep:bitmap];
        sample.drawn = DBSceneHostCanvasDrawCount(self.host) > before;
        const CGFloat sx = (CGFloat)bitmap.pixelsWide / NSWidth(canvas.bounds);
        const CGFloat sy = (CGFloat)bitmap.pixelsHigh / NSHeight(canvas.bounds);
        sample.drawOK = sample.drawn;
        for (size_t at = 0U; at < count && sample.drawOK; ++at)
            sample.drawOK = db_draw_matches(bitmap, sx, sy, points[at]);
        sample.drawTrueOK = sample.drawn;
        for (size_t at = 0U; at < trueCount && sample.drawTrueOK; ++at)
            sample.drawTrueOK = db_draw_matches(bitmap, sx, sy, truePoints[at]);
    }
    self.drawChecks += 1U;
    self.allDrawn = self.allDrawn && sample.drawOK;
    [self.ticks addObject:@[@(progress.poll), @(progress.sampled), @(progress.retired)]];
    self.lastTick = progress.poll;
    self.lastRetired = progress.retired;
    return sample;
}

- (BOOL)samplePasses:(DBPacedSample)sample
{
    return sample.available && sample.tickOK && sample.sampleOK && sample.rawOK && sample.providerOK && sample.drawOK;
}

- (void)failWithReason:(NSString *)reason name:(NSString *)name sample:(DBPacedSample)sample
{
    [self.failures addObject:reason];
    [self.observations addObject:[self recordName:name status:@"failed" reason:reason sample:sample]];
    self.exitCode = 1;
    [self finish];
}

/* Names the first failing layer of an unexpected positive-journey mismatch. */
- (void)failJourney:(NSString *)label sample:(DBPacedSample)sample
{
    if (!sample.available || !sample.tickOK || !sample.sampleOK)
        [self failWithReason:@"TICK_PROGRESS" name:@"tick-progress" sample:sample];
    else if (!sample.rawOK || !sample.providerOK)
        [self failWithReason:@"ORACLE_PIXEL" name:label sample:sample];
    else
        [self failWithReason:@"CACHED_DRAW" name:@"cached-draw" sample:sample];
}

- (BOOL)ownForeground
{
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSWindow *window = DBSceneHostWindow(self.host);
    return focus.window_visible != 0U && focus.window_can_be_key != 0U && focus.window_key != 0U &&
        focus.application_active != 0U && window.firstResponder == DBSceneHostCanvas(self.host);
}

- (BOOL)preflightBeforeEvent:(NSString *)eventName
{
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSWindow *window = DBSceneHostWindow(self.host);
    const BOOL foreground = [self ownForeground];
    [self.preflights addObject:@{@"event": eventName, @"visible": db_bool(focus.window_visible != 0U),
        @"active": db_bool(focus.application_active != 0U), @"key": db_bool(focus.window_key != 0U),
        @"first_responder": db_bool(window.firstResponder == DBSceneHostCanvas(self.host)),
        @"events_before": @(DBSceneHostDispatchedEventCount(self.host)), @"passed": db_bool(foreground)}];
    if (!foreground) {
        self.unavailableReason = @"preflight-failed";
        self.exitCode = 77;
        return NO;
    }
    return YES;
}

/* Background modes call the production canvas responder directly; the own-window mode posts the key event
 * to the application queue and relies on the active key window to deliver it. */
- (BOOL)sendKey:(BOOL)down keyCode:(unsigned short)keyCode characters:(NSString *)characters name:(NSString *)name
{
    NSWindow *window = DBSceneHostWindow(self.host);
    NSEvent *event = [NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp
        location:NSZeroPoint modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:window.windowNumber context:nil characters:characters
        charactersIgnoringModifiers:characters isARepeat:NO keyCode:keyCode];
    if (event == nil) return NO;
    self.expectedDispatched = DBSceneHostDispatchedEventCount(self.host) + 1U;
    if ([self isOwnWindow]) {
        if (![self preflightBeforeEvent:name]) return NO;
        self.queuedEvents += 1U;
        [NSApp postEvent:event atStart:NO];
        self.deadline = CFAbsoluteTimeGetCurrent() + 3.0;
        return YES;
    }
    NSView *canvas = DBSceneHostCanvas(self.host);
    self.responderCalls += 1U;
    if (down) [canvas keyDown:event];
    else [canvas keyUp:event];
    return YES;
}

- (BOOL)dispatchReached { return DBSceneHostDispatchedEventCount(self.host) >= self.expectedDispatched; }

- (void)finish
{
    if (self.finished) return;
    self.finished = YES;
    NSWindow *window = DBSceneHostWindow(self.host);
    const BOOL own = [self isOwnWindow];
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSString *ownStatus = @"unavailable";
    NSString *ownReason = @"not-authorised";
    if (own) {
        const BOOL passed = self.unavailableReason == nil && self.exitCode == 0 && self.failures.count == 0U &&
            DBSceneHostDispatchedEventCount(self.host) > 0U && self.queuedEvents > 0U;
        ownStatus = passed ? @"passed" : @"unavailable";
        ownReason = passed ? @"none" : (self.unavailableReason ?: @"journey-failed");
    }
    if ([self.mode isEqualToString:@"positive"] || (own && self.failures.count == 0U)) {
        if (own && self.unavailableReason == nil && ![ownStatus isEqualToString:@"passed"]) {
            self.exitCode = 1;
            [self.failures addObject:@"OWN_WINDOW_EVENTS"];
        }
        [self.observations addObject:@{@"name": @"own-window-events", @"status": ownStatus, @"reason": ownReason,
            @"tick": @0, @"sampled": @0, @"busy": @0, @"retired": @0, @"pixel": @0}];
    }
    const char *executablePath = NSBundle.mainBundle.executablePath.fileSystemRepresentation;
    NSString *executableSHA = executablePath != NULL ? db_file_sha256([NSString stringWithUTF8String:executablePath]) : @"";
    NSString *status = self.unavailableReason != nil ? @"unavailable" :
        (self.exitCode == 0 ? @"passed" : ([self isControl] ? @"expected_failure" : @"failed"));
    NSDictionary *record = @{
        @"schema": @1, @"run_id": self.runID, @"pid": @(getpid()), @"mode": self.mode,
        @"status": status, @"exit_code": @(self.exitCode), @"api_revision": @(DB_API_REVISION),
        @"build_id": @EXPECTED_BUILD_ID, @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256,
        @"image_bytes": @(DB_INTERACTIVE_GUEST_BYTES), @"executable_sha256": executableSHA,
        @"window_visible": db_bool(window.isVisible), @"window_key": db_bool(window.isKeyWindow),
        @"application_active": db_bool(NSApp.isActive), @"responder_calls": @(self.responderCalls),
        @"queued_events": @(self.queuedEvents), @"dispatched_events": @(DBSceneHostDispatchedEventCount(self.host)),
        @"reset_count": @(DBSceneHostResetCount(self.host)), @"draw_count": @(DBSceneHostCanvasDrawCount(self.host)),
        @"ticks": self.ticks, @"observations": self.observations, @"failures": self.failures,
        @"preflight": self.preflights,
        @"own_window": @{@"authorised": db_bool(own), @"status": ownStatus, @"reason": ownReason}
    };
    NSError *error = nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingSortedKeys error:&error];
    if (data == nil || ![data writeToFile:self.reportPath options:NSDataWritingAtomic error:&error]) {
        (void)fprintf(stderr, "PACED_REPORT: could not write native result\n");
        self.exitCode = 70;
    }
    if (self.unavailableReason != nil) (void)fprintf(stderr, "PACED_UNAVAILABLE: %s\n", self.unavailableReason.UTF8String);
    else if (self.failures.count != 0U) (void)fprintf(stderr, "PACED_FAILURE: %s\n", self.failures.firstObject.UTF8String);
    [NSApp stop:nil];
    NSEvent *wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0
        context:nil subtype:0 data1:0 data2:0];
    if (wake != nil) [NSApp postEvent:wake atStart:YES];
    DBSceneHostClose(self.host);
    self.host = nil;
}

- (void)markUnavailable:(NSString *)reason event:(NSString *)event
{
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    NSWindow *window = DBSceneHostWindow(self.host);
    [self.preflights addObject:@{@"event": event, @"visible": db_bool(focus.window_visible != 0U),
        @"active": db_bool(focus.application_active != 0U), @"key": db_bool(focus.window_key != 0U),
        @"first_responder": db_bool(window.firstResponder == DBSceneHostCanvas(self.host)),
        @"events_before": @(DBSceneHostDispatchedEventCount(self.host)), @"passed": db_bool(NO)}];
    self.unavailableReason = reason;
    self.exitCode = 77;
    [self finish];
}

/* The three negative controls. Each runs in the background and ends in exactly one named failure. */
- (void)runControl
{
    DBPacedSample first = [self observeExpectedSample:PACED_NEUTRAL wrong:[self.mode isEqualToString:@"wrong-pixel"]];
    if ([self.mode isEqualToString:@"wrong-pixel"]) {
        /* The only wrong thing is the expectation at one centre pixel: raw and provider hold the true
         * green, the production draw of the very same bitmap matches every probe point with the true
         * expectation and fails the deliberately wrong red. A draw that is broken anywhere fails the true
         * expectation as well, so it is reported as an unexpected result and not as this control. */
        const BOOL cause = first.available && first.tickOK && first.sampleOK && first.centerRaw == PACED_GREEN &&
            first.centerProvider == PACED_GREEN && first.drawTrueOK && !first.drawOK;
        [self.observations addObject:[self recordName:@"tick-progress" status:@"passed" reason:@"none" sample:first]];
        [self failWithReason:cause ? @"WRONG_EXPECTED_PIXEL" : @"UNEXPECTED_CONTROL_RESULT"
            name:@"cached-draw" sample:first];
        return;
    }
    if (![self samplePasses:first]) { [self failJourney:@"released" sample:first]; return; }
    [self.observations addObject:[self recordName:@"tick-progress" status:@"passed" reason:@"none" sample:first]];
    if ([self.mode isEqualToString:@"missing-output"]) {
        DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureMissingOutput);
        DBSceneHostUpdate(self.host);
        DBSceneHostInteractiveObservation progress = {0};
        const BOOL available = DBSceneHostGetInteractiveObservation(self.host, &progress);
        uint16_t stale = 0U;
        const BOOL staleReadable = DBSceneHostReadRawPixel(self.host, 72U, 72U, &stale);
        DBPacedSample second;
        memset(&second, 0, sizeof(second));
        second.available = available;
        second.tick = progress.poll;
        second.sampled = progress.sampled;
        second.busy = progress.busy;
        second.retired = progress.retired;
        const BOOL cause = available && progress.poll == first.tick + 1U && progress.busy == 0U &&
            progress.sampled == PACED_NEUTRAL && !DBSceneHostHasGuestImage(self.host) && !staleReadable;
        [self.ticks addObject:@[@(progress.poll), @(progress.sampled), @(progress.retired)]];
        [self failWithReason:cause ? @"MISSING_OUTPUT" : @"MISSING_OUTPUT_NOT_SUPPRESSED"
            name:@"missing-output" sample:second];
        return;
    }
    /* suppress-input: the host drops one A press, so the next completed tick still shows the released
     * word and a green tile where the pressed oracle expects the word 0xfffb and a red tile. */
    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureSuppressInput);
    if (![self sendKey:YES keyCode:49U characters:@" " name:@"space-down"]) return;
    DBPacedSample second = [self observeExpectedSample:PACED_PRESSED wrong:NO];
    const BOOL cause = second.available && second.tickOK && second.sampled == PACED_NEUTRAL &&
        second.centerRaw == PACED_GREEN && second.centerProvider == PACED_GREEN && !second.drawOK;
    [self failWithReason:cause ? @"SUPPRESSED_INPUT" : @"UNEXPECTED_CONTROL_RESULT"
        name:@"responder-press" sample:second];
}

/* The positive journey, one step per timer tick so that posted events can be delivered in own-window mode. */
- (void)tick:(NSTimer *)timer
{
    (void)timer;
    if (self.finished) return;
    const BOOL own = [self isOwnWindow];
    if (self.step == 0U) {
        DBSceneHostFocusObservation focus = {0};
        (void)DBSceneHostGetFocusObservation(self.host, &focus);
        const BOOL ready = focus.window_visible != 0U && (!own || [self ownForeground]);
        if (!ready) {
            if (CFAbsoluteTimeGetCurrent() > self.deadline) {
                if (own) [self markUnavailable:@"startup-not-ready" event:@"startup"];
                else { [self.failures addObject:@"STARTUP_DEADLINE"]; self.exitCode = 1; [self finish]; }
            }
            return;
        }
        [self resetModel];
        self.deadline = CFAbsoluteTimeGetCurrent() + 5.0;
        if ([self isControl]) { [self runControl]; return; }
        self.step = 1U;
        return;
    }
    if (CFAbsoluteTimeGetCurrent() > self.deadline) {
        [self.failures addObject:@"DEADLINE"];
        self.exitCode = 1;
        [self finish];
        return;
    }
    DBPacedSample sample;
    switch (self.step) {
    case 1U: /* ticks 1 to 3, A released */
        for (uint32_t tick = 1U; tick < PACED_PRESS_BEFORE_TICK; ++tick) {
            sample = [self observeExpectedSample:PACED_NEUTRAL wrong:NO];
            if (![self samplePasses:sample]) { [self failJourney:@"released" sample:sample]; return; }
            self.marks[@"released"] = [self recordName:@"released" status:@"passed" reason:@"none" sample:sample];
        }
        self.step = 2U;
        return;
    case 2U: /* press A */
        if (![self sendKey:YES keyCode:49U characters:@" " name:@"space-down"]) { [self finish]; return; }
        self.step = 3U;
        return;
    case 3U: /* ticks 4 and 5, A pressed: red tiles */
        if (![self dispatchReached]) {
            if (CFAbsoluteTimeGetCurrent() > self.deadline) { [self.failures addObject:@"EVENT_DISPATCH"]; self.exitCode = 1; [self finish]; }
            return;
        }
        for (uint32_t tick = PACED_PRESS_BEFORE_TICK; tick < PACED_RELEASE_BEFORE_TICK; ++tick) {
            sample = [self observeExpectedSample:PACED_PRESSED wrong:NO];
            if (![self samplePasses:sample]) { [self failJourney:own ? @"os-press" : @"responder-press" sample:sample]; return; }
            if (tick == PACED_PRESS_BEFORE_TICK)
                self.marks[own ? @"os-press" : @"responder-press"] =
                    [self recordName:own ? @"os-press" : @"responder-press" status:@"passed" reason:@"none" sample:sample];
        }
        self.step = 4U;
        return;
    case 4U: /* release A */
        if (![self sendKey:NO keyCode:49U characters:@" " name:@"space-up"]) { [self finish]; return; }
        self.step = 5U;
        return;
    case 5U: /* ticks 6 to 18, A released again, through the wrap at tick 17 */
        if (![self dispatchReached]) {
            if (CFAbsoluteTimeGetCurrent() > self.deadline) { [self.failures addObject:@"EVENT_DISPATCH"]; self.exitCode = 1; [self finish]; }
            return;
        }
        for (uint32_t tick = PACED_RELEASE_BEFORE_TICK; tick <= PACED_LAST_TICK; ++tick) {
            sample = [self observeExpectedSample:PACED_NEUTRAL wrong:NO];
            if (![self samplePasses:sample]) { [self failJourney:own ? @"os-release" : @"responder-release" sample:sample]; return; }
            if (tick == PACED_RELEASE_BEFORE_TICK)
                self.marks[own ? @"os-release" : @"responder-release"] =
                    [self recordName:own ? @"os-release" : @"responder-release" status:@"passed" reason:@"none" sample:sample];
            self.marks[@"tick-progress"] = [self recordName:@"tick-progress" status:@"passed" reason:@"none" sample:sample];
            self.marks[@"cached-draw"] = [self recordName:@"cached-draw" status:@"passed" reason:@"none" sample:sample];
        }
        self.step = 6U;
        return;
    case 6U: /* reset through the production responder */
        if (![self sendKey:YES keyCode:15U characters:@"r" name:@"r-reset"]) { [self finish]; return; }
        self.step = 7U;
        return;
    default: /* replay of the initial trace */
        if (![self dispatchReached]) {
            if (CFAbsoluteTimeGetCurrent() > self.deadline) { [self.failures addObject:@"RESET_EVENT"]; self.exitCode = 1; [self finish]; }
            return;
        }
        if (DBSceneHostResetCount(self.host) != 1U || DBSceneHostHasGuestImage(self.host)) {
            DBPacedSample empty;
            memset(&empty, 0, sizeof(empty));
            [self failWithReason:@"RESET_CLEAR" name:@"reset" sample:empty];
            return;
        }
        [self resetModel];
        sample = [self observeExpectedSample:PACED_NEUTRAL wrong:NO];
        if (![self samplePasses:sample]) { [self failJourney:@"reset" sample:sample]; return; }
        self.marks[@"reset"] = [self recordName:@"reset" status:@"passed" reason:@"none" sample:sample];
        if (!self.allDrawn) {
            [self failWithReason:@"CACHED_DRAW" name:@"cached-draw" sample:sample];
            return;
        }
        for (NSString *name in own ? @[@"tick-progress", @"released", @"os-press", @"os-release", @"cached-draw", @"reset"]
                : @[@"tick-progress", @"released", @"responder-press", @"responder-release", @"cached-draw", @"reset"]) {
            NSDictionary *mark = self.marks[name];
            if (mark == nil) { [self failWithReason:@"OBSERVATION_MISSING" name:name sample:sample]; return; }
            [self.observations addObject:mark];
        }
        self.exitCode = 0;
        [self finish];
        return;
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
        ([*mode isEqualToString:@"positive"] || [*mode isEqualToString:@"wrong-pixel"] ||
            [*mode isEqualToString:@"missing-output"] || [*mode isEqualToString:@"suppress-input"] ||
            [*mode isEqualToString:@"own-window"]);
}

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        NSString *reportPath = nil, *runID = nil, *mode = nil;
        if (!db_parse_arguments(argc, argv, &reportPath, &runID, &mode)) {
            (void)fprintf(stderr, "USAGE: --report PATH --run-id 32hex [--mode positive|wrong-pixel|missing-output|suppress-input|own-window]\n");
            return 64;
        }
        NSString *executablePath = NSBundle.mainBundle.executablePath;
        NSDictionary *handshake = @{@"status": @"running", @"run_id": runID, @"pid": @(getpid()),
            @"build_id": @EXPECTED_BUILD_ID, @"image_sha256": @DB_INTERACTIVE_GUEST_SHA256,
            @"executable_sha256": executablePath != nil ? db_file_sha256(executablePath) : @""};
        NSData *handshakeData = [NSJSONSerialization dataWithJSONObject:handshake options:NSJSONWritingSortedKeys error:nil];
        if (handshakeData == nil || ![handshakeData writeToFile:reportPath options:NSDataWritingAtomic error:nil]) {
            (void)fprintf(stderr, "PACED_REPORT: could not write startup handshake\n");
            return 70;
        }
        NSError *error = nil;
        NSString *guest = [[NSBundle mainBundle] pathForResource:@"guest" ofType:@"bin"];
        DBSceneHost *host = DBSceneHostCreate(guest, &error);
        if (host == nil || error != nil) {
            (void)fprintf(stderr, "INITIALIZATION: paced guest host rejected its bundled image\n");
            return 1;
        }
        (void)DBSceneHostStart(host, NO, YES);
        DBPacedSelfTest *test = [[DBPacedSelfTest alloc] init];
        test.host = host;
        /* Every mode but own-window stays in the background: the window is ordered in without activation. */
        if (![mode isEqualToString:@"own-window"]) DBSceneHostSetBackgroundSmoke(host, YES);
        test.reportPath = reportPath;
        test.runID = runID;
        test.mode = mode;
        test.observations = [NSMutableArray array];
        test.failures = [NSMutableArray array];
        test.ticks = [NSMutableArray array];
        test.preflights = [NSMutableArray array];
        test.marks = [NSMutableDictionary dictionary];
        test.allDrawn = YES;
        test.deadline = CFAbsoluteTimeGetCurrent() + 5.0;
        test.exitCode = 1;
        [NSTimer scheduledTimerWithTimeInterval:0.01 target:test selector:@selector(tick:) userInfo:nil repeats:YES];
        [NSApp run];
        return test.exitCode;
    }
}
