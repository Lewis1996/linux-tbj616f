/* ============================================================
 * tbj_plat_init.c — 在无 consys DTB 节点的情况下给厂商平台层喂基址
 *
 * 为什么需要
 *   mtk_wcn_get_consys_ic_ops() 走 of_match_node(apwmt_of_ids, of_node)，
 *   运行中的 DTB（ULF-btif，无 consys@18002000）匹配不到 ->
 *   wmt_consys_ic_ops 恒 NULL -> 后续 adie chipid 探测、reg_ctrl 全部跳过。
 *   conn_reg 同理，只在 mtk_wcn_consys_hw_probe() 里由 of_iomap 填充。
 *
 * 做法
 *   把原厂 mt6785.dts:2536 consys@18002000 的 12 段 reg 按
 *   consys_read_reg_from_dts() 的 of_iomap(node,0..11) 顺序硬编码 ioremap，
 *   填 conn_reg；再把 IC ops 指向内置的 consys_ic_ops_mt6785。
 *   这两步等效于“补上缺失的 DTB 节点”，但不动 DTB、不刷机。
 *
 * 与 probe_main.c 的区别：那个是独立验证模块，这个是正式移植入口的一环。
 * ============================================================ */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/slab.h>
#include <linux/mm.h>
#include <linux/gfp.h>
#include <linux/dma-mapping.h>
#include <linux/of_irq.h>
#include <linux/irq.h>
#include <linux/irqdomain.h>
#include <linux/string.h>
#include "wmt_plat.h"   /* CONSYS_EMI_ADDR_INFO */

/* 厂商 mt6785.c 把 mtk_wcn_emi_addr_info 定义为 static，不能直接 extern。
 * 用全局访问器：它走 wmt_consys_ic_ops（我们在 tbj_plat_init() 开头已注入）。
 * 不填这个结构，mtk_wcn_soc_rom_patch_dwn() 会看到 emi_size=0，
 * 打印 "The rom patch is too big to overflow on EMI" 并拒绝写入。 */
extern P_CONSYS_EMI_ADDR_INFO mtk_wcn_consys_soc_get_emi_phy_add(VOID);

/* CONNSYS BGF_EINT 是原厂 mt6785.dts:2536 consys@18002000 的第 0 个中断
 * （GIC_SPI 321, LEVEL_LOW）。主线 DTB 没有该节点，而平台层
 * consys_read_irq_info_from_dts() 依赖 pdev->dev.of_node 解析中断号，
 * g_pdev 为 NULL 时直接空指针崩溃 —— 这里给条后路：
 * 无节点就用它，Linux 虚拟中断号 = 32 + SPI。设 -1 可关闭兜底。 */
int tbj_consys_hwirq = 321;
module_param(tbj_consys_hwirq, int, 0644);
MODULE_PARM_DESC(tbj_consys_hwirq, "CONNSYS BGF_EINT GIC SPI number (default 321)");

/* ---- consys 中断映射兜底 ----------------------------------------------
 * SPARSE_IRQ 下没有 irq_desc 的号 request_irq() 直接返回 -EINVAL，所以不能
 * 把 "32 + SPI" 当 Linux 中断号硬塞。这里借 BTIF 节点（DTB 里真实存在、且
 * 走同一个 GIC）先拿到 GIC 的 irq_domain，再把 consys 的 SPI 显式映射出来。
 * 返回 >0 = virq；<0 = 失败。
 * --------------------------------------------------------------------- */
