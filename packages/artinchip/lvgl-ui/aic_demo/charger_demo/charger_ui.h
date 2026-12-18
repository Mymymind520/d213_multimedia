/*
 * Copyright (C) 2022-2024, ArtInChip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors:  Ning Fang <ning.fang@artinchip.com>
 */

#ifndef METER_UI_H
#define METER_UI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

#define SW3538_I2C_ADDR_7BIT             0x3Cu

#define SW3538_PORT_USB_A                0x01u
#define SW3538_PORT_USB_C                0x02u

#define SW3538_REG_VERSION               0x00u
#define SW3538_REG_MAX_POWER             0x02u
#define SW3538_REG_DAC_VOL_LOW           0x05u
#define SW3538_REG_DAC_VOL_HIGH          0x06u
#define SW3538_REG_CH1_CURRENT_LIMIT     0x07u
#define SW3538_REG_CH2_CURRENT_LIMIT     0x08u
#define SW3538_REG_QC_STATUS             0x09u
#define SW3538_REG_SYS_STATUS0           0x0Au
#define SW3538_REG_SYS_STATUS1           0x0Du
#define SW3538_REG_IIC_ENABLE            0x10u
#define SW3538_REG_SYS_CTRL0             0x11u
#define SW3538_REG_SYS_CTRL1             0x13u
#define SW3538_REG_SYS_CTRL2             0x14u
#define SW3538_REG_FORCE_OP_ENABLE       0x15u
#define SW3538_REG_FORCE_OP0             0x16u
#define SW3538_REG_FORCE_OP1             0x17u
#define SW3538_REG_FORCE_OP2             0x18u
#define SW3538_REG_FORCE_OP3             0x19u
#define SW3538_REG_INT_STATUS            0x20u
#define SW3538_REG_INT_ENABLE            0x28u
#define SW3538_REG_FORCE_CH1_CURRENT     0x38u
#define SW3538_REG_FORCE_CH2_CURRENT     0x39u
#define SW3538_REG_ADC_CONFIG            0x40u
#define SW3538_REG_ADC_DATA_LOW          0x41u
#define SW3538_REG_ADC_DATA_HIGH         0x42u
#define SW3538_REG_NTC_CURRENT_STATUS    0x44u
#define SW3538_REG_PD_CMD_CTRL           0x47u
#define SW3538_REG_EXT_MOS_SETTING       0x107u
#define SW3538_REG_SINGLE_FAIL_SETTING   0x10Cu
#define SW3538_REG_TEMP_SETTING          0x10Du
#define SW3538_REG_VIN_THRESHOLD         0x10Eu
#define SW3538_REG_NO_LOAD_SETTING0      0x10Fu
#define SW3538_REG_NO_LOAD_SETTING1      0x110u
#define SW3538_REG_OFFSET_SETTING        0x112u
#define SW3538_REG_LINE_COMP_OFFSET      0x113u
#define SW3538_REG_DPDM_CURRENT_SETTING  0x114u
#define SW3538_REG_DUAL_PORT_SETTING     0x115u
#define SW3538_REG_DPDM_PROTOCOL_SETTING0 0x116u
#define SW3538_REG_DPDM_PROTOCOL_SETTING1 0x117u
#define SW3538_REG_DPDM_PROTOCOL_SETTING2 0x118u
#define SW3538_REG_DPDM_PROTOCOL_SETTING3 0x119u
#define SW3538_REG_DPDM_PROTOCOL_SETTING4 0x11Au
#define SW3538_REG_PORT_PROTOCOL_SETTING 0x11Bu
#define SW3538_REG_PD_PROTOCOL_SETTING0  0x120u
#define SW3538_REG_PD_PROTOCOL_SETTING1  0x122u
#define SW3538_REG_PD_PROTOCOL_SETTING2  0x124u
#define SW3538_REG_PD_PROTOCOL_SETTING3  0x125u
#define SW3538_REG_PD_PROTOCOL_SETTING4  0x126u
#define SW3538_REG_PD_PROTOCOL_SETTING5  0x127u
#define SW3538_REG_PD_PROTOCOL_SETTING6  0x128u
#define SW3538_REG_PD_PROTOCOL_SETTING7  0x129u
#define SW3538_REG_PD_PROTOCOL_SETTING8  0x12Au
#define SW3538_REG_PD_PROTOCOL_SETTING9  0x12Bu
#define SW3538_REG_PD_PROTOCOL_SETTING10 0x12Cu
#define SW3538_REG_PD_PROTOCOL_SETTING12 0x12Eu
#define SW3538_REG_PD_PROTOCOL_SETTING13 0x12Fu
#define SW3538_REG_PD_PROTOCOL_SETTING15 0x131u
#define SW3538_REG_PD_PROTOCOL_SETTING16 0x132u
#define SW3538_REG_PD_PROTOCOL_SETTING17 0x133u
#define SW3538_REG_PD_PROTOCOL_SETTING18 0x134u
#define SW3538_REG_PD_PROTOCOL_SETTING19 0x135u
#define SW3538_REG_PD_PROTOCOL_SETTING21 0x137u
#define SW3538_REG_PD_VID0               0x138u
#define SW3538_REG_PD_VID1               0x139u
#define SW3538_REG_PD_BCDDEVICE0         0x13Au
#define SW3538_REG_PD_BCDDEVICE1         0x13Bu
#define SW3538_REG_PD_PID0               0x13Cu
#define SW3538_REG_PD_PID1               0x13Du
#define SW3538_REG_PD_SVID0              0x13Eu
#define SW3538_REG_PD_SVID1              0x13Fu

