# Requirement Traceability Matrix – SBPIPE

## 1. Đối chiếu yêu cầu với mã nguồn và kiểm thử

| ID | Yêu cầu | Thành phần thực hiện | Test case | Kết quả |
|---|---|---|---|---|
| R01 | Module sbpipe.ko | driver/Makefile | Build test | PASS |
| R02 | Dynamic major number | sbpipe_init | Device registration | PASS |
| R03 | Hai device node tự động | cdev_add, device_create | TC01 | PASS |
| R04 | Capacity mặc định 4096 | module_param | TC01 | PASS |
| R05 | Capacity tùy chỉnh | sbpipe_buffer_init | TC02–TC03 | PASS |
| R06 | Load/unload module | sbpipe_init, sbpipe_exit | TC04 | PASS |
| R07 | FIFO read/write | sbpipe_read, sbpipe_write | TC05 | PASS |
| R08 | Hai thiết bị độc lập | devices[2] | TC06 | PASS |
| R09 | Ring buffer wrap-around | head, tail, first, second | TC07 | PASS |
| R10 | Partial write | sbpipe_write | TC08, TC23 | PASS |
| R11 | Mutex riêng từng thiết bị | dev->lock | TC13–TC14, TC45 | PASS |
| R12 | Atomic write tối đa 64 byte | sbpipe_write | TC10–TC11, TC13, TC18, TC22 | PASS |
| R13 | Concurrent writers | sbpipe_write | TC13, TC45 | PASS |
| R14 | Concurrent readers | sbpipe_read | TC14, TC45 | PASS |
| R15 | EOF khi không còn writer | sbpipe_read | TC15, TC19, TC24 | PASS |
| R16 | Blocking read | read_queue | TC16 | PASS |
| R17 | Blocking write | write_queue | TC17 | PASS |
| R18 | Blocking atomic write | required, write_queue | TC18 | PASS |
| R19 | Non-blocking read | O_NONBLOCK | TC20 | PASS |
| R20 | Non-blocking write | O_NONBLOCK | TC21–TC23 | PASS |
| R21 | Signal handling | wait_event_interruptible | TC25–TC27 | PASS |
| R22 | EOF wakeup | sbpipe_release | TC28 | PASS |
| R23 | Poll readiness | sbpipe_poll | TC29–TC32 | PASS |
| R24 | Poll timeout | poll_wait | TC33 | PASS |
| R25 | Poll read wakeup | read_queue | TC34 | PASS |
| R26 | POLLHUP | sbpipe_poll | TC35, TC49–TC50 | PASS |
| R27 | Write EFAULT | Temporary kernel buffer | TC36–TC37, TC47 | PASS |
| R28 | Read EFAULT | Deferred tail/count update | TC38–TC39, TC46 | PASS |
| R29 | Recovery sau EFAULT | sbpipe_read, sbpipe_write | TC40 | PASS |
| R30 | Stream semantics và ESPIPE | stream_open | TC41–TC44 | PASS |
| R31 | Stress test tối thiểu 60 giây | test_stress.c | TC45 | PASS |
| R32 | Poll write wakeup | write_queue | TC48 | PASS |
| R33 | Zero-length read/write | count == 0 | TC51–TC54 | PASS |
| R34 | Không unload khi file còn mở | THIS_MODULE | Module lifecycle test | PASS |
| R35 | Không phát hiện lỗi kernel | dmesg, LOCKDEP | Kernel log checks | PASS |
| R36 | Automated test suite | run_all_tests.sh | 22 nhóm kiểm thử | PASS |
| R37 | Fault Injection | fault-injection.patch | test_atomic | DETECTED |
| R38 | Recovery sau Fault Injection | Driver baseline | Final regression | PASS |
| R39 | Error cleanup khi init thất bại | Error labels trong sbpipe_init | Code Review | PARTIAL |

## 2. Danh sách test case

