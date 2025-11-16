/*
 * touchpad.c
 *
 * touchpad driver
 *
 * Copyright (c) 2023-2023 Huawei Technologies Co., Ltd.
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

#include <linux/init.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/gpio.h>
#include <linux/of_gpio.h>
#include <linux/time.h>
#include <linux/delay.h>
#include <linux/regulator/consumer.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/suspend.h>
#include <platform_include/cee/linux/ulsr.h>
#include "touchpad_func.h"

#define TOUCHPAD_SR_NOTIFIER_PRIORITY	0

struct touchpad_data {
	int reset_gpio;
	int reset_gpio_status;
	int shut_gpio;
	int post_power_delay_ms;
	bool wakeup_source;
	struct i2c_client *client;
	struct regulator_bulk_data supplies[2];
};

static struct touchpad_data *g_touchpad_data = NULL;
static struct touchpad_func* g_touchpad_func[TOUCHPAD_FUNC_MAX];

static void touchpad_parse_dts(struct device_node *np, struct touchpad_data *pdata)
{
	if (of_property_read_u32(np, "reset-gpio", (u32 *)&pdata->reset_gpio))
		pdata->reset_gpio = -1;

	pr_info("touchpad reset-gpio: %d\n", pdata->reset_gpio);

	if (of_property_read_u32(np, "reset-gpio-status", (u32 *)&pdata->reset_gpio_status))
		pdata->reset_gpio_status = 1;

	pr_info("touchpad reset-gpio-status: %d\n", pdata->reset_gpio_status);

	if (of_property_read_u32(np, "shut-gpio", (u32 *)&pdata->shut_gpio))
		pdata->shut_gpio = -1;

	pr_info("touchpad shut-gpio: %d\n", pdata->shut_gpio);

	if (of_property_read_u32(np, "post-power-delay-ms", (u32 *)&pdata->post_power_delay_ms))
		pdata->post_power_delay_ms = 0;

	pr_info("touchpad post-power-delay-ms: %d\n", pdata->post_power_delay_ms);

	pdata->wakeup_source = of_property_read_bool(np, "wakeup_source");
	pr_info("touchpad wakeup_source: %d\n", pdata->wakeup_source);
}

int touchpad_register_func(struct touchpad_func *func)
{
	if (func == NULL || func->type >= TOUCHPAD_FUNC_MAX)
		return -EINVAL;

	if (g_touchpad_func[func->type] != NULL) {
		pr_info("repeated registration func: %s!\n", func->name);
		return -EINVAL;
	}

	g_touchpad_func[func->type] = func;

	if (g_touchpad_data && g_touchpad_data->client) {
		pr_info("touchpad aleardy online call func: %s!\n", func->name);
		return func->probe(g_touchpad_data->client);
	}
	return 0;
}

void touchpad_unregister_func(struct touchpad_func *func)
{
	if (func == NULL || func->type >= TOUCHPAD_FUNC_MAX)
		return;

	if (g_touchpad_func[func->type] == NULL)
		return;

	g_touchpad_func[func->type]->remove();
	g_touchpad_func[func->type] = NULL;
}

static void lid_event(struct input_handle *handle, unsigned int type, unsigned int code, int value)
{
	struct touchpad_data *pdata;

	if (!handle || !handle->private || type != EV_SW || code != SW_LID)
		return;

	pdata = handle->private;
	pr_info("[touchpad] lid status: %d\n", value);

	if (!gpio_is_valid(pdata->shut_gpio))
		return;

	/* lid close: pull up shut-gpio, lid open: pull down shut-gpio */
	if (value)
		gpio_set_value(pdata->shut_gpio, 1);
	else
		gpio_set_value(pdata->shut_gpio, 0);
}

static int lid_connect(struct input_handler *handler, struct input_dev *dev, const struct input_device_id *id)
{
	int ret;
	struct input_handle *handle;

	if (!handler)
		return -EINVAL;

	handle = kzalloc(sizeof(struct input_handle), GFP_KERNEL);
	if (!handle)
		return -ENOMEM;

	handle->dev = dev;
	handle->handler = handler;
	handle->private = handler->private;
	handle->name = "lid_handler";

	ret = input_register_handle(handle);
	if (ret)
		goto err_free;

	ret = input_open_device(handle);
	if (ret)
		goto err_unregister;

	return 0;

err_unregister:
	input_unregister_handle(handle);
err_free:
	kfree(handle);
	return ret;
}

static void lid_disconnect(struct input_handle *handle)
{
	input_close_device(handle);
	input_unregister_handle(handle);
	kfree(handle);
}

static const struct input_device_id lid_ids[] = {
	{
		.flags = INPUT_DEVICE_ID_MATCH_SWBIT,
		.swbit = { BIT_MASK(SW_LID) },
	},
	{ },
};

MODULE_DEVICE_TABLE(input, lid_ids);

