/*
 * Copyright (C) 2026 ArtInChip Technology Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Parameter ids of the AT32F435 FOC_FAN firmware (foc_param.h).
 */

#ifndef FM_PARAM_IDS_H
#define FM_PARAM_IDS_H

#define FM_PID_B_PWM_FREQ        0x0001
#define FM_PID_B_DEADTIME        0x0002
#define FM_PID_B_MAX_DUTY        0x0003
#define FM_PID_B_VDC_NOM         0x0004
#define FM_PID_B_VIN_GAIN        0x0005
#define FM_PID_B_VBUS_GAIN       0x0006
#define FM_PID_B_I12V_GAIN       0x0007
#define FM_PID_B_I12V_OFF        0x0008
#define FM_PID_B_CUR_SHUNT       0x0009
#define FM_PID_B_CUR_AMP_GAIN    0x000A
#define FM_PID_B_OV              0x000D
#define FM_PID_B_UV              0x000E
#define FM_PID_B_OT              0x000F
#define FM_PID_B_LED_ENABLE      0x0011

#define FM_MOTOR_PID_OFF_ENABLE      0x01
#define FM_MOTOR_PID_OFF_POLE_PAIRS  0x02
#define FM_MOTOR_PID_OFF_DIR         0x03
#define FM_MOTOR_PID_OFF_CUR_FS      0x04
#define FM_MOTOR_PID_OFF_CUR_OFFSET  0x05
#define FM_MOTOR_PID_OFF_RS          0x09
#define FM_MOTOR_PID_OFF_LS          0x0A
#define FM_MOTOR_PID_OFF_I_LIMIT     0x0B
#define FM_MOTOR_PID_OFF_OC_TRIP     0x0C
#define FM_MOTOR_PID_OFF_ID_REF      0x0D
#define FM_MOTOR_PID_OFF_SPD_MIN     0x0E
#define FM_MOTOR_PID_OFF_SPD_MAX     0x0F
#define FM_MOTOR_PID_OFF_ACC         0x10
#define FM_MOTOR_PID_OFF_CUR_KP      0x11
#define FM_MOTOR_PID_OFF_CUR_KI      0x12
#define FM_MOTOR_PID_OFF_SPD_KP      0x13
#define FM_MOTOR_PID_OFF_SPD_KI      0x14
#define FM_MOTOR_PID_OFF_POS_SRC     0x15
#define FM_MOTOR_PID_OFF_HALL_OFF    0x16
#define FM_MOTOR_PID_OFF_ENC_CPR     0x17
#define FM_MOTOR_PID_OFF_ENC_DIR     0x18
#define FM_MOTOR_PID_OFF_ALIGN_CUR   0x19
#define FM_MOTOR_PID_OFF_ALIGN_MS    0x1A
#define FM_MOTOR_PID_OFF_OL_CUR      0x1B
#define FM_MOTOR_PID_OFF_OL_ACC      0x1C
#define FM_MOTOR_PID_OFF_CUR_SIGN    0x1D
#define FM_MOTOR_PID_OFF_PHASE_MAP   0x1E
#define FM_MOTOR_PID_OFF_HALL_DIR    0x1F
#define FM_MOTOR_PID_OFF_CTRL_MODE   0x20
#define FM_MOTOR_PID_OFF_IF_CUR      0x21
#define FM_MOTOR_PID_OFF_IF_FREQ     0x22
#define FM_MOTOR_PID_OFF_IF_ACC      0x23
#define FM_MOTOR_PID_OFF_VF_VOLT     0x24
#define FM_MOTOR_PID_OFF_VF_BOOST    0x25
#define FM_MOTOR_PID_OFF_DQ_ID       0x26
#define FM_MOTOR_PID_OFF_DQ_IQ       0x27
#define FM_MOTOR_PID_OFF_POS_KP      0x28
#define FM_MOTOR_PID_OFF_POS_MAX     0x29
#define FM_MOTOR_PID_OFF_POS_BAND    0x2A

#define FM_PID_M(motor, off)     ((uint16_t)(0x0100 + ((motor) & 1) * 0x0100 + (off)))

#define FM_PID_M1_CTRL_MODE      FM_PID_M(0, FM_MOTOR_PID_OFF_CTRL_MODE)
#define FM_PID_M1_ENABLE         FM_PID_M(0, FM_MOTOR_PID_OFF_ENABLE)
#define FM_PID_M1_DIR            FM_PID_M(0, FM_MOTOR_PID_OFF_DIR)
#define FM_PID_M1_POS_SRC        FM_PID_M(0, FM_MOTOR_PID_OFF_POS_SRC)
#define FM_PID_M1_ACC             FM_PID_M(0, FM_MOTOR_PID_OFF_ACC)

#define FM_PID_S_NODE_ID         0x0301
#define FM_PID_S_BAUD_CODE       0x0302
#define FM_PID_S_TELEM_MS        0x0303
#define FM_PID_S_FW_VERSION      0x0304
#define FM_PID_S_PROTO_VERSION   0x0305
#define FM_PID_S_FLASH_SEQ       0x0306
#define FM_PID_S_UPTIME_S        0x0307
#define FM_PID_S_FAULT_BOARD     0x0308

#endif /* FM_PARAM_IDS_H */
