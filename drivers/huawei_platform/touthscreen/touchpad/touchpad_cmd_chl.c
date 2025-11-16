/*
 * Huawei touchpad command channel
 *
 * Copyright (c) 2024-2024 Huawei Technologies Co., Ltd.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 */

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include "touchpad_func.h"

#define TOUCHPAD_I2C_RDWR	_IOWR(0xED, 0x10, struct i2c_rdwr_ioctl_data)
#define RDWR_MAX_MSGS		32
#define RDWR_MSG_MAX_LEN	8192

struct tp_cmd_chl_dev {
	int major;
	struct class *class;
	struct device *dev;
	struct i2c_client *client;
};

static struct tp_cmd_chl_dev *g_tp_cmd_chl_dev = NULL;

static int tp_cmd_chl_open(struct inode *inode, struct file *filp)
{
	int ret;
	if ((inode == NULL) || (filp == NULL)) {
		pr_err("%s, invalid arguments\n", __func__);
		return -EINVAL;
	}

	ret = nonseekable_open(inode, filp);
	if (ret < 0) {
		pr_err("%s, nonseekable_open failed, %d\n", __func__, ret);
		return ret;
	}

	filp->private_data = (void *)g_tp_cmd_chl_dev;
	return ret;
}

static int tp_cmd_chl_release(struct inode *inode, struct file *filp)
{
	if ((inode == NULL) || (filp == NULL)) {
		pr_err("%s, invalid arguments\n", __func__);
		return -EINVAL;
	}

	filp->private_data = NULL;
	return 0;
}

static int tp_cmd_chl_ioctl_rdwr(struct i2c_client *client, struct i2c_msg *msgs, unsigned nmsgs)
{
	u8 __user **user_data_ptrs;
	int i;
	int j;
	int ret;

	user_data_ptrs = kmalloc_array(nmsgs, sizeof(u8 __user *), GFP_KERNEL);
	if (user_data_ptrs == NULL) {
		pr_err("%s, alloc user data failed\n", __func__);
		return -ENOMEM;
	}

	for (i = 0; i < nmsgs; i++) {
		if (msgs[i].len > RDWR_MSG_MAX_LEN) {
			pr_err("%s, msg data too long: %d\n", __func__, msgs[i].len);
			ret = -EINVAL;
			break;
		}
		msgs[i].addr = client->addr;
		user_data_ptrs[i] = (u8 __user *)msgs[i].buf;
		msgs[i].buf = memdup_user(user_data_ptrs[i], msgs[i].len);
		if (IS_ERR(msgs[i].buf)) {
			pr_err("%s, dump user data failed\n", __func__);
			ret = PTR_ERR(msgs[i].buf);
			break;
		}
		msgs[i].flags |= I2C_M_DMA_SAFE;
	}

	/* free memory alloced by kmalloc_array and memdup_user after failed */
	if (ret < 0) {
		for (j = 0; j < i; ++j)
			kfree(msgs[j].buf);
		kfree(user_data_ptrs);
		return ret;
	}

	ret = i2c_transfer(client->adapter, msgs, nmsgs);
	/* copy data to user and free memory */
	while (i-- > 0) {
		if (ret >= 0 && (msgs[i].flags & I2C_M_RD)) {
			if (copy_to_user(user_data_ptrs[i], msgs[i].buf, msgs[i].len)) {
				pr_err("%s, copy data to user failed\n", __func__);
				ret = -EFAULT;
			}
		}
		kfree(msgs[i].buf);
	}
	kfree(user_data_ptrs);
	return ret;
}

