/* Shared Kernel <-> Userspace ABI Header (Unit 1.2.1)
 * Included by BOTH mock_sensor.c (kernel C) and sensor_cli.cpp (userspace C++17).
 */
#ifndef MOCK_SENSOR_UAPI_H
#define MOCK_SENSOR_UAPI_H

#ifdef __KERNEL__
#include <linux/ioctl.h>
#include <linux/types.h>
typedef __u32 mock_u32;
#else
#include <stdint.h>
#include <sys/ioctl.h>
typedef uint32_t mock_u32;
#endif

struct mock_reading {
    mock_u32 seq;        /* Monotonically increasing sample sequence number */
    mock_u32 raw_value;  /* Synthetic sensor reading                        */
};

#define MOCK_SENSOR_IOC_MAGIC  'M'
/* Reset sequence counter back to 0 */
#define MOCK_SENSOR_IOC_RESET  _IO(MOCK_SENSOR_IOC_MAGIC, 1)
/* Set synthetic step increment (passes u32 value from userspace -> kernel) */
#define MOCK_SENSOR_IOC_SET_STEP _IOW(MOCK_SENSOR_IOC_MAGIC, 2, mock_u32)

#endif /* MOCK_SENSOR_UAPI_H */
