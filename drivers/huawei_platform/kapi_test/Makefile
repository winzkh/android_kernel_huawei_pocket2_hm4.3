ifneq ($(TARGET_BUILD_VARIANT), user)
ccflags-y += -I$(srctree)/drivers/huawei_platform/kapi_test/include/

obj-$(CONFIG_KAPI_TEST) += fwk/test_object.o
obj-$(CONFIG_KAPI_TEST) += fwk/test_system.o
obj-$(CONFIG_KAPI_TEST) += fwk/test_func.o
obj-$(CONFIG_KAPI_TEST) += fwk/test_context.o
obj-$(CONFIG_KAPI_TEST) += fwk/test_result.o
obj-$(CONFIG_KAPI_TEST) += fwk/test_case.o

obj-$(CONFIG_KAPI_TEST) += test_mm.o
obj-$(CONFIG_KAPI_TEST) += test_preempt.o
obj-$(CONFIG_KAPI_TEST) += test_lock.o
obj-$(CONFIG_KAPI_TEST) += test_percpu.o
obj-$(CONFIG_KAPI_TEST) += test_file.o
obj-$(CONFIG_KAPI_TEST) += test_timer.o
obj-$(CONFIG_KAPI_TEST) += test_sched.o
obj-$(CONFIG_KAPI_TEST) += test_driver_model.o
obj-$(CONFIG_KAPI_TEST) += test_iomem.o
endif
