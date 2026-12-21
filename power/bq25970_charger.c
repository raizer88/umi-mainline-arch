/*
 * BQ2570x battery charging driver
 *
 * Copyright (C) 2017 Texas Instruments *
 * Copyright (C) 2021 XiaoMi, Inc.
 * This package is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.

 * THIS PACKAGE IS PROVIDED ``AS IS'' AND WITHOUT ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED
 * WARRANTIES OF MERCHANTIBILITY AND FITNESS FOR A PARTICULAR PURPOSE.
 */

#define pr_fmt(fmt)	"[bq2597x] %s: " fmt, __func__

#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/power_supply.h>
#include <linux/slab.h>
#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/err.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>
#include <linux/regulator/machine.h>
#include <linux/debugfs.h>
#include <linux/bitops.h>
#include <linux/math64.h>
#include <asm/neon.h>
#include "bq25970_reg.h"
/*#include "bq2597x.h"*/

enum {
	VBUS_ERROR_NONE,
	VBUS_ERROR_LOW,
	VBUS_ERROR_HIGH,
};

enum {
	ADC_IBUS,
	ADC_VBUS,
	ADC_VAC,
	ADC_VOUT,
	ADC_VBAT,
	ADC_IBAT,
	ADC_TBUS,
	ADC_TBAT,
	ADC_TDIE,
	ADC_MAX_NUM,
};

#define BQ25970_ROLE_STDALONE   0
#define BQ25970_ROLE_SLAVE	1
#define BQ25970_ROLE_MASTER	2
#define BQ2597X_CHARGE_RETRY_MS	5000
#define BQ2597X_ONLINE_RETRY_MS	1000
#define BQ2597X_ONLINE_RETRY_MAX_MS	30000

enum {
	BQ25970_STDALONE,
	BQ25970_SLAVE,
	BQ25970_MASTER,
};

enum {
	BQ25968,
	BQ25970,
	SC8551,
};

static int bq2597x_mode_data[] = {
	[BQ25970_STDALONE] = BQ25970_STDALONE,
	[BQ25970_MASTER] = BQ25970_ROLE_MASTER,
	[BQ25970_SLAVE] = BQ25970_ROLE_SLAVE,
};


#define	BAT_OVP_ALARM		BIT(7)
#define BAT_OCP_ALARM		BIT(6)
#define	BUS_OVP_ALARM		BIT(5)
#define	BUS_OCP_ALARM		BIT(4)
#define	BAT_UCP_ALARM		BIT(3)
#define	VBUS_INSERT		BIT(2)
#define VBAT_INSERT		BIT(1)
#define	ADC_DONE		BIT(0)

#define BAT_OVP_FAULT		BIT(7)
#define BAT_OCP_FAULT		BIT(6)
#define BUS_OVP_FAULT		BIT(5)
#define BUS_OCP_FAULT		BIT(4)
#define TBUS_TBAT_ALARM		BIT(3)
#define TS_BAT_FAULT		BIT(2)
#define	TS_BUS_FAULT		BIT(1)
#define	TS_DIE_FAULT		BIT(0)

/*below used for comm with other module*/
#define	BAT_OVP_FAULT_SHIFT			0
#define	BAT_OCP_FAULT_SHIFT			1
#define	BUS_OVP_FAULT_SHIFT			2
#define	BUS_OCP_FAULT_SHIFT			3
#define	BAT_THERM_FAULT_SHIFT			4
#define	BUS_THERM_FAULT_SHIFT			5
#define	DIE_THERM_FAULT_SHIFT			6

#define	BAT_OVP_FAULT_MASK		(1 << BAT_OVP_FAULT_SHIFT)
#define	BAT_OCP_FAULT_MASK		(1 << BAT_OCP_FAULT_SHIFT)
#define	BUS_OVP_FAULT_MASK		(1 << BUS_OVP_FAULT_SHIFT)
#define	BUS_OCP_FAULT_MASK		(1 << BUS_OCP_FAULT_SHIFT)
#define	BAT_THERM_FAULT_MASK		(1 << BAT_THERM_FAULT_SHIFT)
#define	BUS_THERM_FAULT_MASK		(1 << BUS_THERM_FAULT_SHIFT)
#define	DIE_THERM_FAULT_MASK		(1 << DIE_THERM_FAULT_SHIFT)

#define	BAT_OVP_ALARM_SHIFT			0
#define	BAT_OCP_ALARM_SHIFT			1
#define	BUS_OVP_ALARM_SHIFT			2
#define	BUS_OCP_ALARM_SHIFT			3
#define	BAT_THERM_ALARM_SHIFT			4
#define	BUS_THERM_ALARM_SHIFT			5
#define	DIE_THERM_ALARM_SHIFT			6
#define BAT_UCP_ALARM_SHIFT			7

#define	BAT_OVP_ALARM_MASK		(1 << BAT_OVP_ALARM_SHIFT)
#define	BAT_OCP_ALARM_MASK		(1 << BAT_OCP_ALARM_SHIFT)
#define	BUS_OVP_ALARM_MASK		(1 << BUS_OVP_ALARM_SHIFT)
#define	BUS_OCP_ALARM_MASK		(1 << BUS_OCP_ALARM_SHIFT)
#define	BAT_THERM_ALARM_MASK		(1 << BAT_THERM_ALARM_SHIFT)
#define	BUS_THERM_ALARM_MASK		(1 << BUS_THERM_ALARM_SHIFT)
#define	DIE_THERM_ALARM_MASK		(1 << DIE_THERM_ALARM_SHIFT)
#define	BAT_UCP_ALARM_MASK		(1 << BAT_UCP_ALARM_SHIFT)

#define VBAT_REG_STATUS_SHIFT			0
#define IBAT_REG_STATUS_SHIFT			1

#define VBAT_REG_STATUS_MASK		(1 << VBAT_REG_STATUS_SHIFT)
#define IBAT_REG_STATUS_MASK		(1 << IBAT_REG_STATUS_SHIFT)

