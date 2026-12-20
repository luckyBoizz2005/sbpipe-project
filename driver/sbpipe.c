
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#define DEVICE_NAME "sbpipe"
#define DEVICE_COUNT 2
#define ATOMIC_WRITE_SIZE 64
static unsigned int capacity = 4096;

module_param(capacity, uint, 0444);
MODULE_PARM_DESC(capacity, "Ring buffer capacity in bytes");

struct sbpipe_dev {
    struct cdev cdev;

    char *buffer;
    size_t head;
    size_t tail;
    size_t count;
    size_t capacity;
    struct mutex lock;
};

static dev_t dev_number;
static struct class *sbpipe_class;
static struct sbpipe_dev devices[DEVICE_COUNT];

static int sbpipe_open(struct inode *inode, struct file *filp)
{
    struct sbpipe_dev *dev;

    dev = container_of(inode->i_cdev, struct sbpipe_dev, cdev);
    filp->private_data = dev;

    return stream_open(inode, filp);
}

static int sbpipe_release(struct inode *inode, struct file *filp)
{
    return 0;
}


static ssize_t sbpipe_read(struct file *filp,
                           char __user *buf,
                           size_t count,
                           loff_t *ppos)
{
    struct sbpipe_dev *dev = filp->private_data;
    size_t n;
    size_t first;
    size_t second;
    ssize_t ret;

    if (count == 0)
        return 0;

    /* Acquire the device mutex. */
    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    /* Temporary empty-buffer behavior. */
    if (dev->count == 0) {
        ret = 0;
        goto out_unlock;
    }

    n = min(count, dev->count);

    first = min(n, dev->capacity - dev->tail);
    second = n - first;

    if (copy_to_user(buf,
                     dev->buffer + dev->tail,
                     first)) {
        ret = -EFAULT;
        goto out_unlock;
    }

    if (second > 0) {
        if (copy_to_user(buf + first,
                         dev->buffer,
                         second)) {
            ret = -EFAULT;
            goto out_unlock;
        }
    }

    /* Consume data after a successful copy. */
    dev->tail = (dev->tail + n) % dev->capacity;
    dev->count -= n;

    ret = n;

out_unlock:
    mutex_unlock(&dev->lock);
    return ret;
}



static ssize_t sbpipe_write(struct file *filp,
                            const char __user *buf,
                            size_t count,
                            loff_t *ppos)
{
    struct sbpipe_dev *dev = filp->private_data;
    char *tmp;
    size_t space;
    size_t n;
    size_t first;
    size_t second;
    ssize_t ret;

    if (count == 0)
        return 0;

    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    space = dev->capacity - dev->count;

    if (space == 0) {
        ret = -EAGAIN;
        goto out_unlock;
    }

    /* Small writes must be completed atomically. */
    if (count <= ATOMIC_WRITE_SIZE && space < count) {
        ret = -EAGAIN;
        goto out_unlock;
    }

    /* Large writes may be partial. */
    n = min(count, space);

    tmp = kmalloc(n, GFP_KERNEL);
    if (!tmp) {
        ret = -ENOMEM;
        goto out_unlock;
    }

    if (copy_from_user(tmp, buf, n)) {
        ret = -EFAULT;
        goto out_free;
    }

    first = min(n, dev->capacity - dev->head);
    second = n - first;

    memcpy(dev->buffer + dev->head, tmp, first);

    if (second > 0)
        memcpy(dev->buffer, tmp + first, second);

    dev->head = (dev->head + n) % dev->capacity;
    dev->count += n;

    ret = n;

out_free:
    kfree(tmp);

out_unlock:
    mutex_unlock(&dev->lock);

    return ret;
}


static const struct file_operations sbpipe_fops = {
    .owner   = THIS_MODULE,
    .open    = sbpipe_open,
    .release = sbpipe_release,
    .read    = sbpipe_read,
    .write   = sbpipe_write,
};

static int sbpipe_buffer_init(struct sbpipe_dev *dev)
{
    dev->buffer = kmalloc(capacity, GFP_KERNEL);
    if (!dev->buffer)
        return -ENOMEM;

    dev->capacity = capacity;
    dev->head = 0;
    dev->tail = 0;
    dev->count = 0;

    mutex_init(&dev->lock);

    return 0;
}

static void sbpipe_buffer_destroy(struct sbpipe_dev *dev)
{
    mutex_destroy(&dev->lock);

    kfree(dev->buffer);
    dev->buffer = NULL;
}

static int __init sbpipe_init(void)
{
    int ret, i;
    struct device *device;

    if (capacity < ATOMIC_WRITE_SIZE)
        return -EINVAL;

    ret = alloc_chrdev_region(&dev_number, 0,
                              DEVICE_COUNT, DEVICE_NAME);
    if (ret < 0)
        return ret;

    sbpipe_class = class_create(DEVICE_NAME);
    if (IS_ERR(sbpipe_class)) {
        ret = PTR_ERR(sbpipe_class);
        goto err_region;
    }

    for (i = 0; i < DEVICE_COUNT; i++) {
        ret = sbpipe_buffer_init(&devices[i]);
        if (ret < 0)
            goto err_devices;

        cdev_init(&devices[i].cdev, &sbpipe_fops);
        devices[i].cdev.owner = THIS_MODULE;

        ret = cdev_add(&devices[i].cdev, dev_number + i, 1);
        if (ret < 0) {
            sbpipe_buffer_destroy(&devices[i]);
            goto err_devices;
        }

        device = device_create(sbpipe_class, NULL,
                               dev_number + i, NULL,
                               "sbpipe%d", i);

        if (IS_ERR(device)) {
            ret = PTR_ERR(device);
            cdev_del(&devices[i].cdev);
            sbpipe_buffer_destroy(&devices[i]);
            goto err_devices;
        }
    }

    pr_info("sbpipe: loaded, major=%d, capacity=%u\n",
            MAJOR(dev_number), capacity);

    return 0;

err_devices:
    while (i > 0) {
        i--;
        device_destroy(sbpipe_class, dev_number + i);
        cdev_del(&devices[i].cdev);
        sbpipe_buffer_destroy(&devices[i]);
    }

    class_destroy(sbpipe_class);

err_region:
    unregister_chrdev_region(dev_number, DEVICE_COUNT);
    return ret;
}

static void __exit sbpipe_exit(void)
{
    int i;

    for (i = DEVICE_COUNT - 1; i >= 0; i--) {
        device_destroy(sbpipe_class, dev_number + i);
        cdev_del(&devices[i].cdev);
        sbpipe_buffer_destroy(&devices[i]);
    }

    class_destroy(sbpipe_class);
    unregister_chrdev_region(dev_number, DEVICE_COUNT);

    pr_info("sbpipe: unloaded\n");
}

module_init(sbpipe_init);
module_exit(sbpipe_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Luckyboizz");
MODULE_DESCRIPTION("Concurrent pipe character device driver");
