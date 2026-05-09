FROM ubuntu:24.04

ARG ZIG_VERSION=0.14.0

ENV DEBIAN_FRONTEND=noninteractive
ENV PATH="/usr/local/zig:/root/.cargo/bin:${PATH}"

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
    curl -L "https://ziglang.org/download/${ZIG_VERSION}/zig-linux-${ARCH}-${ZIG_VERSION}.tar.xz" \
        | tar -xJ -C /usr/local; \
    mv "/usr/local/zig-linux-${ARCH}-${ZIG_VERSION}" /usr/local/zig

WORKDIR /yyapl
COPY . .

RUN make clean && make yyapl

CMD ["./yyapl", "--help"]