#define bq_err(fmt, ...)								\
do {											\
	if (bq->mode == BQ25970_ROLE_MASTER)						\
		printk(KERN_ERR "[bq2597x-MASTER]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else if (bq->mode == BQ25970_ROLE_SLAVE)					\
		printk(KERN_ERR "[bq2597x-SLAVE]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else										\
		printk(KERN_ERR "[bq2597x-STANDALONE]:%s:" fmt, __func__, ##__VA_ARGS__);\
} while (0);

#define bq_info(fmt, ...)								\
do {											\
	if (bq->mode == BQ25970_ROLE_MASTER)						\
		printk(KERN_INFO "[bq2597x-MASTER]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else if (bq->mode == BQ25970_ROLE_SLAVE)					\
		printk(KERN_INFO "[bq2597x-SLAVE]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else										\
		printk(KERN_INFO "[bq2597x-STANDALONE]:%s:" fmt, __func__, ##__VA_ARGS__);\
} while (0);

#define bq_dbg(fmt, ...)								\
do {											\
	if (bq->mode == BQ25970_ROLE_MASTER)						\
		printk(KERN_DEBUG "[bq2597x-MASTER]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else if (bq->mode == BQ25970_ROLE_SLAVE)					\
		printk(KERN_DEBUG "[bq2597x-SLAVE]:%s:" fmt, __func__, ##__VA_ARGS__);	\
	else										\
		printk(KERN_DEBUG "[bq2597x-STANDALONE]:%s:" fmt, __func__, ##__VA_ARGS__);\
} while (0);

enum hvdcp3_type {
	HVDCP3_NONE = 0,
	HVDCP3_CLASSA_18W,
	HVDCP3_CLASSB_27W,
	HVDCP3P5_CLASSA_18W,
	HVDCP3P5_CLASSB_27W,
};

#define BUS_OVP_FOR_QC			10500
#define BUS_OVP_ALARM_FOR_QC			9500
#define BUS_OCP_FOR_QC_CLASS_A			3250
#define BUS_OCP_ALARM_FOR_QC_CLASS_A			2000
#define BUS_OCP_FOR_QC_CLASS_B			4000
#define BUS_OCP_ALARM_FOR_QC_CLASS_B			3000
#define BUS_OCP_FOR_QC3P5_CLASS_A			3000
#define BUS_OCP_ALARM_FOR_QC3P5_CLASS_A		2500
#define BUS_OCP_FOR_QC3P5_CLASS_B			3500
#define BUS_OCP_ALARM_FOR_QC3P5_CLASS_B		3200

/*end*/

struct bq2597x_cfg {
	bool bat_ovp_disable;
	bool bat_ocp_disable;
	bool bat_ovp_alm_disable;
	bool bat_ocp_alm_disable;

	int bat_ovp_th;
	int bat_ovp_alm_th;
	int bat_ocp_th;
	int bat_ocp_alm_th;

	bool bus_ovp_alm_disable;
	bool bus_ocp_disable;
	bool bus_ocp_alm_disable;

	int bus_ovp_th;
	int bus_ovp_alm_th;
	int bus_ocp_th;
	int bus_ocp_alm_th;

	bool bat_ucp_alm_disable;

	int bat_ucp_alm_th;
	int ac_ovp_th;

	bool bat_therm_disable;
	bool bus_therm_disable;
	bool die_therm_disable;

	int bat_therm_th; /*in %*/
	int bus_therm_th; /*in %*/
	int die_therm_th; /*in degC*/

	int sense_r_mohm;
};

struct bq2597x {
	struct device *dev;
	struct i2c_client *client;

	int part_no;
	int revision;

	int chip_vendor;
	int mode;



	struct mutex data_lock;
	struct mutex i2c_rw_lock;
	struct mutex charging_disable_lock;
	struct mutex irq_complete;

	bool irq_waiting;
	bool irq_disabled;
	bool resume_completed;

	bool batt_present;
	bool vbus_present;

	bool usb_present;
	bool charge_enabled;	/* Register bit status */

	/* ADC reading */
	int vbat_volt;
	int vbus_volt;
	int vout_volt;
	int vac_volt;

	int ibat_curr;
	int ibus_curr;

	int bat_temp;
	int bus_temp;
	int die_temp;

	/* alarm/fault status */
	bool bat_ovp_fault;
	bool bat_ocp_fault;
	bool bus_ovp_fault;
	bool bus_ocp_fault;

	bool bat_ovp_alarm;
	bool bat_ocp_alarm;
	bool bus_ovp_alarm;
	bool bus_ocp_alarm;

	bool bat_ucp_alarm;

	bool bat_therm_alarm;
	bool bus_therm_alarm;
	bool die_therm_alarm;

	bool bat_therm_fault;
	bool bus_therm_fault;
	bool die_therm_fault;

	bool therm_shutdown_flag;
	bool therm_shutdown_stat;

	bool vbat_reg;
	bool ibat_reg;

	int  prev_alarm;
	int  prev_fault;

	int chg_ma;
	int chg_mv;

	int charge_state;

	struct bq2597x_cfg *cfg;

	struct bq2597x_platform_data *platform_data;

	struct delayed_work monitor_work;

	struct dentry *debug_root;

	struct power_supply_desc psy_desc;
	struct power_supply_config psy_cfg;
	struct power_supply *fc2_psy;
	struct power_supply *typec_psy;

    struct notifier_block nb;
	struct delayed_work status_changed_work;
	unsigned int online_retry_delay_ms;
};

static int bq2597x_set_acovp_th(struct bq2597x *bq, int threshold);
static int bq2597x_set_busovp_th(struct bq2597x *bq, int threshold);

/************************************************************************/
static int __bq2597x_read_byte(struct bq2597x *bq, u8 reg, u8 *data)
{
	s32 ret;

	ret = i2c_smbus_read_byte_data(bq->client, reg);
	if (ret < 0) {
		bq_err("i2c read fail: can't read from reg 0x%02X\n", reg);
		return ret;
	}

	*data = (u8) ret;

	return 0;
}

static int __bq2597x_write_byte(struct bq2597x *bq, int reg, u8 val)
{
	s32 ret;

	ret = i2c_smbus_write_byte_data(bq->client, reg, val);
	if (ret < 0) {
		bq_err("i2c write fail: can't write 0x%02X to reg 0x%02X: %d\n",
		       val, reg, ret);
		return ret;
	}
	return 0;
}

static int bq2597x_read_byte(struct bq2597x *bq, u8 reg, u8 *data)
{
	int ret;

	mutex_lock(&bq->i2c_rw_lock);
	ret = __bq2597x_read_byte(bq, reg, data);
	mutex_unlock(&bq->i2c_rw_lock);

	return ret;
}

static int bq2597x_write_byte(struct bq2597x *bq, u8 reg, u8 data)
{
	int ret;

	mutex_lock(&bq->i2c_rw_lock);
	ret = __bq2597x_write_byte(bq, reg, data);
	mutex_unlock(&bq->i2c_rw_lock);

	return ret;
}

static int bq2597x_update_bits(struct bq2597x *bq, u8 reg,
				    u8 mask, u8 data)
{
	int ret;
	u8 tmp;

	mutex_lock(&bq->i2c_rw_lock);
	ret = __bq2597x_read_byte(bq, reg, &tmp);
	if (ret) {
		bq_err("Failed: reg=%02X, ret=%d\n", reg, ret);
		goto out;
	}

	tmp &= ~mask;
	tmp |= data & mask;

	ret = __bq2597x_write_byte(bq, reg, tmp);
	if (ret)
		bq_err("Failed: reg=%02X, ret=%d\n", reg, ret);

out:
	mutex_unlock(&bq->i2c_rw_lock);
	return ret;
}

static int bq2597x_enable_charge(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_CHG_ENABLE;
	else
		val = BQ2597X_CHG_DISABLE;

	val <<= BQ2597X_CHG_EN_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_0C,
				BQ2597X_CHG_EN_MASK, val);

	return ret;
}

static int bq2597x_check_charge_enabled(struct bq2597x *bq, bool *enabled)
{
	int ret;
	u8 val;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0C, &val);
	if (!ret)
		*enabled = !!(val & BQ2597X_CHG_EN_MASK);
	return ret;
}

static void bq2597x_update_charge_enable(struct bq2597x *bq, bool enable)
{
	bool enabled = false;
	int ret, check_ret;

	ret = bq2597x_enable_charge(bq, enable);
	if (ret)
		bq_err("failed to %s charge: %d\n",
		       enable ? "enable" : "disable", ret);

	check_ret = bq2597x_check_charge_enabled(bq, &enabled);
	if (check_ret) {
		bq_err("failed to read charge enable state: %d\n", check_ret);
		if (!ret)
			ret = check_ret;
	} else {
		mutex_lock(&bq->charging_disable_lock);
		bq->charge_enabled = enabled;
		mutex_unlock(&bq->charging_disable_lock);
	}

	if (ret)
		schedule_delayed_work(&bq->status_changed_work,
				      msecs_to_jiffies(BQ2597X_CHARGE_RETRY_MS));
}

static int bq2597x_enable_wdt(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_WATCHDOG_ENABLE;
	else
		val = BQ2597X_WATCHDOG_DISABLE;

	val <<= BQ2597X_WATCHDOG_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_0B,
				BQ2597X_WATCHDOG_DIS_MASK, val);
	return ret;
}

static int bq2597x_enable_batovp(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BAT_OVP_ENABLE;
	else
		val = BQ2597X_BAT_OVP_DISABLE;

	val <<= BQ2597X_BAT_OVP_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_00,
				BQ2597X_BAT_OVP_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_batovp_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BAT_OVP_BASE)
		threshold = BQ2597X_BAT_OVP_BASE;
	if (threshold > BQ2597X_BAT_OVP_BASE +
	    BQ2597X_BAT_OVP_MASK * BQ2597X_BAT_OVP_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BAT_OVP_BASE) / BQ2597X_BAT_OVP_LSB;

	val <<= BQ2597X_BAT_OVP_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_00,
				BQ2597X_BAT_OVP_MASK, val);
	return ret;
}

static int bq2597x_enable_batovp_alarm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BAT_OVP_ALM_ENABLE;
	else
		val = BQ2597X_BAT_OVP_ALM_DISABLE;

	val <<= BQ2597X_BAT_OVP_ALM_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_01,
				BQ2597X_BAT_OVP_ALM_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_batovp_alarm_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BAT_OVP_ALM_BASE)
		threshold = BQ2597X_BAT_OVP_ALM_BASE;
	if (threshold > BQ2597X_BAT_OVP_ALM_BASE +
	    BQ2597X_BAT_OVP_ALM_MASK * BQ2597X_BAT_OVP_ALM_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BAT_OVP_ALM_BASE) / BQ2597X_BAT_OVP_ALM_LSB;

	val <<= BQ2597X_BAT_OVP_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_01,
				BQ2597X_BAT_OVP_ALM_MASK, val);
	return ret;
}

static int bq2597x_enable_batocp(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BAT_OCP_ENABLE;
	else
		val = BQ2597X_BAT_OCP_DISABLE;

	val <<= BQ2597X_BAT_OCP_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_02,
				BQ2597X_BAT_OCP_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_batocp_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BAT_OCP_BASE)
		threshold = BQ2597X_BAT_OCP_BASE;
	if (threshold > BQ2597X_BAT_OCP_BASE +
	    BQ2597X_BAT_OCP_MASK * BQ2597X_BAT_OCP_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BAT_OCP_BASE) / BQ2597X_BAT_OCP_LSB;

	val <<= BQ2597X_BAT_OCP_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_02,
				BQ2597X_BAT_OCP_MASK, val);
	return ret;
}

static int bq2597x_enable_batocp_alarm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BAT_OCP_ALM_ENABLE;
	else
		val = BQ2597X_BAT_OCP_ALM_DISABLE;

	val <<= BQ2597X_BAT_OCP_ALM_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_03,
				BQ2597X_BAT_OCP_ALM_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_batocp_alarm_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BAT_OCP_ALM_BASE)
		threshold = BQ2597X_BAT_OCP_ALM_BASE;
	if (threshold > BQ2597X_BAT_OCP_ALM_BASE +
	    BQ2597X_BAT_OCP_ALM_MASK * BQ2597X_BAT_OCP_ALM_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BAT_OCP_ALM_BASE) / BQ2597X_BAT_OCP_ALM_LSB;

	val <<= BQ2597X_BAT_OCP_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_03,
				BQ2597X_BAT_OCP_ALM_MASK, val);
	return ret;
}


static int bq2597x_set_busovp_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BUS_OVP_BASE)
		threshold = BQ2597X_BUS_OVP_BASE;
	if (threshold > BQ2597X_BUS_OVP_BASE +
	    BQ2597X_BUS_OVP_MASK * BQ2597X_BUS_OVP_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BUS_OVP_BASE) / BQ2597X_BUS_OVP_LSB;

	val <<= BQ2597X_BUS_OVP_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_06,
				BQ2597X_BUS_OVP_MASK, val);
	return ret;
}

static int bq2597x_enable_busovp_alarm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BUS_OVP_ALM_ENABLE;
	else
		val = BQ2597X_BUS_OVP_ALM_DISABLE;

	val <<= BQ2597X_BUS_OVP_ALM_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_07,
				BQ2597X_BUS_OVP_ALM_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_busovp_alarm_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BUS_OVP_ALM_BASE)
		threshold = BQ2597X_BUS_OVP_ALM_BASE;
	if (threshold > BQ2597X_BUS_OVP_ALM_BASE +
	    BQ2597X_BUS_OVP_ALM_MASK * BQ2597X_BUS_OVP_ALM_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BUS_OVP_ALM_BASE) / BQ2597X_BUS_OVP_ALM_LSB;

	val <<= BQ2597X_BUS_OVP_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_07,
				BQ2597X_BUS_OVP_ALM_MASK, val);
	return ret;
}

static int bq2597x_enable_busocp(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BUS_OCP_ENABLE;
	else
		val = BQ2597X_BUS_OCP_DISABLE;

	val <<= BQ2597X_BUS_OCP_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_08,
				BQ2597X_BUS_OCP_DIS_MASK, val);
	return ret;
}


