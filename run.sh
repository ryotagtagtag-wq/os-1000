#!/bin/bash
set -xue

QEMU=qemu-system-riscv32
export PATH="$(brew --prefix)/opt/llvm/bin:$PATH"
CC=/opt/homebrew/opt/llvm/bin/clang

CFLAGS="-std=c11 -O2 -g3 -Wall -Wextra --target=riscv32-unknown-elf -fuse-ld=lld -fno-stack-protector -ffreestanding -nostdlib"

mkdir -p build

# カーネルをビルド
$CC $CFLAGS -Wl,-Tkernel.ld -Wl,-Map=build/kernel.map -o build/kernel.elf \
    kernel.c common.c

# QEMUを起動
$QEMU -machine virt -bios default -nographic -serial mon:stdio --no-reboot \
    -kernel build/kernel.elf
