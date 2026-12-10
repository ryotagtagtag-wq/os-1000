#!/bin/bash
set -xue

QEMU=qemu-system-riscv32
export PATH="$(brew --prefix)/opt/llvm/bin:$PATH"
CC=/opt/homebrew/opt/llvm/bin/clang

CFLAGS="-std=c11 -O2 -g3 -Wall -Wextra --target=riscv32-unknown-elf -fuse-ld=lld -fno-stack-protector -ffreestanding -nostdlib"

mkdir -p build

# ディスクイメージを作成（セクタ0にテストデータ）
dd if=/dev/zero of=build/disk.img bs=512 count=64 2>/dev/null
printf 'Lorem ipsum dolor sit amet, consectetur adipiscing elit.' > build/sector0.bin
dd if=build/sector0.bin of=build/disk.img bs=512 conv=notrunc 2>/dev/null

# ユーザーアプリケーションをビルド
$CC $CFLAGS -Wl,-Tuser.ld -o build/user.elf shell.c user.c common.c

# user.elf -> user.bin -> user.bin.o (カーネルに組み込むためのオブジェクト)
( cd build && llvm-objcopy -O binary user.elf user.bin )
( cd build && llvm-objcopy -I binary -O elf32-littleriscv user.bin user.bin.o --binary-architecture riscv32 )

# カーネルをビルド（user.bin.oを含めてリンク）
$CC $CFLAGS -Wl,-Tkernel.ld -Wl,-Map=build/kernel.map -o build/kernel.elf \
    kernel.c common.c build/user.bin.o

# QEMUを起動
$QEMU -machine virt -bios default -nographic -serial mon:stdio --no-reboot \
    -drive id=drive0,file=build/disk.img,format=raw,if=none \
    -device virtio-blk-device,drive=drive0,bus=virtio-mmio-bus.0 \
    -kernel build/kernel.elf