static int bq2597x_set_busocp_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BUS_OCP_BASE)
		threshold = BQ2597X_BUS_OCP_BASE;
	if (threshold > BQ2597X_BUS_OCP_BASE +
	    BQ2597X_BUS_OCP_MASK * BQ2597X_BUS_OCP_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BUS_OCP_BASE) / BQ2597X_BUS_OCP_LSB;

	val <<= BQ2597X_BUS_OCP_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_08,
				BQ2597X_BUS_OCP_MASK, val);
	return ret;
}

static int bq2597x_enable_busocp_alarm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BUS_OCP_ALM_ENABLE;
	else
		val = BQ2597X_BUS_OCP_ALM_DISABLE;

	val <<= BQ2597X_BUS_OCP_ALM_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_09,
				BQ2597X_BUS_OCP_ALM_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_busocp_alarm_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BUS_OCP_ALM_BASE)
		threshold = BQ2597X_BUS_OCP_ALM_BASE;
	if (threshold > BQ2597X_BUS_OCP_ALM_BASE +
	    BQ2597X_BUS_OCP_ALM_MASK * BQ2597X_BUS_OCP_ALM_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BUS_OCP_ALM_BASE) / BQ2597X_BUS_OCP_ALM_LSB;

	val <<= BQ2597X_BUS_OCP_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_09,
				BQ2597X_BUS_OCP_ALM_MASK, val);
	return ret;
}

static int bq2597x_enable_batucp_alarm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_BAT_UCP_ALM_ENABLE;
	else
		val = BQ2597X_BAT_UCP_ALM_DISABLE;

	val <<= BQ2597X_BAT_UCP_ALM_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_04,
				BQ2597X_BAT_UCP_ALM_DIS_MASK, val);
	return ret;
}

static int bq2597x_set_batucp_alarm_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_BAT_UCP_ALM_BASE)
		threshold = BQ2597X_BAT_UCP_ALM_BASE;
	if (threshold > BQ2597X_BAT_UCP_ALM_BASE +
	    BQ2597X_BAT_UCP_ALM_MASK * BQ2597X_BAT_UCP_ALM_LSB)
		return -EINVAL;

	val = (threshold - BQ2597X_BAT_UCP_ALM_BASE) / BQ2597X_BAT_UCP_ALM_LSB;

	val <<= BQ2597X_BAT_UCP_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_04,
				BQ2597X_BAT_UCP_ALM_MASK, val);
	return ret;
}

static int bq2597x_set_acovp_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_AC_OVP_BASE)
		threshold = BQ2597X_AC_OVP_BASE;
	if (threshold > BQ2597X_AC_OVP_BASE +
	    BQ2597X_AC_OVP_MASK * BQ2597X_AC_OVP_LSB &&
	    threshold != BQ2597X_AC_OVP_6P5V)
		return -EINVAL;

	if (threshold == BQ2597X_AC_OVP_6P5V)
		val = 0x07;
	else
		val = (threshold - BQ2597X_AC_OVP_BASE) /  BQ2597X_AC_OVP_LSB;

	val <<= BQ2597X_AC_OVP_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_05,
				BQ2597X_AC_OVP_MASK, val);

	return ret;

}

static int bq2597x_set_vdrop_th(struct bq2597x *bq, int threshold)
{
	int ret;
	u8 val;

	if (threshold == 300)
		val = BQ2597X_VDROP_THRESHOLD_300MV;
	else if (threshold == 400)
		val = BQ2597X_VDROP_THRESHOLD_400MV;
	else
		return -EINVAL;

	val <<= BQ2597X_VDROP_THRESHOLD_SET_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_05,
				BQ2597X_VDROP_THRESHOLD_SET_MASK,
				val);

	return ret;
}

static int bq2597x_set_vdrop_deglitch(struct bq2597x *bq, int us)
{
	int ret;
	u8 val;

	if (us == 8)
		val = BQ2597X_VDROP_DEGLITCH_8US;
	else
		val = BQ2597X_VDROP_DEGLITCH_5MS;

	val <<= BQ2597X_VDROP_DEGLITCH_SET_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_05,
				BQ2597X_VDROP_DEGLITCH_SET_MASK,
				val);
	return ret;
}

static int bq2597x_enable_bat_therm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_TSBAT_ENABLE;
	else
		val = BQ2597X_TSBAT_DISABLE;

	val <<= BQ2597X_TSBAT_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_0C,
				BQ2597X_TSBAT_DIS_MASK, val);
	return ret;
}

/*
 * the input threshold is the raw value that would write to register directly.
 */
static int bq2597x_set_bat_therm_th(struct bq2597x *bq, u8 threshold)
{
	int ret;

	ret = bq2597x_write_byte(bq, BQ2597X_REG_29, threshold);
	return ret;
}

static int bq2597x_enable_bus_therm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_TSBUS_ENABLE;
	else
		val = BQ2597X_TSBUS_DISABLE;

	val <<= BQ2597X_TSBUS_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_0C,
				BQ2597X_TSBUS_DIS_MASK, val);
	return ret;
}

/*
 * the input threshold is the raw value that would write to register directly.
 */
static int bq2597x_set_bus_therm_th(struct bq2597x *bq, u8 threshold)
{
	int ret;

	ret = bq2597x_write_byte(bq, BQ2597X_REG_28, threshold);
	return ret;
}


static int bq2597x_enable_die_therm(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_TDIE_ENABLE;
	else
		val = BQ2597X_TDIE_DISABLE;

	val <<= BQ2597X_TDIE_DIS_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_0C,
				BQ2597X_TDIE_DIS_MASK, val);
	return ret;
}

/*
 * please be noted that the unit here is degC
 */
static int bq2597x_set_die_therm_th(struct bq2597x *bq, u8 threshold)
{
	int ret;
	u8 val;

	if (threshold < BQ2597X_TDIE_ALM_BASE ||
	    threshold > BQ2597X_TDIE_ALM_BASE +
	    BQ2597X_TDIE_ALM_MASK / BQ2597X_TDIE_ALM_LSB)
		return -EINVAL;

	/*BE careful, LSB is here is 1/LSB, so we use multiply here*/
	val = (threshold - BQ2597X_TDIE_ALM_BASE) * BQ2597X_TDIE_ALM_LSB;
	val <<= BQ2597X_TDIE_ALM_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2A,
				BQ2597X_TDIE_ALM_MASK, val);
	return ret;
}

static int bq2597x_enable_adc(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_ADC_ENABLE;
	else
		val = BQ2597X_ADC_DISABLE;

	val <<= BQ2597X_ADC_EN_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_14,
				BQ2597X_ADC_EN_MASK, val);
	return ret;
}

static int bq2597x_set_adc_average(struct bq2597x *bq, bool avg)
{
	int ret;
	u8 val;

	if (avg)
		val = BQ2597X_ADC_AVG_ENABLE;
	else
		val = BQ2597X_ADC_AVG_DISABLE;

	val <<= BQ2597X_ADC_AVG_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_14,
				BQ2597X_ADC_AVG_MASK, val);
	return ret;
}

static int bq2597x_set_adc_scanrate(struct bq2597x *bq, bool oneshot)
{
	int ret;
	u8 val;

	if (oneshot)
		val = BQ2597X_ADC_RATE_ONESHOT;
	else
		val = BQ2597X_ADC_RATE_CONTINOUS;

	val <<= BQ2597X_ADC_RATE_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_14,
				BQ2597X_ADC_RATE_MASK, val);
	return ret;
}

static int bq2597x_set_adc_bits(struct bq2597x *bq, int bits)
{
	int ret;
	u8 val;

	if (bits > 15)
		bits = 15;
	if (bits < 12)
		bits = 12;
	val = 15 - bits;

	val <<= BQ2597X_ADC_SAMPLE_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_14,
				BQ2597X_ADC_SAMPLE_MASK, val);
	return ret;
}

#define ADC_REG_BASE 0x16
static int bq2597x_set_adc_scan(struct bq2597x *bq, int channel, bool enable)
{
	int ret;
	u8 reg;
	u8 mask;
	u8 shift;
	u8 val;

	if (channel >= ADC_MAX_NUM)
		return -EINVAL;

	if (channel == ADC_IBUS) {
		reg = BQ2597X_REG_14;
		shift = BQ2597X_IBUS_ADC_DIS_SHIFT;
		mask = BQ2597X_IBUS_ADC_DIS_MASK;
	} else {
		reg = BQ2597X_REG_15;
		shift = 8 - channel;
		mask = 1 << shift;
	}

	if (enable)
		val = 0 << shift;
	else
		val = 1 << shift;

	ret = bq2597x_update_bits(bq, reg, mask, val);

	return ret;
}

static int sc8551_init_adc(struct bq2597x *bq)
{
	int ret;
	/* improve adc accuracy */
	ret = bq2597x_write_byte(bq, SC8551_REG_34, 0x01);
	return ret;
}

static int bq2597x_set_alarm_int_mask(struct bq2597x *bq, u8 mask)
{
	int ret;
	u8 val;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0F, &val);
	if (ret)
		return ret;

	val |= mask;

	ret = bq2597x_write_byte(bq, BQ2597X_REG_0F, val);

	return ret;
}

static int bq2597x_set_fault_int_mask(struct bq2597x *bq, u8 mask)
{
	int ret;
	u8 val;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_12, &val);
	if (ret)
		return ret;

	val |= mask;

	ret = bq2597x_write_byte(bq, BQ2597X_REG_12, val);

	return ret;
}

static int bq2597x_set_sense_resistor(struct bq2597x *bq, int r_mohm)
{
	int ret;
	u8 val;

	if (r_mohm == 2)
		val = BQ2597X_SET_IBAT_SNS_RES_2MHM;
	else if (r_mohm == 5)
		val = BQ2597X_SET_IBAT_SNS_RES_5MHM;
	else
		return -EINVAL;

	val <<= BQ2597X_SET_IBAT_SNS_RES_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2B,
				BQ2597X_SET_IBAT_SNS_RES_MASK,
				val);
	return ret;
}