int tbj_map_consys_irq(int spi, unsigned int *irq_flag)
{
	struct device_node *np;
	struct irq_data *ird;
	struct irq_domain *dom;
	unsigned int base_irq, virq;

	np = of_find_compatible_node(NULL, NULL, "mediatek,mtk-btif");
	if (!np)
		np = of_find_compatible_node(NULL, NULL, "mediatek,btif");
	if (!np) {
		pr_err("tbj: no btif node in DT, cannot resolve GIC domain\n");
		return -ENODEV;
	}
	base_irq = irq_of_parse_and_map(np, 0);
	of_node_put(np);

	ird = base_irq ? irq_get_irq_data(base_irq) : NULL;
	dom = ird ? ird->domain : NULL;
	if (!dom) {
		pr_err("tbj: btif irq %u has no irq_domain\n", base_irq);
		return -ENODEV;
	}

	virq = irq_create_mapping(dom, 32 + spi);
	if (virq && irq_set_irq_type(virq, IRQ_TYPE_LEVEL_LOW) == 0) {
		pr_info("tbj: consys GIC_SPI %d -> virq %u hwirq %d (btif virq %u)\n",
			spi, virq, 32 + spi, base_irq);
		if (irq_flag)
			*irq_flag = IRQ_TYPE_LEVEL_LOW;
		return virq;
	}

	/* 上面的 hwirq 约定不对（不是 32+SPI），再试裸 SPI 号 */
	pr_warn("tbj: hwirq %d on %s failed, trying %d\n", 32 + spi,
		irq_domain_get_of_node(dom) ? irq_domain_get_of_node(dom)->name : "?",
		spi);
	virq = irq_create_mapping(dom, spi);
	if (virq && irq_set_irq_type(virq, IRQ_TYPE_LEVEL_LOW) == 0) {
		pr_info("tbj: consys raw SPI %d -> virq %u (btif virq %u)\n",
			spi, virq, base_irq);
		if (irq_flag)
			*irq_flag = IRQ_TYPE_LEVEL_LOW;
		return virq;
	}

	pr_err("tbj: cannot map consys SPI %d in domain %s\n", spi,
	       irq_domain_get_of_node(dom) ? irq_domain_get_of_node(dom)->name : "?");
	return -EINVAL;
}

/* 与 mtk_wcn_consys_hw.h 的 struct CONSYS_BASE_ADDRESS 完全一致：
 * 14 个 SIZE_T(unsigned long) 字段，顺序不可改。 */
struct tbj_conn_reg {
	unsigned long mcu_base;
	unsigned long ap_rgu_base;
	unsigned long topckgen_base;
	unsigned long spm_base;
	unsigned long mcu_conn_hif_on_base;
	unsigned long mcu_top_misc_off_base;
	unsigned long mcu_cfg_on_base;
	unsigned long mcu_cirq_base;
	unsigned long da_xobuf_base;
	unsigned long mcu_top_misc_on_base;
	unsigned long mcu_conn_hif_pdma_base;
	unsigned long ap_pccif4_base;
	unsigned long infra_ao_pericfg_base;
	unsigned long infracfg_reg_base;
};

extern struct tbj_conn_reg conn_reg;
extern void *wmt_consys_ic_ops;
extern char consys_ic_ops_mt6785[];

/* 厂商平台层的 EMI 基址（mtk_wcn_consys_hw.c:91，均 EXPORT_SYMBOL）
 * mtk_wcn_consys_hw_pwr_on() 第一行就判空，为 0 直接返回 -EMI_NOT_READY。 */
extern phys_addr_t gConEmiPhyBase;
extern unsigned long long gConEmiSize;

/* 原厂 consys-reserve-memory：size = 4MB。这里用 order=10 的 DMA32 连续页代替，
 * 只在 bring-up 阶段使用；正式方案应改为 DTB reserved-memory。 */
#define TBJ_EMI_ORDER   10
#define TBJ_EMI_SIZE    (1u << (TBJ_EMI_ORDER + PAGE_SHIFT))   /* 4 MiB */

#define TBJ_TOPCK_EMI_MAP       0x380   /* CONSYS_EMI_MAPPING_OFFSET */
#define TBJ_TOPCK_EMI_PERI_MAP  0x388   /* CONSYS_EMI_PERI_MAPPING_OFFSET */
#define TBJ_PERISYS_PHY         0x10003000UL

static struct page *tbj_emi_pages;
void *tbj_emi_va;
phys_addr_t tbj_emi_phys;

