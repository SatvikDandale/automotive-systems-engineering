// SPDX-License-Identifier: MIT
/* Unit 1.2.3 - 1.2.5 Upgraded /dev/mock_sensor Driver
 * Adds:
 *   - MOCK_SENSOR_IOC_SPINLOCK_HAZARD: deliberate 8 ms mdelay() under spin_lock_irqsave
 *   - MOCK_SENSOR_IOC_SAFE_WORK: refactored sleepable mutex + msleep(8) (no IRQ lock!)
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/hrtimer.h>
#include <linux/io.h>
#include <linux/ktime.h>
#include <linux/miscdevice.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include "mock_sensor_uapi.h"

#define REG_MAGIC       0x00
#define REG_SEQ         0x04
#define REG_VALUE       0x08
#define MOCK_MAGIC      0x4155544FU

#define MOCK_RING_CAP   16U
#define MOCK_RING_MASK  (MOCK_RING_CAP - 1U)
#define MOCK_PERIOD_MS  20U
#define MOCK_HAZARD_MS  8U /* >5 ms -> must use mdelay(), never udelay() on ARM64! */

struct mock_sensor_dev {
	struct device *dev;
	struct miscdevice misc;
	void __iomem *mmio;

	struct hrtimer timer;
	spinlock_t lock;
	struct mutex config_mtx; /* Sleepable lock for slow non-IRQ driver paths */
	wait_queue_head_t read_wq;

	struct mock_sample ring[MOCK_RING_CAP];
	u32 head;
	u32 tail;
	u32 count;
	u32 seq;
	u32 overruns;
};

static enum hrtimer_restart mock_timer_cb(struct hrtimer *t)
{
	struct mock_sensor_dev *mdev =
		container_of(t, struct mock_sensor_dev, timer);
	struct mock_sample s;
	unsigned long flags;
	u32 val;

	spin_lock_irqsave(&mdev->lock, flags);

	mdev->seq++;
	writel(mdev->seq, mdev->mmio + REG_SEQ);
	writel(mdev->seq * 10U, mdev->mmio + REG_VALUE);
	val = readl(mdev->mmio + REG_VALUE);

	/* Record the timer's SCHEDULED expiry (before forwarding) so end-to-end
	 * userspace delta includes IRQ-off + spinlock wait + scheduler wakeup!
	 */
	s.ktime_ns  = (u64)hrtimer_get_expires_ns(t);
	s.seq       = mdev->seq;
	s.raw_value = val;
	s.reserved  = 0;

	if (mdev->count == MOCK_RING_CAP) {
		mdev->tail = (mdev->tail + 1U) & MOCK_RING_MASK;
		mdev->overruns++;
	} else {
		WRITE_ONCE(mdev->count, mdev->count + 1U);
	}
	s.overruns = mdev->overruns;

	mdev->ring[mdev->head] = s;
	mdev->head = (mdev->head + 1U) & MOCK_RING_MASK;

	spin_unlock_irqrestore(&mdev->lock, flags);

	wake_up_interruptible(&mdev->read_wq);

	hrtimer_forward_now(t, ms_to_ktime(MOCK_PERIOD_MS));
	return HRTIMER_RESTART;
}

static ssize_t mock_read(struct file *filp, char __user *buf,
			 size_t count, loff_t *ppos)
{
	struct mock_sensor_dev *mdev =
		container_of(filp->private_data, struct mock_sensor_dev, misc);
	struct mock_sample sample;
	unsigned long flags;
	int ret;

	if (count < sizeof(sample))
		return -EINVAL;

	for (;;) {
		ret = wait_event_interruptible(mdev->read_wq,
					       READ_ONCE(mdev->count) > 0U);
		if (ret)
			return ret;

		spin_lock_irqsave(&mdev->lock, flags);
		if (mdev->count > 0U) {
			sample = mdev->ring[mdev->tail];
			mdev->tail = (mdev->tail + 1U) & MOCK_RING_MASK;
			WRITE_ONCE(mdev->count, mdev->count - 1U);
			spin_unlock_irqrestore(&mdev->lock, flags);
			break;
		}
		spin_unlock_irqrestore(&mdev->lock, flags);
	}

	if (copy_to_user(buf, &sample, sizeof(sample)))
		return -EFAULT;

	return sizeof(sample);
}

