/* TB-J616F 全量移植模块唯一入口。
 *
 * 顺序刻意与厂商 do_common_drv_init() 对齐：
 *   BTIF_init()                 注册 5.10 BTIF platform_driver（probe 里做硬件初始化）
 *   mtk_wcn_common_drv_init()   厂商 WMT_dev 入口：stp_drv_init() -> mtk_wcn_stp_init()
 *                               -> register_chrdev(/dev/stpwmt) -> wmt_lib_init()
 *                                  -> wmt_plat_init() -> wmt_core_init() -> 起 wmtd 线程
 * 上电/STP open 不会在加载时发生：它由 mtk_wcn_wmt_func_on() 投递到 wmtd worker，
 * 所以这里用可选的延时 work 触发，方便分阶段观察、也避免 init 期阻塞。
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/string.h>

#include "osal.h"
#include "wmt_core.h"
#include "wmt_lib.h"
#include "wmt_exp.h"   /* ENUM_WMTDRV_TYPE_T */

/* 5.10 BTIF 驱动的入口（static 已在 6.16 适配补丁里去掉） */
extern int BTIF_init(void);
extern void BTIF_exit(void);
/* 厂商 WMT 统一入口（wmt_dev.c:1832，原厂 EXPORT_SYMBOL） */
extern int mtk_wcn_common_drv_init(void);
extern void mtk_wcn_common_drv_exit(void);
/* 无 consys DTB 节点时补 12 段 reg 基址 + IC ops（tbj_plat_init.c） */
extern int tbj_plat_init(void);
extern void tbj_plat_deinit(void);
/* Android 上 HIF 配置由 wmt daemon 通过 /dev/stpwmt ioctl 下发，这里直接调用：
 *   wmt_lib_set_hif() 只填 gDevWmt.rWmtHifConf，**不会**置 WMT_OP_HIF_BIT；
 *   daemon 紧接着还会投一个 WMT_OPID_HIF_CONF 的 op（wmt_dev.c:880 那段），
 *   由 opfunc_hif_conf() 把配置拷进 gMtkWmtCtx 并置位。两步都必须做，
 *   否则 wmt_core_stp_init() 直接以 NO_HIF_INFO 返回。
 *   hifconf 低 4 位 = STP 模式，bit4-7 = FM 模式（WMT_FM_COMM=2 或 I2C=1）。 */
#define TBJ_STP_BTIF_FULL 0x03
#define TBJ_WMT_FM_COMM   0x02
#define TBJ_HIFCONF       ((TBJ_WMT_FM_COMM << 4) | TBJ_STP_BTIF_FULL)   /* 0x23 */

#define TBJ_WMTDRV_TYPE_BT   0
#define TBJ_WMTDRV_TYPE_WIFI 3

static int autopwr;          /* 0=不自动上电，1=上电后调 func_on */
module_param(autopwr, int, 0644);
MODULE_PARM_DESC(autopwr, "1 = auto func_on after init");

static int pwr_type = 0;     /* WMTDRV_TYPE_BT=0 / WIFI=3 */
module_param(pwr_type, int, 0644);
MODULE_PARM_DESC(pwr_type, "func_on type: 0=BT 3=WIFI");

static int pwr_delay_ms = 1500;
module_param(pwr_delay_ms, int, 0644);
MODULE_PARM_DESC(pwr_delay_ms, "delay before auto func_on (ms)");

static int tbj_rom_patch = 1;   /* 0 = 关闭注入，便于 A/B 对照 */
module_param(tbj_rom_patch, int, 0644);
MODULE_PARM_DESC(tbj_rom_patch, "inject MT6785 ROM patch info without WMT daemon");

static struct delayed_work tbj_pwr_work;
static int tbj_inited;

/* 把 wmt_lib_set_hif() 填好的 HIF 配置真正投递给 wmtd（等价 daemon 的
 * WMT_IOCTL_SET_STP_MODE 后半段），否则 gMtkWmtCtx.wmtInfoBit 缺 HIF 位。 */