static const struct tbj_reg_desc {
	unsigned long phys;
	unsigned long size;
	const char *name;
} tbj_regs[12] = {
	{ 0x18002000UL, 0x1000, "CONN_MCU_CONFIG"   },
	{ 0x10007000UL, 0x0100, "TOP_RGU"           },
	{ 0x10001000UL, 0x1000, "INFRACFG_AO"       },
	{ 0x10006000UL, 0x1000, "SPM"               },
	{ 0x18007000UL, 0x1000, "CONN_HIF_ON"       },
	{ 0x180b1000UL, 0x1000, "CONN_TOP_MISC_OFF" },
	{ 0x180a3000UL, 0x1000, "CONN_MCU_CFG_ON"   },
	{ 0x180a5000UL, 0x0800, "CONN_MCU_CIRQ"     },
	{ 0x180c1000UL, 0x1000, "CONN_TOP_MISC_ON"  },
	{ 0x18004000UL, 0x1000, "CONN_HIF_PDMA"     },
	{ 0x1024c000UL, 0x0040, "AP_PCCIF4"         },
	{ 0x10003000UL, 0x1000, "INFRA_AO_PERICFG"  },
};

static void __iomem *tbj_bases[12];
static int tbj_plat_ready;

/* 分配 CONNSYS EMI（等效原厂 reserved-memory），并写好两处 remap 寄存器。
 * 必须在 mtk_wcn_consys_hw_pwr_on() 之前完成，否则被 EMI_NOT_READY 拦下。 */
static int tbj_emi_alloc(void)
{
	void __iomem *topck;
	unsigned long long phys;

	if (gConEmiPhyBase) {
		pr_info("tbj_conn: EMI already set by others (0x%pa), keep it\n",
			&gConEmiPhyBase);
		return 0;
	}

	tbj_emi_pages = alloc_pages(GFP_KERNEL | GFP_DMA32 | __GFP_ZERO |
				    __GFP_NORETRY | __GFP_NOWARN, TBJ_EMI_ORDER);
	if (!tbj_emi_pages) {
		pr_err("tbj_conn: alloc %u bytes EMI failed (DMA32 order=%d)\n",
		       TBJ_EMI_SIZE, TBJ_EMI_ORDER);
		return -ENOMEM;
	}
	phys = page_to_phys(tbj_emi_pages);
	tbj_emi_va = page_address(tbj_emi_pages);
	tbj_emi_phys = (phys_addr_t)phys;

	gConEmiPhyBase = (phys_addr_t)phys;
	gConEmiSize = TBJ_EMI_SIZE;
	pr_info("tbj_conn: EMI 4MiB phys=0x%llx va=%p\n", phys, tbj_emi_va);

	topck = (void __iomem *)conn_reg.topckgen_base;
	if (!topck) {
		pr_err("tbj_conn: topckgen base null, skip remap\n");
		return 0;
	}
	/* CONSYS_EMI_MAPPING = gConEmiPhyBase，寄存器存 (phys >> 16) */
	writel((u32)((phys >> 16) & 0xfffff), topck + TBJ_TOPCK_EMI_MAP);
	/* PERISYS 固定指向 0x10003000 */
	writel((u32)(TBJ_PERISYS_PHY >> 16), topck + TBJ_TOPCK_EMI_PERI_MAP);
	pr_info("tbj_conn: remap 380=%08x 388=%08x\n",
		readl(topck + TBJ_TOPCK_EMI_MAP),
		readl(topck + TBJ_TOPCK_EMI_PERI_MAP));

	/* Android 基线：EMI 4MiB，buildtime offsets 见 mt6785.h(0x68300/310/320)。
	 * phys 是动态分配的，但 CONNSYS 通过 remap 寄存器寻址，等价。 */
	{
		P_CONSYS_EMI_ADDR_INFO emi = mtk_wcn_consys_soc_get_emi_phy_add();
		if (emi) {
			emi->emi_ap_phy_addr = (UINT32)phys;
			emi->emi_size = (UINT32)TBJ_EMI_SIZE;
			emi->emi_ram_bt_buildtime_offset   = 0x68300;
			emi->emi_ram_wifi_buildtime_offset = 0x68310;
			emi->emi_ram_mcu_buildtime_offset  = 0x68320;
			pr_info("tbj_conn: emi_addr_info phys=0x%x size=0x%x\n",
				emi->emi_ap_phy_addr, emi->emi_size);
		} else {
			pr_err("tbj_conn: emi_addr_info accessor returned NULL!\n");
		}
	}

	/* EMI 必须清零（厂商 probe 里的 memset_io 我们同样绕过了） */
	memset(tbj_emi_va, 0, TBJ_EMI_SIZE);
	return 0;
}

