/* Shared Kernel <-> Userspace ABI Header (Unit 1.2.2)
 * Adds CLOCK_MONOTONIC kernel timestamp + overrun counter.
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
    mock_u32 raw_value;  /* Synthetic sensor reading (read back from MMIO reg!) */
    mock_u32 overruns;   /* Cumulative dropped samples when ring was full       */
    mock_u32 reserved;   /* Explicit 8-byte alignment padding                   */
};

#define MOCK_SENSOR_IOC_MAGIC   'M'
#define MOCK_SENSOR_IOC_RESET   _IO(MOCK_SENSOR_IOC_MAGIC, 1)

#endif /* MOCK_SENSOR_UAPI_H */
