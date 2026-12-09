# Phase 7 review fixes and retained evidence

## Real AppKit view transform

2026-11-10. The first plan's bitmap oracle called the renderer shared by
drawRect but did not exercise AppKit's flipped-view CTM. A new independent test
obtains the compatible bitmap from bitmapImageRepForCachingDisplayInRect, then
uses cacheDisplayInRect to invoke the real view drawing path. It checks tile
center and its vertical mirror, actual draw invocation and unchanged guest work
for both neutral green and pressed red. This is view-cache evidence, not a
Window Server screenshot.

RED: run 3c8324a21357 showed the expected tile center black and its mirror colored
in both states. The helper-only oracle still passed. The fix compensates for
the flipped AppKit CTM at the drawRect boundary, leaving guest bytes and the
independently tested Quartz renderer unchanged.

GREEN: run 955aeda67628 passed the complete focused host check after the fix.
The compatible AppKit cache now has the colored tile at the intended position
and an opaque black mirror in both states. Exact raw RGB565/provider and RGBA
helper assertions remain unchanged. The real cache checks independent dominant
red/green and alpha because cache/profile conversion changes numeric components.
Saved appkit-neutral.png and appkit-pressed.png are local view-cache artifacts;
the neutral image was also inspected. No user data or actual-window capture.

Apple's documented cache contract requires a compatible bitmap:
[bitmapImageRepForCachingDisplayInRect](https://developer.apple.com/documentation/appkit/nsview/bitmapimagerepforcachingdisplay(in:))
and [cacheDisplayInRect](https://developer.apple.com/documentation/appkit/nsview/cachedisplay(in:to:)).

## Plan 02 follow-ups (completed)

Normal production main currently loads its bundled default only; it does not
parse the selected optional --fixture argument. Add bounded exact override
handling and explicit initialization diagnostics. Automate production-main
default-fixture launch with a bounded quiet lifetime/report control; a self-test
explicit path cannot prove the default resource lookup works.

The current driver uses subprocess.run capture_output and LaunchServices open.
Plan 02 must enforce bounded output and clean up the attributable native app,
not only the open launcher, on timeout. Bind a fresh launch/run handshake to the
actual executable/PID before accepting or terminating it; do not target another
instance. A directly owned native subprocess is also a valid simpler test path
if it retains genuine AppKit event-loop/callback evidence. Do not change OS
security settings or retry the stalled CUA service.


## Independent review corrections

2026-11-10. The code review identified loss of per-frame sample provenance at a
ring overflow gap and audio API errors mislabeled as queue OSStatus values. The
callback now copies each frame's sample tag into preallocated storage, and the
oracle checks those actual tags, including a read spanning a deliberately dropped
frame. Padding and PCM mismatches have an independent frame sentinel. Core audio
sampling errors retain their own category; production startup preserves the real
queue error instead of replacing it with -1. A failure/recovery test exercises the
real producer and Reset transaction.

The UI audit identified absent canvas focus indication and untested keyboard Reset.
The canvas now supplies a native focus mask and an explicit canvas/Reset key loop.
Ordinary queued Tab and Space events verify actual Reset focus and activation;
resigning the canvas clears held guest input even when no key-up arrives.

The security audit found that opening a FIFO before checking its type could block
fixture admission. RED: the previous production binary timed out on a FIFO with no
writer. Host and independent consumer now open nonblocking, require a regular file
of the exact admitted size, then read bounded bytes. GREEN: both production paths
refuse the same FIFO without waiting. Native JSON observations are capped before
decode, reject nonregular files, duplicate keys, nonfinite values and nonobject
roots; bounded regression tests cover those cases.

Production quiet smoke now passes its quiet flag through to queue startup and
records AudioQueueGetParameter volume/status; both production paths require actual
volume zero. A full host check requires genuine initial foreground availability
and reports a named unavailable result before dependent focus assertions. After
the owner made the Mac available, real focus transitions passed. A short first
audio callback previously froze an observation containing only seven active frames;
the observer now waits for at least 204 active frames before publishing its bounded
snapshot. It still fails at the deadline if enough guest PCM never arrives.

Current exact reports and retained regression evidence are in 07-EVIDENCE.md.
No CUA retry, permission change, new dependency or core/guest change was needed.
