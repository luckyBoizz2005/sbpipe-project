# Synchronization Design

## 1. Shared variables và cơ chế bảo vệ

| Biến | Đọc tại | Ghi tại | Cơ chế bảo vệ |
|---|---|---|---|
| buffer | read | write | dev->lock |
| head | write | write | dev->lock |
| tail | read | read | dev->lock |
| count | read, write, poll, wait condition | read, write | Mutex và READ_ONCE/WRITE_ONCE cho truy cập liên quan đến wait condition |
| writers | read, poll, release, wait condition | open, release | Mutex và READ_ONCE/WRITE_ONCE cho truy cập liên quan đến wait condition |
| capacity | read, write, poll | buffer_init | Bất biến sau khởi tạo |
| read_queue | read, poll | Khởi tạo và quản lý bởi wait queue API | Cơ chế đồng bộ nội bộ của kernel |
| write_queue | write, poll | Khởi tạo và quản lý bởi wait queue API | Cơ chế đồng bộ nội bộ của kernel |

## 2. Điều kiện chờ

| Thao tác | Điều kiện ngủ | Điều kiện tiếp tục |
|---|---|---|
| Blocking read | count == 0 và writers > 0 | count > 0 hoặc writers == 0 |
| Blocking write lớn hơn 64 byte | Không còn chỗ trống | Có ít nhất 1 byte trống |
| Blocking atomic write | Chỗ trống nhỏ hơn số byte yêu cầu | Đủ chỗ cho toàn bộ yêu cầu |

## 3. Điều kiện đánh thức

| Sự kiện | Wait queue được đánh thức |
|---|---|
| Ghi dữ liệu thành công | read_queue |
| Đọc dữ liệu thành công | write_queue |
| Writer cuối cùng đóng file | read_queue |

## 4. Deadlock prevention

Driver không giữ mutex khi ngủ chờ điều kiện I/O trên wait queue.

Quy trình:

1. Lấy mutex.
2. Kiểm tra điều kiện.
3. Nhả mutex nếu cần chờ.
4. Gọi wait_event_interruptible.
5. Lấy lại mutex sau khi thức dậy.
6. Kiểm tra lại điều kiện bằng vòng lặp while.

Việc nhả mutex cho phép tiến trình đối tác thay đổi trạng thái ring buffer và đánh thức tiến trình đang chờ.

## 5. Lost wakeup prevention

wait_event_interruptible kiểm tra điều kiện trước khi ngủ và trong quá trình thiết lập chờ.

READ_ONCE và WRITE_ONCE được sử dụng cho các truy cập liên quan đến biến trạng thái được quan sát bên ngoài mutex.

Sau khi thức dậy, driver lấy lại mutex và kiểm tra điều kiện thực tế.

READ_ONCE và WRITE_ONCE không thay thế mutex và không tự biến phép tăng giảm thành atomic operation.

## 6. Atomic write

Đối với yêu cầu ghi tối đa 64 byte:

- Kiểm tra đủ dung lượng cho toàn bộ yêu cầu.
- Sao chép dữ liệu user vào temporary kernel buffer.
- Giữ mutex trong suốt quá trình cập nhật ring buffer.
- Chỉ nhả mutex sau khi hoàn tất cập nhật.

Nhờ đó, writer khác không thể xen dữ liệu vào giữa một lần atomic write thành công.

## 7. Fault Injection

Phiên bản thử nghiệm cố ý chia một lần ghi 64 byte thành hai phần 32 byte và nhả mutex giữa hai phần.

Kết quả thực tế:

```text
FAIL: interleaved record
Test exit code: 1
```

Sau khi triển khai lại driver đúng, toàn bộ 22 nhóm regression test đều PASS.

Kết quả chứng minh bộ test có khả năng phát hiện lỗi vi phạm atomicity, nhưng không chứng minh tuyệt đối mọi lỗi đồng thời đều đã được loại bỏ.