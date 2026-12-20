# Tiến độ bài tập lớn – SBPIPE

## Thông tin dự án

- Môn học: Lập trình điều khiển thiết bị (LDD).
- Trường Đại học Công nghệ – ĐHQGHN.
- Đặc tả: LDD_CuoiKy_2026S1_project.pdf.
- Workspace: ~/sbpipe-project.
- Git branch: main.
- Nền tảng kiểm thử: QEMU ARM64 virt, 4 vCPU.
- Kernel: Linux 6.12.122 LTS.
- Guest OS: Debian 12 Bookworm.

## Phase 1 – Environment Setup

- [x] Chuẩn bị WSL2 Ubuntu.
- [x] Cài đặt ARM64 cross compiler và QEMU.
- [x] Build kernel ARM64.
- [x] Chuẩn bị rootfs Debian 12.
- [x] Khởi động QEMU với 4 vCPU.
- [x] Thiết lập SSH và SCP.
- [x] Bật LOCKDEP, PROVE_LOCKING, DEBUG_ATOMIC_SLEEP.
- [x] Smoke test hello.ko: PASS.
- [x] Lưu log môi trường.

## Phase 2 – Project Setup

- [x] Khởi tạo Git repository và kết nối GitHub.
- [x] Lưu baseline simplebuf.c.
- [x] Tạo cấu trúc thư mục dự án.
- [x] Tạo driver/Makefile.
- [x] Hoàn thiện .gitignore và .gitattributes.
- [x] Tạo script khởi động QEMU, SSH và SCP.

## Phase 3 – Basic Character Driver

- [x] Phát triển simplebuf thành sbpipe.
- [x] Dynamic major number.
- [x] Đăng ký cdev và class.
- [x] Tự động tạo /dev/sbpipe0 và /dev/sbpipe1.
- [x] Khởi tạo trạng thái độc lập từng thiết bị.
- [x] Sử dụng stream_open và filp->private_data.
- [x] Hiện thực init, exit và error cleanup.
- [x] Kiểm thử load/unload.
- [x] Kiểm thử rmmod khi còn file mở.

## Phase 4 – Ring Buffer

- [x] Ring buffer với head, tail, count, capacity.
- [x] Capacity mặc định 4096 byte.
- [x] Capacity tùy chỉnh.
- [x] FIFO read/write.
- [x] Partial write.
- [x] Wrap-around.
- [x] Kiểm thử tính độc lập giữa hai thiết bị.
- [x] ESPIPE được kiểm chứng tại TC41–TC44.
- [x] TC01–TC09: PASS.

## Phase 5 – Synchronization

- [x] Phân tích race condition.
- [x] Mutex riêng từng thiết bị.
- [x] Bảo vệ shared variables.
- [x] Atomic write tối đa 64 byte.
- [x] TC10–TC12: PASS.
- [x] TC13: Concurrent writers 100/100 PASS.
- [x] TC14: Concurrent readers 100/100 PASS.
- [x] Lưu log kiểm thử.

## Phase 6 – Blocking I/O

- [x] Read wait queue và write wait queue.
- [x] Writer counter trong open/release.
- [x] Blocking read/write.
- [x] Blocking atomic write.
- [x] EOF khi buffer rỗng và không còn writer.
- [x] O_NONBLOCK và EAGAIN.
- [x] Signal handling với ERESTARTSYS.
- [x] EOF wakeup.
- [x] TC15–TC27: PASS.
- [x] TC28: EOF wakeup 20/20 PASS.
- [x] Không phát hiện deadlock hoặc lost wakeup trong các lần stress test.
- [x] Lưu log kiểm thử.

## Phase 7 – Advanced Features

