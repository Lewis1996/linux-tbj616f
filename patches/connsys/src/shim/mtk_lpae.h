/* shim: vendor LPAE helpers - 4G mapping not used on this SoC (no DRAM above 4G) */
#ifndef __MTK_LPAE_H__
#define __MTK_LPAE_H__
#define MT_OVERFLOW_ADDR_START 0x100000000ULL
#define CROSS_OVERFLOW_ADDR_TRANSFER(phy_addr, size, ret) do { } while (0)
#define MAPPING_DRAM_ACCESS_ADDR(phy_addr) (phy_addr)
static inline unsigned int enable_4G(void) { return 0; }
#endif