/* 主线 6.16 的 ioremap() 拒绝对普通 DRAM（EMI 为 alloc_pages 得到的低端 RAM）
 * 建立映射，厂商 4.14 代码里所有针对 EMI 的 ioremap 都会返回 NULL。
 * 这里直接返回 tbj_emi_alloc() 已持有的线性映射地址；调用方不要 iounmap。
 * 返回 NULL 表示 phys/len 不在本次分配的 4 MiB EMI 范围内。 */
void *tbj_conn_emi_va(unsigned long phys, unsigned long len)
{
	unsigned long off;

	if (!tbj_emi_va || phys < tbj_emi_phys) {
		pr_err("tbj_conn: EMI va unavailable (phys=0x%lx base=0x%pa va=%p)\n",
		       phys, &tbj_emi_phys, tbj_emi_va);
		return NULL;
	}
	off = phys - tbj_emi_phys;
	if (off + len > TBJ_EMI_SIZE) {
		pr_err("tbj_conn: EMI map out of range off=0x%lx len=0x%lx\n",
		       off, len);
		return NULL;
	}
	return (void *)((unsigned char *)tbj_emi_va + off);
}

int tbj_plat_init(void)
{
	int i;

	if (tbj_plat_ready)
		return 0;

	wmt_consys_ic_ops = (void *)consys_ic_ops_mt6785;
	pr_info("tbj_conn: consys ic ops -> %p\n", wmt_consys_ic_ops);

	for (i = 0; i < 12; i++) {
		tbj_bases[i] = ioremap(tbj_regs[i].phys, tbj_regs[i].size);
		if (!tbj_bases[i]) {
			pr_err("tbj_conn: ioremap[%d] %s 0x%08lx FAILED\n",
			       i, tbj_regs[i].name, tbj_regs[i].phys);
			while (--i >= 0)
				iounmap(tbj_bases[i]);
			return -ENOMEM;
		}
	}

	conn_reg.mcu_base               = (unsigned long)tbj_bases[0];
	conn_reg.ap_rgu_base            = (unsigned long)tbj_bases[1];
	conn_reg.topckgen_base          = (unsigned long)tbj_bases[2];
	conn_reg.spm_base               = (unsigned long)tbj_bases[3];
	conn_reg.mcu_conn_hif_on_base   = (unsigned long)tbj_bases[4];
	conn_reg.mcu_top_misc_off_base  = (unsigned long)tbj_bases[5];
	conn_reg.mcu_cfg_on_base        = (unsigned long)tbj_bases[6];
	conn_reg.mcu_cirq_base          = (unsigned long)tbj_bases[7];
	conn_reg.mcu_top_misc_on_base   = (unsigned long)tbj_bases[8];
	conn_reg.mcu_conn_hif_pdma_base = (unsigned long)tbj_bases[9];
	conn_reg.ap_pccif4_base         = (unsigned long)tbj_bases[10];
	conn_reg.infra_ao_pericfg_base  = (unsigned long)tbj_bases[11];

	tbj_plat_ready = 1;
	pr_info("tbj_conn: conn_reg filled 12/12 (no DTB consys node)\n");

	if (tbj_emi_alloc())
		pr_err("tbj_conn: EMI alloc failed -> pwr_on will be blocked\n");

	return 0;
}

void tbj_plat_deinit(void)
{
	int i;

	if (!tbj_plat_ready)
		return;
	for (i = 0; i < 12; i++) {
		if (tbj_bases[i]) {
			iounmap(tbj_bases[i]);
			tbj_bases[i] = NULL;
		}
	}
	if (tbj_emi_pages) {
		__free_pages(tbj_emi_pages, TBJ_EMI_ORDER);
		tbj_emi_pages = NULL;
		tbj_emi_va = NULL;
	}
	tbj_plat_ready = 0;
}
