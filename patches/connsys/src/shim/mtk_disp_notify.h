#ifndef __TBJ_MTK_DISP_NOTIFY_H__
#define __TBJ_MTK_DISP_NOTIFY_H__
#include <linux/notifier.h>
#define MTK_DISP_EVENT_BLANK        1
#define MTK_DISP_BLANK_UNBLANK      0
#define MTK_DISP_BLANK_POWERDOWN    4
static inline int mtk_disp_notifier_register(const char *name,
					     struct notifier_block *nb)
{ return 0; }
static inline int mtk_disp_notifier_unregister(struct notifier_block *nb)
{ return 0; }
#endif
