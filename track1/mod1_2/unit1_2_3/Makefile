# Out-of-Tree ARM64 Kbuild Makefile (Unit 1.2.3)
# Place at: ~/automotive-labs/mod1_2/unit1_2_3/Makefile

obj-m += mock_sensor.o

KDIR ?= $(HOME)/automotive-labs/buildroot/output/build/linux-6.12.27
CROSS_COMPILE ?= $(HOME)/automotive-labs/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-

all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) ARCH=arm64 CROSS_COMPILE=$(CROSS_COMPILE) clean
