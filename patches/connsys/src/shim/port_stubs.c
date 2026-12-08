/* ============================================================
 * 主线缺失的 MTK 平台接口：最小实现
 * 补丁 #9：clk_buf_ctrl 真实实现（XO_WCN 使能，2026-11-11）
 *   Android 路径: mtk_wcn_consys_hw_reg_ctrl → consys_clock_buffer_ctrl
 *     → clk_buf_ctrl(CLK_BUF_CONN, FORCE_ON)
 *       = pwrap DCXO_ENABLE 清 bit1 (退出 HW SRCLKEN 模式)
 *       + PMIC CW00_CLR(0x78C)<-0x18 (清 EXTBUF2_MODE bits[4:3])
 *       + PMIC CW00_SET(0x78A)<-0x20 (置 EXTBUF2_EN_M bit5)
 *   寄存器依据: kernel_xiaomi_mt6785 clkbuf_v1/mt6785/mtk_clkbuf_hw.c
 *     + include/linux/mfd/mt6359/registers.h（CW00=0x788/SET=0x78A/CLR=0x78C）
 *   PMIC 访问走 mainline pwrap 驱动的 regmap（1000d000.pwrap，
 *   MT6359 MFD 同源，/sys/kernel/debug/regmap/1000d000.pwrap 可对照）。
 *   ⚠ 不能用 /dev/mem 裸 WACS2：与内核驱动并发会读到假值。
 * ============================================================ */
#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/io.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>

/* ---- pwrap wrapper 侧寄存器（AP 物理地址） ---- */
#define TBJ_PWRAP_PHYS       0x1000d000u
#define TBJ_REG_DCXO_ENABLE  0x190u    /* pwrap+0x190 */
#define TBJ_DCXO_CONN_EN     0x2u      /* bit1: DCXO_CONN_ENABLE(HW SRCLKEN 模式) */

/* ---- MT6359 PMIC DCXO 寄存器（字节地址，走 regmap） ---- */
#define TBJ_PMIC_CW00        0x0788
#define TBJ_PMIC_CW00_SET    0x078A
#define TBJ_PMIC_CW00_CLR    0x078C
#define TBJ_EXTBUF2_MODE     0x18u     /* CW00[4:3] EXTBUF2_MODE mask */
#define TBJ_EXTBUF2_EN_M     0x20u     /* CW00[5]   EXTBUF2_EN_M */

static void __iomem *tbj_dcxo_en_iomem;
static struct regmap *tbj_pmic_regmap;

static struct regmap *tbj_pmic_regmap_get(void)
{
	struct device *dev;

	if (tbj_pmic_regmap)
		return tbj_pmic_regmap;

	dev = bus_find_device_by_name(&platform_bus_type, NULL,
				      "1000d000.pwrap");
	if (!dev) {
		pr_info("tbj-port: clkbuf: pwrap platform device not found\n");
		return NULL;
	}
	tbj_pmic_regmap = dev_get_regmap(dev, NULL);
	put_device(dev);
	pr_info("tbj-port: clkbuf: pmic regmap = %p\n", tbj_pmic_regmap);
	return tbj_pmic_regmap;
}

static void __iomem *tbj_dcxo_iomem_get(void)
{
	if (!tbj_dcxo_en_iomem)
		tbj_dcxo_en_iomem =
			ioremap(TBJ_PWRAP_PHYS + TBJ_REG_DCXO_ENABLE, 0x4);
	return tbj_dcxo_en_iomem;
}

