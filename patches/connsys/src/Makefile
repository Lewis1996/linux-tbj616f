# Out-of-tree build for the TB-J616F CONNSYS (MT6631) driver.
#
# Usage:
#   make KDIR=/path/to/linux-6.16-tbj616f
#
# NOTE: this module must be built with GCC, not LLVM=1. LLVM's
# -fconserve-stack handling in this vendor-derived tree breaks the build.
ARCH ?= arm64
CROSS_COMPILE ?= aarch64-linux-gnu-
KDIR ?= ../../../linux
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(PWD) clean
