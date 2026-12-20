# Ring Buffer Design

## 1. Cấu trúc dữ liệu

SBPIPE sử dụng ring buffer riêng cho mỗi thiết bị, với bốn biến quản lý:

- head: vị trí ghi tiếp theo.
- tail: vị trí đọc tiếp theo.
- count: số byte hiện có.
- capacity: dung lượng tối đa, mặc định 4096 byte.

## 2. Sơ đồ minh họa

Ví dụ ring buffer có capacity = 8:

```text
Index:    0   1   2   3   4   5   6   7
        +---+---+---+---+---+---+---+---+
Buffer: |   |   | A | B | C | D |   |   |
        +---+---+---+---+---+---+---+---+
                  ^               ^
                 tail            head

head = 6
tail = 2
count = 4
capacity = 8
```

Sau khi ghi E, F, G:

```text
Index:    0   1   2   3   4   5   6   7
        +---+---+---+---+---+---+---+---+
Buffer: | G |   | A | B | C | D | E | F |
        +---+---+---+---+---+---+---+---+
              ^   ^
             head tail

head = 1
tail = 2
count = 7
```

Thứ tự đọc FIFO: A, B, C, D, E, F, G.

## 3. Các bất biến

```text
0 <= count <= capacity
0 <= head < capacity
0 <= tail < capacity
head == (tail + count) % capacity
```

Buffer rỗng khi count = 0.

Buffer đầy khi count = capacity.

Cả hai trường hợp đều có thể có head = tail. Vì vậy, count được sử dụng để phân biệt buffer đầy và buffer rỗng.

## 4. Thuật toán ghi

Dung lượng còn trống:

```c
space = dev->capacity - dev->count;
```

Số byte ghi:

```c
n = min(count, space);
```

Chia dữ liệu thành hai phần khi vượt qua cuối buffer:

```c
first = min(n, dev->capacity - dev->head);
second = n - first;
```

Sau khi sao chép thành công:

```c
dev->head = (dev->head + n) % dev->capacity;
WRITE_ONCE(dev->count, dev->count + n);
```

## 5. Thuật toán đọc

Số byte đọc:

```c
n = min(count, dev->count);
```

Chia dữ liệu tại ranh giới ring buffer:

```c
first = min(n, dev->capacity - dev->tail);
second = n - first;
```

Sau khi copy_to_user thành công:

```c
dev->tail = (dev->tail + n) % dev->capacity;
WRITE_ONCE(dev->count, dev->count - n);
```

Dữ liệu đã đọc được loại bỏ về mặt logic thông qua tail và count. Không cần xóa vật lý các byte trong buffer.

## 6. Độ phức tạp

- Cập nhật head, tail và count: O(1).
- Sao chép n byte dữ liệu: O(n).
- Không cần dịch chuyển toàn bộ dữ liệu sau mỗi lần đọc.

## 7. Đồng bộ

Các thao tác thay đổi ring buffer và các biến quản lý được thực hiện dưới mutex riêng của từng thiết bị.

Điều này bảo đảm tính nhất quán của trạng thái và tính atomic của các yêu cầu ghi tối đa 64 byte.