#define SW3538_DEBUG_DPDM_REG_COUNT      5u

typedef enum {
    DISABLE = 0, 
    ENABLE = !DISABLE
} FunctionalState;

#define IS_FUNCTIONAL_STATE(STATE) (((STATE) == DISABLE) || ((STATE) == ENABLE))

typedef enum
{
    BSP_I2C_OK = 0,
    BSP_I2C_ERR_PARAM,
    BSP_I2C_ERR_BUSY,
    BSP_I2C_ERR_TIMEOUT,
    BSP_I2C_ERR_NACK,
    BSP_I2C_ERR_BUS,
    BSP_I2C_ERR_HW
} BSP_I2C_Status_t;

typedef enum
{
    SW3538_OK = 0,
    SW3538_ERR_PARAM,
    SW3538_ERR_TIMEOUT,
    SW3538_ERR_I2C,
    SW3538_ERR_NACK,
    SW3538_ERR_BUS,
    SW3538_ERR_DATA
} SW3538_Status_t;

typedef enum
{
    SW3538_IIC_EN = 0,
    SW3538_IIC_H_REG,
    SW3538_IIC_L_REG
} SW3538_IicMode_t;

typedef enum
{
    SW3538_ADC_IOUT_USB_C = 1,
    SW3538_ADC_IOUT_USB_A = 2,
    SW3538_ADC_VOUT = 5,
    SW3538_ADC_VIN = 6,
    SW3538_ADC_TEMPERATURE = 7
} SW3538_ADCType_t;

typedef struct
{
    uint8_t qc_status_raw;
    uint8_t sys_status1_raw;
    uint8_t comm_status;
    uint8_t pd_version_code;
    uint8_t sub_protocol_code;
    uint8_t has_pd;
    uint8_t has_sub_protocol;
    const char *pd_version_name;
    const char *sub_protocol_name;
} SW3538_ProtocolDecoded_t;

typedef struct
{
    uint8_t dpdm_protocol_setting[SW3538_DEBUG_DPDM_REG_COUNT];
    uint8_t port_protocol_setting;
    uint16_t pd_vid;
    uint16_t pd_pid;
    uint16_t pd_svid;
    uint8_t dpdm_valid;
    uint8_t port_valid;
    uint8_t pd_id_valid;
    SW3538_Status_t last_status;
} SW3538_DebugRegs_t;