/* id: CLK_BUF_CONN=0, onoff: 1=FORCE_ON 0=FORCE_OFF */
int tbj_clk_buf_ctrl(int id, int onoff)
{
	struct regmap *rm;
	void __iomem *p;
	u32 v = 0, cw_before = 0, cw_after = 0;
	int on = !!onoff;

	if (id != 0) {
		pr_debug("tbj-port: clk_buf_ctrl(id=%d, on=%d) not implemented\n",
			 id, onoff);
		return 1;
	}

	rm = tbj_pmic_regmap_get();
	p = tbj_dcxo_iomem_get();

	if (rm)
		regmap_read(rm, TBJ_PMIC_CW00, &cw_before);

	if (p) {
		v = readl(p);
		writel(v & ~TBJ_DCXO_CONN_EN, p);   /* 退出 DCXO HW 模式 */
		pr_info("tbj-port: clkbuf: DCXO_ENABLE 0x%08x -> 0x%08x\n",
			v, readl(p));
	}

	if (rm) {
		if (on) {
			regmap_write(rm, TBJ_PMIC_CW00_CLR, TBJ_EXTBUF2_MODE);
			regmap_write(rm, TBJ_PMIC_CW00_SET, TBJ_EXTBUF2_EN_M);
		} else {
			regmap_write(rm, TBJ_PMIC_CW00_CLR,
				     TBJ_EXTBUF2_MODE | TBJ_EXTBUF2_EN_M);
		}
		regmap_read(rm, TBJ_PMIC_CW00, &cw_after);
		pr_info("tbj-port: clkbuf: XO_WCN(%s) CW00 0x%04x -> 0x%04x "
			"(EN_M=%d mode=%d)\n",
			on ? "on" : "off", cw_before, cw_after,
			(cw_after >> 5) & 1, (cw_after >> 3) & 3);
		return 1;
	}

	pr_info("tbj-port: clkbuf: regmap unavailable, PMIC untouched\n");
	return 1;
}
EXPORT_SYMBOL(tbj_clk_buf_ctrl);

/* 兼容导出：保持 clk_buf_ctrl 符号（int 形参，供外部/调试调用） */
int clk_buf_ctrl(int id, int onoff)
{
	return tbj_clk_buf_ctrl(id, onoff);
}
EXPORT_SYMBOL(clk_buf_ctrl);

void clk_buf_get_swctrl_status(void *status)
{
	if (status)
		memset(status, 0, sizeof(int));
}
EXPORT_SYMBOL(clk_buf_get_swctrl_status);

/* ---- wmt 依赖的少量外部符号（后续接真实现） ---- */
/* 注意：以下 4 个符号在全量工程里由 core 层提供真实实现，不能再打桩：
 *   wmt_lib_trigger_assert / wmt_lib_get_drv_status        (wmt_lib.c)
 *   mtk_wcn_soc_rom_patch_dwn / mtk_wcn_soc_restore_wifi_cal_result (wmt_ic_soc.c)
 */
/* wmt_alarm.c 依赖 4.14 enum alarmtimer_restart / struct alarm（6.16 已移除），
 * 属可选的定时唤醒功能，这里桩化；核心上电/STP 流程不依赖它。 */
int wmt_alarm_init(void) { return 0; }
void wmt_alarm_deinit(void) {}
/* 以下符号现在由新增的真实源文件提供，勿再打桩：
 *   fw_log_wmt_{init,deinit}                    (fw_log_wmt.c)
 *   wmt_plat_{audio_ctrl,eirq_ctrl,gpio_ctrl,get_comm_if_type} (wmt_plat_alps.c)
 *   mtk_wcn_dump_util_destroy                  (mtk_wcn_dump_util.c)
 *   mtk_wcn_wmt_chipid_query                   (common_detect/mtk_wcn_stub_alps.c)
 */
void _ring_read_commit(void *r) {}
void _ring_write_commit(void *r) {}
void connectivity_export_show_stack(void *t) {}
void _ring_segment_prepare(void *r) {}
void _ring_segment_prepare_item(void *r) {}
void connectivity_export_dump_thread_state(void *t) {}
int connsys_dedicated_log_path_apsoc_init(unsigned long long *base,
					  void *param, void *irq)
{
	return 0;
}
void connsys_dedicated_log_set_ap_state(int state) {}
int ring_init(void *r, unsigned long a, unsigned long b) { return 0; }
void ring_overwrite_prepare(void *r) {}
void ring_read_prepare(void *r) {}

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("tbj616f connectivity port stubs (patch9: real clk_buf_ctrl)");
