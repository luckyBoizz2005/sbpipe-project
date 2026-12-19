#!/usr/bin/env bash
set -euo pipefail

ENV_DIR="${SBPIPE_ENV:-$HOME/sbpipe-env}"

exec qemu-system-aarch64 \
    -machine virt \
    -cpu cortex-a57 \
    -smp 4 \
    -m 1024 \
    -kernel "$ENV_DIR/linux-6.12.122/arch/arm64/boot/Image" \
    -drive "file=$ENV_DIR/rootfs-arm64.img,format=raw,if=virtio" \
    -append "root=/dev/vda rw rootwait console=ttyAMA0" \
    -netdev user,id=net0,hostfwd=tcp:127.0.0.1:2222-:22 \
    -device virtio-net-device,netdev=net0 \
    -nographic
