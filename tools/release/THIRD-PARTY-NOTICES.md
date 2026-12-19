# Third-party notices

The player tarball contains project code, documentation and the two authorized
sample assets described below. It does not bundle SDL2, glibc or any other
shared library: the player links the runtime's system `libSDL2-2.0.so.0` and
`libc.so.6`, and the tarball contains neither.

## SDL2 (zlib license)

The player is built and linked against SDL2 2.30.11, whose source release has
SHA-256
`8b8d4aef2038533da814965220f88f77d60dfa0f32685f80ead65e501337da7f`.
The following notice is reproduced from the SDL2 2.30.11 `LICENSE.txt`:

```
Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

SDL2 is a separate work. It is not modified or redistributed by this tarball.

## Dreamblast

The Dreamblast player and host tools are licensed under the Apache License 2.0.
See `LICENSE` for the full text.

Copyright 2026 Dreamblast contributors.

## Test card and expected frame

`samples/testcard.bin` and `samples/testcard-frame.bin` are original
project-authored assets. They contain no third-party, Sega or retail content.
The owner authorized their redistribution under Apache-2.0 on 2026-12-10,
reaffirmed 2026-12-11.

The test card is 284 bytes with SHA-256
`50580e9066287ee5f337f7392f0bb1ebd2a8b333280030c7a221590161d07fc1`. The
expected frame is 153,600 bytes with SHA-256
`2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e`. The
sizes, digests and authorization record are repeated in `SAMPLES.md`.
