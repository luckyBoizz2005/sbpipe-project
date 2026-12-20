
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#define DEVICE_NAME "sbpipe"
#define DEVICE_COUNT 2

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

    if (count == 0)
        return 0;

    /* Empty buffer: temporary behavior for Phase 4. */
    if (dev->count == 0)
        return 0;

    /* defind the number of bytes */
    n = min(count, dev->count);

    /* Split the transfer at the end of the ring. */
    first = min(n, dev->capacity - dev->tail);
    second = n - first;

    if (copy_to_user(buf,
                     dev->buffer + dev->tail,
                     first))
        return -EFAULT;

    if (second > 0) {
        if (copy_to_user(buf + first,
                         dev->buffer,
                         second))
            return -EFAULT;
    }

    /* Consume data only after a successful copy. */
    dev->tail = (dev->tail + n) % dev->capacity;
    dev->count -= n;

    return n;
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

    if (count == 0)
        return 0;

    space = dev->capacity - dev->count;

    /* Temporary non-blocking behavior for Phase 4. */
    if (space == 0)
        return -EAGAIN;

    n = min(count, space);

    /* Copy user data into temporary kernel memory. */
    tmp = kmalloc(n, GFP_KERNEL);
    if (!tmp)
        return -ENOMEM;

    if (copy_from_user(tmp, buf, n)) {
        kfree(tmp);
        return -EFAULT;
    }

    /* Split the transfer at the end of the ring. */
    first = min(n, dev->capacity - dev->head);
    second = n - first;

    memcpy(dev->buffer + dev->head, tmp, first);

    if (second > 0)
        memcpy(dev->buffer, tmp + first, second);

    /* Publish the successfully written data. */
    dev->head = (dev->head + n) % dev->capacity;
    dev->count += n;

    kfree(tmp);

    return n;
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

    return 0;
}

static void sbpipe_buffer_destroy(struct sbpipe_dev *dev)
{
    kfree(dev->buffer);
    dev->buffer = NULL;
}

static int __init sbpipe_init(void)
{
    int ret, i;
    struct device *device;

    /* Capacity must support atomic writes of up to 64 bytes. */
    if (capacity < 64)
        return -EINVAL;

    /* Allocate a dynamic major and two minor numbers. */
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

        /* Allocate an independent ring buffer. */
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

        /* Release ring buffer memory. */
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
