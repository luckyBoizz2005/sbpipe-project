KDIR ?= $(HOME)/sbpipe-env/linux-6.12.122
ARCH := arm64
CROSS_COMPILE := aarch64-linux-gnu-

obj-m += sbpipe.o

.PHONY: all clean

all:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(CURDIR) modules

clean:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(CURDIR) clean