static int bq2597x_set_ibus_ucp_thr(struct bq2597x *bq, int ibus_ucp_thr)
{
	int ret;
	u8 val;

	if (ibus_ucp_thr == 300)
		val = BQ2597X_IBUS_UCP_RISE_300MA;
	else if (ibus_ucp_thr == 500)
		val = BQ2597X_IBUS_UCP_RISE_500MA;
	else
		return -EINVAL;

	val <<= BQ2597X_IBUS_UCP_RISE_TH_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2B,
				BQ2597X_IBUS_UCP_RISE_TH_MASK,
				val);
	return ret;
}

static int bq2597x_enable_regulation(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_EN_REGULATION_ENABLE;
	else
		val = BQ2597X_EN_REGULATION_DISABLE;

	val <<= BQ2597X_EN_REGULATION_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2B,
				BQ2597X_EN_REGULATION_MASK,
				val);

	return ret;

}

static int bq2597x_enable_ucp(struct bq2597x *bq, bool enable)
{
	int ret;
	u8 val;

	if (enable)
		val = BQ2597X_IBUS_LOW_DG_5MS;
	else
		val = BQ2597X_IBUS_LOW_DG_10US;

	val <<= BQ2597X_IBUS_LOW_DG_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2E,
				BQ2597X_IBUS_LOW_DG_MASK,
				val);

	return ret;

}

static int bq2597x_set_ss_timeout(struct bq2597x *bq, int timeout)
{
	int ret;
	u8 val;

	switch (timeout) {
	case 0:
		val = BQ2597X_SS_TIMEOUT_DISABLE;
		break;
	case 12:
		val = BQ2597X_SS_TIMEOUT_12P5MS;
		break;
	case 25:
		val = BQ2597X_SS_TIMEOUT_25MS;
		break;
	case 50:
		val = BQ2597X_SS_TIMEOUT_50MS;
		break;
	case 100:
		val = BQ2597X_SS_TIMEOUT_100MS;
		break;
	case 400:
		val = BQ2597X_SS_TIMEOUT_400MS;
		break;
	case 1500:
		val = BQ2597X_SS_TIMEOUT_1500MS;
		break;
	case 100000:
		val = BQ2597X_SS_TIMEOUT_100000MS;
		break;
	default:
		val = BQ2597X_SS_TIMEOUT_DISABLE;
		break;
	}

	val <<= BQ2597X_SS_TIMEOUT_SET_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2B,
				BQ2597X_SS_TIMEOUT_SET_MASK,
				val);

	return ret;
}

static int bq2597x_set_ibat_reg_th(struct bq2597x *bq, int th_ma)
{
	int ret;
	u8 val;

	if (th_ma == 200)
		val = BQ2597X_IBAT_REG_200MA;
	else if (th_ma == 300)
		val = BQ2597X_IBAT_REG_300MA;
	else if (th_ma == 400)
		val = BQ2597X_IBAT_REG_400MA;
	else if (th_ma == 500)
		val = BQ2597X_IBAT_REG_500MA;
	else
		return -EINVAL;

	val <<= BQ2597X_IBAT_REG_SHIFT;
	ret = bq2597x_update_bits(bq, BQ2597X_REG_2C,
				BQ2597X_IBAT_REG_MASK,
				val);

	return ret;

}

static int bq2597x_set_vbat_reg_th(struct bq2597x *bq, int th_mv)
{
	int ret;
	u8 val;

	if (th_mv == 50)
		val = BQ2597X_VBAT_REG_50MV;
	else if (th_mv == 100)
		val = BQ2597X_VBAT_REG_100MV;
	else if (th_mv == 150)
		val = BQ2597X_VBAT_REG_150MV;
	else
		return -EINVAL;

	val <<= BQ2597X_VBAT_REG_SHIFT;

	ret = bq2597x_update_bits(bq, BQ2597X_REG_2C,
				BQ2597X_VBAT_REG_MASK,
				val);

	return ret;
}

static int bq2597x_get_work_mode(struct bq2597x *bq, int *mode)
{
	int ret;
	u8 val;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0C, &val);

	if (ret) {
		bq_err("Failed to read operation mode register\n");
		return ret;
	}

	val = (val & BQ2597X_MS_MASK) >> BQ2597X_MS_SHIFT;
	if (val == BQ2597X_MS_MASTER)
		*mode = BQ25970_ROLE_MASTER;
	else if (val == BQ2597X_MS_SLAVE)
		*mode = BQ25970_ROLE_SLAVE;
	else
		*mode = BQ25970_ROLE_STDALONE;

	bq_info("work mode:%s\n", *mode == BQ25970_ROLE_STDALONE ? "Standalone" :
			(*mode == BQ25970_ROLE_SLAVE ? "Slave" : "Master"));
	return ret;
}

static int bq2597x_detect_device(struct bq2597x *bq)
{
	int ret;
	u8 data;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_13, &data);
	if (ret == 0) {
		bq->part_no = (data & BQ2597X_DEV_ID_MASK);
		bq->part_no >>= BQ2597X_DEV_ID_SHIFT;

		/*
		 * The comparison below is byte-exact and deliberately unchanged:
		 * which bits of REG_13 carry the part ID is not established
		 * (BQ2597X_DEV_ID_MASK is 0x0F but BQ25970_DEVICE_ID is 0x10, and
		 * 0x51 & 0x0F == 0x01), so masking today would silently change
		 * which chip is detected — see code-review/domande/nuove-8.md.
		 * One info line per probe: the raw byte is the datum that
		 * decision needs, and part_no is already the masked value
		 * (BQ2597X_DEV_ID_SHIFT is 0), so printing it twice adds nothing.
		 */
		dev_info(bq->dev, "ID: raw=0x%02x part=%u\n", data, bq->part_no);
		if (data == SC8551_DEVICE_ID || data == SC8551A_DEVICE_ID)
			bq->chip_vendor = SC8551;
		else if (data == BQ25968_DEV_ID)
			bq->chip_vendor = BQ25968;
		else if (data == BQ25970_DEVICE_ID)
			bq->chip_vendor = BQ25970;
		else {
			pr_err("unknown device id:0x%02x\n", data);
			return -ENODEV;
		}
	}

	return ret;
}