static struct input_handler lid_handler = {
	.name = "lid_handler",
	.event = lid_event,
	.connect = lid_connect,
	.disconnect = lid_disconnect,
	.id_table =	lid_ids,
};

static void touchpad_device_online(struct i2c_client *client)
{
	int i;
	int ret;

	if (!g_touchpad_data)
		return;

	if (g_touchpad_data->client) {
		pr_info("touchpad aleardy online, ignore!\n");
		return;
	}
	g_touchpad_data->client = client;

	device_disable_async_suspend(&client->dev);

	lid_handler.private = g_touchpad_data;
	ret = input_register_handler(&lid_handler);
	if (ret)
		pr_err("failed to register handler for lid event\n");

	for (i = 0; i < TOUCHPAD_FUNC_MAX; ++i) {
		if (g_touchpad_func[i] != NULL && g_touchpad_func[i]->probe != NULL) {
			pr_info("foreach func name: %s\n", g_touchpad_func[i]->name);
			ret = g_touchpad_func[i]->probe(client);
			if (ret)
				pr_info("touchpad func %s probe failed %d\n", g_touchpad_func[i]->name, ret);
		}
	}
}

static void touchpad_device_offline(struct i2c_client *client)
{
	int i;

	if (!g_touchpad_data)
		return;

	if (client != g_touchpad_data->client) {
		pr_info("touchpad addr not match, ignore!\n");
		return;
	}
	g_touchpad_data->client = NULL;

	input_unregister_handler(&lid_handler);

	for (i = 0; i < TOUCHPAD_FUNC_MAX; ++i) {
		if (g_touchpad_func[i] != NULL && g_touchpad_func[i]->remove != NULL)
			g_touchpad_func[i]->remove();
	}
}

static int touchpad_i2cdev_notifier_call(struct notifier_block *nb, unsigned long action, void *data)
{
	struct device *dev = data;
	struct i2c_client *client;

	if (dev->type != &i2c_client_type)
		return 0;

	client = to_i2c_client(dev);
	switch (action) {
	case BUS_NOTIFY_BOUND_DRIVER:
		if (!of_property_match_string(client->dev.of_node, "device-type", "touchpad")) {
			touchpad_device_online(client);
			pr_info("touchpad online\n");
		}
		break;
	case BUS_NOTIFY_UNBOUND_DRIVER:
		if (!of_property_match_string(client->dev.of_node, "device-type", "touchpad")) {
			touchpad_device_offline(client);
			pr_info("touchpad offline\n");
		}
		break;
	default:
		break;
	}

	return 0;
}

static struct notifier_block touchpad_i2cdev_notifier = {
	.notifier_call = touchpad_i2cdev_notifier_call,
};

static int touchpad_pm_notify(struct notifier_block *nb, unsigned long mode, void *dummy)
{
	if (!g_touchpad_data || !g_touchpad_data->client)
		return 0;

	pr_info("%s mode: %d, wakeup_source: %d, is_ulsr: %d\n", __func__, mode, g_touchpad_data->wakeup_source, is_ulsr());
	if (mode == PM_SUSPEND_PREPARE && g_touchpad_data->wakeup_source && !is_ulsr()) /* suspend with no ulsr */
		device_init_wakeup(&g_touchpad_data->client->dev, true);
	else
		device_init_wakeup(&g_touchpad_data->client->dev, false);

	return 0;
}

static int regulator_bulk_enable_sync(int num_consumers, struct regulator_bulk_data *consumers)
{
	int i;
	int ret;

	if (consumers == NULL)
		return -EINVAL;

	for (i = 0; i < num_consumers; i++) {
		ret = regulator_enable(consumers[i].consumer);
		if (ret) {
			pr_err("Failed to enable %s: %d\n", consumers[i].supply, ret);
			goto err;
		}
	}

	return 0;

err:
	for (i = i - 1; i >= 0; i--) {
		regulator_disable(consumers[i].consumer);
	}

	return ret;
}

