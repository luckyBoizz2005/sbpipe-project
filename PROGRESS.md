# Tiến độ Bài tập lớn: sbpipe (Character Device Driver)

## Thông tin dự án
- **Môn học:** Lập trình điều khiển thiết bị (LDD) – Trường Đại học Công nghệ, ĐHQGHN
- **Đặc tả chính thức:** `LDD_CuoiKy_2026S1_project.pdf`
- **Nền tảng kiểm thử:** QEMU ARM64 `virt` (multi-CPU SMP)
- **Thư mục dự án:** `~/sbpipe-project` (Git branch: `main`, remote: `https://github.com/luckyBoizz2005/sbpipe-project.git`)
- **Môi trường Lab cũ (giữ nguyên, không sửa/xóa):** `~/linux-5.15.163` (`x86_64`), `~/rootfs.img` (`amd64`)

---

### Phase 1 - Environment verification

- Kernel: Linux 6.12.122 LTS.
- Guest OS: Debian 12 Bookworm.
- Architecture: ARM64 (aarch64).
- QEMU machine: virt.
- CPU: Cortex-A57, 4 vCPU.
- RAM: 1024 MiB.
- SSH: localhost port 2222.
- Cross compiler: GCC 15.2.0.
- LOCKDEP, PROVE_LOCKING, DEBUG_ATOMIC_SLEEP: enabled.
- Smoke test hello.ko: PASS (build, SCP, insmod, rmmod).
- Evidence: logs/smoke-test-dmesg.log.
- Environment: logs/environment.log.
## Phase 2 – Project Setup
- [x] Kiểm tra Git repository hiện tại (`main`, remote `origin` -> `https://github.com/luckyBoizz2005/sbpipe-project.git`, commit `4b10732 Initial commit: simplebuf baseline`).
- [x] Đọc và phân tích mã nguồn baseline `driver/simplebuf.c`.
- [x] Hoàn thiện `.gitignore` (bổ sung `*.symvers`, `*.order`, `*.mod.o`, `.*.cmd`, binary test, v.v. nếu cần) và kiểm tra kết nối push/pull GitHub.
- [x] Commit `PROGRESS.md` và hoàn thiện cấu trúc thư mục dự án (`report/`, `README.md`).

## Phase 3 – Basic Character Driver
- [ ] Phát triển `simplebuf.c` thành `driver/sbpipe.c` với `driver/Makefile` (cross-compile cho ARM64, không warning).
- [ ] Đăng ký major number động (`alloc_chrdev_region`) và 2 thiết bị `/dev/sbpipe0`, `/dev/sbpipe1` (`cdev`, `class_create`, `device_create`).
- [ ] Khởi tạo `struct sbpipe_dev` độc lập cho từng thiết bị và dùng `stream_open()` / `container_of()` / `filp->private_data`.
- [ ] Xử lý `init`, `exit` và error cleanup đúng thứ tự đảo ngược.
- [ ] Kiểm thử `insmod` / `rmmod` và xác nhận node `/dev/sbpipe0`, `/dev/sbpipe1` trên QEMU ARM64.

## Phase 4 – Ring Buffer
- [x] Hiện thực ring buffer với head, tail, count, capacity.
- [x] Hiện thực FIFO read/write và partial write.
- [x] Xử lý wrap-around.
- [x] Kiểm thử tính độc lập giữa hai thiết bị.
- [ ] Kiểm thử lseek() trả về ESPIPE.
- [x] TC01–TC09: PASS.
- [x] Lưu bằng chứng tại logs/phase4-dmesg.log.

## Phase 5 – Synchronization
- [x] Phân tích race condition trên shared variables.
- [x] Mutex riêng cho từng thiết bị.
- [x] Bảo vệ read/write bằng mutex.
- [x] Atomic write tối đa 64 byte.
- [x] TC10–TC12: PASS.
- [x] TC13: Concurrent writers 100/100 PASS.
- [x] TC14: Concurrent readers 100/100 PASS.
- [x] Không phát hiện Oops, BUG, WARNING trong kiểm thử.
- [x] Lưu log kiểm thử Phase 5.
## Phase 6 – Blocking I/O
- [x] Wait queue riêng cho reader và writer.
- [x] Quản lý writer counter trong open/release.
- [x] Blocking read và EOF.
- [x] Blocking write và blocking atomic write.
- [x] O_NONBLOCK và EAGAIN.
- [x] Signal handling với ERESTARTSYS.
- [x] Đánh thức reader khi writer cuối cùng đóng file.
- [x] TC15–TC27: PASS.
- [x] TC28: EOF wakeup 20/20 PASS.
- [x] Lưu log kiểm thử Phase 6.
- [ ] Kiểm chứng lost wakeup và deadlock bằng stress test Phase 8.
## Phase 7 – Advanced Features
- [x] Hiện thực poll() và poll_wait().
- [x] Hỗ trợ POLLIN, POLLOUT, POLLHUP.
- [x] Kiểm thử EFAULT và data integrity.
- [x] Kiểm thử stream semantics và ESPIPE.
- [x] Rà soát mutex và module lifecycle.
- [x] Bổ sung WRITE_ONCE cho count và writers.
- [x] TC29–TC44: PASS.
- [x] Regression test: PASS.
- [x] Lưu log kiểm thử Phase 7.
- [ ] Kiểm thử EFAULT kết hợp wrap-around.
- [ ] Kiểm thử poll write wakeup và HUP wakeup.
- [ ] Kiểm chứng concurrency bằng stress test Phase 8.
## Phase 8 – Testing
- [ ] Thiết kế bộ test case có mã số, mô tả chi tiết và bảng đối chiếu với từng yêu cầu đặc tả.
- [ ] Viết các test chương trình bằng C (`pthreads`) và shell script trong `tests/`.
- [ ] Tạo `scripts/run_all_tests.sh` chạy toàn bộ test, kiểm tra `dmesg` (Oops/BUG/WARNING), trả exit code `0` chỉ khi tất cả đạt.
- [ ] Thực hiện stress test tối thiểu 4 writer và 4 reader trong ít nhất 60 giây với dữ liệu tự kiểm chứng và `timeout` chống deadlock.

## Phase 9 – Fault Injection
- [ ] Tạo phiên bản driver cố ý mắc lỗi đồng thời (chỉ thử nghiệm trên QEMU ARM64).
- [ ] Chạy bộ test để chứng minh ít nhất một test case phát hiện được lỗi và lưu bằng chứng log thực tế.
- [ ] Khôi phục phiên bản driver đúng và chạy lại toàn bộ bộ test xác nhận PASS 100%.

## Phase 10 – Documentation
- [ ] Hoàn thiện `README.md` hướng dẫn chi tiết cách build, load và chạy test.
- [ ] Lưu toàn bộ log chạy test cuối cùng và `dmesg` nguyên bản vào `logs/`.
- [ ] Chuẩn bị nội dung báo cáo PDF (tối đa 10 trang không tính phụ lục, cỡ chữ 12 pt) kèm sơ đồ kiến trúc, ring buffer, bảng shared variables/locks, bảng đối chiếu test case, kết quả và phân tích lỗi đồng thời.