static int bq2597x_parse_dt(struct bq2597x *bq, struct device *dev)
{
	int ret;
	struct device_node *np = dev->of_node;

	bq->cfg = devm_kzalloc(dev, sizeof(struct bq2597x_cfg),
					GFP_KERNEL);

	if (!bq->cfg)
		return -ENOMEM;

	bq->cfg->bat_ovp_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-ovp-disable");
	bq->cfg->bat_ocp_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-ocp-disable");
	bq->cfg->bat_ovp_alm_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-ovp-alarm-disable");
	bq->cfg->bat_ocp_alm_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-ocp-alarm-disable");
	bq->cfg->bus_ocp_disable = of_property_read_bool(np,
			"ti,bq2597x,bus-ocp-disable");
	bq->cfg->bus_ovp_alm_disable = of_property_read_bool(np,
			"ti,bq2597x,bus-ovp-alarm-disable");
	bq->cfg->bus_ocp_alm_disable = of_property_read_bool(np,
			"ti,bq2597x,bus-ocp-alarm-disable");
	bq->cfg->bat_ucp_alm_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-ucp-alarm-disable");
	bq->cfg->bat_therm_disable = of_property_read_bool(np,
			"ti,bq2597x,bat-therm-disable");
	bq->cfg->bus_therm_disable = of_property_read_bool(np,
			"ti,bq2597x,bus-therm-disable");
	bq->cfg->die_therm_disable = of_property_read_bool(np,
			"ti,bq2597x,die-therm-disable");

	ret = of_property_read_u32(np, "ti,bq2597x,bat-ovp-threshold",
			&bq->cfg->bat_ovp_th);
	if (ret) {
		bq_err("failed to read bat-ovp-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bat-ovp-alarm-threshold",
			&bq->cfg->bat_ovp_alm_th);
	if (ret) {
		bq_err("failed to read bat-ovp-alarm-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bat-ocp-threshold",
			&bq->cfg->bat_ocp_th);
	if (ret) {
		/* missing DT property: use an explicit safe default */
		bq->cfg->bat_ocp_th = 8000;
		bq_err("bat-ocp-threshold missing, using %dmA\n",
				bq->cfg->bat_ocp_th);
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bat-ocp-alarm-threshold",
			&bq->cfg->bat_ocp_alm_th);
	if (ret) {
		bq->cfg->bat_ocp_alm_th = 7000;
		bq_err("bat-ocp-alarm-threshold missing, using %dmA\n",
				bq->cfg->bat_ocp_alm_th);
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bus-ovp-threshold",
			&bq->cfg->bus_ovp_th);
	if (ret) {
		bq_err("failed to read bus-ovp-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bus-ovp-alarm-threshold",
			&bq->cfg->bus_ovp_alm_th);
	if (ret) {
		bq_err("failed to read bus-ovp-alarm-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bus-ocp-threshold",
			&bq->cfg->bus_ocp_th);
	if (ret) {
		bq_err("failed to read bus-ocp-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bus-ocp-alarm-threshold",
			&bq->cfg->bus_ocp_alm_th);
	if (ret) {
		bq_err("failed to read bus-ocp-alarm-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bat-ucp-alarm-threshold",
			&bq->cfg->bat_ucp_alm_th);
	if (ret) {
		/* missing DT property: use an explicit safe default */
		bq->cfg->bat_ucp_alm_th = 3000;
		bq_err("bat-ucp-alarm-threshold missing, using %dmA\n",
				bq->cfg->bat_ucp_alm_th);
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bat-therm-threshold",
			&bq->cfg->bat_therm_th);
	if (ret) {
		bq_err("failed to read bat-therm-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,bus-therm-threshold",
			&bq->cfg->bus_therm_th);
	if (ret) {
		bq_err("failed to read bus-therm-threshold\n");
		return ret;
	}
	ret = of_property_read_u32(np, "ti,bq2597x,die-therm-threshold",
			&bq->cfg->die_therm_th);
	if (ret) {
		bq_err("failed to read die-therm-threshold\n");
		return ret;
	}

	ret = of_property_read_u32(np, "ti,bq2597x,ac-ovp-threshold",
			&bq->cfg->ac_ovp_th);
	if (ret) {
		bq_err("failed to read ac-ovp-threshold\n");
		return ret;
	}

	if (bq->chip_vendor == SC8551) {
		ret = of_property_read_u32(np, "sc8551,ac-ovp-threshold",
				&bq->cfg->ac_ovp_th);
		if (ret) {
			bq_err("failed to read sc8551 ac-ovp-threshold\n");
			return ret;
		}
	}

	ret = of_property_read_u32(np, "ti,bq2597x,sense-resistor-mohm",
			&bq->cfg->sense_r_mohm);
	if (ret) {
		/* missing DT property: most boards use a 2mOhm sense resistor */
		bq->cfg->sense_r_mohm = 2;
		bq_err("sense-resistor-mohm missing, using %dmOhm\n",
				bq->cfg->sense_r_mohm);
	}


	return 0;
}

static int bq2597x_track_err(int *first_err, int ret)
{
	if (ret && !*first_err)
		*first_err = ret;

	return ret;
}

static int bq2597x_init_protection(struct bq2597x *bq)
{
	int ret, first_err = 0;

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_batovp(bq, !bq->cfg->bat_ovp_disable));
	bq_info("%s bat ovp %s\n",
		bq->cfg->bat_ovp_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_batocp(bq, !bq->cfg->bat_ocp_disable));
	bq_info("%s bat ocp %s\n",
		bq->cfg->bat_ocp_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_batovp_alarm(bq, !bq->cfg->bat_ovp_alm_disable));
	bq_info("%s bat ovp alarm %s\n",
		bq->cfg->bat_ovp_alm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_batocp_alarm(bq, !bq->cfg->bat_ocp_alm_disable));
	bq_info("%s bat ocp alarm %s\n",
		bq->cfg->bat_ocp_alm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_batucp_alarm(bq, !bq->cfg->bat_ucp_alm_disable));
	bq_info("%s bat ocp alarm %s\n",
		bq->cfg->bat_ucp_alm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_busovp_alarm(bq, !bq->cfg->bus_ovp_alm_disable));
	bq_info("%s bus ovp alarm %s\n",
		bq->cfg->bus_ovp_alm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_busocp(bq, !bq->cfg->bus_ocp_disable));
	bq_info("%s bus ocp %s\n",
		bq->cfg->bus_ocp_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_busocp_alarm(bq, !bq->cfg->bus_ocp_alm_disable));
	bq_info("%s bus ocp alarm %s\n",
		bq->cfg->bus_ocp_alm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_bat_therm(bq, !bq->cfg->bat_therm_disable));
	bq_info("%s bat therm %s\n",
		bq->cfg->bat_therm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_bus_therm(bq, !bq->cfg->bus_therm_disable));
	bq_info("%s bus therm %s\n",
		bq->cfg->bus_therm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_enable_die_therm(bq, !bq->cfg->die_therm_disable));
	bq_info("%s die therm %s\n",
		bq->cfg->die_therm_disable ? "disable" : "enable",
		!ret ? "successfullly" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_batovp_th(bq, bq->cfg->bat_ovp_th));
	bq_info("set bat ovp th %d %s\n", bq->cfg->bat_ovp_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_batovp_alarm_th(bq, bq->cfg->bat_ovp_alm_th));
	bq_info("set bat ovp alarm threshold %d %s\n", bq->cfg->bat_ovp_alm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_batocp_th(bq, bq->cfg->bat_ocp_th));
	bq_info("set bat ocp threshold %d %s\n", bq->cfg->bat_ocp_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_batocp_alarm_th(bq, bq->cfg->bat_ocp_alm_th));
	bq_info("set bat ocp alarm threshold %d %s\n", bq->cfg->bat_ocp_alm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_busovp_th(bq, bq->cfg->bus_ovp_th));
	bq_info("set bus ovp threshold %d %s\n", bq->cfg->bus_ovp_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_busovp_alarm_th(bq, bq->cfg->bus_ovp_alm_th));
	bq_info("set bus ovp alarm threshold %d %s\n", bq->cfg->bus_ovp_alm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_busocp_th(bq, bq->cfg->bus_ocp_th));
	bq_info("set bus ocp threshold %d %s\n", bq->cfg->bus_ocp_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_busocp_alarm_th(bq, bq->cfg->bus_ocp_alm_th));
	bq_info("set bus ocp alarm th %d %s\n", bq->cfg->bus_ocp_alm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_batucp_alarm_th(bq, bq->cfg->bat_ucp_alm_th));
	bq_info("set bat ucp threshold %d %s\n", bq->cfg->bat_ucp_alm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_bat_therm_th(bq, bq->cfg->bat_therm_th));
	bq_info("set die therm threshold %d %s\n", bq->cfg->bat_therm_th,
		!ret ? "successfully" : "failed");
	ret = bq2597x_track_err(&first_err,
			bq2597x_set_bus_therm_th(bq, bq->cfg->bus_therm_th));
	bq_info("set bus therm threshold %d %s\n", bq->cfg->bus_therm_th,
		!ret ? "successfully" : "failed");
	ret = bq2597x_track_err(&first_err,
			bq2597x_set_die_therm_th(bq, bq->cfg->die_therm_th));
	bq_info("set die therm threshold %d %s\n", bq->cfg->die_therm_th,
		!ret ? "successfully" : "failed");

	ret = bq2597x_track_err(&first_err,
			bq2597x_set_acovp_th(bq, bq->cfg->ac_ovp_th));
	bq_info("set ac ovp threshold %d %s\n", bq->cfg->ac_ovp_th,
		!ret ? "successfully" : "failed");

	if (first_err)
		bq_err("protection init failed: %d\n", first_err);

	return first_err;
}

static int bq2597x_init_adc(struct bq2597x *bq)
{
	int first_err = 0;

	bq2597x_track_err(&first_err, bq2597x_set_adc_scanrate(bq, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_bits(bq, 13));
	bq2597x_track_err(&first_err, bq2597x_set_adc_average(bq, true));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_IBUS, true));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_VBUS, true));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_VOUT, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_VBAT, true));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_IBAT, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_TBUS, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_TBAT, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_TDIE, false));
	bq2597x_track_err(&first_err, bq2597x_set_adc_scan(bq, ADC_VAC, true));

	if (bq->chip_vendor == SC8551)
		bq2597x_track_err(&first_err, sc8551_init_adc(bq));

	bq2597x_track_err(&first_err, bq2597x_enable_adc(bq, true));

	if (first_err)
		bq_err("adc init failed: %d\n", first_err);

	return first_err;
}

static int bq2597x_init_int_src(struct bq2597x *bq)
{
	int ret;
	/*TODO:be careful ts bus and ts bat alarm bit mask is in
	 *	fault mask register, so you need call
	 *	bq2597x_set_fault_int_mask for tsbus and tsbat alarm
	 */
	ret = bq2597x_set_alarm_int_mask(bq, ADC_DONE
					| BAT_OCP_ALARM | BAT_UCP_ALARM
					| BAT_OVP_ALARM
					| BUS_OVP_ALARM | BUS_OCP_ALARM
					| VBUS_INSERT | VBAT_INSERT);
	if (ret) {
		bq_err("failed to set alarm mask:%d\n", ret);
		return ret;
	}
//#if 0
	ret = bq2597x_set_fault_int_mask(bq,
			BAT_OVP_FAULT | BAT_OCP_FAULT
			| BUS_OVP_FAULT | BUS_OCP_FAULT
			| TBUS_TBAT_ALARM
			| TS_BUS_FAULT | TS_DIE_FAULT | TS_BAT_FAULT);
	if (ret) {
		bq_err("failed to set fault mask:%d\n", ret);
		return ret;
	}
//#endif
	return ret;
}

static int bq2597x_init_regulation(struct bq2597x *bq)
{
	int first_err = 0;

	bq2597x_track_err(&first_err, bq2597x_set_ibat_reg_th(bq, 200));
	bq2597x_track_err(&first_err, bq2597x_set_vbat_reg_th(bq, 50));

	bq2597x_track_err(&first_err, bq2597x_set_vdrop_deglitch(bq, 5000));
	bq2597x_track_err(&first_err, bq2597x_set_vdrop_th(bq, 400));

	bq2597x_track_err(&first_err, bq2597x_enable_regulation(bq, true));

	if (first_err)
		bq_err("regulation init failed: %d\n", first_err);

	return first_err;
}

static int bq2597x_init_device(struct bq2597x *bq)
{
	int ret, first_err = 0;

	bq2597x_track_err(&first_err, bq2597x_enable_wdt(bq, false));

	bq2597x_track_err(&first_err, bq2597x_set_ss_timeout(bq, 1500));
	bq2597x_track_err(&first_err, bq2597x_set_ibus_ucp_thr(bq, 300));
	bq2597x_track_err(&first_err, bq2597x_enable_ucp(bq, 1));

	ret = bq2597x_set_sense_resistor(bq, bq->cfg->sense_r_mohm);
	if (ret) {
		bq_err("failed to set sense resistor %dmohm: %d\n",
			bq->cfg->sense_r_mohm, ret);
		first_err = ret;
	}

	ret = bq2597x_init_protection(bq);
	if (ret && !first_err)
		first_err = ret;

	ret = bq2597x_init_adc(bq);
	if (ret && !first_err)
		first_err = ret;

	ret = bq2597x_init_int_src(bq);
	if (ret && !first_err)
		first_err = ret;

	if (bq->chip_vendor == BQ25968)
		return first_err;

	ret = bq2597x_init_regulation(bq);
	if (ret && !first_err)
		first_err = ret;

	return first_err;
}

