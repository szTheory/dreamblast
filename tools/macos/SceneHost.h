#ifndef DREAMBLAST_SCENE_HOST_H
#define DREAMBLAST_SCENE_HOST_H

#import <AppKit/AppKit.h>
#import <stdint.h>

@class DBSceneHost;

typedef struct DBSceneHostFocusObservation {
    uint32_t window_visible;
    uint32_t window_key;
    uint32_t window_can_be_key;
    uint32_t application_active;
    uint32_t application_running;
    uint32_t activation_policy_set;
    uint32_t activation_requested;
    uint32_t became_key_count;
    uint32_t resigned_key_count;
} DBSceneHostFocusObservation;

typedef struct DBSceneHostCanvasObservation {
    uint32_t has_image;
    uint32_t frame_data_valid;
    uint32_t provider_data_valid;
    uint32_t image_width;
    uint32_t image_height;
    uint32_t image_bits_per_component;
    uint32_t image_bits_per_pixel;
    uint32_t image_bytes_per_row;
    uint16_t frame_data_pixel;
    uint16_t provider_data_pixel;
} DBSceneHostCanvasObservation;

typedef struct DBSceneHostLifecycleObservation {
    uint32_t callback_entries;
    uint32_t callback_exits;
    uint32_t queue_disposals;
    int32_t stop_status;
    int32_t dispose_status;
    uint32_t callbacks_balanced_at_dispose;
    uint32_t synchronous_dispose_succeeded;
#ifdef DB_HOST_SELFTEST
    uint32_t callback_error_cleanup_on_main_thread;
    uint32_t callback_enqueue_successes;
    int32_t callback_error;
#endif
} DBSceneHostLifecycleObservation;

typedef struct DBSceneHostPCMObservation {
    uint64_t start_sample;
    uint64_t first_mismatch_sample;
    uint32_t first_mismatch_frame;
    uint32_t captured_frames;
    uint32_t ring_copied_frames;
    uint32_t first_nonzero_offset;
    uint32_t guest_frames_checked;
    uint32_t silent_frames_checked;
    int16_t observed_left;
    int16_t observed_right;
    int16_t expected_sample;
} DBSceneHostPCMObservation;

typedef struct DBSceneHostTelemetryObservation {
    uint64_t requested_retired;
    uint64_t completed_retired;
    uint64_t requested_sample_frames;
    uint64_t produced_sample_frames;
    uint64_t produced_sample_bytes;
    uint64_t snapshot_requests;
    uint64_t successful_snapshots;
    uint32_t callback_entries;
    uint32_t callback_consumed_frames;
    uint32_t callback_zero_fill_frames;
    uint32_t reset_count;
} DBSceneHostTelemetryObservation;

typedef struct DBSceneHostInteractiveObservation {
    uint32_t poll;
    uint32_t sampled;
    uint32_t busy;
    uint64_t retired;
} DBSceneHostInteractiveObservation;

#ifdef DB_HOST_SELFTEST
typedef enum DBSceneHostTestFailurePoint {
    DBSceneHostTestFailureNone = 0,
    DBSceneHostTestFailureQueueCreate,
    DBSceneHostTestFailureBufferAllocate,
    DBSceneHostTestFailureSetupEnqueue,
    DBSceneHostTestFailureQueueStart,
    DBSceneHostTestFailureMissingFrame,
    DBSceneHostTestFailureInvalidFrame,
    DBSceneHostTestFailureGuestStop,
    DBSceneHostTestFailureAPIRun,
    DBSceneHostTestFailureAPIAudio,
    DBSceneHostTestFailureCallbackEnqueue,
    DBSceneHostTestFailureSuppressInput,
    DBSceneHostTestFailureBlankOutput,
    DBSceneHostTestFailureMissingOutput
} DBSceneHostTestFailurePoint;
#endif

DBSceneHost *DBSceneHostCreate(NSString *fixturePath, NSError **error);
void DBSceneHostUpdate(DBSceneHost *host);
void DBSceneHostClose(DBSceneHost *host);
NSWindow *DBSceneHostWindow(DBSceneHost *host);
NSView *DBSceneHostCanvas(DBSceneHost *host);
uint32_t DBSceneHostEventCount(DBSceneHost *host);
uint32_t DBSceneHostDispatchedEventCount(DBSceneHost *host);
uint32_t DBSceneHostResetCount(DBSceneHost *host);
uint32_t DBSceneHostCanvasDrawCount(DBSceneHost *host);
BOOL DBSceneHostGetCanvasObservation(DBSceneHost *host, uint32_t x, uint32_t y,
    DBSceneHostCanvasObservation *out);
BOOL DBSceneHostGetLifecycleObservation(DBSceneHost *host, DBSceneHostLifecycleObservation *out);
BOOL DBSceneHostHasAudioCallback(DBSceneHost *host);
BOOL DBSceneHostHasNonzeroConsumedPCM(DBSceneHost *host);
BOOL DBSceneHostVerifyConsumedPCM(DBSceneHost *host);
BOOL DBSceneHostGetPCMObservation(DBSceneHost *host, DBSceneHostPCMObservation *out);
BOOL DBSceneHostGetTelemetryObservation(DBSceneHost *host, DBSceneHostTelemetryObservation *out);
uint64_t DBSceneHostAudioPosition(DBSceneHost *host);
#ifdef DB_HOST_SELFTEST
void DBSceneHostSetBackgroundSmoke(DBSceneHost *host, BOOL enabled);
void DBSceneHostSetTestFailure(DBSceneHost *host, DBSceneHostTestFailurePoint point);
BOOL DBSceneHostDisposeAudioForTest(DBSceneHost *host);
BOOL DBSceneHostResetForSelfTest(DBSceneHost *host);
#ifdef DB_TESTCARD_HOST
uint32_t DBSceneHostResetGeneration(DBSceneHost *host);
uint64_t DBSceneHostSnapshotSourceRevision(DBSceneHost *host);
#endif
BOOL DBSceneHostHasAudioQueue(DBSceneHost *host);
BOOL DBSceneHostHasGuestImage(DBSceneHost *host);
BOOL DBSceneHostResetEnabled(DBSceneHost *host);
NSString *DBSceneHostStatusText(DBSceneHost *host);
void DBSceneHostProduceAudioForTest(DBSceneHost *host, double elapsed);
int32_t DBSceneHostCallbackEnqueueError(DBSceneHost *host);
uint32_t DBSceneHostCallbackEnqueueSuccesses(DBSceneHost *host);
#endif
BOOL DBSceneHostStart(DBSceneHost *host, BOOL automaticUpdates, BOOL muteQueue);
BOOL DBSceneHostRingSelfTest(void);
BOOL DBSceneHostGetFocusObservation(DBSceneHost *host, DBSceneHostFocusObservation *out);
BOOL DBSceneHostReadRawPixel(DBSceneHost *host, uint32_t x, uint32_t y, uint16_t *pixel);
BOOL DBSceneHostDrawCanvasForSelfTest(DBSceneHost *host, CGContextRef context, CGRect bounds);
CGImageRef DBSceneHostCopyCanvasImage(DBSceneHost *host);
BOOL DBSceneHostReadImageProviderPixel(CGImageRef image, uint32_t x, uint32_t y, uint16_t *pixel);
#ifdef DB_TESTCARD_HOST
BOOL DBSceneHostCopyProviderFrame(CGImageRef image, uint8_t *bytes, size_t capacity, size_t *length);
#endif
uint64_t DBSceneHostRetired(DBSceneHost *host);
BOOL DBSceneHostGetInteractiveObservation(DBSceneHost *host,
    DBSceneHostInteractiveObservation *out);

#endif
