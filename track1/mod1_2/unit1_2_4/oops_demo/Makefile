# Out-of-Tree ARM64 Kbuild Makefile for Oops Forensics Demo (Unit 1.2.4)
# Place at: ~/automotive-labs/mod1_2/unit1_2_4/oops_demo/Makefile

obj-m += oops_demo.o
ccflags-y := -g

KDIR ?= $(HOME)/automotive-labs/buildroot/output/build/linux-6.12.27
CROSS_COMPILE ?= $(HOME)/automotive-labs/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=$(CROSS_COMPILE) clean
