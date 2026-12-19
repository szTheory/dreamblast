#import "SceneHost.h"

#import <CommonCrypto/CommonDigest.h>
#import <CoreGraphics/CoreGraphics.h>
#import <dreamblast/dreamblast.h>
#import <stdio.h>
#import <string.h>
#import <unistd.h>

/* The frozen eight-bar card: one centre pixel per 30-row bar plus the
 * (319,239) sentinel. The expected words repeat the frozen pattern spec so the
 * driver can compare the native reads against its own independent oracle. */
static const struct {
    __unsafe_unretained NSString *name;
    uint32_t x, y;
    uint16_t word;
} db_testcard_probes[] = {
    {@"white", 160U, 15U, UINT16_C(0xffff)},
    {@"yellow", 160U, 45U, UINT16_C(0xffe0)},
    {@"cyan", 160U, 75U, UINT16_C(0x07ff)},
    {@"green", 160U, 105U, UINT16_C(0x07e0)},
    {@"magenta", 160U, 135U, UINT16_C(0xf81f)},
    {@"red", 160U, 165U, UINT16_C(0xf800)},
    {@"blue", 160U, 195U, UINT16_C(0x001f)},
    {@"black", 160U, 225U, UINT16_C(0x0000)},
    {@"sentinel", 319U, 239U, UINT16_C(0x7e57)}
};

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

static NSString *db_bytes_sha256(const uint8_t *bytes, size_t length)
{
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    if (bytes == NULL || CC_SHA256(bytes, (CC_LONG)length, digest) == NULL) return @"";
    NSMutableString *value = [NSMutableString stringWithCapacity:64U];
    for (size_t index = 0U; index < sizeof(digest); ++index) [value appendFormat:@"%02x", digest[index]];
    return value;
}

@interface DBTestCardSelfTest : NSObject
@property(nonatomic, strong) DBSceneHost *host;
@property(nonatomic, copy) NSString *reportPath;
@property(nonatomic, copy) NSString *runID;
@property(nonatomic, copy) NSString *mode;
@property(nonatomic, copy) NSString *oracleSHA256;
@property(nonatomic) uint64_t oracleBytes;
@property(nonatomic) uint64_t observedSourceRevision;
@property(nonatomic, strong) NSMutableArray<NSDictionary *> *pixelSamples;
@property(nonatomic, strong) NSMutableArray<NSString *> *observations;
@property(nonatomic, strong) NSMutableArray<NSString *> *failures;
@property(nonatomic) int exitCode;
@property(nonatomic) BOOL unavailable;
@property(nonatomic) BOOL audioReady;
@property(nonatomic) BOOL finished;
@property(nonatomic) double deadline;
- (void)tick:(NSTimer *)timer;
@end

@implementation DBTestCardSelfTest
- (NSDictionary *)captureRecord
{
    const BOOL authorized = CGPreflightScreenCaptureAccess();
    NSString *reason = authorized ? @"screencapturekit_unsupported" : @"screen_capture_access_denied";
    NSDictionary *row = @{@"status": @"unavailable", @"reason": reason};
    return @{@"method": @"ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter",
        @"pid": @(getpid()), @"neutral": row, @"pressed": row};
}

- (NSArray<NSDictionary *> *)samplePixels:(CGImageRef)image wrongExpectation:(BOOL)wrong
{
    NSMutableArray<NSDictionary *> *samples = [NSMutableArray array];
    for (size_t index = 0U; index < sizeof(db_testcard_probes) / sizeof(db_testcard_probes[0]); ++index) {
        uint16_t raw = 0U, provider = 0U;
        const BOOL rawAvailable = DBSceneHostReadRawPixel(self.host, db_testcard_probes[index].x,
            db_testcard_probes[index].y, &raw);
        const BOOL providerAvailable = DBSceneHostReadImageProviderPixel(image,
            db_testcard_probes[index].x, db_testcard_probes[index].y, &provider);
        const BOOL deliberateWrong = wrong && index == 0U;
        const uint16_t expected = deliberateWrong ? UINT16_C(0x0000) : db_testcard_probes[index].word;
        [samples addObject:@{@"name": db_testcard_probes[index].name, @"raw_pixel": @(raw),
            @"provider_pixel": @(provider), @"expected_pixel": @(expected),
            @"raw_available": @(rawAvailable), @"provider_available": @(providerAvailable)}];
    }
    return samples;
}

