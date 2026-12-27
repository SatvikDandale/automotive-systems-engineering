// SPDX-License-Identifier: MIT
/* Mode 1 (Guided Hand-Type): Minimal ARM64 Platform + Misc Char Driver (Unit 1.2.1)
 * Binds automatically to Device Tree node: compatible = "auto,mock-sensor"
 */

#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/uaccess.h>

#include "mock_sensor_uapi.h"

struct mock_sensor_dev {
	struct device *dev;
	struct miscdevice misc;
	u32 seq;
	u32 step;
};

static ssize_t mock_read(struct file *filp, char __user *buf,
			 size_t count, loff_t *ppos)
{
	/* miscdevice core stores &mdev->misc in filp->private_data */
	struct mock_sensor_dev *mdev =
		container_of(filp->private_data, struct mock_sensor_dev, misc);
	struct mock_reading sample;

	if (count < sizeof(sample))
		return -EINVAL;

	mdev->seq++;
	sample.seq = mdev->seq;
	sample.raw_value = mdev->seq * mdev->step;

	/* NEVER dereference `buf` directly — always cross EL1->EL0 via copy_to_user */
	if (copy_to_user(buf, &sample, sizeof(sample)))
		return -EFAULT;

	return sizeof(sample);
}

static long mock_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	struct mock_sensor_dev *mdev =
		container_of(filp->private_data, struct mock_sensor_dev, misc);
	u32 new_step;

	switch (cmd) {
	case MOCK_SENSOR_IOC_RESET:
		mdev->seq = 0;
		dev_info(mdev->dev, "sequence counter reset via ioctl\n");
		return 0;

	case MOCK_SENSOR_IOC_SET_STEP:
		if (copy_from_user(&new_step, (void __user *)arg, sizeof(new_step)))
			return -EFAULT;
		if (new_step == 0 || new_step > 1000)
			return -EINVAL;
		mdev->step = new_step;
		dev_info(mdev->dev, "step updated to %u\n", mdev->step);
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
	int ret;

	/* Managed allocation: kernel auto-frees if probe() fails or after remove() */
	mdev = devm_kzalloc(&pdev->dev, sizeof(*mdev), GFP_KERNEL);
	if (!mdev)
		return -ENOMEM;

	mdev->dev = &pdev->dev;
	mdev->step = 10;
	mdev->misc.minor = MISC_DYNAMIC_MINOR;
	mdev->misc.name = "mock_sensor";
	mdev->misc.fops = &mock_fops;

	platform_set_drvdata(pdev, mdev);

	ret = misc_register(&mdev->misc);
	if (ret) {
		dev_err(&pdev->dev, "misc_register failed: %d\n", ret);
		return ret;
	}

	dev_info(&pdev->dev, "probed via Device Tree -> /dev/%s ready\n",
		 mdev->misc.name);
	return 0;
}

/* Note: In Linux 6.11+, platform_driver.remove returns void (not int) */
static void mock_remove(struct platform_device *pdev)
{
	struct mock_sensor_dev *mdev = platform_get_drvdata(pdev);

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
MODULE_DESCRIPTION("Unit 1.2.1 Minimal Platform/Misc Sensor Driver");
