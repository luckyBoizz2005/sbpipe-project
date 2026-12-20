
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/poll.h>
#include <linux/compiler.h>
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

    wait_queue_head_t read_queue;
    wait_queue_head_t write_queue;

    unsigned int writers;
};

static dev_t dev_number;
static struct class *sbpipe_class;
static struct sbpipe_dev devices[DEVICE_COUNT];


static int sbpipe_open(struct inode *inode, struct file *filp)
{
    struct sbpipe_dev *dev;
    int ret;

    dev = container_of(inode->i_cdev,
                       struct sbpipe_dev, cdev);

    filp->private_data = dev;

    ret = stream_open(inode, filp);
    if (ret)
        return ret;

    /* Count open files with write permission. */
    if (filp->f_mode & FMODE_WRITE) {
        if (mutex_lock_interruptible(&dev->lock))
            return -ERESTARTSYS;

        WRITE_ONCE(dev->writers, dev->writers + 1);

        mutex_unlock(&dev->lock);
    }

    return 0;
}



static int sbpipe_release(struct inode *inode, struct file *filp)
{
    struct sbpipe_dev *dev = filp->private_data;
    bool last_writer = false;

    if (filp->f_mode & FMODE_WRITE) {
        mutex_lock(&dev->lock);

        WRITE_ONCE(dev->writers, dev->writers - 1);

        if (dev->writers == 0)
            last_writer = true;

        mutex_unlock(&dev->lock);

        /* Readers must recheck the EOF condition. */
        if (last_writer)
            wake_up_interruptible(&dev->read_queue);
    }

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

    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    /* Wait until data is available or all writers close. */
    while (dev->count == 0) {

        /* Empty buffer and no writers: EOF. */
        if (dev->writers == 0) {
            ret = 0;
            goto out_unlock;
        }

        /* Non-blocking read must not wait for data. */
        if (filp->f_flags & O_NONBLOCK) {
            ret = -EAGAIN;
            goto out_unlock;
        }

        /* Release the mutex before sleeping. */
        mutex_unlock(&dev->lock);

        ret = wait_event_interruptible(
            dev->read_queue,
            READ_ONCE(dev->count) > 0 ||
            READ_ONCE(dev->writers) == 0
        );

        if (ret)
            return -ERESTARTSYS;

        /* Reacquire the mutex and recheck the condition. */
        if (mutex_lock_interruptible(&dev->lock))
            return -ERESTARTSYS;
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

    /* Consume data only after a successful copy. */
    dev->tail = (dev->tail + n) % dev->capacity;
    WRITE_ONCE(dev->count, dev->count - n);

    mutex_unlock(&dev->lock);

    /* Notify writers that free space is available. */
    wake_up_interruptible(&dev->write_queue);

    return n;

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
    size_t required;
    size_t space;
    size_t n;
    size_t first;
    size_t second;
    ssize_t ret;

    if (count == 0)
        return 0;

    /*
     * Small writes require enough space for the entire request.
     * Large writes require at least one free byte.
     */
    required = count <= ATOMIC_WRITE_SIZE ? count : 1;

    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    /* Wait until enough free space is available. */
    while (dev->capacity - dev->count < required) {

        if (filp->f_flags & O_NONBLOCK) {
            ret = -EAGAIN;
            goto out_unlock;
        }

        /* Readers need this mutex to free buffer space. */
        mutex_unlock(&dev->lock);

        ret = wait_event_interruptible(
            dev->write_queue,
            dev->capacity - READ_ONCE(dev->count) >= required
        );

        if (ret)
            return -ERESTARTSYS;

        /* Reacquire the mutex and recheck free space. */
        if (mutex_lock_interruptible(&dev->lock))
            return -ERESTARTSYS;
    }

    space = dev->capacity - dev->count;
    n = min(count, space);

    /* Stage user data before modifying the ring buffer. */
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

    /* Commit the write while holding the mutex. */
    dev->head = (dev->head + n) % dev->capacity;
    WRITE_ONCE(dev->count, dev->count + n);

    ret = n;

out_free:
    kfree(tmp);

out_unlock:
    mutex_unlock(&dev->lock);

    if (ret > 0)
        wake_up_interruptible(&dev->read_queue);

    return ret;
}


static __poll_t sbpipe_poll(struct file *filp,
                           poll_table *wait)
{
    struct sbpipe_dev *dev = filp->private_data;
    __poll_t mask = 0;

    /* Register the wait queues with the polling mechanism. */
    poll_wait(filp, &dev->read_queue, wait);
    poll_wait(filp, &dev->write_queue, wait);

    /* Protect the shared device state. */
    mutex_lock(&dev->lock);

    /* Data is available for reading. */
    if (dev->count > 0)
        mask |= EPOLLIN | EPOLLRDNORM;

    /* Free space is available for writing. */
    if (dev->count < dev->capacity)
        mask |= EPOLLOUT | EPOLLWRNORM;

    /* No writer remains on the device. */
    if (dev->writers == 0)
        mask |= EPOLLHUP;

    mutex_unlock(&dev->lock);

    return mask;
}


static const struct file_operations sbpipe_fops = {
    .owner   = THIS_MODULE,
    .open    = sbpipe_open,
    .release = sbpipe_release,
    .read    = sbpipe_read,
    .write   = sbpipe_write,
    .poll    = sbpipe_poll,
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

    /* Initialize independent wait queues. */
    init_waitqueue_head(&dev->read_queue);
    init_waitqueue_head(&dev->write_queue);

    /* Initially, no writer has opened the device. */
    dev->writers = 0;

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
