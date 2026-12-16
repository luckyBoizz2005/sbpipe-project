#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/minmax.h>

#define SIMPLEBUF_MAJOR 120
#define DEVICE_NAME "simplebuf"
#define BUF_SIZE 128

static struct {
    char data[BUF_SIZE];
    size_t len;
} sbuf;

static ssize_t simplebuf_read(struct file *file, char __user *buf,
                              size_t count, loff_t *ppos)
{
    size_t n;

    if (*ppos >= sbuf.len)
        return 0;                       /* (1) */

    n = min_t(size_t, count, sbuf.len - *ppos);
    if (copy_to_user(buf, sbuf.data + *ppos, n))   /* (2) */
        return -EFAULT;                 /* (3) */

    *ppos += n;
    return n;                           /* (4) */
}

static ssize_t simplebuf_write(struct file *file, const char __user *buf,
                               size_t count, loff_t *ppos)
{
    size_t n;

    if (count == 0)
        return 0;

    if (count > BUF_SIZE)
        return -EFBIG;

    if (copy_from_user(sbuf.data, buf, count))
        return -EFAULT;

    sbuf.len = count;
    *ppos = count;
    return count;
}

static loff_t simplebuf_llseek(struct file *file, loff_t off, int whence)
{
    loff_t pos;

    switch (whence) {
    case SEEK_SET:
        pos = off;
        break;
    case SEEK_CUR:
        pos = file->f_pos + off;
        break;
    case SEEK_END:
        pos = sbuf.len + off;
        break;
    default:
        return -EINVAL;
    }

    if (pos < 0 || pos > sizeof(sbuf.data))
        return -EINVAL;

    file->f_pos = pos;
    return pos;
}

static const struct file_operations simplebuf_fops = {
    .owner  = THIS_MODULE,
    .read   = simplebuf_read,
    .write  = simplebuf_write,
    .llseek = simplebuf_llseek,
};

static int __init simplebuf_init(void)
{
    int ret;

    memset(&sbuf, 0, sizeof(sbuf));
    ret = register_chrdev(SIMPLEBUF_MAJOR, DEVICE_NAME, &simplebuf_fops);
    if (ret < 0) {
        pr_err("simplebuf: failed to register major %d (err %d)\n",
               SIMPLEBUF_MAJOR, ret);
        return ret;
    }

    pr_info("simplebuf: registered with major %d\n", SIMPLEBUF_MAJOR);
    return 0;
}

static void __exit simplebuf_exit(void)
{
    unregister_chrdev(SIMPLEBUF_MAJOR, DEVICE_NAME);
    pr_info("simplebuf: unregistered\n");
}

module_init(simplebuf_init);
module_exit(simplebuf_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("LDD Test");
MODULE_DESCRIPTION("Simple buffer char driver for Bài 7a/7b");