- [x] Poll và poll_wait.
- [x] POLLIN, POLLOUT, POLLHUP.
- [x] EFAULT handling.
- [x] Bảo toàn ring buffer khi copy_to_user hoặc copy_from_user thất bại.
- [x] Stream semantics và ESPIPE.
- [x] Bổ sung READ_ONCE và WRITE_ONCE.
- [x] Code Review.
- [x] TC29–TC44: PASS.
- [x] Regression test: PASS.
- [x] Lưu log kiểm thử.

## Phase 8 – Testing

- [x] Triển khai các test case TC01–TC54.
- [x] TC45: Stress test 4 writer và 4 reader trong ít nhất 60 giây.
- [x] TC46–TC47: EFAULT wrap-around.
- [x] TC48–TC50: Poll wakeup nâng cao.
- [x] TC51–TC54: Zero-length I/O.
- [x] Tạo tests/Makefile.
- [x] Tạo scripts/run_all_tests.sh.
- [x] Bổ sung blocking read/write và FIFO wrap-around vào automated test suite.
- [x] Final regression: 22/22 nhóm PASS.
- [x] Exit code: 0.
- [x] Kernel log check: PASS.
- [x] Lưu log kiểm thử và dmesg nguyên bản.

### Kết quả stress test

| Lần chạy | Thời gian (s) | Written | Read |
|---|---:|---:|---:|
| Initial stress | 60.140 | 414505 | 414505 |
| Regression | 60.002 | 512901 | 512901 |
| After recovery | 60.058 | 282247 | 282247 |

Cả ba lần chạy trên đều có Missing, Duplicates, Corrupted và Unexpected bằng 0.

## Phase 9 – Fault Injection

- [x] Xác định baseline commit 5ff4204.
- [x] Tạo Git worktree riêng.
- [x] Cố ý chia atomic write 64 byte thành hai phần 32 byte.
- [x] Nhả mutex giữa hai phần ghi.
- [x] Build module lỗi.
- [x] Kiểm thử trên QEMU ARM64.
- [x] Phát hiện lỗi: FAIL: interleaved record.
- [x] Fault test exit code: 1.
- [x] Xác minh checksum driver chính không thay đổi.
- [x] Build và triển khai lại driver đúng.
- [x] Recovery regression: 22/22 PASS.
- [x] Recovery exit code: 0.
- [x] Lưu patch, log FAIL, log PASS và dmesg.

Evidence commit: 3c9a54f.

## Phase 10 – Documentation

- [x] Final Project Audit sơ bộ.
- [x] Hoàn thiện README.md.
- [x] Chuẩn hóa PROGRESS.md.
- [x] Tổng hợp kết quả kiểm thử thực tế.
- [x] Lưu log final regression và Fault Injection.
- [x] Hoàn thiện bảng đối chiếu yêu cầu với test case.
- [x] Vẽ sơ đồ kiến trúc driver.
- [x] Vẽ sơ đồ ring buffer.
- [x] Lập bảng shared variables và lock protection.
- [X] Đối chiếu PDF đề bài chính thức.
- [X] Hoàn thiện báo cáo PDF tối đa 10 trang, không tính phụ lục.
- [X] Kiểm tra và commit bản nộp cuối cùng.

## Giới hạn kiểm thử

- Các nhánh error cleanup khi module init thất bại chưa được kiểm thử trực tiếp đầy đủ.
- Một số blocking test sử dụng sleep để điều phối tiến trình.
- Capacity nhỏ nhất hiện được hỗ trợ là 64 byte.
- Stress test không chứng minh tuyệt đối rằng mọi race condition hoặc deadlock đã được loại bỏ.
- Cần đối chiếu lại toàn bộ yêu cầu với PDF đề bài chính thức.

## Trạng thái hiện tại

- Driver chính: đã triển khai và kiểm thử.
- Automated test suite: 22/22 PASS.
- Fault Injection: phát hiện thành công lỗi atomicity.
- Recovery: 22/22 PASS.
- Tiến độ: 9/10 milestone chính.
- Công việc còn lại: Documentation và chuẩn bị bảo vệ.