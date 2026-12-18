/*
 * Copyright (c) 2006-2018, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2021-01-13     RiceChen     the first version
 * 2023-04-30     Geo          modified for ArtInChip
 * 2025-01-20     Modified     modified for GT9271
 */

#ifndef __GT9271_H__
#define __GT9271_H__

#include "drivers/touch.h"
#include <aic_hal_gpio.h>
#include <aic_drv_gpio.h>

#define GT9271_ADDR_LEN       2
#define GT9271_REGITER_LEN    2
#define GT9271_MAX_TOUCH      10      /* GT9271 supports up to 10 touch points */
#define GT9271_POINT_INFO_NUM 8

#define GT9271_ADDRESS_HIGH 0x5D
#define GT9271_ADDRESS_LOW  0x14

/* GT9271 Register Definitions */
#define GT9271_COMMAND_REG  0x8040
#define GT9271_CONFIG_REG   0x8047
#define GT9271_MOD_SWT_REG  0x804D

#define GT9271_PRODUCT_ID   0x8140
#define GT9271_VENDOR_ID    0x814A
#define GT9271_READ_STATUS  0x814E

/* GT9271 supports 10 touch points */
#define GT9271_POINT1_REG   0x814F
#define GT9271_POINT2_REG   0x8157
#define GT9271_POINT3_REG   0x815F
#define GT9271_POINT4_REG   0x8167
#define GT9271_POINT5_REG   0x816F
#define GT9271_POINT6_REG   0x8177
#define GT9271_POINT7_REG   0x817F
#define GT9271_POINT8_REG   0x8187
#define GT9271_POINT9_REG   0x818F
#define GT9271_POINT10_REG  0x8197

#define GT9271_CHECK_SUM    0x80FF

#endif /* __GT9271_H__ */