static int bq2597x_set_present(struct bq2597x *bq, bool present)
{
	bool changed;

	mutex_lock(&bq->charging_disable_lock);
	changed = present != bq->usb_present;
	mutex_unlock(&bq->charging_disable_lock);

	if (changed && present) {
		int ret = bq2597x_init_device(bq);

		/* do not swallow it: the caller (set_property) must see it */
		if (ret) {
			bq_err("re-init after plug failed: %d\n", ret);
			return ret;
		}
	}

	if (changed) {
		mutex_lock(&bq->charging_disable_lock);
		bq_info("changed usb_present [%d] -> [%d]\n",
			bq->usb_present, present);
		bq->usb_present = present;
		mutex_unlock(&bq->charging_disable_lock);
	}

	return 0;
}

static ssize_t bq2597x_show_registers(struct device *dev,
				struct device_attribute *attr, char *buf)
{
	struct bq2597x *bq = dev_get_drvdata(dev);
	u8 addr;
	u8 val;
	u8 tmpbuf[300];
	int len;
	int idx = 0;
	int ret;

	idx = snprintf(buf, PAGE_SIZE, "%s:\n", "bq25970");
	for (addr = 0x0; addr <= 0x36; addr++) {
		ret = bq2597x_read_byte(bq, addr, &val);
		if (ret == 0) {
			len = snprintf(tmpbuf, sizeof(tmpbuf),
					"Reg[%.2X] = 0x%.2x\n", addr, val);
			if (len < 0 || len >= (int)sizeof(tmpbuf))
				continue;
			if (idx + len >= PAGE_SIZE)
				break;
			memcpy(&buf[idx], tmpbuf, len);
			idx += len;
		}
	}

	return idx;
}

static ssize_t bq2597x_store_register(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct bq2597x *bq = dev_get_drvdata(dev);
	int ret;
	unsigned int reg;
	unsigned int val;

	ret = sscanf(buf, "%x %x", &reg, &val);
	if (ret != 2 || reg > 0x36 || val > 0xff)
		return -EINVAL;

	ret = bq2597x_write_byte(bq, reg, val);
	if (ret)
		return ret;

	return count;
}

static DEVICE_ATTR(registers, 0660, bq2597x_show_registers, bq2597x_store_register);

static struct attribute *bq2597x_attributes[] = {
	&dev_attr_registers.attr,
	NULL,
};

static const struct attribute_group bq2597x_attr_group = {
	.attrs = bq2597x_attributes,
};

static enum power_supply_property bq2597x_charger_props[] = {
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_MODEL_NAME,
};
static void bq2597x_check_alarm_status(struct bq2597x *bq);
static void bq2597x_check_fault_status(struct bq2597x *bq);

static int bq2597x_charger_get_property(struct power_supply *psy,
				enum power_supply_property psp,
				union power_supply_propval *val)
{
	struct bq2597x *bq = power_supply_get_drvdata(psy);
	bool result;
	int mode;
	int ret;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		ret = bq2597x_check_charge_enabled(bq, &result);
		if (ret < 0)
			return ret;
		val->intval = result ? POWER_SUPPLY_STATUS_CHARGING :
				       POWER_SUPPLY_STATUS_NOT_CHARGING;
		break;
	case POWER_SUPPLY_PROP_PRESENT: {
		/*
		 * usb_present is only refreshed by the IRQ handler and at
		 * probe: one lost interrupt and the cached value lies.
		 * Re-read the hardware VBUS_INSERT bit on request - a single
		 * I2C read, no polling - and refresh the cache with it.
		 *
		 * Context: get_property runs in process context (the sysfs read
		 * path, or a consumer calling power_supply_get_property()), and
		 * in-tree supplies already do single i2c/regmap reads here, so
		 * this read may sleep.  It is kept synchronous on purpose: a
		 * cached value is exactly what this case exists to stop
		 * trusting, so a deferred refresh would reintroduce the bug.
		 *
		 * In standalone mode a transition is handed to the existing
		 * status work, which enables/disables the charge path and
		 * notifies the supply change.
		 */
		u8 stat;
		bool present, changed;

		ret = bq2597x_read_byte(bq, BQ2597X_REG_0D, &stat);
		if (ret)
			return ret;

		present = !!(stat & VBUS_INSERT);

		mutex_lock(&bq->charging_disable_lock);
		changed = present != bq->usb_present;
		bq->vbus_present = present;
		bq->usb_present = present;
		val->intval = present;
		mutex_unlock(&bq->charging_disable_lock);

		if (changed && !bq->typec_psy)
			schedule_delayed_work(&bq->status_changed_work, 0);
		break;
	}
	case POWER_SUPPLY_PROP_MODEL_NAME:
		/* read-only property: use a local copy, never mutate bq->mode */
		ret = bq2597x_get_work_mode(bq, &mode);
		if (ret) {
			val->strval = "unknown";
		} else {
			if (mode == BQ25970_ROLE_MASTER)
				val->strval = "bq2597x-master";
			else if (mode == BQ25970_ROLE_SLAVE)
				val->strval = "bq2597x-slave";
			else
				val->strval = "bq2597x-standalone";
		}
		break;
	default:
		return -EINVAL;

	}

	return 0;
}

static int bq2597x_charger_set_property(struct power_supply *psy,
				       enum power_supply_property prop,
				       const union power_supply_propval *val)
{
	struct bq2597x *bq = power_supply_get_drvdata(psy);
	int ret;

	switch (prop) {
	case POWER_SUPPLY_PROP_PRESENT:
		/* set_property -> set_present -> init_device: no hop drops it */
		ret = bq2597x_set_present(bq, !!val->intval);
		if (ret)
			return ret;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

static int bq2597x_charger_is_writeable(struct power_supply *psy,
				       enum power_supply_property prop)
{
	int ret;

	switch (prop) {
	//case POWER_SUPPLY_PROP_CHARGING_ENABLED:
	//case POWER_SUPPLY_PROP_TI_SET_BUS_PROTECTION_FOR_QC3:
	//	ret = 1;
	//	break;
	default:
		ret = 0;
		break;
	}
	return ret;
}

static int bq2597x_psy_register(struct bq2597x *bq)
{
	bq->psy_cfg.drv_data = bq;
	bq->psy_cfg.fwnode = bq->dev->fwnode;

	if (bq->mode == BQ25970_ROLE_MASTER)
		bq->psy_desc.name = "bq2597x-master";
	else if (bq->mode == BQ25970_ROLE_SLAVE)
		bq->psy_desc.name = "bq2597x-slave";
	else
		bq->psy_desc.name = "bq2597x-standalone";

	bq->psy_desc.type = POWER_SUPPLY_TYPE_USB;
	bq->psy_desc.usb_types = BIT(POWER_SUPPLY_USB_TYPE_UNKNOWN) |
		     BIT(POWER_SUPPLY_USB_TYPE_SDP)     |
		     BIT(POWER_SUPPLY_USB_TYPE_DCP)     |
		     BIT(POWER_SUPPLY_USB_TYPE_CDP)     |
		     BIT(POWER_SUPPLY_USB_TYPE_ACA)     |
		     BIT(POWER_SUPPLY_USB_TYPE_C)       |
		     BIT(POWER_SUPPLY_USB_TYPE_PD)      |
		     BIT(POWER_SUPPLY_USB_TYPE_PD_DRP)  |
		     BIT(POWER_SUPPLY_USB_TYPE_PD_PPS)  |
		     BIT(POWER_SUPPLY_USB_TYPE_APPLE_BRICK_ID),
	bq->psy_desc.properties = bq2597x_charger_props;
	bq->psy_desc.num_properties = ARRAY_SIZE(bq2597x_charger_props);
	bq->psy_desc.get_property = bq2597x_charger_get_property;
	bq->psy_desc.set_property = bq2597x_charger_set_property;
	bq->psy_desc.property_is_writeable = bq2597x_charger_is_writeable;

	bq->fc2_psy = devm_power_supply_register(bq->dev,
			&bq->psy_desc, &bq->psy_cfg);
	if (IS_ERR(bq->fc2_psy)) {
		bq_err("failed to register fc2_psy\n");
		return PTR_ERR(bq->fc2_psy);
	}

	bq_info("%s power supply register successfully\n", bq->psy_desc.name);

	return 0;
}

static void bq2597x_dump_important_regs(struct bq2597x *bq)
{

	int ret;
	u8 val;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0A, &val);
	if (!ret)
		bq_err("dump converter state Reg [%02X] = 0x%02X\n",
				BQ2597X_REG_0A, val);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0D, &val);
	if (!ret)
		bq_err("dump int stat Reg[%02X] = 0x%02X\n",
				BQ2597X_REG_0D, val);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0E, &val);
	if (!ret)
		bq_err("dump int flag Reg[%02X] = 0x%02X\n",
				BQ2597X_REG_0E, val);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_10, &val);
	if (!ret)
		bq_err("dump fault stat Reg[%02X] = 0x%02X\n",
				BQ2597X_REG_10, val);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_11, &val);
	if (!ret)
		bq_err("dump fault flag Reg[%02X] = 0x%02X\n",
				BQ2597X_REG_11, val);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_2D, &val);
	if (!ret)
		bq_err("dump regulation flag Reg[%02X] = 0x%02X\n",
				BQ2597X_REG_2D, val);
}

