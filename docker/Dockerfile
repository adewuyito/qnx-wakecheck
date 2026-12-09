ARG BASE_IMAGE=ubuntu:22.04@sha256:b000e69a50ff940390233025e7a337fb8469b509e2334fa4d018ac30f3e18cdb
FROM ${BASE_IMAGE}

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
       build-essential ca-certificates file libncurses5 \
       qemu-system-x86 qemu-utils openssh-client \
    && rm -rf /var/lib/apt/lists/*

# SDKs and licenses are supplied at runtime, never copied into an image layer.
WORKDIR /workspace
CMD ["bash"]
