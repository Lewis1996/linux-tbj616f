/* shim: vendor arm64 IO cast helper */
#ifndef __MT_IO_H__
#define __MT_IO_H__
#ifndef IOMEM
#define IOMEM(a) ((void __force __iomem *)((a)))
#endif
#endif
