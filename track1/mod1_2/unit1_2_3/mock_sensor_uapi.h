/* Shared Kernel <-> Userspace ABI Header (Units 1.2.3 - 1.2.5)
 * Binary-compatible with Unit 1.2.2 struct mock_sample; adds locking-hazard IOCTLs.
 */
#ifndef MOCK_SENSOR_UAPI_H
#define MOCK_SENSOR_UAPI_H

#ifdef __KERNEL__
#include <linux/ioctl.h>
#include <linux/types.h>
typedef __u32 mock_u32;
typedef __u64 mock_u64;
#else
#include <stdint.h>
#include <sys/ioctl.h>
typedef uint32_t mock_u32;
typedef uint64_t mock_u64;
#endif

struct mock_sample {
    mock_u64 ktime_ns;   /* Scheduled hrtimer expiry (CLOCK_MONOTONIC ns)       */
    mock_u32 seq;        /* Monotonically increasing sample sequence number     */
    mock_u32 raw_value;  /* Synthetic sensor reading (read back from MMIO reg)  */
    mock_u32 overruns;   /* Cumulative dropped samples when ring was full       */
    mock_u32 reserved;   /* Explicit 8-byte alignment padding                   */
};

#define MOCK_SENSOR_IOC_MAGIC           'M'
#define MOCK_SENSOR_IOC_RESET           _IO(MOCK_SENSOR_IOC_MAGIC, 1)
/* BAD: Holds spin_lock_irqsave(&mdev->lock) while busy-waiting 8 ms via mdelay(8) */
#define MOCK_SENSOR_IOC_SPINLOCK_HAZARD _IO(MOCK_SENSOR_IOC_MAGIC, 2)
/* GOOD: Holds sleepable mutex (NOT the IRQ spinlock!) and sleeps 8 ms via msleep(8) */
#define MOCK_SENSOR_IOC_SAFE_WORK       _IO(MOCK_SENSOR_IOC_MAGIC, 3)

#endif /* MOCK_SENSOR_UAPI_H */
