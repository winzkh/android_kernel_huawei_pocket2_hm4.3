/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2024. All rights reserved.
 * Description: mas bkops core framework
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#define pr_fmt(fmt) "[BKOPS]" fmt

#include <linux/bio.h>
#include <linux/blk-mq.h>
#include <linux/blkdev.h>
#include <linux/delay.h>
#include <linux/gfp.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/namei.h>
#include <linux/proc_fs.h>
#include <linux/reboot.h>
#include <linux/statfs.h>
#include <linux/suspend.h>
#ifdef CONFIG_MAS_UNISTORE_PRESERVE
#include <trace/iotrace.h>
#include "mas_blk.h"
#endif
#include "blk.h"
#include "mas_enhanced_gc_core.h"

static char user_enhanced_gc = 0;
static u32 user_enhance_gc_targetsize = 0;
static DEFINE_MUTEX(enhanced_gc_lock);
static struct enhanced_ops *g_enhanced_bkops = NULL;

#define USER_ENHANCED_GC_START 1
#define USER_ENHANCED_GC_STOP 0
#define USER_BUF_MAX_LEN 12

static int mas_enhanced_gc_proc_show(struct seq_file *m, void *v)
{
    seq_printf(m, "user_enhanced_gc:%d\n", user_enhanced_gc);
	seq_printf(m, "user_enhance_gc_targetsize:0x%xMB\n", user_enhance_gc_targetsize);
	return 0;
}

static int mas_enhanced_gc_proc_open(
	struct inode *p_inode, struct file *p_file)
{
	return single_open((struct file *)p_file,
		mas_enhanced_gc_proc_show, NULL);
}

static ssize_t mas_enhanced_gc_proc_write(struct file *p_file,
	const char __user *userbuf, size_t count, loff_t *ppos)
{
	const int input_max_len = 11;
	const int input_min_len = 3;
	char buf[USER_BUF_MAX_LEN];
	int cur_idx = 0;
	int ret = 0;

    if (!g_enhanced_bkops) {
		pr_err("%s %d: g_enhanced_bkops is null.\n", __func__, __LINE__);
		return -EINVAL;
	}
	if (count < input_min_len || count > input_max_len || !userbuf) {
		pr_err("%s %d: input error.\n", __func__, __LINE__);
		return -EINVAL;
	}
	if (copy_from_user(buf, userbuf, count)) {
		pr_err("%s %d: input error.\n", __func__, __LINE__);
		return -EFAULT;
	}
	if (buf[cur_idx] != '0' && buf[cur_idx] != '1') {
		pr_err("%s %d: input error.\n", __func__, __LINE__);
		return -EINVAL;
	}
	user_enhanced_gc = buf[cur_idx++] == '0' ? 0 : 1;
	if (buf[cur_idx++] != ' ') {
		pr_err("%s %d: input error.\n", __func__, __LINE__);
		return -EINVAL;
	}
	buf[count] = '\0';
	user_enhance_gc_targetsize = (u32)simple_strtoul(&buf[cur_idx], NULL, 16);
	if (user_enhanced_gc == USER_ENHANCED_GC_STOP) {
		mutex_lock(&enhanced_gc_lock);
		ret = g_enhanced_bkops->bkops_enhanced_gc_start_stop(g_enhanced_bkops->bkops_data, ENHANCED_GC_STOP, &user_enhance_gc_targetsize);
		mutex_unlock(&enhanced_gc_lock);
		if (ret) {
			pr_err("%s: bkops_enhanced_gc_start_stop failed, ret = %d!\n", __func__, ret);
		}
	} else if (user_enhanced_gc == USER_ENHANCED_GC_START) {
		mutex_lock(&enhanced_gc_lock);
		ret = g_enhanced_bkops->bkops_enhanced_gc_start_stop(g_enhanced_bkops->bkops_data, ENHANCED_GC_START, &user_enhance_gc_targetsize);
		mutex_unlock(&enhanced_gc_lock);
		if (ret) {
			pr_err("%s: bkops_enhanced_gc_start_stop failed, ret = %d!\n", __func__, ret);
		}
	}
	return (ssize_t)count;
}

static int mas_enhanced_gc_status_proc_show(struct seq_file *m, void *v)
{
	u32 status = 0;
	int ret;
	u32 device_target = 0;
	u32 now_free_cnt = 0;

    struct enhanced_ops *enhance_ops = m->private;

    mutex_lock(&enhanced_gc_lock);
	ret = enhance_ops->bkops_enhanced_gc_status_query(
		enhance_ops->bkops_data, &status, &device_target, &now_free_cnt);
	mutex_unlock(&enhanced_gc_lock);
	if (ret) {
		pr_err("%s: mas_enhanced_gc_query failed, ret = %d!\n", __func__, ret);
		return ret;
	}
 
	seq_printf(m, "status:%u\n", status);
	seq_printf(m, "device_target:0x%xMB\n", device_target);
	seq_printf(m, "now_free_cnt:0x%xMB\n", now_free_cnt);
	return 0;
}

static int mas_enhanced_gc_status_proc_open(
	struct inode *p_inode, struct file *p_file)
{
	return single_open((struct file *)p_file,
		mas_enhanced_gc_status_proc_show, PDE_DATA(p_inode));
}

static const struct proc_ops mas_enhanced_gc_fops = {
	.proc_open = mas_enhanced_gc_proc_open,
	.proc_read = seq_read,
	.proc_write = mas_enhanced_gc_proc_write,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static const struct proc_ops mas_enhanced_gc_status_fops = {
	.proc_open = mas_enhanced_gc_status_proc_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};

static void mas_enhanced_gc_proc_init(const struct enhanced_ops *bkops)
{
	struct proc_dir_entry *dir = NULL;

	dir = proc_mkdir("block", NULL);
	if (!dir) {
		pr_err("%s %d: proc mk error.\n", __func__, __LINE__);
		return;
	}

	proc_create("enhanced_gc", 0440 | 0220, dir, &mas_enhanced_gc_fops);
	proc_create_data(
		"enhanced_status", 0440, dir, &mas_enhanced_gc_status_fops, (void *)bkops);
}

int mas_enhanced_gc_enable(struct enhanced_ops *bkops)
{
	if (g_enhanced_bkops) {
		pr_err("mas_enhanced_gc already init!\n");
		return 0;
	}

	mas_enhanced_gc_proc_init(bkops);
    g_enhanced_bkops = bkops;
	return 0;
}