- (BOOL)samplesMatch:(NSArray<NSDictionary *> *)samples
{
    for (NSDictionary *sample in samples) {
        if (![sample[@"raw_available"] boolValue] || ![sample[@"provider_available"] boolValue]) return NO;
        if ([sample[@"raw_pixel"] unsignedShortValue] != [sample[@"expected_pixel"] unsignedShortValue]) return NO;
        if ([sample[@"provider_pixel"] unsignedShortValue] != [sample[@"expected_pixel"] unsignedShortValue]) return NO;
    }
    return YES;
}

- (void)runMissingOutput
{
    /* Drive the host's own DB_NO_OUTPUT path (the same injection the scene
     * lane uses) and require its observable consequence: no guest image and no
     * provider frame. The failure is then observed, not self-declared. */
    DBSceneHostSetTestFailure(self.host, DBSceneHostTestFailureMissingOutput);
    DBSceneHostUpdate(self.host);
    if (DBSceneHostHasGuestImage(self.host)) {
        [self.failures addObject:@"MISSING_OUTPUT_NOT_OBSERVED"];
    } else {
        [self.failures addObject:@"MISSING_OUTPUT"];
    }
    self.exitCode = 1;
    [self finishWithFrameSHA:@"" length:0U available:NO];
}

- (void)runPositiveOrWrong
{
    const BOOL wrong = [self.mode isEqualToString:@"wrong-pixel"];
    DBSceneHostUpdate(self.host);
    self.observedSourceRevision = DBSceneHostSnapshotSourceRevision(self.host);
    CGImageRef image = DBSceneHostCopyCanvasImage(self.host);
    NSArray<NSDictionary *> *samples = [self samplePixels:image wrongExpectation:wrong];
    uint8_t frame[DB_FRAME_BYTES];
    size_t frameLength = 0U;
    const BOOL frameAvailable = image != NULL &&
        DBSceneHostCopyProviderFrame(image, frame, sizeof(frame), &frameLength);
    if (image != NULL) CGImageRelease(image);
    [self.pixelSamples addObjectsFromArray:samples];
    if (frameAvailable) {
        [self.observations addObject:@"provider_frame"];
    } else {
        [self.observations addObject:@"provider_frame_unavailable:provider_frame_length_mismatch"];
    }
    NSString *frameSHA = frameAvailable ? db_bytes_sha256(frame, frameLength) : @"";

    if (wrong) {
        BOOL observed = NO;
        for (NSDictionary *sample in samples) {
            if ([sample[@"raw_pixel"] unsignedShortValue] != [sample[@"expected_pixel"] unsignedShortValue])
                observed = YES;
        }
        [self.failures addObject:observed ? @"WRONG_EXPECTED_PIXEL" : @"WRONG_PIXEL_NOT_OBSERVED"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }

    if (![self samplesMatch:samples]) {
        [self.failures addObject:@"PIXEL_ORACLE"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    /* The positive claims a full-frame oracle comparison, so the whole provider
     * frame must be present. A truncated or absent copy is a failure, never a
     * silently downgraded observation. */
    if (!frameAvailable) {
        [self.failures addObject:@"PROVIDER_FRAME_UNAVAILABLE"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    if (frameLength != (size_t)self.oracleBytes || ![frameSHA isEqualToString:self.oracleSHA256]) {
        [self.failures addObject:@"FRAME_DIGEST_MISMATCH"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:YES];
        return;
    }

    if (!DBSceneHostResetForSelfTest(self.host)) {
        [self.failures addObject:@"RESET_REQUEST"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    if (DBSceneHostResetCount(self.host) != 1U || DBSceneHostResetGeneration(self.host) != 1U ||
        DBSceneHostHasGuestImage(self.host) ||
        DBSceneHostRetired(self.host) != (uint64_t)DB_TESTCARD_WORK) {
        [self.failures addObject:@"RESET_CLEAR"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    DBSceneHostUpdate(self.host);
    CGImageRef replayImage = DBSceneHostCopyCanvasImage(self.host);
    NSArray<NSDictionary *> *replaySamples = [self samplePixels:replayImage wrongExpectation:NO];
    uint8_t replay[DB_FRAME_BYTES];
    size_t replayLength = 0U;
    const BOOL replayAvailable = replayImage != NULL &&
        DBSceneHostCopyProviderFrame(replayImage, replay, sizeof(replay), &replayLength);
    if (replayImage != NULL) CGImageRelease(replayImage);
    if (![self samplesMatch:replaySamples]) {
        [self.failures addObject:@"RESET_REPLAY_PIXELS"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    if (frameAvailable && (!replayAvailable || replayLength != frameLength ||
            memcmp(replay, frame, frameLength) != 0)) {
        [self.failures addObject:@"RESET_REPLAY_MISMATCH"];
        self.exitCode = 1;
        [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
        return;
    }
    [self.observations addObject:@"reset_replay"];
    self.exitCode = 0;
    [self finishWithFrameSHA:frameSHA length:frameLength available:frameAvailable];
}

- (void)finishWithFrameSHA:(NSString *)frameSHA length:(size_t)frameLength available:(BOOL)frameAvailable
{
    if (self.finished) return;
    self.finished = YES;
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    const uint32_t resetCount = DBSceneHostResetCount(self.host);
    if (focus.window_visible != 0U) [self.observations addObject:@"window_visible"];
    DBSceneHostClose(self.host);
    DBSceneHostLifecycleObservation life = {0};
    (void)DBSceneHostGetLifecycleObservation(self.host, &life);
    if (life.callbacks_balanced_at_dispose != 0U) [self.observations addObject:@"callbacks_balanced_at_dispose"];
    if (life.synchronous_dispose_succeeded != 0U) [self.observations addObject:@"synchronous_dispose_succeeded"];
    if (life.callbacks_balanced_at_dispose != 0U && life.synchronous_dispose_succeeded != 0U) {
        [self.observations addObject:@"clean_close"];
    } else if (life.queue_disposals == 0U) {
        /* This lane proves video only. If the host could not create an Audio
         * Queue there is no queue to dispose, so a missing synchronous dispose
         * is recorded as audio unavailability, not as a failed close. */
        [self.observations addObject:@"audio_unavailable"];
        [self.observations addObject:@"clean_close"];
    } else if (!self.unavailable) {
        [self.failures addObject:@"CLEAN_CLOSE"];
        self.exitCode = 1;
    }
    NSString *captureReason = CGPreflightScreenCaptureAccess() ? @"screencapturekit_unsupported" :
        @"screen_capture_access_denied";
    [self.observations addObject:[@"capture_unavailable:" stringByAppendingString:captureReason]];
    if (!self.audioReady) [self.observations addObject:@"audio_start_unavailable"];
    const char *executablePath = NSBundle.mainBundle.executablePath.fileSystemRepresentation;
    NSString *executableSHA = executablePath != NULL ?
        db_file_sha256([NSString stringWithUTF8String:executablePath]) : @"";
    NSDictionary *record = @{
        @"schema": @1, @"run_id": self.runID, @"pid": @(getpid()),
        @"build_id": @EXPECTED_BUILD_ID, @"api_revision": @(DB_API_REVISION),
        @"image_sha256": @DB_TESTCARD_GUEST_SHA256, @"executable_sha256": executableSHA,
        @"mode": self.mode,
        @"status": self.unavailable ? @"unavailable" : (self.exitCode == 0 ? @"passed" : @"expected_failure"),
        @"exit_code": @(self.exitCode),
        @"window_visible": [NSNumber numberWithBool:(focus.window_visible != 0U)],
        @"window_key": [NSNumber numberWithBool:(focus.window_key != 0U)],
        @"application_active": [NSNumber numberWithBool:(focus.application_active != 0U)],
        @"provider_frame_sha256": frameSHA ?: @"", @"provider_frame_length": @(frameLength),
        @"provider_frame_available": @(frameAvailable),
        @"pixel_samples": self.pixelSamples, @"reset_count": @(resetCount),
        @"reset_generation": @(DBSceneHostResetGeneration(self.host)),
        @"snapshot_source_revision": @(self.observedSourceRevision),
        @"capture": [self captureRecord],
        @"observations": self.observations, @"failures": self.failures
    };
    NSError *error = nil;
    NSData *data = [NSJSONSerialization dataWithJSONObject:record options:NSJSONWritingSortedKeys error:&error];
    if (data == nil || ![data writeToFile:self.reportPath options:NSDataWritingAtomic error:&error]) {
        (void)fprintf(stderr, "TESTCARD_REPORT: could not write native result\n");
        self.exitCode = 70;
    }
    if (self.unavailable) (void)fprintf(stderr, "TESTCARD_UNAVAILABLE: own window did not become visible\n");
    else if (self.failures.count != 0U)
        (void)fprintf(stderr, "TESTCARD_EXPECTED_FAILURE: %s\n", self.failures.firstObject.UTF8String);
    [NSApp stop:nil];
    NSEvent *wake = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0U timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:0
        context:nil subtype:0 data1:0 data2:0];
    if (wake != nil) [NSApp postEvent:wake atStart:YES];
}

- (void)tick:(NSTimer *)timer
{
    (void)timer;
    if (self.finished) return;
    if (CFAbsoluteTimeGetCurrent() > self.deadline) {
        self.unavailable = YES;
        self.exitCode = 77;
        [self.failures addObject:@"FOREGROUND_UNAVAILABLE"];
        [self finishWithFrameSHA:@"" length:0U available:NO];
        return;
    }
    DBSceneHostFocusObservation focus = {0};
    (void)DBSceneHostGetFocusObservation(self.host, &focus);
    if (focus.window_visible == 0U) return;
    if ([self.mode isEqualToString:@"missing-output"]) {
        [self runMissingOutput];
    } else {
        [self runPositiveOrWrong];
    }
}
@end

static BOOL db_parse_arguments(int argc, const char *argv[], NSString **report, NSString **runID,
    NSString **mode, NSString **oracleSHA256, uint64_t *oracleBytes)
{
    BOOL seenReport = NO, seenRunID = NO, seenMode = NO, seenSHA = NO, seenBytes = NO;
    *mode = @"positive";
    for (int index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--report") == 0 && index + 1 < argc && !seenReport) {
            *report = [NSString stringWithUTF8String:argv[++index]];
            seenReport = *report != nil;
        } else if (strcmp(argv[index], "--run-id") == 0 && index + 1 < argc && !seenRunID) {
            *runID = [NSString stringWithUTF8String:argv[++index]];
            seenRunID = *runID != nil;
        } else if (strcmp(argv[index], "--mode") == 0 && index + 1 < argc && !seenMode) {
            *mode = [NSString stringWithUTF8String:argv[++index]];
            seenMode = *mode != nil;
        } else if (strcmp(argv[index], "--oracle-sha256") == 0 && index + 1 < argc && !seenSHA) {
            *oracleSHA256 = [NSString stringWithUTF8String:argv[++index]];
            seenSHA = *oracleSHA256 != nil;
        } else if (strcmp(argv[index], "--oracle-bytes") == 0 && index + 1 < argc && !seenBytes) {
            char *end = NULL;
            unsigned long long parsed = strtoull(argv[++index], &end, 10);
            seenBytes = end != argv[index] && *end == '\0' && parsed == (unsigned long long)DB_FRAME_BYTES;
            *oracleBytes = (uint64_t)parsed;
        } else {
            return NO;
        }
    }
    BOOL validRunID = (*runID).length == 32U;
    for (NSUInteger index = 0U; validRunID && index < (*runID).length; ++index) {
        unichar c = [*runID characterAtIndex:index];
        validRunID = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    }
    BOOL validSHA = (*oracleSHA256).length == 64U;
    for (NSUInteger index = 0U; validSHA && index < (*oracleSHA256).length; ++index) {
        unichar c = [*oracleSHA256 characterAtIndex:index];
        validSHA = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    }
    return seenReport && seenRunID && seenSHA && seenBytes && validRunID && validSHA &&
        ([(NSString *)*mode isEqualToString:@"positive"] || [(NSString *)*mode isEqualToString:@"wrong-pixel"] ||
            [(NSString *)*mode isEqualToString:@"missing-output"]);
}

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        NSString *reportPath = nil, *runID = nil, *mode = nil, *oracleSHA256 = nil;
        uint64_t oracleBytes = 0U;
        if (!db_parse_arguments(argc, argv, &reportPath, &runID, &mode, &oracleSHA256, &oracleBytes)) {
            (void)fprintf(stderr, "USAGE: --report PATH --run-id 32hex --mode positive|wrong-pixel|missing-output"
                " --oracle-sha256 64hex --oracle-bytes 153600\n");
            return 64;
        }
        NSString *executablePath = NSBundle.mainBundle.executablePath;
        NSDictionary *handshake = @{@"status": @"running", @"run_id": runID, @"pid": @(getpid()),
            @"build_id": @EXPECTED_BUILD_ID, @"image_sha256": @DB_TESTCARD_GUEST_SHA256,
            @"executable_sha256": executablePath != nil ? db_file_sha256(executablePath) : @""};
        NSData *handshakeData = [NSJSONSerialization dataWithJSONObject:handshake
            options:NSJSONWritingSortedKeys error:nil];
        if (handshakeData == nil || ![handshakeData writeToFile:reportPath options:NSDataWritingAtomic error:nil]) {
            (void)fprintf(stderr, "TESTCARD_REPORT: could not write startup handshake\n");
            return 70;
        }
        NSError *error = nil;
        NSString *guest = [[NSBundle mainBundle] pathForResource:@"guest" ofType:@"bin"];
        DBSceneHost *host = DBSceneHostCreate(guest, &error);
        if (host == nil || error != nil) {
            (void)fprintf(stderr, "INITIALIZATION: compiled test-card host rejected its bundled image\n");
            return 1;
        }
        DBSceneHostSetBackgroundSmoke(host, YES);
        const BOOL audioReady = DBSceneHostStart(host, NO, YES);
        DBTestCardSelfTest *test = [[DBTestCardSelfTest alloc] init];
        test.host = host;
        test.reportPath = reportPath;
        test.runID = runID;
        test.mode = mode;
        test.oracleSHA256 = oracleSHA256;
        test.oracleBytes = oracleBytes;
        test.pixelSamples = [NSMutableArray array];
        test.observations = [NSMutableArray array];
        test.failures = [NSMutableArray array];
        test.exitCode = 1;
        test.audioReady = audioReady;
        test.deadline = CFAbsoluteTimeGetCurrent() + 5.0;
        [NSTimer scheduledTimerWithTimeInterval:0.01 target:test selector:@selector(tick:) userInfo:nil repeats:YES];
        [NSApp run];
        return test.exitCode;
    }
}
