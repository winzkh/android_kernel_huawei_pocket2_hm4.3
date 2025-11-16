#ifndef _ANTLIA_PLAT_PARTITION_OHOS_H_
#define _ANTLIA_PLAT_PARTITION_OHOS_H_
 
#include "partition_macro.h"
#include "partition_macro_plus.h"
#include "partition_def.h"
 
static const struct partition partition_table_emmc[] = {
    {"0", 0, 0, 0},
};
 
static const struct partition partition_table_ufs[] = {
    {PART_PTABLE,                      0,           136, SPI_NOR_PART}, /* ptable            136K    p0  */
    {PART_BOOT_CTRL,                  136,            4, SPI_NOR_PART}, /* boot_ctrl            4KB p1 */
    {PART_BL2,                        140,          900, SPI_NOR_PART}, /* bl2                900KB p2 */
    {PART_FW_CPU_LPCTRL,             1040,          256, SPI_NOR_PART}, /* fw_cpu_lpctrl      256KB p3 */
    {PART_FW_GPU_LPCTRL,             1296,          128, SPI_NOR_PART}, /* fw_gpu_lpctrl      128KB p4 */
    {PART_FW_DDR_LPCTRL,             1424,          128, SPI_NOR_PART}, /* fw_ddr_lpctrl      128KB p5 */
    {PART_DDR_XPU_BOOT0,             1552,          136, SPI_NOR_PART}, /* ddr_xpu_boot0      136KB p6 */
    {PART_DDR_XPU_BOOT1,             1688,          136, SPI_NOR_PART}, /* ddr_xpu_boot1      136KB p7 */
    {PART_FW_DTB,                    1824,          516, SPI_NOR_PART}, /* fw_dtb             516KB p8 */
    {PART_DACC,                      2340,          128, SPI_NOR_PART}, /* dacc               128KB p9 */
    {PART_TRUSTFIRMWARE,             2468,          512, SPI_NOR_PART}, /* trustfirmware      512KB p10 */
    {PART_MSPC_DATA,                 2980,           96, SPI_NOR_PART}, /* mspc_data           96KB p11 */
    {PART_HHEE,                      3076,          200, SPI_NOR_PART}, /* hhee               200KB p12 */
    {PART_RESERVED1,                 3276,          104, SPI_NOR_PART}, /* reserved1          104KB p13 */
    /* !!!Attention!!! cannot modify xloader_a offset */
    {PART_XLOADER,                   3380,         1024, SPI_NOR_PART}, /* xloader        1024KB p12 */
    {PART_NVME,                      4404,         1024, SPI_NOR_PART}, /* nvme              1024KB p13 */
#ifdef CONFIG_FACTORY_MODE
    {PART_FASTBOOT,                  5428,         5120, SPI_NOR_PART}, /* fastboot             5MB p14 */
    {PART_HIBENCH_IMG,              10548,         4608, SPI_NOR_PART}, /* hibench_img       4608KB p15 */
    {PART_HIBENCH_LOG,              15156,          512, SPI_NOR_PART}, /* hibench_log        512KB p16 */
#else
    {PART_FASTBOOT,                  5428,         6144, SPI_NOR_PART}, /* fastboot             6MB p14 */
    {PART_RESERVED2,                11572,         4096, SPI_NOR_PART}, /* reserved2            4MB p15 */
#endif
    {PART_UEFI_VB,                  15668,          256, SPI_NOR_PART}, /* uefi_vb            256KB p18 */
    {PART_UEFI_LOGO,                15924,          768, SPI_NOR_PART}, /* uefi_logo          768KB p19 */
    {PART_LOWPOWER_PARA,            16692,          512, SPI_NOR_PART}, /* lowpower_para      512KB p20 */
    {PART_FW_LPM3,                  17204,          512, SPI_NOR_PART}, /* fw_lpm3            512KB p21 */
    {PART_TOC,                      17716,           32, SPI_NOR_PART}, /* toc                 32KB p22 */
    {PART_RESERVED3,                17748,          316, SPI_NOR_PART}, /* reserved3          316KB p23 */
    {PART_DDR_PARA,                 18064,          256, SPI_NOR_PART}, /* ddr_para           256KB p24 */
    {PART_HDMI,                     18320,           80, SPI_NOR_PART}, /* hdmi                80KB p25 */
    {PART_THEE,                     18400,         2048, SPI_NOR_PART}, /* thee                 2MB p26 */
    {PART_TZSP,                     20448,         3072, SPI_NOR_PART}, /* tzsp                 3MB p27 */
    {PART_TEEOS,                    23520,         5120, SPI_NOR_PART}, /* teeos                5MB p28 */
    {PART_OEMINFO_NOR,              28640,         3072, SPI_NOR_PART}, /* oeminfo_nor          3MB p29 */
    {PART_RPM_MAC,                  31712,            4, SPI_NOR_PART}, /* rpm_mac              4KB p30 */
    {PART_UAPP,                     31716,            4, SPI_NOR_PART}, /* uapp                 4KB p31 */
    {PART_VERIFI_BOOT,              31720,            4, SPI_NOR_PART}, /* verifi_boot          4KB p32 */
    {PART_MSPC_CODE,                31724,          216, SPI_NOR_PART}, /* mspc_code          216KB p33 */
    {PART_MSPC_IMG,                 31940,          256, SPI_NOR_PART}, /* mspc_img           256KB p34 */
    {PART_VECTOR,                   32196,          512, SPI_NOR_PART}, /* vector             512KB p35 */
    {PART_RESERVED4,                32708,           40, SPI_NOR_PART}, /* reserved4           40KB p36 */
    {PART_PTABLE_SSD,                   0,               512, SSD_PART}, /* ptable_ssd           512K p0 */
    {PART_PERSIST,                    512,          6 * 1024, SSD_PART}, /* persist              6MB p1 */
    {PART_CONN_CALIDATA,           (6 * 1024 + 512),    1024, SSD_PART}, /* conn_calidata     1024KB p2 */
    {PART_OEMINFO,                 (7 * 1024 + 512),   96 * 1024, SSD_PART}, /* oeminfo             96MB p3 */
    {PART_SECURE_STORAGE,          (103 * 1024 + 512), 32 * 1024, SSD_PART}, /* secure_storage      32MB p4 */
    {PART_SECURE_TEE,              (135 * 1024 + 512), 13 * 1024, SSD_PART}, /* secure_tee          13MB p5 */
    {PART_HISEE_ENCOS,             (148 * 1024 + 512),  4 * 1024, SSD_PART}, /* hisee_encos          4MB p6 */
    {PART_NVME_BAK,                (152 * 1024 + 512),  1 * 1024, SSD_PART}, /* nvme_bak             1MB p7 */
    {PART_RESERVED5,               (153 * 1024 + 512),  19 * 1024, SSD_PART}, /* reserved5          19MB p8 */
    {PART_LOG,                 (172 * 1024 + 512),    80 * 1024, SSD_PART}, /* log                 80MB p9 */
    {PART_BOOTFAIL_INFO,       (252 * 1024 + 512),     2 * 1024, SSD_PART}, /* bootfail_info        2MB p10 */
    {PART_MISC,                (254 * 1024 + 512),     2 * 1024, SSD_PART}, /* misc                 2MB p11 */
    {PART_DFX,                 (256 * 1024 + 512),    16 * 1024, SSD_PART}, /* dfx                 16MB p12 */
    {PART_RRECORD,             (272 * 1024 + 512),    16 * 1024, SSD_PART}, /* rrecord             16MB p13 */
    {PART_CACHE,               (288 * 1024 + 512),   104 * 1024, SSD_PART}, /* cache              104MB p14 */
    {PART_METADATA,            (392 * 1024 + 512),    16 * 1024, SSD_PART}, /* metadata            16MB p15 */
    {PART_RESERVED6,           (408 * 1024 + 512),     4 * 1024, SSD_PART}, /* reserved6            4MB p16 */
    {PART_NPU,                 (412 * 1024 + 512),     8 * 1024, SSD_PART}, /* npu                  8MB p17 */
    {PART_IVP,                 (420 * 1024 + 512),     2 * 1024, SSD_PART}, /* ivp                  2MB p18 */
    {PART_VENC,                (422 * 1024 + 512),          512, SSD_PART}, /* venc               512KB p19 */
    {PART_HISEE_IMG,           423 * 1024,     4 * 1024, SSD_PART}, /* hisee_img            4MB p20 */
    {PART_HISEE_FS,            427 * 1024,     8 * 1024, SSD_PART}, /* hisee_fs             8MB p21 */
    {PART_ISP_BOOT,            435 * 1024,     2 * 1024, SSD_PART}, /* isp_boot             2MB p22 */
    {PART_ISP_FIRMWARE,        437 * 1024,    14 * 1024, SSD_PART}, /* isp_firmware        14MB p23 */
    {PART_FW_HIFI,             451 * 1024,    12 * 1024, SSD_PART}, /* fw_hifi             12MB p24 */
    {PART_SENSORHUB,           463 * 1024,    13 * 1024, SSD_PART}, /* sensorhub           13MB p25 */
    {PART_SENSORHUB_LOG_DIC,   476 * 1024,     3 * 1024, SSD_PART}, /* sensorhub_log_dic    3MB p26 */
    {PART_RESERVED7,           479 * 1024,    24 * 1024, SSD_PART}, /* reserved7           24MB p27 */
    {PART_ESP,                 503 * 1024,   200 * 1024, SSD_PART}, /* esp                200MB p28 */
    {PART_UPDATER_RAMDISK,     703 * 1024,    32 * 1024, SSD_PART}, /* updater_ramdisk     32MB p29 */
    {PART_UPDATER_VENDOR,      735 * 1024,    24 * 1024, SSD_PART}, /* updater_vendor      24MB p30 */
#ifdef CONFIG_SANITIZER_ENABLE
    {PART_BOOT,                759 * 1024,    65 * 1024, SSD_PART}, /* boot                65MB p31 */
    {PART_UPDATER_BOOT,        824 * 1024,    54 * 1024, SSD_PART}, /* updater_boot        54MB p32 */
    {PART_UPDATER_BOOT_BAK,    878 * 1024,    54 * 1024, SSD_PART}, /* updater_boot_bak    54MB p33 */
    {PART_UPDATER_RAMDISK_BAK,   932 * 1024,    32 * 1024, SSD_PART}, /* updater_ramdisk_bak  32MB p34 */
    {PART_UPDATER_VENDOR_BAK,   964 * 1024,    24 * 1024, SSD_PART}, /* updater_vendor_bak  24MB p35 */
    {PART_ENG_SYSTEM,          988 * 1024,    12 * 1024, SSD_PART}, /* eng_system          12MB p36 */
    {PART_ENG_CHIPSET,        1000 * 1024,    20 * 1024, SSD_PART}, /* eng_chipset         20MB p37 */
    {PART_DTBO,               1020 * 1024,    14 * 1024, SSD_PART}, /* dtbo                14MB p38 */
    {PART_RAMDISK,            1034 * 1024,     3 * 1024, SSD_PART}, /* ramdisk              3MB p39 */
    {PART_RVT_SYSTEM,         1037 * 1024,     1 * 1024, SSD_PART}, /* rvt_system        1024KB p40 */
    {PART_RVT_VENDOR,         1038 * 1024,     1 * 1024, SSD_PART}, /* rvt_vendor        1024KB p41 */
    {PART_RVT_CHIP_PROD,      1039 * 1024,     1 * 1024, SSD_PART}, /* rvt_chip_prod     1024KB p42 */
    {PART_RVT_CUST,           1040 * 1024,     1 * 1024, SSD_PART}, /* rvt_cust          1024KB p43 */
    {PART_RVT_SYS_PROD,       1041 * 1024,     1 * 1024, SSD_PART}, /* rvt_sys_prod      1024KB p44 */
    {PART_UPDATER_RVT,        1042 * 1024,     2 * 1024, SSD_PART}, /* updater_rvt          2MB p45 */
    {PART_UPDATER_BAK_RVT,    1044 * 1024,     2 * 1024, SSD_PART}, /* updater_bak_rvt      2MB p46 */
    {PART_RVT,                1046 * 1024,     4 * 1024, SSD_PART}, /* rvt                  4MB p47 */
    {PART_SEPLAT,             1050 * 1024,     4 * 1024, SSD_PART}, /* seplat               4MB p48 */
    {PART_KPATCH,             1054 * 1024,     4 * 1024, SSD_PART}, /* kpatch               4MB p49 */
    {PART_PATCH,              1058 * 1024,    32 * 1024, SSD_PART}, /* patch               32MB p50 */
    {PART_CUST,               1090 * 1024,    88 * 1024, SSD_PART}, /* cust                88MB p51 */
    {PART_CHIP_PROD,          1178 * 1024,   616 * 1024, SSD_PART}, /* chip_prod          616MB p52 */
    {PART_VENDOR,             1794 * 1024,   920 * 1024, SSD_PART}, /* vendor             920MB p53 */
    {PART_SYS_PROD,           2714 * 1024,  9766 * 1024, SSD_PART}, /* sys_prod          9766MB p54 */
    {PART_SYSTEM,            12480 * 1024,  6860 * 1024, SSD_PART}, /* system            6860MB p55 */
    {PART_HYPERHOLD,         19340 * 1024,     4 * 1024, SSD_PART}, /* hyperhold            4MB p56 */
    {PART_RESERVED8,         19344 * 1024,  1006 * 1024, SSD_PART}, /* reserved8         1006 * 1024KB p57 */
#elif defined CONFIG_ASAN_SUPPORT_ENABLE
    {PART_BOOT,                759 * 1024,    65 * 1024, SSD_PART}, /* boot                65MB p31 */
    {PART_UPDATER_BOOT,        824 * 1024,    45 * 1024, SSD_PART}, /* updater_boot        45MB p32 */
    {PART_UPDATER_BOOT_BAK,    869 * 1024,    45 * 1024, SSD_PART}, /* updater_boot_bak    45MB p33 */
    {PART_UPDATER_RAMDISK_BAK,   914 * 1024,    32 * 1024, SSD_PART}, /* updater_ramdisk_bak  32MB p34 */
    {PART_UPDATER_VENDOR_BAK,   946 * 1024,    24 * 1024, SSD_PART}, /* updater_vendor_bak  24MB p35 */
    {PART_ENG_SYSTEM,          970 * 1024,    12 * 1024, SSD_PART}, /* eng_system          12MB p36 */
    {PART_ENG_CHIPSET,         982 * 1024,    20 * 1024, SSD_PART}, /* eng_chipset         20MB p37 */
    {PART_DTBO,               1002 * 1024,    14 * 1024, SSD_PART}, /* dtbo                14MB p38 */
    {PART_RAMDISK,            1016 * 1024,     3 * 1024, SSD_PART}, /* ramdisk              3MB p39 */
    {PART_RVT_SYSTEM,         1019 * 1024,     1 * 1024, SSD_PART}, /* rvt_system        1024KB p40 */
    {PART_RVT_VENDOR,         1020 * 1024,     1 * 1024, SSD_PART}, /* rvt_vendor        1024KB p41 */
    {PART_RVT_CHIP_PROD,      1021 * 1024,     1 * 1024, SSD_PART}, /* rvt_chip_prod     1024KB p42 */
    {PART_RVT_CUST,           1022 * 1024,     1 * 1024, SSD_PART}, /* rvt_cust          1024KB p43 */
    {PART_RVT_SYS_PROD,       1023 * 1024,     1 * 1024, SSD_PART}, /* rvt_sys_prod      1024KB p44 */
    {PART_UPDATER_RVT,        1024 * 1024,     2 * 1024, SSD_PART}, /* updater_rvt          2MB p45 */
    {PART_UPDATER_BAK_RVT,    1026 * 1024,     2 * 1024, SSD_PART}, /* updater_bak_rvt      2MB p46 */
    {PART_RVT,                1028 * 1024,     4 * 1024, SSD_PART}, /* rvt                  4MB p47 */
    {PART_SEPLAT,             1032 * 1024,     4 * 1024, SSD_PART}, /* seplat               4MB p48 */
    {PART_KPATCH,             1036 * 1024,     4 * 1024, SSD_PART}, /* kpatch               4MB p49 */
    {PART_PATCH,              1040 * 1024,    32 * 1024, SSD_PART}, /* patch               32MB p50 */
    {PART_CUST,               1072 * 1024,    88 * 1024, SSD_PART}, /* cust                88MB p51 */
    {PART_CHIP_PROD,          1160 * 1024,   616 * 1024, SSD_PART}, /* chip_prod          616MB p52 */
    {PART_VENDOR,             1776 * 1024,   1900 * 1024, SSD_PART}, /* vendor             1900MB p53 */
    {PART_SYS_PROD,           3676 * 1024,  9766 * 1024, SSD_PART}, /* sys_prod          9766MB p54 */
    {PART_SYSTEM,            13442 * 1024,  6860 * 1024, SSD_PART}, /* system            6860MB p55 */
    {PART_HYPERHOLD,         20302 * 1024,     4 * 1024, SSD_PART}, /* hyperhold            4MB p56 */
    {PART_RESERVED8,         20306 * 1024,  44 * 1024, SSD_PART}, /* reserved8         44 * 1024KB p57 */
#else
    {PART_BOOT,                759 * 1024,    65 * 1024, SSD_PART}, /* boot                65MB p31 */
    {PART_UPDATER_BOOT,        824 * 1024,    45 * 1024, SSD_PART}, /* updater_boot        45MB p32 */
    {PART_UPDATER_BOOT_BAK,    869 * 1024,    45 * 1024, SSD_PART}, /* updater_boot_bak    45MB p33 */
    {PART_UPDATER_RAMDISK_BAK,   914 * 1024,    32 * 1024, SSD_PART}, /* updater_ramdisk_bak  32MB p34 */
    {PART_UPDATER_VENDOR_BAK,   946 * 1024,    24 * 1024, SSD_PART}, /* updater_vendor_bak  24MB p35 */
    {PART_ENG_SYSTEM,          970 * 1024,    12 * 1024, SSD_PART}, /* eng_system          12MB p36 */
    {PART_ENG_CHIPSET,         982 * 1024,    20 * 1024, SSD_PART}, /* eng_chipset         20MB p37 */
    {PART_DTBO,               1002 * 1024,    14 * 1024, SSD_PART}, /* dtbo                14MB p38 */
    {PART_RAMDISK,            1016 * 1024,     3 * 1024, SSD_PART}, /* ramdisk              3MB p39 */
    {PART_RVT_SYSTEM,         1019 * 1024,     1 * 1024, SSD_PART}, /* rvt_system        1024KB p40 */
    {PART_RVT_VENDOR,         1020 * 1024,     1 * 1024, SSD_PART}, /* rvt_vendor        1024KB p41 */
    {PART_RVT_CHIP_PROD,      1021 * 1024,     1 * 1024, SSD_PART}, /* rvt_chip_prod     1024KB p42 */
    {PART_RVT_CUST,           1022 * 1024,     1 * 1024, SSD_PART}, /* rvt_cust          1024KB p43 */
    {PART_RVT_SYS_PROD,       1023 * 1024,     1 * 1024, SSD_PART}, /* rvt_sys_prod      1024KB p44 */
    {PART_UPDATER_RVT,        1024 * 1024,     2 * 1024, SSD_PART}, /* updater_rvt          2MB p45 */
    {PART_UPDATER_BAK_RVT,    1026 * 1024,     2 * 1024, SSD_PART}, /* updater_bak_rvt      2MB p46 */
    {PART_RVT,                1028 * 1024,     4 * 1024, SSD_PART}, /* rvt                  4MB p47 */
    {PART_SEPLAT,             1032 * 1024,     4 * 1024, SSD_PART}, /* seplat               4MB p48 */
    {PART_KPATCH,             1036 * 1024,     4 * 1024, SSD_PART}, /* kpatch               4MB p49 */
    {PART_PATCH,              1040 * 1024,    32 * 1024, SSD_PART}, /* patch               32MB p50 */
    {PART_CUST,               1072 * 1024,    88 * 1024, SSD_PART}, /* cust                88MB p51 */
    {PART_CHIP_PROD,          1160 * 1024,   616 * 1024, SSD_PART}, /* chip_prod          616MB p52 */
    {PART_VENDOR,             1776 * 1024,   920 * 1024, SSD_PART}, /* vendor             920MB p53 */
    {PART_SYS_PROD,           2696 * 1024,  9766 * 1024, SSD_PART}, /* sys_prod          9766MB p54 */
    {PART_SYSTEM,            12462 * 1024,  6860 * 1024, SSD_PART}, /* system            6860MB p55 */
    {PART_HYPERHOLD,         19322 * 1024,     4 * 1024, SSD_PART}, /* hyperhold            4MB p56 */
    {PART_RESERVED8,         19326 * 1024,  1024 * 1024, SSD_PART}, /* reserved8         1024 * 1024KB p57 */
#endif
    {PART_VERSION,           20350 * 1024,   576 * 1024, SSD_PART}, /* version            576MB p58 */
    {PART_PRELOAD,           20926 * 1024,  1400 * 1024, SSD_PART}, /* preload           1400MB p59 */
    {PART_AI_MODELS,         22326 * 1024,     4 * 1024, SSD_PART}, /* ai_models            4MB p60 */
#if defined(CONFIG_FACTORY_MODE)
    {PART_HIBENCH1_LOG,      22330 * 1024,    20 * 1024, SSD_PART}, /* hibench1_log        20MB p61 */
    {PART_HIBENCH_DATA,      22350 * 1024,   512 * 1024, SSD_PART}, /* hibench_data       512MB p62 */
    {PART_HIBENCH_LPM3,      22862 * 1024,     2 * 1024, SSD_PART}, /* hibench_lpm3         2MB p63 */
    {PART_FLASH_AGEING,      22864 * 1024,   512 * 1024, SSD_PART}, /* flash_ageing       512MB p64 */
    {PART_USERDATA,          23376 * 1024,(16UL) * 1024 * 1024, SSD_PART}, /* userdata        6G p65 */
#else
    {PART_USERDATA,          22330 * 1024,(16UL) * 1024 * 1024, SSD_PART}, /* userdata        6G p61 */
#endif
    {"0", 0, 0, 0},
};
 
#endif