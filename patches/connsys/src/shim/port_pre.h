/* ============================================================
 * force-included compat prelude
 * vendor connectivity 4.14 / MTK -> mainline 6.16
 * ============================================================ */
#ifndef __TBJ_PORT_PRE_H__
#define __TBJ_PORT_PRE_H__

#include <linux/types.h>
#include <linux/string.h>
#include <linux/device.h>
#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/version.h>
#include <linux/time64.h>
#include <linux/ktime.h>
#include <linux/timekeeping.h>
#include <linux/timer.h>
#include <asm/cacheflush.h>
#include <asm/barrier.h>

/* [1b] 6.x renamed from_timer() -> timer_container_of().
 *      Vendor osal.h GET_HANDLER_DATA() still uses the old name. */
#ifndef from_timer
#define from_timer(var, callback_timer, timer_fieldname) \
	timer_container_of(var, callback_timer, timer_fieldname)
#endif

/* [1] 4.14 struct timeval / do_gettimeofday() removed in 6.x */
struct tbj_timeval {
	long tv_sec;
	long tv_usec;
};

static inline void tbj_gettimeofday(struct tbj_timeval *tv)
{
	struct timespec64 ts;

	ktime_get_real_ts64(&ts);
	tv->tv_sec = (long)ts.tv_sec;
	tv->tv_usec = (long)(ts.tv_nsec / 1000);
}

/* [2] arch/arm64 private dma cache ops are NOT exported to modules in 6.x,
 *     so perform the maintenance inline exactly like the kernel does.
 *     clean=1 -> dc civac (TX: write back + invalidate)
 *     clean=0 -> dc ivac  (RX: invalidate so CPU re-reads DMA data)
 */
static inline void tbj_dcache_maint(void *vaddr, size_t size, int clean)
{
	u64 ctr;
	unsigned long dline, p, end;

	asm volatile("mrs %0, ctr_el0" : "=r"(ctr));
	dline = 4UL << ((ctr >> 16) & 0xf);
	p = (unsigned long)vaddr & ~(dline - 1);
	end = ((unsigned long)vaddr + size + dline - 1) & ~(dline - 1);
	for (; p < end; p += dline) {
		if (clean)
			asm volatile("dc civac, %0" :: "r"(p) : "memory");
		else
			asm volatile("dc ivac, %0" :: "r"(p) : "memory");
	}
	dsb(sy);
	isb();
}

static inline void tbj_dma_flush_area(void *vaddr, size_t size)
{
	tbj_dcache_maint(vaddr, size, 1);
}

static inline void tbj_dma_inv_area(void *vaddr, size_t size)
{
	tbj_dcache_maint(vaddr, size, 0);
}

/* [3] dma_zalloc_coherent() removed in 5.0 */
static inline void *tbj_dma_zalloc_coherent(struct device *dev, size_t size,
					    dma_addr_t *dma_handle, gfp_t flag)
{
	void *p = dma_alloc_coherent(dev, size, dma_handle, flag);

	if (p)
		memset(p, 0, size);
	return p;
}

/* ============================================================
 * [4] MTK 平台私有 API 的垫片
 *     这些在主线内核里不存在；先用 no-op 顶上，
 *     功能等价实现留到上电链验证之后再做。
 * ============================================================ */

/* ioremap_nocache 在 5.6 之后并入 ioremap */
#ifndef ioremap_nocache
#define ioremap_nocache(addr, size) ioremap((addr), (size))
#endif

/* ============================================================
 * [5] CONNSYS EMI 线性地址访问器
 *     EMI 是 tbj_plat_init.c 用 alloc_pages() 分配出来的普通低端 DRAM，
 *     主线 6.16 的 ioremap() 拒绝映射 RAM（返回 NULL），厂商 4.14 允许。
 *     统一改成复用 page_address() 的线性地址；对应 iounmap 必须 no-op。
 * ============================================================ */
extern void *tbj_conn_emi_va(unsigned long phys, unsigned long len);
#define tbj_conn_emi_unmap(x) do { } while (0)

/* clk buffer（BB clock buffer）—— 主线无对应驱动 */
#ifndef CLK_BUF_CONN
#define CLK_BUF_CONN 0
#endif
#ifndef CLK_BUF_BT
#define CLK_BUF_BT 1
#endif
#ifndef CLK_BUF_WIFI
#define CLK_BUF_WIFI 2
#endif
#ifndef CLK_BUF_GPS
#define CLK_BUF_GPS 3
#endif
int tbj_clk_buf_ctrl(int id, int onoff);
#define KERNEL_clk_buf_ctrl(id, onoff) tbj_clk_buf_ctrl((int)(id), (int)(onoff)) /* patch9 */

/* PMIC LDO 直控接口（upmu）—— 主线走 regulator 框架，暂用 no-op */
#define KERNEL_pmic_ldo_vcn18_lp(...) (0)
#define KERNEL_pmic_ldo_vcn18_hp(...) (0)
#define KERNEL_pmic_ldo_vcn28_lp(...) (0)
#define KERNEL_pmic_ldo_vcn28_hp(...) (0)
#define KERNEL_pmic_ldo_vcn33_1_lp(...) (0)
#define KERNEL_pmic_ldo_vcn33_1_hp(...) (0)
#define KERNEL_pmic_ldo_vcn33_2_lp(...) (0)
#define KERNEL_pmic_ldo_vcn33_2_hp(...) (0)
#define KERNEL_pmic_set_vcn18_sw(...) (0)
#define KERNEL_pmic_set_vcn28_sw(...) (0)
#define KERNEL_pmic_set_vcn33_1_sw(...) (0)
#define KERNEL_pmic_set_vcn33_2_sw(...) (0)

#endif