static int touchpad_probe(struct platform_device *pdev)
{
	int ret;
	struct touchpad_data *pdata = NULL;

	pdata = devm_kzalloc(&pdev->dev, sizeof(struct touchpad_data), GFP_KERNEL);
	if (pdata == NULL) {
		pr_err("failed to allocate mem for touchpad\n");
		return -ENOMEM;
	}

	touchpad_parse_dts(pdev->dev.of_node, pdata);
	platform_set_drvdata(pdev, pdata);

	pdata->supplies[0].supply = "vdd";
	pdata->supplies[1].supply = "vddl";
	ret = devm_regulator_bulk_get(&pdev->dev, ARRAY_SIZE(pdata->supplies), pdata->supplies);
	if (ret) {
		pr_err("query regulator failed, ret: %d\n", ret);
		devm_kfree(&pdev->dev, pdata);
		return ret;
	}

	if (gpio_is_valid(pdata->reset_gpio)) {
		gpio_request(pdata->reset_gpio, "touchpad_rest");
		gpio_direction_output(pdata->reset_gpio, !pdata->reset_gpio_status);
	}

	ret = regulator_bulk_enable_sync(ARRAY_SIZE(pdata->supplies), pdata->supplies);
	if (ret) {
		pr_err("enable regulator failed, ret: %d\n", ret);
		devm_kfree(&pdev->dev, pdata);
		return ret;
	}

	if (pdata->post_power_delay_ms)
		mdelay(pdata->post_power_delay_ms);

	if (gpio_is_valid(pdata->reset_gpio)) {
		gpio_set_value(pdata->reset_gpio, pdata->reset_gpio_status);
	}

	if (gpio_is_valid(pdata->shut_gpio)) {
		gpio_request(pdata->shut_gpio, "touchpad_shut");
		gpio_direction_output(pdata->shut_gpio, 0);
	}

	pdata->client = NULL;
	g_touchpad_data = pdata;

	ret = bus_register_notifier(&i2c_bus_type, &touchpad_i2cdev_notifier);
	if (ret)
		pr_err("failed to register bus notifier\n");
	
	pm_notifier(touchpad_pm_notify, TOUCHPAD_SR_NOTIFIER_PRIORITY);

	return 0;
}

static int touchpad_remove(struct platform_device *pdev)
{
	int ret;
	struct touchpad_data *pdata = platform_get_drvdata(pdev);

	if (pdata == NULL)
		return 0;

	if (gpio_is_valid(pdata->shut_gpio)) {
		gpio_free(pdata->shut_gpio);
	}

	if (gpio_is_valid(pdata->reset_gpio)) {
		gpio_set_value(pdata->reset_gpio, !pdata->reset_gpio_status);
		gpio_free(pdata->reset_gpio);
	}

	if (pdata->post_power_delay_ms)
		mdelay(pdata->post_power_delay_ms);

	ret = regulator_bulk_disable(ARRAY_SIZE(pdata->supplies), pdata->supplies);
	if (ret)
		pr_err("disable regulator failed when remove, ret: %d\n", ret);

	return ret;
}

#ifdef CONFIG_PM_SLEEP
static int touchpad_suspend(struct device *dev)
{
	int ret;
	struct platform_device *pdev = to_platform_device(dev);
	struct touchpad_data *pdata = platform_get_drvdata(pdev);

	if (!pdata || !pdata->client)
		return 0;

	if (device_may_wakeup(&pdata->client->dev)) {
		enable_irq(pdata->client->irq);
		return 0;
	}

	if (gpio_is_valid(pdata->reset_gpio))
		gpio_set_value(pdata->reset_gpio, !pdata->reset_gpio_status);

	if (pdata->post_power_delay_ms)
		mdelay(pdata->post_power_delay_ms);

	ret = regulator_bulk_disable(ARRAY_SIZE(pdata->supplies), pdata->supplies);
	if (ret)
		pr_err("disable regulator failed when suspend, ret: %d\n", ret);

	return ret;
}

static int touchpad_resume(struct device *dev)
{
	int ret;
	struct platform_device *pdev = to_platform_device(dev);
	struct touchpad_data *pdata = platform_get_drvdata(pdev);

	if (!pdata || !pdata->client)
		return 0;

	if (device_may_wakeup(&pdata->client->dev)) {
		disable_irq(pdata->client->irq);
		return 0;
	}

	ret = regulator_bulk_enable_sync(ARRAY_SIZE(pdata->supplies), pdata->supplies);
	if (ret) {
		pr_err("enable regulator failed when resume, ret: %d\n", ret);
		return ret;
	}

	if (pdata->post_power_delay_ms)
		mdelay(pdata->post_power_delay_ms);

	if (gpio_is_valid(pdata->reset_gpio))
		gpio_set_value(pdata->reset_gpio, pdata->reset_gpio_status);

	return 0;
}
#endif /* CONFIG_PM_SLEEP */

static struct of_device_id touchpad_match_table[] = {
	{ .compatible = "huawei,touchpad", },
	{},
};

static const struct dev_pm_ops touchpad_pm = {
	SET_SYSTEM_SLEEP_PM_OPS(touchpad_suspend, touchpad_resume)
};

static struct platform_driver touchpad_driver = {
	.probe        = touchpad_probe,
	.remove       = touchpad_remove,
	.driver       = {
		.name           = "huawei,touchpad",
		.owner          = THIS_MODULE,
		.pm				= &touchpad_pm,
		.of_match_table = of_match_ptr(touchpad_match_table),
	},
};

int __init touchpad_init(void)
{
	return platform_driver_register(&touchpad_driver);
}

void __exit touchpad_exit(void)
{
	platform_driver_unregister(&touchpad_driver);
}

rootfs_initcall(touchpad_init);
module_exit(touchpad_exit);

MODULE_AUTHOR("Huawei Technologies Co., Ltd");
MODULE_DESCRIPTION("touchpad module driver");
MODULE_LICENSE("GPL");
