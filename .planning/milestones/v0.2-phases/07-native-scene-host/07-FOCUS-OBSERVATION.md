# Phase 7 native focus observation and bounded remedy

2026-11-10. The first native scaffold RED used a real NSApplication run loop,
visible standard window, canvas first responder and queued NSEvent key-down/up.
Both events reached the canvas. The app remained inactive and its window non-key
in direct and LaunchServices launches. Escalation removed an XPC sandbox denial
but did not establish activation. Source guest/audio/drawing methods are still
stubs, so their expected RED results are not evidence of platform unavailability.
No Dreamblast native process remained at the subsequent targeted process check.

The native computer-use service returned timeoutReached without app state. That
call stalled for an abnormally long period; do not repeat it automatically or
change unrelated machine settings. No UI observation or focus result was obtained.

Independent bounded review concluded that key status is an extra prerequisite
for the first synthetic responder/bitmap tracer: NSApplication's ordinary event
queue and production drawing can be exercised without a foreground capture.
Keep the genuine event→guest→raw output→production draw→real queue→dispose
requirements unchanged. Report foreground availability separately; removing the
extra first-tracer prerequisite does not qualify actual keyboard targeting or
the finished app's focus-loss behavior. Full native qualification remains open
until key/focus transitions and required control behavior have evidence.

Selected small lifecycle remedy: initialize/order the window and establish its
first responder from applicationDidFinishLaunching, make one availability-guarded
activate request, then observe bounded completion/notifications. Check the
activation-policy result, canBecomeKeyWindow and isRunning. Do not override key
eligibility, spoof focus, repeatedly escalate or use another app to manufacture
activation. run already calls finishLaunching; calling it again is not the fix.
Optional session diagnostics retain only documented on-console and login-done
booleans, not user/session identity; they cannot establish screen lock state.

Primary evidence checked independently:
- [Application event dispatch](https://developer.apple.com/documentation/appkit/nsapplication/sendevent(_:))
- [Launch completion](https://developer.apple.com/documentation/appkit/nsapplicationdelegate/applicationdidfinishlaunching(_:))
- [finishLaunching](https://developer.apple.com/documentation/appkit/nsapplication/finishlaunching())
- [Key eligibility](https://developer.apple.com/documentation/appkit/nswindow/canbecomekey)
- [Cooperative activation](https://developer.apple.com/documentation/appkit/passing-control-from-one-app-to-another-with-cooperative-activation)
- [Window Server session properties](https://developer.apple.com/documentation/coregraphics/window-server-session-properties)

Continue all unaffected production, native seam, package and verification work.
Keep the unresolved observation explicit; ask the owner only if a necessary
external action remains after a concrete reviewable implementation is ready.


## Resolved foreground qualification

2026-11-10. The owner confirmed the Mac was available. The corrected full native
check then observed an active/key window, two become-key notifications and one
resign-key notification. Ordinary queued events exercised held A, focus loss and
regain, Tab to Reset and Space activation with neutral guest state. Current exact
reports are recorded in 07-EVIDENCE.md. No further owner action is needed for this
focus requirement. Actual-window capture remains a separate Phase 8 observation;
the timed-out CUA service must not be retried automatically.
