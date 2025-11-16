#
# Makefile for kernel touchpad driver.
#

obj-$(CONFIG_HUAWEI_TOUCHPAD) += touchpad_core.o
obj-$(CONFIG_HUAWEI_TOUCHPAD) += touchpad_fw_update.o touchpad_api.o
obj-$(CONFIG_HUAWEI_TOUCHPAD) += touchpad_tp_ic_update.o btl_firmware_update.o goodix_firmware_update.o

ifeq ($(TARGET_VERSION_MODE),factory)
	obj-$(CONFIG_HUAWEI_TOUCHPAD) += touchpad_cmd_chl.o
	ccflags-$(CONFIG_HUAWEI_TOUCHPAD) += -DTOUCHPAD_FACTORY_ENABLE
endif