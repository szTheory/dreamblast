# Phase 7 Audio Bridge Decision

## Recommendation

Keep the host bridge private to the optional macOS Objective-C/AppKit target and
AudioToolbox. The core already exposes caller-owned stereo PCM16LE at 44,100 Hz
through bounded `db_advance_audio` calls (maximum 4,096 frames); keep that
operation independent from CPU work and framebuffer snapshots. A serialized
host producer owns all machine calls and pushes copied PCM into a preallocated
2,048-frame SPSC ring (8 KiB). Use a preallocated 512-frame scratch block and
three 512-frame Audio Queue buffers. This gives about 46 ms of ring headroom and
35 ms of queued output at the nominal rate, with small fixed storage. Calls may
use smaller chunks than the core maximum.

Create the output queue with `AudioQueueNewOutputWithDispatchQueue` and a private
serial dispatch queue, so the ring has one producer and one serialized consumer
without running the callback on AppKit's main thread. Allocate queue buffers and
all state before start. Describe the queue format as interleaved linear PCM,
signed packed 16-bit stereo at 44,100 Hz (four bytes per frame), matching the
host's little-endian representation without conversion. The callback copies
available ring frames into the reusable Audio Queue buffer, zero-fills any
underrun remainder, sets the byte count, and re-enqueues it. It does not call
the machine, allocate, block, log, touch AppKit, or mutate UI state. Use C11
atomic indices/counters with acquire/release ordering; verify the actual atomics
are lock-free before starting audio, otherwise report audio initialization
failure.

The host producer paces `db_advance_audio` from host monotonic time using a
fractional 44,100-frames/second accumulator, capped to bounded work per pump.
It separately schedules bounded CPU work and framebuffer snapshots on the
host's presentation cadence. This is a reproducible host policy only; it does
not define guest cycles, VBlank, hardware audio timing, or synchronized A/V.

## Policy choices and failure behavior

| Concern | Decision | Reason / rejected alternative |
|---|---|---|
| Ring size | 2,048 frames; producer requests 512-frame chunks | 1,024 frames cuts buffering but tolerates less scheduling jitter; 4,096 frames can hold a maximum API request but doubles ring latency without need when using smaller chunks. |
| Underrun | Copy available frames, zero-fill the rest, increment atomic underrun frame/callback counters | Playback stays defined and no guest state is changed by callback demand. Do not repeat stale samples. |
| Overflow | Advance core samples normally, enqueue as much as free capacity allows, drop the newest tail, count dropped frames | The queue is bounded and no callback can wait for space. Never rewind or advance machine state based on ring occupancy. |
| Startup | Check every create/allocate/enqueue/start status; fill initial queue buffers before start; surface failure in host status | A callback can only recycle supplied buffers. Failed audio setup is explicit; video/input may remain usable, but the host-audio acceptance check fails. |
| Reset | Quiesce the producer; mark reconfiguring; `AudioQueueStop(queue, true)` from a control thread; after it returns clear ring and reset the machine on its serialized owner; refill buffers and restart | Stop is synchronous and discards pending presentation. Do not clear ring indices while callback can consume them. |
| Close / lifetime | Stop producer; mark stopping; immediate stop, then `AudioQueueDispose(queue, true)` from outside callbacks; keep ring, callback capture/state, and queue-owned storage alive through dispose return; only then destroy machine/state | Async disposal complicates lifetime; callback-initiated stop/dispose is unsafe for this ownership model. |
| Runtime error | Callback records first `OSStatus` and stops re-enqueueing; control thread observes it, stops/disposes, and updates visible status | No logging, AppKit, or teardown work in callback. Tests require a successful queue and reject initialization/enqueue errors. |

For a quiet automated smoke, set only that Audio Queue instance's
`kAudioQueueParam_Volume` to `0.0`; still require nonzero core PCM, nonzero
queued bytes, and callback consumption. Do not gate the test on system-wide
volume or whether the owner is listening. Callback consumption establishes that
the host callback used PCM buffers, not that a signal was audible or reached the
system output mix. Actual device audibility and optional loopback capture remain
separate observations; report them unavailable when the platform does not expose
a supported capture path.

## Verification and adversarial checks

- Deterministic local ring checks: wraparound, empty/full, partial write/read,
  producer overflow dropping only the new tail, consumer underrun zero-fill,
  reset only after consumer stop, and repeated start/stop state transitions.
- Host seam check: feed a known non-silent PCM pattern; verify copied callback
  bytes, underrun/overflow counters, successful enqueue/consumption counters,
  quiet queue-local volume, queue error propagation, reset discarding stale
  queued samples, and close without callback use-after-free.
- Core cross-check: preserve Phase 6's independent guest PCM oracle and prove
  that underrun, overflow, queue failure, reset, and callback activity do not
  add core calls or alter the sample position except for explicit serialized
  `db_advance_audio` operations.
- Adversarial cases: callback after stop begins, enqueue attempted during stop,
  late producer tick, full ring, empty ring, partial final buffer, audio device
  unavailable, allocation/start/enqueue failure, and window close during a
  callback. Verify teardown never frees callback state before disposal returns.

One important source limit: `AudioQueueOutputCallback` signals that a buffer is
available for reuse; Apple says this alone does not prove its samples have
played. `AudioQueueStop(..., true)` synchronously stops and may invoke callbacks
while stopping. The installed macOS 26.5 SDK header further says immediate stop
can still be followed by callbacks if called from a buffer callback, and dispose
must not itself be called from a buffer callback/property listener if the caller
needs the no-more-callbacks guarantee. Therefore perform stop/dispose on the
host control thread, retain callback state until `AudioQueueDispose(..., true)`
returns, and never use callback counts as audibility evidence. This lifecycle
qualification is from Apple's API documentation and the installed SDK header;
there is no claim here about undocumented callback timing or device audibility.

## Sources

- Apple [Audio Queue Services](https://developer.apple.com/documentation/audiotoolbox/audio-queue-services) and [AudioQueueNewOutputWithDispatchQueue](https://developer.apple.com/documentation/audiotoolbox/audioqueuenewoutputwithdispatchqueue%28_%3A_%3A_%3A_%3A_%3A%29): system PCM playback queues and selected serialized callback dispatch.
- Apple [AudioQueueOutputCallback](https://developer.apple.com/documentation/audiotoolbox/audioqueueoutputcallback): callback buffer reuse/re-enqueue contract and warning that callback invocation is not proof of playback completion.
- Apple [AudioQueueStop](https://developer.apple.com/documentation/audiotoolbox/audioqueuestop%28_%3A_%3A%29), [AudioQueueDispose](https://developer.apple.com/documentation/audiotoolbox/audioqueuedispose%28_%3A_%3A%29?language=objc), and [AudioQueueReset](https://developer.apple.com/documentation/audiotoolbox/audioqueuereset%28_%3A%29): synchronous/asynchronous stop and dispose, callback/lifecycle behavior, and stop/reset flushing.
- Apple [Audio Queue Parameters](https://developer.apple.com/documentation/audiotoolbox/1552626-audio-queue-parameters): volume is per playback queue; zero is silent for that queue instance.
- Local contract: `include/dreamblast/dreamblast.h`, `src/dreamblast.c`, and `docs/verification.md` define revision-5 host-serialized calls, PCM16LE stereo 44,100 Hz, caller-owned output, and the 4,096-frame API bound. `SCENE-HOST-VERIFY.md` requires ring isolation, explicit loss policy, callback consumption evidence, and separate audibility/loopback claims.