static int tbj_wmt_hif_conf(void)
{
	P_OSAL_OP pOp;
	P_WMT_HIF_CONF pHif;
	MTK_WCN_BOOL bRet;

	pOp = wmt_lib_get_free_op();
	if (!pOp) {
		pr_err("tbj_conn: no free WMT op for HIF_CONF\n");
		return -ENOMEM;
	}

	pHif = wmt_lib_get_hif();
	osal_memcpy(&pOp->op.au4OpData[0], pHif, sizeof(WMT_HIF_CONF));
	pOp->op.opId = WMT_OPID_HIF_CONF;
	pOp->op.u4InfoBit = WMT_OP_HIF_BIT;
	pOp->signal.timeoutValue = 0;

	bRet = wmt_lib_put_act_op(pOp);
	pr_info("tbj_conn: WMT_OPID_HIF_CONF done, ret=%d (hifType=%d fm=%u)\n",
		bRet, pHif->hifType, (unsigned int)pHif->au4StrapConf[0]);

	return (bRet == MTK_WCN_BOOL_FALSE) ? -EIO : 0;
}

static void tbj_pwr_work_fn(struct work_struct *w)
{
	int ret;

	if (!autopwr)
		return;
	pr_info("tbj_conn: func_on(type=%d) start\n", pwr_type);
	ret = mtk_wcn_wmt_func_on(pwr_type);
	pr_info("tbj_conn: func_on(type=%d) ret=%d\n", pwr_type, ret);
}

