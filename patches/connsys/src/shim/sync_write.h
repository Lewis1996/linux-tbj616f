/* shim: vendor sync write macros (identical semantics) */
#ifndef _MT_SYNC_WRITE_H
#define _MT_SYNC_WRITE_H
#include <linux/io.h>
#include <asm/barrier.h>

#define mt_reg_sync_writel(v, a) do { __raw_writel((v), (void __force __iomem *)((a))); mb(); } while (0)
#define mt_reg_sync_writew(v, a) do { __raw_writew((v), (void __force __iomem *)((a))); mb(); } while (0)
#define mt_reg_sync_writeb(v, a) do { __raw_writeb((v), (void __force __iomem *)((a))); mb(); } while (0)
#ifdef CONFIG_64BIT
#define mt_reg_sync_writeq(v, a) do { __raw_writeq((v), (void __force __iomem *)((a))); mb(); } while (0)
#endif
static inline void mt65xx_reg_sync_writel(unsigned int v, unsigned int a) { mt_reg_sync_writel(v, a); }
static inline void mt65xx_reg_sync_writew(unsigned short v, unsigned int a) { mt_reg_sync_writew(v, a); }
static inline void mt65xx_reg_sync_writeb(unsigned char v, unsigned int a) { mt_reg_sync_writeb(v, a); }
#endif