static long mock_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct mock_sensor_dev *mdev =
		container_of(filp->private_data, struct mock_sensor_dev, misc);
	unsigned long flags;

	switch (cmd) {
	case MOCK_SENSOR_IOC_RESET:
		spin_lock_irqsave(&mdev->lock, flags);
		mdev->head = 0;
		mdev->tail = 0;
		WRITE_ONCE(mdev->count, 0U);
		mdev->seq = 0;
		mdev->overruns = 0;
		spin_unlock_irqrestore(&mdev->lock, flags);
		return 0;

	case MOCK_SENSOR_IOC_SPINLOCK_HAZARD:
		/* ANTI-PATTERN: Holding spin_lock_irqsave during an 8 ms busy-wait
		 * blocks both the hrtimer callback AND our SCHED_FIFO reader!
		 */
		spin_lock_irqsave(&mdev->lock, flags);
		mdelay(MOCK_HAZARD_MS);
		spin_unlock_irqrestore(&mdev->lock, flags);
		return 0;

	case MOCK_SENSOR_IOC_SAFE_WORK:
		/* GOOD PATTERN: Slow process-context work uses a sleepable mutex,
		 * never touching the IRQ spinlock or disabling preemption/IRQs!
		 */
		if (mutex_lock_interruptible(&mdev->config_mtx))
			return -ERESTARTSYS;
		msleep(MOCK_HAZARD_MS);
		mutex_unlock(&mdev->config_mtx);
		return 0;

	default:
		return -ENOTTY;
	}
}

static const struct file_operations mock_fops = {
	.owner          = THIS_MODULE,
	.read           = mock_read,
	.unlocked_ioctl = mock_ioctl,
};

static int mock_probe(struct platform_device *pdev)
{
	struct mock_sensor_dev *mdev;
	struct device_node *mem_np;
	struct resource res;
	int ret;

	mdev = devm_kzalloc(&pdev->dev, sizeof(*mdev), GFP_KERNEL);
	if (!mdev)
		return -ENOMEM;

	mdev->dev = &pdev->dev;
	spin_lock_init(&mdev->lock);
	mutex_init(&mdev->config_mtx);
	init_waitqueue_head(&mdev->read_wq);

	mem_np = of_parse_phandle(pdev->dev.of_node, "memory-region", 0);
	if (!mem_np)
		return -ENODEV;
	ret = of_address_to_resource(mem_np, 0, &res);
	of_node_put(mem_np);
	if (ret)
		return ret;

	mdev->mmio = devm_ioremap(&pdev->dev, res.start, resource_size(&res));
	if (!mdev->mmio)
		return -ENOMEM;

	writel(MOCK_MAGIC, mdev->mmio + REG_MAGIC);

	platform_set_drvdata(pdev, mdev);
	hrtimer_init(&mdev->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	mdev->timer.function = mock_timer_cb;

	mdev->misc.minor = MISC_DYNAMIC_MINOR;
	mdev->misc.name  = "mock_sensor";
	mdev->misc.fops  = &mock_fops;

	ret = misc_register(&mdev->misc);
	if (ret)
		return ret;

	hrtimer_start(&mdev->timer, ms_to_ktime(MOCK_PERIOD_MS), HRTIMER_MODE_REL);

	dev_info(&pdev->dev, "/dev/%s ready (Unit 1.2.3 hazard-enabled)\n",
		 mdev->misc.name);
	return 0;
}

static void mock_remove(struct platform_device *pdev)
{
	struct mock_sensor_dev *mdev = platform_get_drvdata(pdev);

	hrtimer_cancel(&mdev->timer);
	misc_deregister(&mdev->misc);
	dev_info(&pdev->dev, "removed /dev/%s cleanly\n", mdev->misc.name);
}

static const struct of_device_id mock_of_match[] = {
	{ .compatible = "auto,mock-sensor" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, mock_of_match);

static struct platform_driver mock_platform_driver = {
	.probe  = mock_probe,
	.remove = mock_remove,
	.driver = {
		.name           = "mock_sensor_drv",
		.of_match_table = mock_of_match,
	},
};

module_platform_driver(mock_platform_driver);

MODULE_LICENSE("Dual MIT/GPL");
MODULE_AUTHOR("Automotive Systems Lab");
MODULE_DESCRIPTION("Unit 1.2.3 Sensor Driver with Locking Hazard vs Safe Mutex");
