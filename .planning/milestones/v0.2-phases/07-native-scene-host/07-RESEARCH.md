# Phase 7 implementation research

Reuse the three focused source-linked decision notes in 07-CONTEXT.md. They
independently checked current official Apple/CMake documentation and installed
SDK declarations. No further broad research phase is needed. Main-thread AppKit,
ordinary responder events, direct RGB565 drawing, private queue dispatch,
bounded SPSC storage and installed-only CMake consumers fit the selected scope.

Parent independently checked Apple's Audio Queue disposal and callback docs:
disposal with true is synchronous and ends callbacks, whereas output callback
reuse does not prove samples played. Stop/reset/dispose can invoke callbacks;
the callback must observe stopping before attempting enqueue, and storage stays
alive through disposal. Reset uses full disposal/recreation to avoid clearing
ring indices while a previous consumer could still use them.

Public primary references:
- https://developer.apple.com/documentation/audiotoolbox/audioqueuedispose(_:_:)
- https://developer.apple.com/documentation/audiotoolbox/audioqueueoutputcallback
- https://developer.apple.com/documentation/audiotoolbox/audio-queue-services
- https://developer.apple.com/documentation/coregraphics/cgimagepixelformatinfo/rgb565

An independent temporary C17/CoreGraphics probe on 2026-11-10 created a two-pixel
CGImage with 5 bits/component, 16 bits/pixel, four-byte row, DeviceRGB,
kCGBitmapByteOrder16Little | kCGImageAlphaNone | kCGImagePixelFormatRGB565 and
shouldInterpolate=false. Drawing bytes e0 07 00 f8 into an RGBA8 bitmap produced
00 ff 00 ff / ff 00 00 ff. This validates the local drawing primitive, not the
future app window, orientation, resizing or capture. Production host tests must
still exercise those actual seams with the admitted guest.

Build/source evidence and source-specific code insights are in the linked SDK
note. Preserve old fixture pins, revision 5, portable core exports and local-only
rights. Keep native-host artifacts distinct from Core's source/configuration ID.
