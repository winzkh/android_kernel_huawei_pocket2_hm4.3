/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2012-2020. All rights reserved.
 * Description: the partition table.
 */

#ifndef _SCORPIO_PARTITION_H_
#define _SCORPIO_PARTITION_H_

#include "partition_macro.h"
#include "partition_macro_plus.h"
#include "partition_def.h"

static const struct partition partition_table_emmc[] = {
    {PART_XLOADER,                0,             2 * 1024,    EMMC_BOOT_MAJOR_PART},
    {PART_RESERVED0,              0,             2 * 1024,    EMMC_BOOT_BACKUP_PART},
    {PART_PTABLE,                 0,                  512,    EMMC_USER_PART}, /* ptable           512K    p0 */
    {PART_FRP,                                512,   512, EMMC_USER_PART}, /* frp                512KB p1 */
    {PART_PERSIST,                    1024,     6 * 1024, EMMC_USER_PART}, /* persist              6MB p2 */
    {PART_RESERVED1,              7 * 1024,         1536, EMMC_USER_PART}, /* reserved1         1536KB p3 */
    {PART_VRL,                        8704,          512, EMMC_USER_PART}, /* vrl                512KB p4 */
    {PART_VRL_BACKUP,             9 * 1024,          512, EMMC_USER_PART}, /* vrl_backup         512KB p5 */
    {PART_MODEM_SECURE,               9728,         8704, EMMC_USER_PART}, /* modem_secure      8704KB p6 */
    {PART_NVME,                  18 * 1024,     5 * 1024, EMMC_USER_PART}, /* nvme                 5MB p7 */
    {PART_CTF,                   23 * 1024,     1 * 1024, EMMC_USER_PART}, /* ctf               1024KB p8 */
    {PART_OEMINFO,               24 * 1024,    96 * 1024, EMMC_USER_PART}, /* oeminfo             96MB p9 */
    {PART_SECURE_STORAGE,       120 * 1024,    32 * 1024, EMMC_USER_PART}, /* secure_storage      32MB p10 */
    {PART_MODEMNVM_FACTORY,     152 * 1024,    16 * 1024, EMMC_USER_PART}, /* modemnvm_factory    16MB p11 */
    {PART_MODEMNVM_BACKUP,      168 * 1024,    16 * 1024, EMMC_USER_PART}, /* modemnvm_backup     16MB p12 */
    {PART_MODEMNVM_IMG,         184 * 1024,    46 * 1024, EMMC_USER_PART}, /* modemnvm_img        46MB p13 */
    {PART_HISEE_ENCOS,          230 * 1024,     4 * 1024, EMMC_USER_PART}, /* hisee_encos          4MB p14 */
    {PART_VERITYKEY,            234 * 1024,     1 * 1024, EMMC_USER_PART}, /* veritykey         1024KB p15 */
    {PART_DDR_PARA,             235 * 1024,     1 * 1024, EMMC_USER_PART}, /* ddr_para          1024KB p16 */
    {PART_LOWPOWER_PARA,        236 * 1024,     1 * 1024, EMMC_USER_PART}, /* lowpower_para     1024KB p17 */
    {PART_BATT_TP_PARA,         237 * 1024,     1 * 1024, EMMC_USER_PART}, /* batt_tp_para      1024KB p18 */
    {PART_DACC,                 238 * 1024,          512, EMMC_USER_PART}, /* dacc               512KB p19 */
    {PART_RESERVED2,    (238 * 1024 + 512), (20 * 1024 + 512), EMMC_USER_PART}, /* reserved2           21MB p20 */
    {PART_LOG,                  259 * 1024,    80 * 1024, EMMC_USER_PART}, /* log                 80MB p21 */
    {PART_BOOTFAIL_INFO,        339 * 1024,     2 * 1024, EMMC_USER_PART}, /* bootfail_info        2MB p22 */
    {PART_MISC,                 341 * 1024,     2 * 1024, EMMC_USER_PART}, /* misc                 2MB p23 */
    {PART_DFX,                  343 * 1024,    16 * 1024, EMMC_USER_PART}, /* dfx                 16MB p24 */
    {PART_RRECORD,              359 * 1024,    16 * 1024, EMMC_USER_PART}, /* rrecord             16MB p25 */
    {PART_CACHE,                375 * 1024,   104 * 1024, EMMC_USER_PART}, /* cache              104MB p26 */
    {PART_METADATA,             479 * 1024,    16 * 1024, EMMC_USER_PART}, /* metadata            16MB p27 */
    {PART_FW_EMMCDEV,           495 * 1024,     4 * 1024, EMMC_USER_PART}, /* fw_emmcdev           4MB p28 */
    {PART_TOC,                  499 * 1024,     1 * 1024, EMMC_USER_PART}, /* toc               1024KB p29 */
    {PART_BL2,                  500 * 1024,     4 * 1024, EMMC_USER_PART}, /* bl2                  4MB p30 */
    {PART_FW_LPM3,              504 * 1024,          512, EMMC_USER_PART}, /* fw_lpm3            512KB p31 */
    {PART_FW_CPU_LPCTRL,       (504 * 1024 + 512),   256, EMMC_USER_PART}, /* fw_cpu_lpctrl      256KB p32 */
    {PART_FW_GPU_LPCTRL,       (504 * 1024 + 768),   128, EMMC_USER_PART}, /* fw_gpu_lpctrl      128KB p33 */
    {PART_FW_DDR_LPCTRL,       (504 * 1024 + 896),   128, EMMC_USER_PART}, /* fw_ddr_lpctrl      128KB p34 */
    {PART_NPU,                  505 * 1024,     8 * 1024, EMMC_USER_PART}, /* npu                  8MB p35 */
    {PART_IVP,                  513 * 1024,     2 * 1024, EMMC_USER_PART}, /* ivp                  2MB p36 */
    {PART_HDCP,                 515 * 1024,     1 * 1024, EMMC_USER_PART}, /* hdcp              1024KB p37 */
    {PART_HISEE_IMG,            516 * 1024,     4 * 1024, EMMC_USER_PART}, /* hisee_img            4MB p38 */
    {PART_HHEE,                 520 * 1024,     4 * 1024, EMMC_USER_PART}, /* hhee                 4MB p39 */
    {PART_HISEE_FS,             524 * 1024,     8 * 1024, EMMC_USER_PART}, /* hisee_fs             8MB p40 */
    {PART_FASTBOOT,             532 * 1024,    12 * 1024, EMMC_USER_PART}, /* fastboot            12MB p41 */
    {PART_VECTOR,               544 * 1024,     4 * 1024, EMMC_USER_PART}, /* vector               4MB p42 */
    {PART_ISP_BOOT,             548 * 1024,     2 * 1024, EMMC_USER_PART}, /* isp_boot             2MB p43 */
    {PART_ISP_FIRMWARE,         550 * 1024,    14 * 1024, EMMC_USER_PART}, /* isp_firmware        14MB p44 */
    {PART_FW_HIFI,              564 * 1024,    12 * 1024, EMMC_USER_PART}, /* fw_hifi             12MB p45 */
    {PART_TEEOS,                576 * 1024,     8 * 1024, EMMC_USER_PART}, /* teeos                8MB p46 */
#ifdef CONFIG_SANITIZER_ENABLE
    {PART_UPDATER_RAMDISK_BAK,   584 * 1024,    32 * 1024, EMMC_USER_PART}, /* updater_ramdisk_bak  32MB p47 */
    {PART_UPDATER_VENDOR_BAK,   616 * 1024,    24 * 1024, EMMC_USER_PART}, /* updater_vendor_bak  24MB p48 */
    {PART_BOOT,                 640 * 1024,    48 * 1024, EMMC_USER_PART}, /* boot                48MB p49 */
    {PART_UPDATER_BOOT,         688 * 1024,    54 * 1024, EMMC_USER_PART}, /* updater_boot        54MB p50 */
    {PART_UPDATER_BOOT_BAK,     742 * 1024,    54 * 1024, EMMC_USER_PART}, /* updater_boot_bak    54MB p51 */
    {PART_RESERVED3,            796 * 1024,    53 * 1024, EMMC_USER_PART}, /* reserved3           53MB p52 */
#else
    {PART_UPDATER_RAMDISK_BAK,   584 * 1024,    32 * 1024, EMMC_USER_PART}, /* updater_ramdisk_bak  32MB p47 */
    {PART_UPDATER_VENDOR_BAK,   616 * 1024,    24 * 1024, EMMC_USER_PART}, /* updater_vendor_bak  24MB p48 */
    {PART_BOOT,                 640 * 1024,    46 * 1024, EMMC_USER_PART}, /* boot                46MB p49 */
    {PART_UPDATER_BOOT,         686 * 1024,    54 * 1024, EMMC_USER_PART}, /* updater_boot        54MB p50 */
    {PART_UPDATER_BOOT_BAK,     740 * 1024,    54 * 1024, EMMC_USER_PART}, /* updater_boot_bak    54MB p51 */
    {PART_RESERVED3,            794 * 1024,    55 * 1024, EMMC_USER_PART}, /* reserved3           55MB p52 */
#endif
    {PART_THEE,                 849 * 1024,     4 * 1024, EMMC_USER_PART}, /* thee                 4MB p53 */
    {PART_TZSP,                 853 * 1024,    12 * 1024, EMMC_USER_PART}, /* tzsp                12MB p54 */
    {PART_UPDATER_RAMDISK,      865 * 1024,    32 * 1024, EMMC_USER_PART}, /* updater_ramdisk     32MB p55 */
    {PART_UPDATER_VENDOR,       897 * 1024,    24 * 1024, EMMC_USER_PART}, /* updater_vendor      24MB p56 */
    {PART_ENG_SYSTEM,           921 * 1024,    12 * 1024, EMMC_USER_PART}, /* eng_system          12MB p57 */
    {PART_ENG_CHIPSET,          933 * 1024,    20 * 1024, EMMC_USER_PART}, /* eng_chipset         20MB p58 */
    {PART_FW_DTB,               953 * 1024,     8 * 1024, EMMC_USER_PART}, /* fw_dtb               8MB p59 */
    {PART_DTBO,                 961 * 1024,    14 * 1024, EMMC_USER_PART}, /* dtbo                14MB p60 */
    {PART_TRUSTFIRMWARE,        975 * 1024,     2 * 1024, EMMC_USER_PART}, /* trustfirmware        2MB p61 */
    {PART_MODEM_FW,             977 * 1024,   124 * 1024, EMMC_USER_PART}, /* modem_fw           124MB p62 */
    {PART_MODEM_VENDOR,        1101 * 1024,    10 * 1024, EMMC_USER_PART}, /* modem_vendor        10MB p63 */
    {PART_MODEM_PATCH_NV,      1111 * 1024,     4 * 1024, EMMC_USER_PART}, /* modem_patch_nv       4MB p64 */
    {PART_MODEM_DRIVER,        1115 * 1024,    20 * 1024, EMMC_USER_PART}, /* modem_driver        20MB p65 */
    {PART_MODEMNVM_UPDATE,     1135 * 1024,    16 * 1024, EMMC_USER_PART}, /* modemnvm_update     16MB p66 */
    {PART_MODEMNVM_CUST,       1151 * 1024,    16 * 1024, EMMC_USER_PART}, /* modemnvm_cust       16MB p67 */
    {PART_RAMDISK,             1167 * 1024,     3 * 1024, EMMC_USER_PART}, /* ramdisk              3MB p68 */
    {PART_RVT_SYSTEM,          1170 * 1024,     1 * 1024, EMMC_USER_PART}, /* rvt_system        1024KB p69 */
    {PART_RVT_VENDOR,          1171 * 1024,     1 * 1024, EMMC_USER_PART}, /* rvt_vendor        1024KB p70 */
    {PART_RVT_CHIP_PROD,       1172 * 1024,     1 * 1024, EMMC_USER_PART}, /* rvt_chip_prod     1024KB p71 */
    {PART_RVT_CUST,            1173 * 1024,     1 * 1024, EMMC_USER_PART}, /* rvt_cust          1024KB p72 */
    {PART_RVT_SYS_PROD,        1174 * 1024,     1 * 1024, EMMC_USER_PART}, /* rvt_sys_prod      1024KB p73 */
    {PART_UPDATER_RVT,         1175 * 1024,     2 * 1024, EMMC_USER_PART}, /* updater_rvt          2MB p74 */
    {PART_UPDATER_BAK_RVT,     1177 * 1024,     2 * 1024, EMMC_USER_PART}, /* updater_bak_rvt      2MB p75 */
    {PART_RVT,                 1179 * 1024,     4 * 1024, EMMC_USER_PART}, /* rvt                  4MB p76 */
    {PART_KPATCH,              1183 * 1024,     4 * 1024, EMMC_USER_PART}, /* kpatch               4MB p77 */
    {PART_PATCH,               1187 * 1024,    32 * 1024, EMMC_USER_PART}, /* patch               32MB p78 */
    {PART_RESERVED5,           1219 * 1024,    31 * 1024, EMMC_USER_PART}, /* reserved5           31MB p79 */
#ifdef CONFIG_FACTORY_MODE
    {PART_SENSORHUB,           1250 * 1024,   128 * 1024, EMMC_USER_PART}, /* sensorhub          128MB p80 */
    {PART_CHIP_PROD,           1378 * 1024,   128 * 1024, EMMC_USER_PART}, /* chip_prod          128MB p82 */
    {PART_VENDOR,              1506 * 1024,   500 * 1024, EMMC_USER_PART}, /* vendor             500MB p83 */
    {PART_SYS_PROD,            2006 * 1024,   400 * 1024, EMMC_USER_PART}, /* sys_prod           400MB p84 */
    {PART_SYSTEM,              2406 * 1024,  2988 * 1024, EMMC_USER_PART}, /* system            2988MB p85 */
    {PART_HIBENCH_IMG,         5394 * 1024,    40 * 1024, EMMC_USER_PART}, /* hibench_img         40MB p88 */
    {PART_HIBENCH_DATA,        5434 * 1024,   600 * 1024, EMMC_USER_PART}, /* hibench_data       600MB p89 */
    {PART_FLASH_AGEING,        6034 * 1024,   512 * 1024, EMMC_USER_PART}, /* flash_ageing       512MB p90 */
    {PART_HIBENCH_LOG,         6546 * 1024,    32 * 1024, EMMC_USER_PART}, /* hibench_log         32MB p91 */
    {PART_HIBENCH_LPM3,        6578 * 1024,     2 * 1024, EMMC_USER_PART}, /* hibench_lpm3         2MB p92 */
    {PART_RESERVED4,           6580 * 1024,   178 * 1024, EMMC_USER_PART}, /* reserved4          178MB p93 */
    {PART_CUST,                6758 * 1024,    88 * 1024, EMMC_USER_PART}, /* cust                88MB p81 */
    {PART_VERSION,             6846 * 1024,   200 * 1024, EMMC_USER_PART}, /* version            200MB p86 */
    {PART_PRELOAD,             7046 * 1024,   520 * 1024, EMMC_USER_PART}, /* preload            520MB p87 */
    {PART_SENSORHUB_SYSTEM,    7566 * 1024,  1536 * 1024, EMMC_USER_PART}, /* sensorhub_system  1536MB p94 */
    {PART_SENSORHUB_DATA,      9102 * 1024,  2560 * 1024, EMMC_USER_PART}, /* sensorhub_data  2560MB p94-1 */
    {PART_USERDATA,           11662 * 1024, (4UL * 1024 * 1024), EMMC_USER_PART}, /* userdata       4G p95 */
#else
    {PART_SENSORHUB,           1250 * 1024,   600 * 1024, EMMC_USER_PART}, /* sensorhub          600MB p80 */
    {PART_CHIP_PROD,           1850 * 1024,   600 * 1024, EMMC_USER_PART}, /* chip_prod          600MB p82 */
    {PART_VENDOR,              2450 * 1024,   920 * 1024, EMMC_USER_PART}, /* vendor             920MB p83 */
    {PART_SYS_PROD,            3370 * 1024,   400 * 1024, EMMC_USER_PART}, /* sys_prod           400MB p84 */
    {PART_SYSTEM,              3770 * 1024,  2988 * 1024, EMMC_USER_PART}, /* system            2988MB p85 */
    {PART_CUST,                6758 * 1024,    88 * 1024, EMMC_USER_PART}, /* cust                88MB p81 */
    {PART_VERSION,             6846 * 1024,   200 * 1024, EMMC_USER_PART}, /* version            200MB p86 */
    {PART_PRELOAD,             7046 * 1024,   520 * 1024, EMMC_USER_PART}, /* preload            520MB p87 */
    {PART_SENSORHUB_SYSTEM,    7566 * 1024,  1536 * 1024, EMMC_USER_PART}, /* sensorhub_system  1536MB p88 */
    {PART_SENSORHUB_DATA,      9102 * 1024,  2560 * 1024, EMMC_USER_PART}, /* sensorhub_data  2560MB p88-1 */
#ifdef CONFIG_PARTITION_ENG
    {PART_FTTEST,             11662 * 1024,   192 * 1024, EMMC_USER_PART}, /* fttest             192MB p89 */
    {PART_DDRTEST,            11854 * 1024,    48 * 1024, EMMC_USER_PART}, /* ddrtest             48MB p90 */
    {PART_HIBENCH_LPM3,       11902 * 1024,     2 * 1024, EMMC_USER_PART}, /* hibench_lpm3         2MB p91 */
    {PART_HITEST_ASP_DHRYSTONE, 11904 * 1024,     2 * 1024, EMMC_USER_PART}, /* hitest_asp_dhrystone   2MB p92 */
    {PART_HITEST_ASP_TEST,    11906 * 1024,    30 * 1024, EMMC_USER_PART}, /* hitest_asp_test     30MB p93 */
    {PART_HITEST_GPU,         11936 * 1024,   100 * 1024, EMMC_USER_PART}, /* hitest_gpu         100MB p94 */
    {PART_HITEST_GPU_1,       12036 * 1024,   256 * 1024, EMMC_USER_PART}, /* hitest_gpu_1       256MB p95 */
    {PART_HITEST_NPU,         12292 * 1024,    64 * 1024, EMMC_USER_PART}, /* hitest_npu          64MB p96 */
    {PART_HITEST_JPEGENC,     12356 * 1024,   200 * 1024, EMMC_USER_PART}, /* hitest_jpegenc     200MB p97 */
    {PART_HITEST_SENSORHUB,   12556 * 1024,     6 * 1024, EMMC_USER_PART}, /* hitest_sensorhub     6MB p98 */
    {PART_VCODE_DATA,         12562 * 1024,   140 * 1024, EMMC_USER_PART}, /* vcode_data         140MB p99 */
    {PART_VCODE_MAX_DATA,     12702 * 1024,   140 * 1024, EMMC_USER_PART}, /* vcode_max_data     140MB p100 */
    {PART_DSS_DISP_BUF,       12842 * 1024,    64 * 1024, EMMC_USER_PART}, /* dss_disp_buf        64MB p101 */
    {PART_MODEM_TSP_TEST,     12906 * 1024,    10 * 1024, EMMC_USER_PART}, /* modem_tsp_test      10MB p102 */
    {PART_MODEM_TSP_DT,       12916 * 1024,     2 * 1024, EMMC_USER_PART}, /* modem_tsp_dt         2MB p103 */
    {PART_MODEM_TSP_AVS,      12918 * 1024,    80 * 1024, EMMC_USER_PART}, /* modem_tsp_avs       80MB p104 */
    {PART_MODEM_PDE_TEST,     12998 * 1024,     4 * 1024, EMMC_USER_PART}, /* modem_pde_test       4MB p105 */
    {PART_MODEM_L2DLE,        13002 * 1024,     4 * 1024, EMMC_USER_PART}, /* modem_l2dle          4MB p106 */
    {PART_MODEM_VECTOR_CONFIG, 13006 * 1024,     4 * 1024, EMMC_USER_PART}, /* modem_vector_config   4MB p107 */
    {PART_USERDATA,           13010 * 1024, (4UL * 1024 * 1024), EMMC_USER_PART}, /* userdata       4G p108 */
#else
    {PART_USERDATA,           11662 * 1024, (4UL * 1024 * 1024), EMMC_USER_PART}, /* userdata       4G p89 */
#endif
#endif
    {"0", 0, 0, 0},
};

static const struct partition partition_table_ufs[] = {
    {"0", 0, 0, 0},
};

#endif
