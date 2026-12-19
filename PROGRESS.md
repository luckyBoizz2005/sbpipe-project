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
- [ ] Hiện thực ring buffer với `head`, `tail`, `count`, `capacity` (module param `capacity`, mặc định `4096`).
- [ ] Hiện thực `read()` theo FIFO (byte cũ nhất trước, xóa khỏi buffer) và `write()` cơ bản (kể cả partial write khi buffer gần đầy).
- [ ] Xử lý wrap-around đúng ở cuối mảng vòng.
- [ ] Kiểm tra tính độc lập hoàn toàn giữa `/dev/sbpipe0` và `/dev/sbpipe1`, và `lseek()` trả `-ESPIPE`.

## Phase 5 – Synchronization
- [ ] Phân tích các race condition trên biến dùng chung (`head`, `tail`, `count`, `writers`, buffer).
- [ ] Thêm `mutex` riêng cho từng thiết bị để bảo vệ toàn bộ trạng thái dùng chung.
- [ ] Hiện thực atomic write cho yêu cầu ghi tối đa 64 byte (lưu toàn bộ một lần, không xen kẽ).
- [ ] Kiểm tra lại không có cảnh báo khóa / lockdep trong `dmesg`.

## Phase 6 – Blocking I/O
- [ ] Thêm wait queue riêng cho reader và writer (`read_queue`, `write_queue`).
- [ ] Hiện thực blocking `read()` (ngủ khi rỗng & còn writer) và EOF (trả `0` khi rỗng & không còn writer).
- [ ] Hiện thực blocking `write()` (ngủ khi đầy) và đánh thức đối xứng giữa reader/writer/release.
- [ ] Quản lý biến đếm số writer (`writers`) trong `open()` và `release()`.
- [ ] Hỗ trợ `O_NONBLOCK` (trả `-EAGAIN`) và xử lý signal (`-ERESTARTSYS`).

## Phase 7 – Advanced Features
- [ ] Hiện thực `poll()` (`poll_wait()`, báo `EPOLLIN | EPOLLRDNORM`, `EPOLLOUT | EPOLLWRNORM`, `EPOLLHUP`).
- [ ] Xử lý con trỏ user không hợp lệ (`-EFAULT`) bằng temporary kernel buffer sao cho ring buffer không bị thay đổi.
- [ ] Rà soát stream semantics, module lifecycle (`rmmod` bị từ chối khi còn file mở, giải phóng sạch tài nguyên khi unload).
- [ ] Rà soát toàn diện deadlock, lost wakeup và race condition.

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
