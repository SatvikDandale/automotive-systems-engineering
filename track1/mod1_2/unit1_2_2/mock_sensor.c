// SPDX-License-Identifier: MIT
/* Mode 2 (Fill-in-the-Blanks): MMIO + hrtimer + Ring Buffer + Wait Queue (Unit 1.2.2)
 * Maps Unit 1.1.3 `reserved-memory` (`0x5f000000`, `no-map;`) via devm_ioremap()
 * and produces timestamped samples at 50 Hz (20 ms period) in hard-IRQ context.
 */

#include <linux/fs.h>
#include <linux/hrtimer.h>
#include <linux/io.h>
#include <linux/ktime.h>
#include <linux/miscdevice.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include "mock_sensor_uapi.h"

/* Simulated MMIO register offsets inside our 64 KiB reserved-memory window */
#define REG_MAGIC    0x00
#define REG_SEQ      0x04
#define REG_VALUE    0x08
#define MOCK_MAGIC   0x4155544FU /* "AUTO" */

#define MOCK_RING_CAP   16U
#define MOCK_RING_MASK  (MOCK_RING_CAP - 1U)
#define MOCK_PERIOD_MS  20U      /* 50 Hz: clean & honest under QEMU ARM64 TCG */

struct mock_sensor_dev {
	struct device *dev;
	struct miscdevice misc;
	void __iomem *mmio;

	struct hrtimer timer;
	spinlock_t lock;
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

	/* Hard-IRQ atomic context: NO sleeping, NO mutex, NO GFP_KERNEL! */
	spin_lock_irqsave(&mdev->lock, flags);

	mdev->seq++;
	/* Exercise real ARM64 MMIO writel/readl on our no-map reserved-memory */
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
		/* Ring full: overwrite oldest sample so newest RT sample wins */
		mdev->tail = (mdev->tail + 1U) & MOCK_RING_MASK;
		mdev->overruns++;
	} else {
		WRITE_ONCE(mdev->count, mdev->count + 1U);
	}
	s.overruns = mdev->overruns;

	mdev->ring[mdev->head] = s;
	mdev->head = (mdev->head + 1U) & MOCK_RING_MASK;

	spin_unlock_irqrestore(&mdev->lock, flags);

	/* TODO 2: Wake any userspace reader sleeping in wait_event_interruptible()
	 * Hint: wake_up_interruptible(&mdev->read_wq);
	 */
	/* TODO */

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
		/* Sleep with 0% CPU until ring has at least 1 sample (or signal arrives) */
		ret = wait_event_interruptible(mdev->read_wq,
					       READ_ONCE(mdev->count) > 0U);
		if (ret)
			return ret; /* -ERESTARTSYS if Ctrl+C interrupted sleep */

		/* TODO 3a: Acquire mdev->lock safely against hard-IRQ hrtimer */
		/* TODO */

		if (mdev->count > 0U) {
			sample = mdev->ring[mdev->tail];
			mdev->tail = (mdev->tail + 1U) & MOCK_RING_MASK;
			WRITE_ONCE(mdev->count, mdev->count - 1U);

			/* TODO 3b: Release mdev->lock and restore IRQ flags */
			/* TODO */
			break;
		}

		/* Spurious wakeup or another reader beat us — release & retry
		 * (same unlock call as TODO 3b!)
		 */
		/* TODO */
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
	init_waitqueue_head(&mdev->read_wq);

	/* Resolve DT phandle: memory-region = <&mock_sensor_mem>; */
	mem_np = of_parse_phandle(pdev->dev.of_node, "memory-region", 0);
	if (!mem_np) {
		dev_err(&pdev->dev, "missing memory-region property in DT\n");
		return -ENODEV;
	}
	ret = of_address_to_resource(mem_np, 0, &res);
	of_node_put(mem_np);
	if (ret) {
		dev_err(&pdev->dev, "of_address_to_resource failed: %d\n", ret);
		return ret;
	}

	/* TODO 1: Map `res.start` for `resource_size(&res)` bytes via devm_ioremap()
	 * Hint: mdev->mmio = devm_ioremap(&pdev->dev, res.start, resource_size(&res));
	 */
	mdev->mmio = /* TODO */;
	if (!mdev->mmio)
		return -ENOMEM;

	writel(MOCK_MAGIC, mdev->mmio + REG_MAGIC);
	dev_info(&pdev->dev, "mapped reserved-memory %pR (magic=0x%08x)\n",
		 &res, readl(mdev->mmio + REG_MAGIC));

	/* Initialize drvdata & hrtimer BEFORE exposing /dev/mock_sensor */
	platform_set_drvdata(pdev, mdev);
	hrtimer_init(&mdev->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	mdev->timer.function = mock_timer_cb;

	mdev->misc.minor = MISC_DYNAMIC_MINOR;
	mdev->misc.name  = "mock_sensor";
	mdev->misc.fops  = &mock_fops;

	ret = misc_register(&mdev->misc);
	if (ret)
		return ret;

	/* Start periodic 20 ms hrtimer on CLOCK_MONOTONIC */
	hrtimer_start(&mdev->timer, ms_to_ktime(MOCK_PERIOD_MS), HRTIMER_MODE_REL);

	dev_info(&pdev->dev, "/dev/%s ready (period=%u ms)\n",
		 mdev->misc.name, MOCK_PERIOD_MS);
	return 0;
}

static void mock_remove(struct platform_device *pdev)
{
	struct mock_sensor_dev *mdev = platform_get_drvdata(pdev);

	/* Cancel timer FIRST (waits for any running callback on other CPUs) */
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
MODULE_DESCRIPTION("Unit 1.2.2 MMIO + hrtimer + Wait Queue Sensor Driver");
