# SBPIPE - Linux Character Device Driver

Bai tap lon mon Lap trinh dieu khien thiet bi
Truong Dai hoc Cong nghe - DHQGHN.

## Environment

- Host: Windows + WSL2 Ubuntu
- Guest: Debian 12 ARM64
- Kernel: Linux 6.12.122 LTS
- QEMU: ARM64 virt, 4 vCPU, 1024 MiB RAM
- Cross compiler: aarch64-linux-gnu-gcc

## Usage

Start QEMU:

    ./scripts/start_qemu.sh

Connect via SSH:

    ./scripts/connect_guest.sh

Build driver (available after Phase 3):

    make -C driver

Transfer module:

    ./scripts/send_module.sh

## Progress

See PROGRESS.md.

## Safety

Load kernel modules only inside the QEMU guest.
