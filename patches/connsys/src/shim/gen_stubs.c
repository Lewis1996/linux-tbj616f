/* ============================================================================
 * gen_stubs.c -- 全量移植收敛后的剩余外部符号桩
 *
 * 由 classify_undef.py 自动分类得到：211 个内核已导出、14 个本可补源码、
 * 11 个平台外部接口。这里只对「可选调试/SDIO/alarm 设施」和
 * 「4.14 平台导出接口」打桩；核心上电、STP、WMT、PDA、BTIF 全部是真实实现。
 *
 * ⚠ 唯一有语义要求的是 wmt_detect_get_chip_type()：必须返回
 *   WMT_CHIP_TYPE_SOC(1)，否则 wmt_core 会误判为 COMBO 芯片、选错 ops 表。
 * ============================================================================ */
#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/module.h>

/* ---- 关键：芯片类型判定 ---- */
int wmt_detect_get_chip_type(void) { return 1; }   /* WMT_CHIP_TYPE_SOC */

/* ---- 4.14 平台桥接 / SDIO 路径（本设备走 BTIF，不执行） ---- */
long connectivity_export_mmc_io_rw_direct(void) { return 0; }
long connectivity_export_pmic_set_register_value(void) { return 0; }
long wmt_export_mtk_wcn_cmb_sdio_disable_eirq(void) { return 0; }
long wmt_export_mtk_wcn_sdio_irq_flag_set(void) { return 0; }
long wmt_export_platform_bridge_register(void) { return 0; }
long wmt_export_platform_bridge_unregister(void) { return 0; }
void mtk_wcn_cmb_sdio_pm_cb(unsigned int state, void *data) {}
void *mtk_wcn_cmb_sdio_pm_data;
unsigned int wifi_irq = 0xffffffff;

/* ---- connsys 日志 / coredump 设施（4.14 alarmtimer 依赖，已裁剪） ---- */
long connsys_log_read_to_user(void) { return 0; }
long connsys_dedicated_log_dump_emi(void) { return 0; }
long connsys_dedicated_log_flush_emi(void) { return 0; }
long connsys_dedicated_log_get_utc_time(void) { return 0; }
long connsys_dedicated_log_path_apsoc_deinit(void) { return 0; }
long connsys_dedicated_log_set_log_mode(void) { return 0; }
long connsys_log_alarm_disable(void) { return 0; }
long connsys_log_alarm_enable(void) { return 0; }
long connsys_log_blank_state_changed(void) { return 0; }
long connsys_log_deinit(void) { return 0; }
long connsys_log_get_buf_size(void) { return 0; }
long connsys_log_init(void) { return 0; }
long connsys_log_register_event_cb(void) { return 0; }
long wmt_alarm_cancel(void) { return 0; }
long wmt_alarm_start(void) { return 0; }

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("TB-J616F full port: residual external-symbol stubs");
