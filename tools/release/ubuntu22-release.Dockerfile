# Pinned Linux x86_64 release build image for the standalone SDL2 player and the
# libretro core. The base is pinned by digest so the image does not move under a
# rebuild; apt still resolves from the live Ubuntu archive, so byte-identical
# rebuilds require the recorded base_image_id in BUILD-INFO.txt, not this file
# alone.
#
# Ubuntu 22.04 supplies glibc 2.35, the floor the release gate enforces. Its
# distro SDL2 is 2.0.20, below the player's 2.0.22 minimum, so SDL2 2.30.11 is
# built from a digest-verified upstream release into /usr/local and linked
# dynamically. The distro libsdl2-dev is deliberately not installed: the source
# build is the only SDL2 in the image and nothing is bundled in the artifact.
FROM ubuntu:22.04@sha256:b000e69a50ff940390233025e7a337fb8469b509e2334fa4d018ac30f3e18cdb

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install --no-install-recommends -y \
      build-essential gcc libc6-dev make binutils git ca-certificates curl \
      python3 python3-pip file gzip tar coreutils \
 && rm -rf /var/lib/apt/lists/* \
 && python3 -m pip install --no-cache-dir --quiet cmake==3.28.3

# Build the pinned SDL2 release from source. The tarball is verified by SHA-256
# before extraction, built outside /work so the bind mount never sees the source
# tree, installed under /usr/local and registered with ldconfig, then removed.
ARG SDL2_VERSION=2.30.11
ARG SDL2_SHA256=8b8d4aef2038533da814965220f88f77d60dfa0f32685f80ead65e501337da7f
RUN set -eux; \
    mkdir -p /tmp/sdl2; \
    cd /tmp/sdl2; \
    curl -fsSL -o "SDL2-${SDL2_VERSION}.tar.gz" \
      "https://github.com/libsdl-org/SDL/releases/download/release-${SDL2_VERSION}/SDL2-${SDL2_VERSION}.tar.gz"; \
    echo "${SDL2_SHA256}  SDL2-${SDL2_VERSION}.tar.gz" | sha256sum -c -; \
    tar -xzf "SDL2-${SDL2_VERSION}.tar.gz"; \
    cmake -S "SDL2-${SDL2_VERSION}" -B build \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=/usr/local \
      -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF \
      -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF \
      -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF \
      -DSDL_JACK=OFF -DSDL_ESD=OFF -DSDL_ARTS=OFF -DSDL_NAS=OFF \
      -DSDL_LIBUDEV=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_FCITX=OFF; \
    cmake --build build --parallel 2; \
    cmake --install build; \
    ldconfig; \
    cd /; \
    rm -rf /tmp/sdl2

WORKDIR /work