static void bq2597x_check_alarm_status(struct bq2597x *bq)
{
	int ret;
	u8 flag = 0;
	u8 stat = 0;

	mutex_lock(&bq->data_lock);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_08, &flag);
	if (!ret && (flag & BQ2597X_IBUS_UCP_FALL_FLAG_MASK))
		bq_info("UCP_FLAG =0x%02X\n",
			!!(flag & BQ2597X_IBUS_UCP_FALL_FLAG_MASK));

	ret = bq2597x_read_byte(bq, BQ2597X_REG_2D, &flag);
	if (!ret && (flag & BQ2597X_VDROP_OVP_FLAG_MASK))
		bq_info("VDROP_OVP_FLAG =0x%02X\n",
			!!(flag & BQ2597X_VDROP_OVP_FLAG_MASK));

	/*read to clear alarm flag*/
	ret = bq2597x_read_byte(bq, BQ2597X_REG_0E, &flag);
	if (!ret && flag)
		bq_info("INT_FLAG =0x%02X\n", flag);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0D, &stat);
	if (!ret && stat != bq->prev_alarm) {
		bq_info("INT_STAT = 0X%02x\n", stat);
		bq->prev_alarm = stat;
		bq->bat_ovp_alarm = !!(stat & BAT_OVP_ALARM);
		bq->bat_ocp_alarm = !!(stat & BAT_OCP_ALARM);
		bq->bus_ovp_alarm = !!(stat & BUS_OVP_ALARM);
		bq->bus_ocp_alarm = !!(stat & BUS_OCP_ALARM);
		bq->batt_present  = !!(stat & VBAT_INSERT);
		bq->vbus_present  = !!(stat & VBUS_INSERT);
		bq->bat_ucp_alarm = !!(stat & BAT_UCP_ALARM);
	}


	ret = bq2597x_read_byte(bq, BQ2597X_REG_08, &stat);
	if (!ret && (stat & 0x50))
		bq_err("Reg[08]BUS_UCPOVP = 0x%02X\n", stat);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0A, &stat);
	if (!ret && (stat & 0x02))
		bq_err("Reg[0A]CONV_OCP = 0x%02X\n", stat);

	mutex_unlock(&bq->data_lock);
}

static void bq2597x_check_fault_status(struct bq2597x *bq)
{
	int ret;
	u8 flag = 0;
	u8 stat = 0;
	bool changed = false;

	mutex_lock(&bq->data_lock);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_10, &stat);
	if (!ret && stat)
		bq_err("FAULT_STAT = 0x%02X\n", stat);

	ret = bq2597x_read_byte(bq, BQ2597X_REG_11, &flag);
	if (!ret && flag)
		bq_err("FAULT_FLAG = 0x%02X\n", flag);

	if (!ret && flag != bq->prev_fault) {
		changed = true;
		bq->prev_fault = flag;
		bq->bat_ovp_fault = !!(flag & BAT_OVP_FAULT);
		bq->bat_ocp_fault = !!(flag & BAT_OCP_FAULT);
		bq->bus_ovp_fault = !!(flag & BUS_OVP_FAULT);
		bq->bus_ocp_fault = !!(flag & BUS_OCP_FAULT);
		bq->bat_therm_fault = !!(flag & TS_BAT_FAULT);
		bq->bus_therm_fault = !!(flag & TS_BUS_FAULT);
		bq->die_therm_fault = !!(flag & TS_DIE_FAULT);

		/* TBUS_TBAT_ALARM is a single combined bus/bat thermal
		 * alarm bit: the hardware provides no per-source
		 * indication, so both fields reflect the combined alarm.
		 */
		bq->bat_therm_alarm = !!(flag & TBUS_TBAT_ALARM);
		bq->bus_therm_alarm = !!(flag & TBUS_TBAT_ALARM);
		bq->die_therm_alarm = !!(flag & TS_DIE_FAULT);
	}

	mutex_unlock(&bq->data_lock);
}

/*
 * interrupt does nothing, just info event chagne, other module could get info
 * through power supply interface
 */
static irqreturn_t bq2597x_charger_interrupt(int irq, void *dev_id)
{
	struct bq2597x *bq = dev_id;

	bq_info("INT OCCURED\n");

	mutex_lock(&bq->irq_complete);
	if (!bq->resume_completed) {
		/*
		 * Suspending: do not service the event now.  Remember that it
		 * is pending (suspend_noirq aborts on it, resume replays it)
		 * and mask the line so it cannot storm.
		 */
		bq->irq_waiting = true;
		dev_dbg(bq->dev, "IRQ triggered before device-resume\n");
		if (!bq->irq_disabled) {
			disable_irq_nosync(irq);
			bq->irq_disabled = true;
		}
		mutex_unlock(&bq->irq_complete);
		return IRQ_HANDLED;
	}
	/* dump some impoartant registers and alarm fault status for debug */
	bq2597x_dump_important_regs(bq);
	bq2597x_check_alarm_status(bq);
	bq2597x_check_fault_status(bq);
	mutex_unlock(&bq->irq_complete);

	/*
	 * Without a Type-C supplier there is no notifier to follow the cable:
	 * track VBUS_INSERT here so standalone charging still reacts to plug
	 * and unplug events.
	 */
	if (!bq->typec_psy) {
		bool present = bq->vbus_present;

		bq2597x_update_charge_enable(bq, present);

		mutex_lock(&bq->charging_disable_lock);
		bq->usb_present = present;
		bq->charge_state = present;
		mutex_unlock(&bq->charging_disable_lock);
	}

	if (bq->fc2_psy)
		power_supply_changed(bq->fc2_psy);

	return IRQ_HANDLED;
}


static void determine_initial_status(struct bq2597x *bq)
{
	if (bq->client->irq)
		bq2597x_charger_interrupt(bq->client->irq, bq);
}

static int show_registers(struct seq_file *m, void *data)
{
	struct bq2597x *bq = m->private;
	u8 addr;
	int ret;
	u8 val;

	for (addr = 0x0; addr <= 0x36; addr++) {
		ret = bq2597x_read_byte(bq, addr, &val);
		if (!ret)
			seq_printf(m, "Reg[%02X] = 0x%02X\n", addr, val);
	}
	return 0;
}


static int reg_debugfs_open(struct inode *inode, struct file *file)
{
	struct bq2597x *bq = inode->i_private;

	return single_open(file, show_registers, bq);
}


static const struct file_operations reg_debugfs_ops = {
	.owner		= THIS_MODULE,
	.open		= reg_debugfs_open,
	.read		= seq_read,
	.llseek		= seq_lseek,
	.release	= single_release,
};

static void create_debugfs_entry(struct bq2597x *bq)
{
	if (bq->mode == BQ25970_ROLE_MASTER)
		bq->debug_root = debugfs_create_dir("bq2597x-master", NULL);
	else if (bq->mode == BQ25970_ROLE_SLAVE)
		bq->debug_root = debugfs_create_dir("bq2597x-slave", NULL);
	else
		bq->debug_root = debugfs_create_dir("bq2597x-standalone", NULL);

	if (!bq->debug_root)
		bq_err("Failed to create debug dir\n");

	if (bq->debug_root) {
		debugfs_create_file("registers",
					S_IFREG | S_IRUGO,
					bq->debug_root, bq, &reg_debugfs_ops);
	}
}

static struct of_device_id bq2597x_charger_match_table[] = {
	{
		.compatible = "ti,bq2597x-standalone",
		.data = &bq2597x_mode_data[BQ25970_STDALONE],
	},
	{
		.compatible = "ti,bq2597x-master",
		.data = &bq2597x_mode_data[BQ25970_MASTER],
	},

	{
		.compatible = "ti,bq2597x-slave",
		.data = &bq2597x_mode_data[BQ25970_SLAVE],
	},
	{},
};
MODULE_DEVICE_TABLE(of, bq2597x_charger_match_table);

static int bq2597x_read_typec_online(struct bq2597x *bq)
{
	union power_supply_propval propval;
	unsigned int delay;
	int ret;

	ret = power_supply_get_property(bq->typec_psy,
			POWER_SUPPLY_PROP_ONLINE, &propval);
	if (ret) {
		/*
		 * Do not lose the charge retry on a transient ONLINE error:
		 * keep the last valid state and re-arm status_changed_work.
		 * The delay doubles up to a cap so a permanent error cannot
		 * busy-loop the work; the notifier still cancels the work on
		 * a valid unplug read.
		 */
		mutex_lock(&bq->charging_disable_lock);
		delay = bq->online_retry_delay_ms ?
			bq->online_retry_delay_ms * 2 : BQ2597X_ONLINE_RETRY_MS;
		if (delay > BQ2597X_ONLINE_RETRY_MAX_MS)
			delay = BQ2597X_ONLINE_RETRY_MAX_MS;
		bq->online_retry_delay_ms = delay;
		mutex_unlock(&bq->charging_disable_lock);

		bq_err("Failed to get ONLINE property: %d, retry in %u ms\n",
		       ret, delay);
		mod_delayed_work(system_wq, &bq->status_changed_work,
				 msecs_to_jiffies(delay));
		return ret;
	}

	mutex_lock(&bq->charging_disable_lock);
	bq->online_retry_delay_ms = 0;
	bq->charge_state = propval.intval;
	bq->usb_present = !!propval.intval;
	mutex_unlock(&bq->charging_disable_lock);

	power_supply_changed(bq->fc2_psy);

	return 0;
}

static void bq2597x_standalone_reconcile(struct bq2597x *bq)
{
	bool present;
	u8 stat;
	int ret;

	ret = bq2597x_read_byte(bq, BQ2597X_REG_0D, &stat);
	if (ret)
		return;

	present = !!(stat & VBUS_INSERT);

	mutex_lock(&bq->charging_disable_lock);
	bq->vbus_present = present;
	bq->usb_present = present;
	bq->charge_state = present;
	mutex_unlock(&bq->charging_disable_lock);

	bq2597x_update_charge_enable(bq, present);

	power_supply_changed(bq->fc2_psy);
}

static void bq2597x_status_changed_worker(struct work_struct *work)
{
	struct bq2597x *bq = container_of(work, struct bq2597x,
					  status_changed_work.work);
	bool present;
	int ret;

	if (!bq->typec_psy) {
		bq2597x_standalone_reconcile(bq);
		return;
	}

	ret = bq2597x_read_typec_online(bq);
	if (ret)
		return;

	mutex_lock(&bq->charging_disable_lock);
	present = bq->usb_present;
	mutex_unlock(&bq->charging_disable_lock);

	bq2597x_update_charge_enable(bq, present);
}

static int bq2597x_notifier_call(struct notifier_block *nb,
		unsigned long val, void *v)
{
	struct bq2597x *chip = container_of(nb, struct bq2597x, nb);
	struct power_supply *psy = v;
	int ret;

	if (psy == chip->typec_psy) {
		ret = bq2597x_read_typec_online(chip);
		if (ret)
			return NOTIFY_OK;

		if (chip->usb_present) {
			schedule_delayed_work(&chip->status_changed_work,
					      msecs_to_jiffies(30000));
		} else {
			cancel_delayed_work_sync(&chip->status_changed_work);

			mutex_lock(&chip->charging_disable_lock);
			chip->usb_present = false;
			mutex_unlock(&chip->charging_disable_lock);

			bq2597x_update_charge_enable(chip, false);
		}
	}

	return NOTIFY_OK;
}