| Test case | Nội dung | Kết quả |
|---|---|---|
| TC01 | Default capacity | PASS |
| TC02 | Custom capacity | PASS |
| TC03 | Invalid capacity | PASS |
| TC04 | Repeated load/unload | PASS |
| TC05 | FIFO | PASS |
| TC06 | Independent devices | PASS |
| TC07 | Wrap-around | PASS |
| TC08 | Partial write | PASS |
| TC09 | Kernel log | PASS |
| TC10 | Atomic write khi thiếu chỗ | PASS |
| TC11 | Exact fit | PASS |
| TC12 | Kernel log | PASS |
| TC13 | Concurrent writers | 100/100 PASS |
| TC14 | Concurrent readers | 100/100 PASS |
| TC15 | EOF | PASS |
| TC16 | Blocking read | PASS |
| TC17 | Blocking write | PASS |
| TC18 | Blocking atomic write | PASS |
| TC19 | EOF without writers | PASS |
| TC20 | Empty non-blocking read | PASS |
| TC21 | Full non-blocking write | PASS |
| TC22 | Insufficient atomic write space | PASS |
| TC23 | Partial non-blocking write | PASS |
| TC24 | EOF after writer closes | PASS |
| TC25 | Interrupted blocking read | PASS |
| TC26 | Interrupted blocking write | PASS |
| TC27 | Data integrity after signal | PASS |
| TC28 | EOF wakeup | 20/20 PASS |
| TC29 | Empty buffer readiness | PASS |
| TC30 | Partial buffer readiness | PASS |
| TC31 | Full buffer readiness | PASS |
| TC32 | POLLOUT after read | PASS |
| TC33 | Poll timeout | PASS |
| TC34 | Poll read wakeup | PASS |
| TC35 | POLLHUP and EOF | PASS |
| TC36 | Invalid write pointer | PASS |
| TC37 | Partial copy_from_user fault | PASS |
| TC38 | Invalid read pointer | PASS |
| TC39 | Partial copy_to_user fault | PASS |
| TC40 | Normal I/O after EFAULT | PASS |
| TC41 | SEEK_SET returns ESPIPE | PASS |
| TC42 | SEEK_CUR returns ESPIPE | PASS |
| TC43 | SEEK_END returns ESPIPE | PASS |
| TC44 | FIFO after failed lseek | PASS |
| TC45 | Concurrent stress test | PASS |
| TC46 | Wrap-around read EFAULT | PASS |
| TC47 | Wrap-around write EFAULT | PASS |
| TC48 | POLLOUT wakeup | PASS |
| TC49 | POLLHUP wakeup | PASS |
| TC50 | POLLIN and POLLHUP together | PASS |
| TC51 | Zero-length read on empty buffer | PASS |
| TC52 | Zero-length write on empty buffer | PASS |
| TC53 | Zero-length write on full buffer | PASS |
| TC54 | Zero-length read on full buffer | PASS |

## 3. Kết quả kiểm thử tổng hợp

- 54 test case đã có kết quả PASS tại các giai đoạn phát triển tương ứng.
- Automated test suite: 22/22 nhóm PASS.
- Fault Injection: phát hiện thành công lỗi interleaved record.
- Fault Injection exit code: 1.
- Recovery regression: 22/22 PASS.
- Recovery exit code: 0.

## 4. Bằng chứng kiểm thử

| Nội dung | File bằng chứng |
|---|---|
| Môi trường | logs/environment.log |
| Module smoke test | logs/smoke-test-dmesg.log |
| Concurrent readers | logs/phase5-readers.log |
| Non-blocking I/O | logs/phase6-nonblock.log |
| Signal handling | logs/phase6-signal.log |
| EOF wakeup | logs/phase6-eof.log |
| Poll | logs/phase7-poll.log |
| EFAULT | logs/phase7-efault.log |
| Stream semantics | logs/phase7-stream.log |
| Stress test | logs/phase8-stress.log |
| EFAULT wrap-around | logs/phase8-efault-wrap.log |
| Poll wakeup nâng cao | logs/phase8-poll-extra.log |
| Zero-length I/O | logs/phase8-zero.log |
| Final regression | logs/final-regression-v2/all-tests.log |
| Final kernel log | logs/final-regression-v2/dmesg.log |
| Fault Injection patch | logs/fault-injection/fault-injection.patch |
| Fault Injection result | logs/fault-injection/phase9-fault.log |
| Recovery regression | logs/fault-injection/restored/all-tests.log |
| Recovery kernel log | logs/fault-injection/restored/dmesg.log |

## 5. Giới hạn đánh giá

- Các test case được thực hiện qua nhiều giai đoạn phát triển; 22 nhóm automated regression không đồng nghĩa với 54 chương trình kiểm thử độc lập.
- Một số kết quả kiểm thử ban đầu được ghi nhận từ terminal nhưng không có log stdout riêng.
- Các nhánh error cleanup khi module init thất bại chưa được kiểm thử trực tiếp đầy đủ.
- Một số blocking test sử dụng sleep để điều phối tiến trình.
- Không phát hiện race condition, deadlock hoặc lost wakeup trong các lần kiểm thử không có nghĩa là chứng minh tuyệt đối chúng không tồn tại.
- Các mã R01–R39 là mã đối chiếu nội bộ của dự án, cần xác nhận lại với PDF đề bài chính thức.