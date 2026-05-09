#!/bin/sh
# setup.sh
set -e

ZIG_VERSION="0.14.0"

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
if ! command -v zig >/dev/null 2>&1; then
    ARCH=$(uname -m)
    curl -L "https://ziglang.org/download/${ZIG_VERSION}/zig-linux-${ARCH}-${ZIG_VERSION}.tar.xz" \
        | tar -xJ
    sudo mv "zig-linux-${ARCH}-${ZIG_VERSION}" /usr/local/zig
    sudo ln -sf /usr/local/zig/zig /usr/local/bin/zig
else
    echo "   zig already installed, skipping"
fi

# Uncomment for RISC-V target support:
# sudo apt-get install -y gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf qemu-user

echo "==> Building yyapl"
make clean
make yyapl

echo "Done. Run: ./yyapl --in ./benchmark/small/small.yyapl --target amd64 --compile"
