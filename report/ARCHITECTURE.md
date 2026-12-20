# Kiến trúc SBPIPE

## Sơ đồ kiến trúc tổng thể

```mermaid
flowchart TD
    subgraph USER["User Space"]
        W["Writer processes"]
        R["Reader processes"]
    end

    SC["System Call Interface"]
    VFS["Linux VFS"]

    W --> SC
    R --> SC
    SC --> VFS

    subgraph KERNEL["Kernel Space"]
        FOPS["sbpipe.ko - file_operations"]

        VFS --> FOPS

        FOPS -->|"private_data"| D0
        FOPS -->|"private_data"| D1

        subgraph DEV0["Device 0 - /dev/sbpipe0"]
            D0["devices[0]"]
            M0["Mutex"]
            Q0["Read / Write Wait Queues"]
            B0["Ring Buffer"]
            D0 --> M0
            D0 --> Q0
            D0 --> B0
        end

        subgraph DEV1["Device 1 - /dev/sbpipe1"]
            D1["devices[1]"]
            M1["Mutex"]
            Q1["Read / Write Wait Queues"]
            B1["Ring Buffer"]
            D1 --> M1
            D1 --> Q1
            D1 --> B1
        end
    end
```

## Các tầng kiến trúc

| Thành phần | Chức năng |
|---|---|
| User Space | Các chương trình reader và writer |
| System Call Interface | Giao tiếp giữa user space và kernel space |
| Linux VFS | Điều phối system call đến device driver |
| file_operations | Đăng ký các callback của SBPIPE |
| struct sbpipe_dev | Quản lý trạng thái riêng từng thiết bị |
| Mutex | Bảo vệ shared variables và ring buffer |
| Read wait queue | Quản lý reader đang chờ dữ liệu hoặc EOF |
| Write wait queue | Quản lý writer đang chờ dung lượng |
| Ring buffer | Lưu dữ liệu theo nguyên tắc FIFO |

## Nguyên tắc thiết kế

Driver đăng ký một dynamic major number và hai minor number tương ứng với hai character device.

Mỗi thiết bị được biểu diễn bằng một struct sbpipe_dev độc lập.

Khi mở thiết bị, sbpipe_open sử dụng container_of để xác định struct sbpipe_dev tương ứng từ inode->i_cdev. Con trỏ này được lưu vào filp->private_data để các callback tiếp theo truy cập đúng thiết bị.

Mỗi thiết bị có mutex, read wait queue, write wait queue, ring buffer và writer counter riêng.

Thiết kế này cho phép nhiều reader và writer truy cập đồng thời, đồng thời bảo đảm hoạt động của sbpipe0 không làm thay đổi trạng thái dữ liệu của sbpipe1.