typedef struct
{
    uint8_t version;
    uint8_t max_power_reg;
    uint8_t sys_status0_raw;
    uint8_t sys_status1_raw;
    uint8_t int_status_raw;
    uint8_t ntc_status_raw;
    int32_t vin_mv;
    int32_t vout_mv;
    int32_t iout_usba_ma;
    int32_t iout_usbc_ma;
    int32_t temp_c;
    int32_t pout_usba_mw;
    int32_t pout_usbc_mw;
    int32_t pout_total_mw;
    SW3538_ProtocolDecoded_t protocol;
    SW3538_DebugRegs_t debug_regs;
} SW3538_RuntimeSnapshot_t;

#define SW3538_NTC_R25              100000.0f
#define SW3538_NTC_BETA             3950.0f

typedef struct
{
    uint8_t protocol_number;
    const char *protocol_name;
} SW3538_ProtocolInfo_t;

SW3538_Status_t SW3538_Init(uint8_t *version);
SW3538_Status_t SW3538_ReadReg8(uint16_t reg, uint8_t *value);
SW3538_Status_t SW3538_WriteReg8(uint16_t reg, uint8_t value);
SW3538_Status_t SW3538_ReadReg16(uint16_t low_reg, uint16_t *value);

SW3538_Status_t SW3538_GetVersion(uint8_t *version);
SW3538_Status_t SW3538_GetMaxPower(uint8_t *max_power);
SW3538_Status_t SW3538_GetDacVoltage(uint16_t *dac_voltage);
SW3538_Status_t SW3538_GetChannelCurrentLimit(uint8_t channel, uint16_t *current_limit_ma);
SW3538_Status_t SW3538_GetChannelCurrentLimitRaw(uint8_t channel, uint8_t *raw_reg);
SW3538_Status_t SW3538_SetChannelCurrentLimit(uint8_t channel, uint16_t current_limit_ma, uint8_t *raw_reg);
SW3538_Status_t SW3538_GetForceChannelCurrentRaw(uint8_t channel, uint8_t *raw_value);
SW3538_Status_t SW3538_SetForceChannelCurrentRaw(uint8_t channel, uint8_t raw_value);
SW3538_Status_t SW3538_GetQcStatus(uint8_t *qc_status);
SW3538_Status_t SW3538_GetSysStatus0(uint8_t *sys_status0);
SW3538_Status_t SW3538_GetSysStatus1Raw(uint8_t *sys_status1);
SW3538_Status_t SW3538_GetIntStatus(uint8_t *int_status);
SW3538_Status_t SW3538_IicEnable(SW3538_IicMode_t mode);
SW3538_Status_t SW3538_ForceOpEnable(void);
SW3538_Status_t SW3538_SetAdcEnable(FunctionalState state);
SW3538_Status_t SW3538_GetCommStatus(uint8_t *comm_status);
SW3538_Status_t SW3538_SetAdcConfig(SW3538_ADCType_t type);
SW3538_Status_t SW3538_GetAdcRaw(uint16_t *raw);
SW3538_Status_t SW3538_GetNtcCurrentStatus(uint8_t *ntc_status);
SW3538_Status_t SW3538_ReadAdcConverted(SW3538_ADCType_t type, int32_t *value);
SW3538_Status_t SW3538_DecodeProtocol(SW3538_ProtocolDecoded_t *protocol);
SW3538_Status_t SW3538_GetProtocol(const char **protocol_name);
SW3538_Status_t SW3538_ReadProtocolDebugRegs(SW3538_DebugRegs_t *regs);
SW3538_Status_t SW3538_ReadRuntimeSnapshot(SW3538_RuntimeSnapshot_t *snapshot);


void charger_ui_init();

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif //METER_UI_H
