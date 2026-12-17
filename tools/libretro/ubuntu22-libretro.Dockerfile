# The base is pinned by digest so the image does not move under a rebuild. The
# apt package set is still resolved from the live Ubuntu archive; byte-identical
# rebuilds require the recorded base_image_id in BUILD-INFO.txt, not the
# Dockerfile alone.
FROM ubuntu:22.04@sha256:b000e69a50ff940390233025e7a337fb8469b509e2334fa4d018ac30f3e18cdb

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install --no-install-recommends -y \
      ca-certificates gcc libc6-dev make binutils git python3 python3-pip \
 && rm -rf /var/lib/apt/lists/* \
 && python3 -m pip install --no-cache-dir --quiet cmake==3.28.3

WORKDIR /work
