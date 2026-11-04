FROM ubuntu:24.04

ARG ZIG_VERSION=0.17.0
ARG UNITY_VERSION=2.6.1

ENV DEBIAN_FRONTEND=noninteractive
ENV PATH="/usr/local/zig:/root/.cargo/bin:${PATH}"
ENV UNITY_DIR=/opt/unity/src

# System packages
RUN apt-get update && apt-get install -y --no-install-recommends \
    gcc-14 \
    flex \
    bison \
    binutils \
    curl \
    xz-utils \
    ca-certificates \
    valgrind \
    lcov \
    gcc-riscv64-unknown-elf \
    binutils-riscv64-unknown-elf \
    qemu-user \
 && rm -rf /var/lib/apt/lists/*

# Rust
RUN curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs \
    | sh -s -- -y --no-modify-path

# Zig
RUN set -eux; \
    ARCH=$(uname -m); \
    curl -L "https://ziglang.org/download/${ZIG_VERSION}/zig-${ARCH}-linux-${ZIG_VERSION}.tar.xz" \
        | tar -xJ -C /usr/local; \
    mv "/usr/local/zig-${ARCH}-linux-${ZIG_VERSION}" /usr/local/zig

# Unity (used by make test_runner)
RUN set -eux; \
    curl -L "https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v${UNITY_VERSION}.tar.gz" \
        | tar -xz -C /opt; \
    mv "/opt/Unity-${UNITY_VERSION}" /opt/unity

WORKDIR /yyapl
COPY . .

RUN make clean && make yyapl

CMD ["./yyapl", "--help"]
