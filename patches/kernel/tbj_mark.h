/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_TBJ_MARK_H
#define _LINUX_TBJ_MARK_H

#include <linux/types.h>

#ifdef CONFIG_ARM64
void tbj_kmark(int idx, u32 colour);
#else
static inline void tbj_kmark(int idx, u32 colour) { }
#endif

#endif /* _LINUX_TBJ_MARK_H */