static long tp_cmd_chl_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	int ret;
	struct i2c_msg *msgs;
	struct i2c_rdwr_ioctl_data rdwr_data;
	struct tp_cmd_chl_dev *tp_cmd_chl_dev = (struct tp_cmd_chl_dev *)file->private_data;

	if (!tp_cmd_chl_dev) {
		pr_err("%s, invalid value\n", __func__);
		return -EINVAL;
	}

	pr_info("%s, cmd: 0x%x\n", __func__, cmd);
	if (cmd == TOUCHPAD_I2C_RDWR) {
		if (copy_from_user(&rdwr_data, (struct i2c_rdwr_ioctl_data __user *)arg, sizeof(rdwr_data))) {
			pr_err("%s, copy user data failed\n", __func__);
			return -EFAULT;
		}

		if (!rdwr_data.msgs || rdwr_data.nmsgs == 0 || rdwr_data.nmsgs > RDWR_MAX_MSGS) {
			pr_err("%s, invalid user param\n", __func__);
			return -EINVAL;
		}

		msgs = memdup_user(rdwr_data.msgs, rdwr_data.nmsgs * sizeof(struct i2c_msg));
		if (IS_ERR(msgs)) {
			pr_err("%s, dump user data failed\n", __func__);
			return PTR_ERR(msgs);
		}

		ret = tp_cmd_chl_ioctl_rdwr(tp_cmd_chl_dev->client, msgs, rdwr_data.nmsgs);
		kfree(msgs);
	} else {
		pr_err("%s, invalid cmd: 0x%x\n", __func__, cmd);
		ret = -ENOTTY;
	}

	return ret;
}

static struct file_operations tp_cmd_chl_fops = {
	.owner = THIS_MODULE,
	.open = tp_cmd_chl_open,
	.release = tp_cmd_chl_release,
	.unlocked_ioctl = tp_cmd_chl_ioctl,
};

static int touchpad_cmd_chl_probe(struct i2c_client *client)
{
	int major;
	int err;
	struct class *class;
	struct device *dev;

	if (client == NULL || g_tp_cmd_chl_dev != NULL)
		return -EINVAL;

	g_tp_cmd_chl_dev = kmalloc(sizeof(struct tp_cmd_chl_dev), GFP_KERNEL);
	if (g_tp_cmd_chl_dev == NULL)
		return -ENOMEM;

	major = register_chrdev(0, "tp_cmd_chl", &tp_cmd_chl_fops);
	class = class_create(THIS_MODULE, "tp_cmd_chl");
	if (IS_ERR(class)) {
		err = PTR_ERR(class);
		goto err_chrdev;
	}

	dev = device_create(class, NULL, MKDEV(major, 0), NULL, "tp_cmd_chl");
	if (IS_ERR(dev)) {
		err = PTR_ERR(dev);
		goto err_class;
	}
	g_tp_cmd_chl_dev->client = client;
	g_tp_cmd_chl_dev->class = class;
	g_tp_cmd_chl_dev->dev = dev;
	g_tp_cmd_chl_dev->major = major;

	return 0;

err_class:
	class_destroy(class);
err_chrdev:
	unregister_chrdev(major, "tp_cmd_chl");
	kfree(g_tp_cmd_chl_dev);
	g_tp_cmd_chl_dev = NULL;

	return err;
}

static void touchpad_cmd_chl_remove()
{
	if (g_tp_cmd_chl_dev) {
		device_destroy(g_tp_cmd_chl_dev->class, MKDEV(g_tp_cmd_chl_dev->major, 0));
		class_destroy(g_tp_cmd_chl_dev->class);
		unregister_chrdev(g_tp_cmd_chl_dev->major, "tp_cmd_chl");
		kfree(g_tp_cmd_chl_dev);
		g_tp_cmd_chl_dev = NULL;
	}
}

static struct touchpad_func tp_cmd_chl_func = {
	.name = "tp_cmd_chl",
	.type = TOUCHPAD_CMD_CHL,
	.probe = touchpad_cmd_chl_probe,
	.remove = touchpad_cmd_chl_remove,
};

static int __init touchpad_cmd_chl_init(void)
{
	return touchpad_register_func(&tp_cmd_chl_func);
}

static void __exit touchpad_cmd_chl_exit(void)
{
	touchpad_unregister_func(&tp_cmd_chl_func);
}

late_initcall(touchpad_cmd_chl_init);
module_exit(touchpad_cmd_chl_exit);

MODULE_AUTHOR("Huawei Technologies Co., Ltd");
MODULE_DESCRIPTION("touchpad module driver");
MODULE_LICENSE("GPL");