static int __init tbj_conn_init(void)
{
	int ret;

	pr_info("tbj_conn: full port (WMT/STP + vendor BTIF) loading\n");

	ret = BTIF_init();
	pr_info("tbj_conn: BTIF_init ret=%d\n", ret);
	if (ret) {
		pr_err("tbj_conn: BTIF_init failed, abort\n");
		return ret;
	}

	/* 运行中的 DTB 没有 consys@18002000：手工注入 12 段 reg 与 IC ops，
	 * 让 wmt_plat_init() 里的 adie chipid 探测和后续 reg_ctrl 能真正执行。 */
	ret = tbj_plat_init();
	pr_info("tbj_conn: tbj_plat_init ret=%d\n", ret);
	if (ret) {
		pr_err("tbj_conn: platform base inject failed, rollback\n");
		BTIF_exit();
		return ret;
	}

	/* TBJ#12: Android 由 wmt_launcher ioctl(CONNSYS_SOC_HW_INIT) 注册 consys
	 * 平台驱动；Ubuntu 无该守护进程，这里直接调用，让 probe 绑定
	 * 18002000.consays 节点（g_pdev/IRQ 解析/conn_reg 走官方路径）。 */
	{
		extern int wmt_plat_consys_hw_init(void);
		int hw_ret = wmt_plat_consys_hw_init();
		pr_info("tbj_conn: wmt_plat_consys_hw_init ret=%d\n", hw_ret);
	}

	ret = mtk_wcn_common_drv_init();
	pr_info("tbj_conn: mtk_wcn_common_drv_init ret=%d\n", ret);
	if (ret) {
		pr_err("tbj_conn: WMT common drv init failed, rollback BTIF\n");
		BTIF_exit();
		return ret;
	}

	tbj_inited = 1;

	/* 配置 HIF + patch 名：Android 由 wmt daemon 下发，主线必须自己设 */
	ret = wmt_lib_set_hif(TBJ_HIFCONF);
	pr_info("tbj_conn: wmt_lib_set_hif(0x%x) ret=%d\n", TBJ_HIFCONF, ret);
	if (!ret) {
		ret = tbj_wmt_hif_conf();
		pr_info("tbj_conn: tbj_wmt_hif_conf ret=%d\n", ret);
	}
	ret = wmt_lib_set_patch_name((unsigned char *)"soc1_0_patch_mcu_2a_1_hdr.bin");
	pr_info("tbj_conn: wmt_lib_set_patch_name ret=%d\n", ret);

	/* ★ Android 基线（dmesg 实测）要求 AP 把 3 个 ROM patch memcpy 进 EMI，
	 * MCU 才会跑起来。厂商 mtk_wcn_soc_rom_patch_dwn() 从
	 * gDevWmt.pWmtRomPatchInfo[] 取文件名和 EMI offset；Android 上这张表由
	 * 用户态 WMT daemon 的 "srh_rom_patch" 命令填充，Linux 侧没有 daemon，
	 * 表恒 NULL -> 整个 ROM patch 下载被跳过 -> MCU 空转 -> BTIF 无回包。
	 * 这里直接注入，等价替代 daemon。
	 * addRess[0..2] = little-endian 的 EMI offset（见 wmt_ic_soc.c:3600）。 */
	if (tbj_rom_patch) {
		struct wmt_rom_patch_info pi;

		/* WMT(4)=mcu 必须最先设：wmt_ctrl_get_rom_patch_info() 检查
		 * pWmtRomPatchInfo[WMTDRV_TYPE_WMT]，为空就会去发 srh_rom_patch
		 * uplink 命令给不存在的 daemon 并返回 -1。 */
		memset(&pi, 0, sizeof(pi));
		pi.type = WMTDRV_TYPE_WMT;
		snprintf((char *)pi.patchName, sizeof(pi.patchName), "%s", "soc1_0_ram_mcu_2a_1_hdr.bin");
		pi.addRess[0] = 0x00; pi.addRess[1] = 0x00; pi.addRess[2] = 0x00;  /* 0x000000 */
		wmt_lib_set_rom_patch_info(&pi, WMTDRV_TYPE_WMT);

		pi.type = WMTDRV_TYPE_BT;
		snprintf((char *)pi.patchName, sizeof(pi.patchName), "%s", "soc1_0_ram_bt_2a_1_hdr.bin");
		pi.addRess[0] = 0x00; pi.addRess[1] = 0x00; pi.addRess[2] = 0x08;  /* 0x080000 */
		wmt_lib_set_rom_patch_info(&pi, WMTDRV_TYPE_BT);

		pi.type = WMTDRV_TYPE_WIFI;
		snprintf((char *)pi.patchName, sizeof(pi.patchName), "%s", "soc1_0_ram_wifi_2a_1_hdr.bin");
		pi.addRess[0] = 0x00; pi.addRess[1] = 0x00; pi.addRess[2] = 0x14;  /* 0x140000 */
		wmt_lib_set_rom_patch_info(&pi, WMTDRV_TYPE_WIFI);

		pr_info("tbj_conn: ROM patch info injected (mcu@0x0 bt@0x80000 wifi@0x140000)\n");
	}
	/* 拒绝热卸载：厂商拆解路径会死锁整机。让 rmmod 直接返回 "in use"，
	 * 而不是进了 exit 再挂死。要重载请 reboot。 */
	__module_get(THIS_MODULE);
	INIT_DELAYED_WORK(&tbj_pwr_work, tbj_pwr_work_fn);
	if (autopwr)
		schedule_delayed_work(&tbj_pwr_work, msecs_to_jiffies(pwr_delay_ms));

	pr_info("tbj_conn: init done (autopwr=%d type=%d)\n", autopwr, pwr_type);
	return 0;
}

static void __exit tbj_conn_exit(void)
{
	/* 实测：调用厂商 mtk_wcn_common_drv_exit() 会让 rmmod 永久阻塞
	 * （WMT_exit -> wmt_lib_deinit 等 wmtd 线程退出，而线程在等一个永不到来的事件），
	 * 整机除中断外冻结。这是 bring-up 模块，不需要热卸载：
	 * 直接返回，让内核在 reboot 时统一回收，避免再锁死设备。
	 */
	if (autopwr)
		cancel_delayed_work_sync(&tbj_pwr_work);
	pr_info("tbj_conn: exit skipped on purpose (no unload support); reboot to reset\n");
}
module_init(tbj_conn_init);
module_exit(tbj_conn_exit);
MODULE_LICENSE("GPL v2");
MODULE_DESCRIPTION("TB-J616F MT6785 CONNSYS full vendor-driver port (mainline 6.16)");
