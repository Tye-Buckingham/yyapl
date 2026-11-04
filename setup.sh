#!/bin/sh
# setup.sh
set -e

ZIG_VERSION="0.17.0"
UNITY_VERSION="2.6.1"

die() { echo "ERROR: $1" >&2; exit 1; }

command -v curl  >/dev/null 2>&1 || die "curl required"
command -v sudo  >/dev/null 2>&1 || die "sudo required"
command -v make  >/dev/null 2>&1 || die "make required"

echo "==> Installing apt packages"
sudo apt-get update -qq
sudo apt-get install -y gcc-14 flex bison binutils valgrind lcov

echo "==> Installing Rust"
if ! command -v rustc >/dev/null 2>&1; then
    curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y --no-modify-path
    export PATH="$HOME/.cargo/bin:$PATH"
else
    echo "   rustc already installed, skipping"
fi

echo "==> Installing Zig $ZIG_VERSION"
if [ "$(zig version 2>/dev/null)" != "$ZIG_VERSION" ]; then
    ARCH=$(uname -m)
    curl -L "https://ziglang.org/download/${ZIG_VERSION}/zig-${ARCH}-linux-${ZIG_VERSION}.tar.xz" \
        | tar -xJ
    sudo rm -rf /usr/local/zig
    sudo mv "zig-${ARCH}-linux-${ZIG_VERSION}" /usr/local/zig
    sudo ln -sf /usr/local/zig/zig /usr/local/bin/zig
else
    echo "   zig $ZIG_VERSION already installed, skipping"
fi

echo "==> Installing Unity $UNITY_VERSION into test/unity"
if [ ! -f test/unity/unity.c ]; then
    mkdir -p test/unity
    curl -L "https://github.com/ThrowTheSwitch/Unity/archive/refs/tags/v${UNITY_VERSION}.tar.gz" \
        | tar -xz --strip-components=2 -C test/unity "Unity-${UNITY_VERSION}/src"
else
    echo "   test/unity already present, skipping"
fi

# Uncomment for RISC-V target support:
# sudo apt-get install -y gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf qemu-user

echo "==> Building yyapl"
make clean
make yyapl

echo "Done. Run: ./yyapl --in ./benchmark/small/small.yyapl --target amd64 --compile"
