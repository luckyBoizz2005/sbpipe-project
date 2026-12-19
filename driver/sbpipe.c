
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>

#define DEVICE_NAME "sbpipe"
#define DEVICE_COUNT 2

struct sbpipe_dev {
    struct cdev cdev;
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

static const struct file_operations sbpipe_fops = {
    .owner   = THIS_MODULE,
    .open    = sbpipe_open,
    .release = sbpipe_release,
};

static int __init sbpipe_init(void)
{
    int ret, i;
    struct device *device;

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
        cdev_init(&devices[i].cdev, &sbpipe_fops);
        devices[i].cdev.owner = THIS_MODULE;

        ret = cdev_add(&devices[i].cdev, dev_number + i, 1);
        if (ret < 0)
            goto err_devices;

        device = device_create(sbpipe_class, NULL,
                               dev_number + i, NULL,
                               "sbpipe%d", i);

        if (IS_ERR(device)) {
            ret = PTR_ERR(device);
            cdev_del(&devices[i].cdev);
            goto err_devices;
        }
    }

    pr_info("sbpipe: loaded, major=%d\n", MAJOR(dev_number));
    return 0;

err_devices:
    while (i > 0) {
        i--;
        device_destroy(sbpipe_class, dev_number + i);
        cdev_del(&devices[i].cdev);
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