static int bq2597x_charger_probe(struct i2c_client *client)
{
	struct bq2597x *bq;
	const struct of_device_id *match;
	struct device_node *node = client->dev.of_node;
	int ret;

	bq = devm_kzalloc(&client->dev, sizeof(struct bq2597x), GFP_KERNEL);
	if (!bq)
		return -ENOMEM;

	bq->dev = &client->dev;

	bq->client = client;
	i2c_set_clientdata(client, bq);

	mutex_init(&bq->i2c_rw_lock);
	mutex_init(&bq->data_lock);
	mutex_init(&bq->charging_disable_lock);
	mutex_init(&bq->irq_complete);

	bq->resume_completed = true;
	bq->irq_waiting = false;

	ret = bq2597x_detect_device(bq);
	if (ret) {
		bq_err("No bq2597x device found!\n");
		return -ENODEV;
	}

	match = of_match_node(bq2597x_charger_match_table, node);
	if (match == NULL) {
		bq_err("device tree match not found!\n");
		return -ENODEV;
	}

	bq2597x_get_work_mode(bq, &bq->mode);

	if (bq->mode !=  *(int *)match->data) {
		bq_err("device operation mode mismatch with dts configuration\n");
		return -EINVAL;
	}

	ret = bq2597x_parse_dt(bq, &client->dev);
	if (ret)
		return -EIO;

	ret = bq2597x_init_device(bq);
	if (ret) {
		bq_err("Failed to init device\n");
		return ret;
	}

	INIT_DELAYED_WORK(&bq->status_changed_work,
			  bq2597x_status_changed_worker);

	determine_initial_status(bq);

	/*
	 * Prefer the Type-C supplier described by the device tree so we do not
	 * depend on the TCPM psy name.  If the TCPM is not probed yet, defer;
	 * if the board describes none, fall back to the legacy name and then
	 * to the charger's own VBUS status.
	 *
	 * This must happen before anything that is not devm-managed is
	 * registered (psy, IRQ, debugfs, sysfs): a -EPROBE_DEFER returned
	 * after them would leave them behind, and the re-probe would then die
	 * with -EEXIST in sysfs_create_group() and never succeed again.
	 */
	bq->typec_psy = power_supply_get_by_phandle(node, "typec");
	if (!bq->typec_psy)
		bq->typec_psy = power_supply_get_by_name(
			"tcpm-source-psy-c440000.spmi:pmic@2:typec@1500");
	if (IS_ERR(bq->typec_psy)) {
		ret = PTR_ERR(bq->typec_psy);
		bq->typec_psy = NULL;
		if (ret == -EPROBE_DEFER) {
			cancel_delayed_work_sync(&bq->status_changed_work);
			return -EPROBE_DEFER;
		}
		dev_warn(bq->dev, "Failed to get USB Type-C: %d\n", ret);
	}

	ret = bq2597x_psy_register(bq);
	if (ret)
		goto err_1;

	if (client->irq) {
		ret = devm_request_threaded_irq(&client->dev, client->irq,
				NULL, bq2597x_charger_interrupt,
				IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
				"bq2597x charger irq", bq);
		if (ret < 0) {
			bq_err("request irq for irq=%d failed, ret =%d\n",
							client->irq, ret);
			goto err_1;
		}
		/* no need to enable this irq as a wakeup source */
		/* enable_irq_wake(client->irq); */
	}

	device_init_wakeup(bq->dev, 1);
	create_debugfs_entry(bq);

	ret = sysfs_create_group(&bq->dev->kobj, &bq2597x_attr_group);
	if (ret) {
		bq_err("failed to register sysfs. err: %d\n", ret);
		goto err_2;
	}

	/* determine_initial_status(bq); */

	bq_info("bq2597x probe successfully, Part Num:%d\n!",
				bq->part_no);

	if (bq->typec_psy) {
		bq->nb.notifier_call = bq2597x_notifier_call;
		ret = power_supply_reg_notifier(&bq->nb);
		if (ret) {
			dev_err(bq->dev,
				"Failed to register notifier: %d\n", ret);
			goto err_3;
		}

		/* Registration does not replay the initial state: re-read it now. */
		bq2597x_notifier_call(&bq->nb, 0, bq->typec_psy);
	} else {
		/*
		 * Standalone setup: no Type-C supplier.  Do not leave the charge
		 * path dead - drive it from the charger's own VBUS_INSERT bit,
		 * which the interrupt handler keeps refreshed.
		 */
		bq2597x_check_alarm_status(bq);

		mutex_lock(&bq->charging_disable_lock);
		bq->usb_present = bq->vbus_present;
		bq->charge_state = bq->vbus_present;
		mutex_unlock(&bq->charging_disable_lock);

		bq2597x_update_charge_enable(bq, bq->vbus_present);
		power_supply_changed(bq->fc2_psy);
	}

	return 0;

err_3:
	sysfs_remove_group(&bq->dev->kobj, &bq2597x_attr_group);
err_2:
	debugfs_remove_recursive(bq->debug_root);
	bq->debug_root = NULL;
err_1:
	cancel_delayed_work_sync(&bq->status_changed_work);
	/* fc2_psy is devm-managed: devres releases it, no explicit unregister */
	if (bq->typec_psy) {
		power_supply_put(bq->typec_psy);
		bq->typec_psy = NULL;
	}
	return ret;
}


static inline bool is_device_suspended(struct bq2597x *bq)
{
	return !bq->resume_completed;
}

static int bq2597x_suspend(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	struct bq2597x *bq = i2c_get_clientdata(client);

	mutex_lock(&bq->irq_complete);
	bq->resume_completed = false;
	mutex_unlock(&bq->irq_complete);
	bq2597x_enable_adc(bq, false);
	bq_err("Suspend successfully!");

	return 0;
}

static int bq2597x_suspend_noirq(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	struct bq2597x *bq = i2c_get_clientdata(client);
	bool irq_waiting;

	mutex_lock(&bq->irq_complete);
	irq_waiting = bq->irq_waiting;
	mutex_unlock(&bq->irq_complete);

	if (irq_waiting) {
		pr_err_ratelimited("Aborting suspend, an interrupt was detected while suspending\n");
		return -EBUSY;
	}
	return 0;
}

static int bq2597x_resume(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	struct bq2597x *bq = i2c_get_clientdata(client);
	bool pending;

	mutex_lock(&bq->irq_complete);
	bq->resume_completed = true;
	/*
	 * Clear the flag in every path, not only when the event is replayed: a
	 * sticky irq_waiting would make the next suspend_noirq abort forever on
	 * an event nobody is going to consume any more.
	 */
	pending = bq->irq_waiting;
	bq->irq_waiting = false;
	if (pending && bq->irq_disabled && client->irq) {
		bq->irq_disabled = false;
		mutex_unlock(&bq->irq_complete);
		enable_irq(client->irq);
		bq2597x_charger_interrupt(client->irq, bq);
	} else {
		mutex_unlock(&bq->irq_complete);
	}
	bq2597x_enable_adc(bq, true);
	power_supply_changed(bq->fc2_psy);
	bq_err("Resume successfully!");

	return 0;
}
static void bq2597x_charger_remove(struct i2c_client *client)
{
	struct bq2597x *bq = i2c_get_clientdata(client);

	if (bq->typec_psy)
		power_supply_unreg_notifier(&bq->nb);

	cancel_delayed_work_sync(&bq->status_changed_work);

	if (bq->typec_psy) {
		power_supply_put(bq->typec_psy);
		bq->typec_psy = NULL;
	}

	bq2597x_enable_adc(bq, false);

	/* fc2_psy is devm-managed: no explicit unregister here */

	/*
	 * Stop the IRQ before tearing down anything the handler touches:
	 * disable_irq() also waits for a handler already running to finish,
	 * while debugfs and sysfs are not devm-managed and would otherwise be
	 * removed under it.  devm releases the IRQ itself afterwards.
	 */
	if (client->irq)
		disable_irq(client->irq);

	debugfs_remove_recursive(bq->debug_root);
	bq->debug_root = NULL;
	sysfs_remove_group(&bq->dev->kobj, &bq2597x_attr_group);

	mutex_destroy(&bq->charging_disable_lock);
	mutex_destroy(&bq->data_lock);
	mutex_destroy(&bq->i2c_rw_lock);
	mutex_destroy(&bq->irq_complete);
}


static void bq2597x_charger_shutdown(struct i2c_client *client)
{
	struct bq2597x *bq = i2c_get_clientdata(client);

	bq2597x_enable_adc(bq, false);
}

static const struct dev_pm_ops bq2597x_pm_ops = {
	.resume		= bq2597x_resume,
	.suspend_noirq = bq2597x_suspend_noirq,
	.suspend	= bq2597x_suspend,
};

static const struct i2c_device_id bq2597x_charger_id[] = {
	{"bq2597x-standalone", BQ25970_ROLE_STDALONE},
	{"bq2597x-master", BQ25970_ROLE_MASTER},
	{"bq2597x-slave", BQ25970_ROLE_SLAVE},
	{},
};

static struct i2c_driver bq2597x_charger_driver = {
	.driver		= {
		.name	= "bq2597x-charger",
		.owner	= THIS_MODULE,
		.of_match_table = bq2597x_charger_match_table,
		.pm	= &bq2597x_pm_ops,
	},
	.id_table	= bq2597x_charger_id,

	.probe		= bq2597x_charger_probe,
	.remove		= bq2597x_charger_remove,
	.shutdown	= bq2597x_charger_shutdown,
};

module_i2c_driver(bq2597x_charger_driver);

MODULE_DESCRIPTION("TI BQ2597x Charger Driver");
MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Texas Instruments");
