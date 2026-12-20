# SBPIPE – Linux Character Device Driver

Bài tập lớn môn Lập trình điều khiển thiết bị
Trường Đại học Công nghệ – Đại học Quốc gia Hà Nội.

## 1. Giới thiệu

SBPIPE là Linux character device driver được phát triển từ simplebuf, cung cấp cơ chế truyền dữ liệu dạng FIFO tương tự pipe và hỗ trợ nhiều reader, writer hoạt động đồng thời.

Driver cung cấp hai thiết bị độc lập:

- `/dev/sbpipe0`
- `/dev/sbpipe1`

Mỗi thiết bị có ring buffer, mutex, read wait queue và write wait queue riêng.

## 2. Tính năng

- Dynamic major number.
- Tự động tạo device node.
- Ring buffer với capacity mặc định 4096 byte.
- FIFO read/write và wrap-around.
- Blocking I/O.
- Non-blocking I/O với O_NONBLOCK và EAGAIN.
- Atomic write tối đa 64 byte.
- Partial write đối với yêu cầu ghi lớn.
- EOF khi buffer rỗng và không còn writer.
- Signal handling với ERESTARTSYS.
- EFAULT không làm thay đổi ring buffer.
- Poll với POLLIN, POLLOUT và POLLHUP.
- Stream semantics, lseek trả ESPIPE.
- Module reference counting và resource cleanup.

## 3. Môi trường phát triển

| Thành phần | Thông tin |
|---|---|
| Host | Windows + WSL2 Ubuntu |
| Host architecture | x86_64 |
| Guest OS | Debian 12 Bookworm |
| Linux Kernel | 6.12.122 LTS |
| Guest architecture | ARM64 / aarch64 |
| QEMU machine | virt |
| CPU | Cortex-A57 |
| vCPU | 4 |
| Guest RAM | 1024 MiB |
| Cross compiler | aarch64-linux-gnu-gcc |
| GCC | 15.2.0 |
| SSH forwarding | 127.0.0.1:2222 |

Kernel debugging được bật với LOCKDEP, PROVE_LOCKING và DEBUG_ATOMIC_SLEEP.

## 4. Cấu trúc dự án

```text
sbpipe-project/
├── driver/
│   ├── simplebuf.c
│   ├── sbpipe.c
│   └── Makefile
├── tests/
│   ├── Makefile
│   └── test_*.c
├── scripts/
│   ├── start_qemu.sh
│   ├── connect_guest.sh
│   ├── send_module.sh
│   └── run_all_tests.sh
├── logs/
│   ├── final-regression/
│   ├── final-regression-v2/
│   └── fault-injection/
├── report/
├── README.md
└── PROGRESS.md
```

## 5. Build driver

Thực hiện trên WSL2:

```bash
make -C driver
```

Kernel source mặc định:

```text
~/sbpipe-env/linux-6.12.122
```

Có thể chỉ định kernel source khác:

```bash
make -C driver KDIR=/path/to/kernel
```

Kernel phải được cấu hình và build phù hợp với Guest ARM64.

## 6. Build chương trình kiểm thử

```bash
make -C tests -j4
```

Các chương trình được cross-compile sang ARM64 và lưu tại `tests/bin/`.

## 7. Khởi động QEMU

Trên WSL2:

```bash
./scripts/start_qemu.sh
```

Kết nối SSH từ terminal khác:

```bash
./scripts/connect_guest.sh
```

## 8. Chuyển module và test sang Guest

Trên WSL2:

```bash
scp -P 2222 \
    driver/sbpipe.ko \
    tests/bin/test_* \
    scripts/run_all_tests.sh \
    student@127.0.0.1:/home/student/
```

## 9. Load và unload module

Chỉ thực hiện trong Guest QEMU với quyền root.

Load với capacity mặc định:

```bash
insmod /home/student/sbpipe.ko
```

Load với capacity tùy chỉnh:

```bash
insmod /home/student/sbpipe.ko capacity=128
```

Kiểm tra:

```bash
ls -l /dev/sbpipe*
lsmod | grep sbpipe
cat /sys/module/sbpipe/parameters/capacity
```

Unload:

```bash
rmmod sbpipe
```

## 10. Chạy toàn bộ kiểm thử

Trong Guest QEMU root, bảo đảm module chưa được load trước khi chạy:

```bash
bash /home/student/run_all_tests.sh \
    /home/student/sbpipe.ko \
    /home/student \
    "/home/student/results-$(date +%Y%m%d-%H%M%S)"
```

Kiểm tra exit code:

```bash
echo $?
```

Script thực hiện 22 nhóm kiểm thử, bao gồm functional tests, concurrent tests, stress test 60 giây, module lifecycle và kernel log check.

Exit code 0 biểu thị bộ kiểm thử đã hoàn thành thành công.

## 11. Kết quả kiểm thử

### Stress test

| Lần chạy | Thời gian (s) | Written records | Read records |
|---|---:|---:|---:|
| Initial stress | 60.140 | 414505 | 414505 |
| Regression | 60.002 | 512901 | 512901 |
| After recovery | 60.058 | 282247 | 282247 |

Mỗi lần chạy sử dụng 4 writer và 4 reader, với record 64 byte.

Trong cả ba lần chạy:

- Missing: 0.
- Duplicates: 0.
- Corrupted: 0.
- Unexpected: 0.

### Final regression

- Passed: 22.
- Failed: 0.
- Exit code: 0.
- Kernel log check: PASS.

## 12. Fault Injection

Fault Injection được thực hiện trên Git worktree riêng dựa trên baseline commit `5ff4204`.

Phiên bản thử nghiệm cố ý chia atomic write 64 byte thành hai phần 32 byte và nhả mutex giữa hai phần, tạo khả năng xen kẽ dữ liệu giữa các writer.

Kết quả thực tế:

```text
FAIL: interleaved record
Test exit code: 1
```

Sau khi sử dụng lại driver đúng:

```text
Passed: 22
Failed: 0
Total: 22
ALL TESTS PASS
Exit code: 0
```

Bằng chứng:

- `logs/fault-injection/fault-injection.patch`
- `logs/fault-injection/phase9-fault.log`
- `logs/fault-injection/phase9-fault-dmesg.log`
- `logs/fault-injection/restored/all-tests.log`
- `logs/fault-injection/restored/dmesg.log`

## 13. Giới hạn kiểm thử

- Capacity nhỏ nhất hiện được hỗ trợ là 64 byte.
- Một số blocking test sử dụng sleep để điều phối tiến trình.
- Các nhánh error cleanup khi module init thất bại chưa được kiểm thử trực tiếp đầy đủ.
- Kết quả stress test không phải bằng chứng tuyệt đối rằng mọi race condition hoặc deadlock đều đã được loại bỏ.

## 14. An toàn

- Chỉ load kernel module trong Guest QEMU.
- Không load module thử nghiệm trên Host WSL2.
- Không sử dụng force rmmod.
- Không sử dụng phiên bản Fault Injection làm driver chính.
- Giữ nguyên các log kiểm thử thực tế.

## 15. Tiến độ

Xem `PROGRESS.md` để biết tiến độ triển khai và kiểm thử.
