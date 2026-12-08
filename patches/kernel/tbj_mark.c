// SPDX-License-Identifier: GPL-2.0-only
/*
 * TB-J616F bring-up aid: paint progress bands straight into the boot
 * framebuffer.  This device has no usable serial console, so the panel is
 * the only place a very early failure can leave evidence behind.
 *
 * Only valid after paging_init(), i.e. once the linear mapping exists.
 */
#include <linux/io.h>
#include <linux/types.h>

#include <asm/cacheflush.h>
#include <asm/memory.h>

#define TBJ_FB_PHYS	0x7cf50000UL
#define TBJ_FB_WIDTH	1200
#define TBJ_BAND_ROW0	700
#define TBJ_BAND_STEP	80
#define TBJ_BAND_H	80

void tbj_kmark(int idx, u32 colour)
{
	void __iomem *base = __phys_to_virt(TBJ_FB_PHYS);
	unsigned long start = (unsigned long)base +
			      (TBJ_BAND_ROW0 + idx * TBJ_BAND_STEP) *
			      TBJ_FB_WIDTH * 4;
	u32 __iomem *p = (u32 __iomem *)start;
	int y, x;

	for (y = 0; y < TBJ_BAND_H; y++) {
		for (x = 0; x < TBJ_FB_WIDTH; x++)
			__raw_writel(colour, p + x);
		p += TBJ_FB_WIDTH;
	}
	dcache_clean_poc(start, (unsigned long)p);
}
EXPORT_SYMBOL_GPL(tbj_kmark);
