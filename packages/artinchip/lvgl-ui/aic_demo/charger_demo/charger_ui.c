/*
 * @Author: lovelessing 2773128204@qq.com
 * @Date: 2026-09-18 17:04:44
 * @LastEditors: lovelessing 2773128204@qq.com
 * @LastEditTime: 2026-09-19 00:41:19
 * @FilePath: \d213multimedia\packages\artinchip\lvgl-ui\aic_demo\charger_demo\charger_ui.c
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
 */
/*
 * Copyright (C) 2022-2024, ArtInChip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Authors:  Ning Fang <ning.fang@artinchip.com>
 */

#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include "lvgl.h"
#include "aic_ui.h"
#include "lv_port_disp.h"
#include "mpp_fb.h"
#include "charger_ui.h"

#include <aic_hal.h>


// GPIO

#define MOD1_PIN    "PE.13"
#define MOD2_PIN    "PE.12"
#define MOD3_PIN    "PE.11"

struct gpio_desc {
    unsigned int g;
    unsigned int p;
};

static struct gpio_desc mod1_gpio;
static struct gpio_desc mod2_gpio;
static struct gpio_desc mod3_gpio;

static void panel_get_gpio(struct gpio_desc *desc, char *name)
{
    long pin;

    if (!desc || !name) {
        pr_err("Invalid parameter\n");
        return;
    }

    pin = hal_gpio_name2pin(name);
    if (pin < 0) {
        pr_err("Failed to get GPIO %s\n", name);
        return;
    }

    desc->g = GPIO_GROUP(pin);
    desc->p = GPIO_GROUP_PIN(pin);

    hal_gpio_direction_output(desc->g, desc->p);
}

static void panel_gpio_set_value(struct gpio_desc *desc, u32 value)
{
    if (!desc) {
        pr_err("Invalid parameter\n");
        return;
    }

    if (value)
        hal_gpio_set_output(desc->g, desc->p);
    else
        hal_gpio_clr_output(desc->g, desc->p);
}

static void mod_pins_init(void)
{
    rt_kprintf("pd mod pins init...\n");

    panel_get_gpio(&mod1_gpio, MOD1_PIN);
    panel_get_gpio(&mod2_gpio, MOD2_PIN);
    panel_get_gpio(&mod3_gpio, MOD3_PIN);

    /* 上电默认0，悬空输出5V */
    panel_gpio_set_value(&mod1_gpio, 0);
    panel_gpio_set_value(&mod2_gpio, 0);
    panel_gpio_set_value(&mod3_gpio, 0);

    rt_kprintf("pd mod pins init ok (default 5V)...\n");
}

/*============================================================================
 *  UI 电压控制回调
 *
 *       5V   9V   12V  15V  20V  28V
 *  MOD1  -    0    -    0    -    0
 *  MOD2  -    -    0    0    -    -
 *  MOD3  -    -    -    -    0    0
 *============================================================================*/
static void ui_voltage_change_callback(int voltage)
{
    int m1, m2, m3;

    switch (voltage) {
    case 5:
        /* MOD1=-  MOD2=-  MOD3=- */
        m1 = 0; m2 = 0; m3 = 0;
        break;
    case 9:
        /* MOD1=0  MOD2=-  MOD3=- */
        m1 = 1; m2 = 0; m3 = 0;
        break;
    case 12:
        /* MOD1=-  MOD2=0  MOD3=- */
        m1 = 0; m2 = 1; m3 = 0;
        break;
    case 15:
        /* MOD1=0  MOD2=0  MOD3=- */
        m1 = 1; m2 = 1; m3 = 0;
        break;
    case 20:
        /* MOD1=-  MOD2=-  MOD3=0 */
        m1 = 0; m2 = 0; m3 = 1;
        break;
    case 28:
        /* MOD1=0  MOD2=-  MOD3=0 */
        m1 = 1; m2 = 0; m3 = 1;
        break;
    default:
        rt_kprintf("pd unknown voltage %dV, fallback to 5V\n", voltage);
        m1 = 0; m2 = 0; m3 = 0;
        break;
    }

    panel_get_gpio(&mod1_gpio, MOD1_PIN);
    panel_get_gpio(&mod2_gpio, MOD2_PIN);
    panel_get_gpio(&mod3_gpio, MOD3_PIN);
    
    panel_gpio_set_value(&mod1_gpio, m1);
    panel_gpio_set_value(&mod2_gpio, m2);
    panel_gpio_set_value(&mod3_gpio, m3);

    rt_kprintf("pd set %dV -> MOD1(PE13)=%d  MOD2(PE12)=%d  MOD3(PE11)=%d\n",
            voltage, m1, m2, m3);
}

// SW3538

static const SW3538_ProtocolInfo_t SW3538_PDProtocol[] =
{
    {0u, "NONE"},
    {1u, "PD2.0"},
    {2u, "PD3.0"}
};

static const SW3538_ProtocolInfo_t SW3538_QCProtocol[] =
{
    {0u, "NO protocol"},
    {1u, "QC2.0"},
    {2u, "QC3.0"},
    {3u, "QC3+"},
    {4u, "FCP"},
    {5u, "SCP"},
    {6u, "PDP FIX"},
    {7u, "PDP PPS"},
    {8u, "PE1.1"},
    {9u, "PE2.0"},
    {10u, "VOOC1.0"},
    {11u, "VOOC4.0"},
    {13u, "SFCP"},
    {14u, "AFC"},
    {15u, "TFCP"}
};

static SW3538_Status_t SW3538_MapI2CStatus(BSP_I2C_Status_t status)
{
    switch (status)
    {
        case BSP_I2C_OK:
            return SW3538_OK;
        case BSP_I2C_ERR_PARAM:
            return SW3538_ERR_PARAM;
        case BSP_I2C_ERR_TIMEOUT:
        case BSP_I2C_ERR_BUSY:
            return SW3538_ERR_TIMEOUT;
        case BSP_I2C_ERR_NACK:
            return SW3538_ERR_NACK;
        case BSP_I2C_ERR_BUS:
            return SW3538_ERR_BUS;
        case BSP_I2C_ERR_HW:
        default:
            return SW3538_ERR_I2C;
    }
}

static float SW3538_CalculateTemperature(float resistance)
{
    float steinhart;

    steinhart = log(resistance / SW3538_NTC_R25) / SW3538_NTC_BETA;
    steinhart += 1.0f / (25.0f + 273.15f);
    return (1.0f / steinhart) - 273.15f;
}

static const char *SW3538_FindProtocolName(const SW3538_ProtocolInfo_t *table, uint8_t count, uint8_t code)
{
    uint8_t i;

    for (i = 0u; i < count; i++)
    {
        if (code == table[i].protocol_number)
        {
            return table[i].protocol_name;
        }
    }

    return "UNKNOWN";
}

static int32_t SW3538_CalculatePowerMw(int32_t voltage_mv, int32_t current_ma)
{
    return (int32_t)(((int64_t)voltage_mv * (int64_t)current_ma) / 1000);
}

static SW3538_Status_t SW3538_GetCurrentLimitReg(uint8_t channel, uint16_t *reg)
{
    if (reg == 0)
    {
        return SW3538_ERR_PARAM;
    }

    if (channel == 1u)
    {
        *reg = SW3538_REG_CH1_CURRENT_LIMIT;
        return SW3538_OK;
    }

    if (channel == 2u)
    {
        *reg = SW3538_REG_CH2_CURRENT_LIMIT;
        return SW3538_OK;
    }

    return SW3538_ERR_PARAM;
}

static SW3538_Status_t SW3538_GetForceCurrentReg(uint8_t channel, uint16_t *reg)
{
    if (reg == 0)
    {
        return SW3538_ERR_PARAM;
    }

    if (channel == 1u)
    {
        *reg = SW3538_REG_FORCE_CH1_CURRENT;
        return SW3538_OK;
    }

    if (channel == 2u)
    {
        *reg = SW3538_REG_FORCE_CH2_CURRENT;
        return SW3538_OK;
    }

    return SW3538_ERR_PARAM;
}

static SW3538_Status_t SW3538_EncodeCurrentLimit(uint16_t current_limit_ma, uint8_t *raw_reg)
{
    uint16_t step;

    if (raw_reg == 0)
    {
        return SW3538_ERR_PARAM;
    }

    if ((current_limit_ma >= 500u) && (current_limit_ma <= 3675u))
    {
        if (((current_limit_ma - 500u) % 25u) != 0u)
        {
            return SW3538_ERR_PARAM;
        }

        step = (uint16_t)((current_limit_ma - 500u) / 25u);
        if (step > 127u)
        {
            return SW3538_ERR_PARAM;
        }

        *raw_reg = (uint8_t)(0x80u | (uint8_t)step);
        return SW3538_OK;
    }

    if ((current_limit_ma >= 3700u) && (current_limit_ma <= 7350u))
    {
        if (((current_limit_ma - 1000u) % 50u) != 0u)
        {
            return SW3538_ERR_PARAM;
        }

        step = (uint16_t)((current_limit_ma - 1000u) / 50u);
        if (step > 127u)
        {
            return SW3538_ERR_PARAM;
        }

        *raw_reg = (uint8_t)step;
        return SW3538_OK;
    }

    return SW3538_ERR_PARAM;
}

#include <string.h>
#include <rtthread.h>
#include <rtdevice.h>
#include <rtdbg.h>

static struct rt_i2c_client g_sw3538_client = {0};

static rt_err_t sw3538_write_reg(struct rt_i2c_client *dev, rt_uint8_t *data, rt_uint8_t len)
{
    struct rt_i2c_msg msgs;

    msgs.addr = dev->client_addr;
    msgs.flags = RT_I2C_WR;
    msgs.buf = data;
    msgs.len = len;

    if (rt_i2c_transfer(dev->bus, &msgs, 1) == 1) {

        return RT_EOK;
    } else {
        LOG_E("I2C write reg error\n");
        return -RT_ERROR;
    }
}

static rt_err_t sw3538_read_reg(struct rt_i2c_client *dev, rt_uint8_t *reg, rt_uint8_t *data, rt_uint8_t len)
{
    struct rt_i2c_msg msgs[2];

    msgs[0].addr = dev->client_addr;
    msgs[0].flags = RT_I2C_WR;
    msgs[0].buf = reg;
    msgs[0].len = 1;

    msgs[1].addr = dev->client_addr;
    msgs[1].flags = RT_I2C_RD;
    msgs[1].buf = data;
    msgs[1].len = len;

    if (rt_i2c_transfer(dev->bus, msgs, 2) == 2) {
        return RT_EOK;
    } else {
        LOG_E("I2C read reg error\n");
        return -RT_ERROR;
    }
}

SW3538_Status_t SW3538_ReadReg8(uint16_t reg, uint8_t *value)
{
    if (value == 0)
    {
        return SW3538_ERR_PARAM;
    }

    return sw3538_read_reg(&g_sw3538_client, (rt_uint8_t *)&reg, value, 1u);
    //return SW3538_MapI2CStatus(BSP_I2C1_MemRead(SW3538_I2C_ADDR_7BIT, reg, value, 1u));
}

// SW3538_Status_t SW3538_WriteReg8(uint16_t reg, uint8_t value)
// {
//     return sw3538_write_reg(&g_sw3538_client, (rt_uint8_t *)&reg, 1u);
//     //return SW3538_MapI2CStatus(BSP_I2C1_MemWrite(SW3538_I2C_ADDR_7BIT, reg, &value, 1u));
//     return 0;
// }
SW3538_Status_t SW3538_WriteReg8(uint16_t reg, uint8_t value)
{
    uint8_t buf[2];
    buf[0] = (uint8_t)(reg & 0xFF);  /* 寄存器地址低字节 */
    buf[1] = value;
    return sw3538_write_reg(&g_sw3538_client, buf, 2u);
}

SW3538_Status_t SW3538_ReadReg16(uint16_t low_reg, uint16_t *value)
{
    uint8_t data[2];
    SW3538_Status_t status;

    if (value == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_ReadReg8(low_reg, &data[0]);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadReg8((uint16_t)(low_reg + 1u), &data[1]);
    if (status != SW3538_OK)
    {
        return status;
    }

    *value = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
    return SW3538_OK;
}

SW3538_Status_t SW3538_GetVersion(uint8_t *version)
{
    return SW3538_ReadReg8(SW3538_REG_VERSION, version);
}

SW3538_Status_t SW3538_GetMaxPower(uint8_t *max_power)
{
    return SW3538_ReadReg8(SW3538_REG_MAX_POWER, max_power);
}

SW3538_Status_t SW3538_GetDacVoltage(uint16_t *dac_voltage)
{
    return SW3538_ReadReg16(SW3538_REG_DAC_VOL_LOW, dac_voltage);
}

SW3538_Status_t SW3538_GetChannelCurrentLimit(uint8_t channel, uint16_t *current_limit_ma)
{
    uint8_t data;
    SW3538_Status_t status;

    if (current_limit_ma == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_GetChannelCurrentLimitRaw(channel, &data);
    if (status != SW3538_OK)
    {
        return status;
    }

    if ((data & 0x80u) != 0u)
    {
        *current_limit_ma = (uint16_t)(500u + (25u * (uint16_t)(data & 0x7Fu)));
    }
    else
    {
        *current_limit_ma = (uint16_t)(1000u + (50u * (uint16_t)(data & 0x7Fu)));
    }

    return SW3538_OK;
}

SW3538_Status_t SW3538_GetChannelCurrentLimitRaw(uint8_t channel, uint8_t *raw_reg)
{
    uint16_t reg;
    SW3538_Status_t status;

    if (raw_reg == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_GetCurrentLimitReg(channel, &reg);
    if (status != SW3538_OK)
    {
        return status;
    }

    return SW3538_ReadReg8(reg, raw_reg);
}

SW3538_Status_t SW3538_SetChannelCurrentLimit(uint8_t channel, uint16_t current_limit_ma, uint8_t *raw_reg)
{
    uint16_t reg;
    uint8_t data;
    uint8_t readback;
    SW3538_Status_t status;

    status = SW3538_GetCurrentLimitReg(channel, &reg);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_EncodeCurrentLimit(current_limit_ma, &data);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_WriteReg8(reg, data);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadReg8(reg, &readback);
    if (status != SW3538_OK)
    {
        return status;
    }

    if (raw_reg != 0)
    {
        *raw_reg = readback;
    }

    if (readback != data)
    {
        return SW3538_ERR_DATA;
    }

    return SW3538_OK;
}

SW3538_Status_t SW3538_GetForceChannelCurrentRaw(uint8_t channel, uint8_t *raw_value)
{
    uint16_t reg;
    SW3538_Status_t status;

    if (raw_value == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_GetForceCurrentReg(channel, &reg);
    if (status != SW3538_OK)
    {
        return status;
    }

    return SW3538_ReadReg8(reg, raw_value);
}

SW3538_Status_t SW3538_SetForceChannelCurrentRaw(uint8_t channel, uint8_t raw_value)
{
    uint16_t reg;
    uint8_t readback;
    uint8_t trigger;
    SW3538_Status_t status;

    status = SW3538_GetForceCurrentReg(channel, &reg);
    if (status != SW3538_OK)
    {
        return status;
    }

    raw_value &= 0x7Fu;
    trigger = (channel == 1u) ? 0x40u : 0x80u;

    status = SW3538_ForceOpEnable();
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_WriteReg8(SW3538_REG_FORCE_OP0, 0x01u);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_WriteReg8(reg, raw_value);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_WriteReg8(SW3538_REG_FORCE_OP1, trigger);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadReg8(reg, &readback);
    if (status != SW3538_OK)
    {
        return status;
    }

    if (readback != raw_value)
    {
        return SW3538_ERR_DATA;
    }

    return SW3538_OK;
}

SW3538_Status_t SW3538_GetQcStatus(uint8_t *qc_status)
{
    return SW3538_ReadReg8(SW3538_REG_QC_STATUS, qc_status);
}

SW3538_Status_t SW3538_GetSysStatus0(uint8_t *sys_status0)
{
    return SW3538_ReadReg8(SW3538_REG_SYS_STATUS0, sys_status0);
}

SW3538_Status_t SW3538_GetSysStatus1Raw(uint8_t *sys_status1)
{
    return SW3538_ReadReg8(SW3538_REG_SYS_STATUS1, sys_status1);
}

SW3538_Status_t SW3538_GetIntStatus(uint8_t *int_status)
{
    return SW3538_ReadReg8(SW3538_REG_INT_STATUS, int_status);
}

SW3538_Status_t SW3538_IicEnable(SW3538_IicMode_t mode)
{
    static const uint8_t data[] = {0x20u, 0x40u, 0x80u, 0x81u, 0x00u};
    SW3538_Status_t status;

    switch (mode)
    {
        case SW3538_IIC_EN:
            status = SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[0]);
            if (status != SW3538_OK) return status;
            status = SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[1]);
            if (status != SW3538_OK) return status;
            return SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[2]);

        case SW3538_IIC_H_REG:
            status = SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[0]);
            if (status != SW3538_OK) return status;
            status = SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[1]);
            if (status != SW3538_OK) return status;
            status = SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[2]);
            if (status != SW3538_OK) return status;
            return SW3538_WriteReg8(SW3538_REG_IIC_ENABLE, data[3]);

        case SW3538_IIC_L_REG:
            return SW3538_WriteReg8(0x180u, data[4]);

        default:
            return SW3538_ERR_PARAM;
    }
}

SW3538_Status_t SW3538_ForceOpEnable(void)
{
    static const uint8_t data[] = {0x20u, 0x40u, 0x80u};
    SW3538_Status_t status;

    status = SW3538_WriteReg8(SW3538_REG_FORCE_OP_ENABLE, data[0]);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_WriteReg8(SW3538_REG_FORCE_OP_ENABLE, data[1]);
    if (status != SW3538_OK)
    {
        return status;
    }

    return SW3538_WriteReg8(SW3538_REG_FORCE_OP_ENABLE, data[2]);
}

SW3538_Status_t SW3538_SetAdcEnable(FunctionalState state)
{
    uint8_t data = 0xF2u;

    if (state != DISABLE)
    {
        return SW3538_WriteReg8(SW3538_REG_FORCE_OP2, data);
    }

    return SW3538_WriteReg8(SW3538_REG_FORCE_OP3, data);
}

SW3538_Status_t SW3538_GetCommStatus(uint8_t *comm_status)
{
    SW3538_Status_t status;

    if (comm_status == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_ReadReg8(SW3538_REG_SYS_STATUS1, comm_status);
    if (status != SW3538_OK)
    {
        return status;
    }

    *comm_status &= 0x03u;
    return SW3538_OK;
}

SW3538_Status_t SW3538_SetAdcConfig(SW3538_ADCType_t type)
{
    return SW3538_WriteReg8(SW3538_REG_ADC_CONFIG, (uint8_t)type);
}

SW3538_Status_t SW3538_GetAdcRaw(uint16_t *raw)
{
    return SW3538_ReadReg16(SW3538_REG_ADC_DATA_LOW, raw);
}

SW3538_Status_t SW3538_GetNtcCurrentStatus(uint8_t *ntc_status)
{
    SW3538_Status_t status;

    if (ntc_status == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_ReadReg8(SW3538_REG_NTC_CURRENT_STATUS, ntc_status);
    if (status != SW3538_OK)
    {
        return status;
    }

    *ntc_status &= 0x80u;
    return SW3538_OK;
}

SW3538_Status_t SW3538_ReadAdcConverted(SW3538_ADCType_t type, int32_t *value)
{
    uint16_t adc_data;
    uint8_t ntc_status;
    uint32_t resistance;
    SW3538_Status_t status;

    if (value == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_SetAdcConfig(type);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetAdcRaw(&adc_data);
    if (status != SW3538_OK)
    {
        return status;
    }

    switch (type)
    {
        case SW3538_ADC_IOUT_USB_C:
        case SW3538_ADC_IOUT_USB_A:
            *value = (int32_t)(((uint32_t)adc_data * 5u) / 2u);
            break;

        case SW3538_ADC_VOUT:
            *value = (int32_t)((uint32_t)adc_data * 6u);
            break;

        case SW3538_ADC_VIN:
            *value = (int32_t)((uint32_t)adc_data * 10u);
            break;

        case SW3538_ADC_TEMPERATURE:
            *value = (int32_t)((uint32_t)adc_data * 120u);
            status = SW3538_GetNtcCurrentStatus(&ntc_status);
            if (status != SW3538_OK)
            {
                return status;
            }

            if ((ntc_status & 0x80u) != 0u)
            {
                resistance = (uint32_t)(*value) / 4u;
            }
            else
            {
                resistance = (uint32_t)(*value) / 2u;
            }

            if ((resistance < 100u) || (resistance > 10000000u))
            {
                rt_kprintf("TEMP raw adc=0x%04X scaled=%ld ntc=0x%02X R=%u\r\n",
                        adc_data, (long)*value, ntc_status, resistance);
                return SW3538_ERR_DATA;
            }

            *value = (int32_t)SW3538_CalculateTemperature((float)resistance);

            if ((*value < -50) || (*value > 150))
            {
                return SW3538_ERR_DATA;
            }
            break;

        default:
            return SW3538_ERR_PARAM;
    }

    return SW3538_OK;
}

SW3538_Status_t SW3538_DecodeProtocol(SW3538_ProtocolDecoded_t *protocol)
{
    uint8_t protocol_data;
    SW3538_Status_t status;

    if (protocol == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_GetQcStatus(&protocol->qc_status_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetSysStatus1Raw(&protocol->sys_status1_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    protocol_data = protocol->qc_status_raw & 0x3Fu;
    protocol->comm_status = protocol->sys_status1_raw & 0x03u;
    protocol->pd_version_code = (uint8_t)((protocol_data & 0x30u) >> 4);
    protocol->sub_protocol_code = protocol_data & 0x0Fu;
    protocol->has_pd = (protocol->pd_version_code != 0u) ? 1u : 0u;
    protocol->has_sub_protocol = (protocol->sub_protocol_code != 0u) ? 1u : 0u;
    protocol->pd_version_name = SW3538_FindProtocolName(SW3538_PDProtocol,
                                                        (uint8_t)(sizeof(SW3538_PDProtocol) / sizeof(SW3538_PDProtocol[0])),
                                                        protocol->pd_version_code);
    protocol->sub_protocol_name = SW3538_FindProtocolName(SW3538_QCProtocol,
                                                         (uint8_t)(sizeof(SW3538_QCProtocol) / sizeof(SW3538_QCProtocol[0])),
                                                         protocol->sub_protocol_code);
    return SW3538_OK;
}

SW3538_Status_t SW3538_GetProtocol(const char **protocol_name)
{
    SW3538_ProtocolDecoded_t protocol;
    SW3538_Status_t status;

    if (protocol_name == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_DecodeProtocol(&protocol);
    if (status != SW3538_OK)
    {
        return status;
    }

    if (protocol.has_pd != 0u)
    {
        *protocol_name = protocol.pd_version_name;
    }
    else
    {
        *protocol_name = protocol.sub_protocol_name;
    }

    return SW3538_OK;
}

SW3538_Status_t SW3538_ReadProtocolDebugRegs(SW3538_DebugRegs_t *regs)
{
    static const uint16_t dpdm_regs[SW3538_DEBUG_DPDM_REG_COUNT] =
    {
        SW3538_REG_DPDM_PROTOCOL_SETTING0,
        SW3538_REG_DPDM_PROTOCOL_SETTING1,
        SW3538_REG_DPDM_PROTOCOL_SETTING2,
        SW3538_REG_DPDM_PROTOCOL_SETTING3,
        SW3538_REG_DPDM_PROTOCOL_SETTING4
    };
    uint8_t i;
    uint8_t dpdm_ok;
    SW3538_Status_t status;
    SW3538_Status_t first_error;

    if (regs == 0)
    {
        return SW3538_ERR_PARAM;
    }

    regs->port_protocol_setting = 0u;
    regs->pd_vid = 0u;
    regs->pd_pid = 0u;
    regs->pd_svid = 0u;
    regs->dpdm_valid = 0u;
    regs->port_valid = 0u;
    regs->pd_id_valid = 0u;
    regs->last_status = SW3538_OK;
    first_error = SW3538_OK;
    dpdm_ok = 1u;

    for (i = 0u; i < SW3538_DEBUG_DPDM_REG_COUNT; i++)
    {
        regs->dpdm_protocol_setting[i] = 0u;
        status = SW3538_ReadReg8(dpdm_regs[i], &regs->dpdm_protocol_setting[i]);
        if (status != SW3538_OK)
        {
            dpdm_ok = 0u;
            if (first_error == SW3538_OK)
            {
                first_error = status;
            }
        }
    }

    regs->dpdm_valid = dpdm_ok;

    status = SW3538_ReadReg8(SW3538_REG_PORT_PROTOCOL_SETTING, &regs->port_protocol_setting);
    if (status == SW3538_OK)
    {
        regs->port_valid = 1u;
    }
    else if (first_error == SW3538_OK)
    {
        first_error = status;
    }

    status = SW3538_ReadReg16(SW3538_REG_PD_VID0, &regs->pd_vid);
    if (status == SW3538_OK)
    {
        status = SW3538_ReadReg16(SW3538_REG_PD_PID0, &regs->pd_pid);
    }
    if (status == SW3538_OK)
    {
        status = SW3538_ReadReg16(SW3538_REG_PD_SVID0, &regs->pd_svid);
    }
    if (status == SW3538_OK)
    {
        regs->pd_id_valid = 1u;
    }
    else if (first_error == SW3538_OK)
    {
        first_error = status;
    }

    regs->last_status = first_error;
    return first_error;
}

SW3538_Status_t SW3538_ReadRuntimeSnapshot(SW3538_RuntimeSnapshot_t *snapshot)
{
    SW3538_Status_t status;

    if (snapshot == 0)
    {
        return SW3538_ERR_PARAM;
    }

    status = SW3538_GetVersion(&snapshot->version);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetMaxPower(&snapshot->max_power_reg);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetSysStatus0(&snapshot->sys_status0_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetSysStatus1Raw(&snapshot->sys_status1_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_GetIntStatus(&snapshot->int_status_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadReg8(SW3538_REG_NTC_CURRENT_STATUS, &snapshot->ntc_status_raw);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadAdcConverted(SW3538_ADC_VIN, &snapshot->vin_mv);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadAdcConverted(SW3538_ADC_VOUT, &snapshot->vout_mv);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadAdcConverted(SW3538_ADC_IOUT_USB_A, &snapshot->iout_usba_ma);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadAdcConverted(SW3538_ADC_IOUT_USB_C, &snapshot->iout_usbc_ma);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ReadAdcConverted(SW3538_ADC_TEMPERATURE, &snapshot->temp_c);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_DecodeProtocol(&snapshot->protocol);
    if (status != SW3538_OK)
    {
        return status;
    }

    snapshot->sys_status1_raw = snapshot->protocol.sys_status1_raw;
    snapshot->pout_usba_mw = SW3538_CalculatePowerMw(snapshot->vout_mv, snapshot->iout_usba_ma);
    snapshot->pout_usbc_mw = SW3538_CalculatePowerMw(snapshot->vout_mv, snapshot->iout_usbc_ma);
    snapshot->pout_total_mw = SW3538_CalculatePowerMw(snapshot->vout_mv,
                                                      snapshot->iout_usba_ma + snapshot->iout_usbc_ma);

    snapshot->debug_regs.dpdm_protocol_setting[0] = 0u;
    snapshot->debug_regs.dpdm_protocol_setting[1] = 0u;
    snapshot->debug_regs.dpdm_protocol_setting[2] = 0u;
    snapshot->debug_regs.dpdm_protocol_setting[3] = 0u;
    snapshot->debug_regs.dpdm_protocol_setting[4] = 0u;
    snapshot->debug_regs.port_protocol_setting = 0u;
    snapshot->debug_regs.pd_vid = 0u;
    snapshot->debug_regs.pd_pid = 0u;
    snapshot->debug_regs.pd_svid = 0u;
    snapshot->debug_regs.dpdm_valid = 0u;
    snapshot->debug_regs.port_valid = 0u;
    snapshot->debug_regs.pd_id_valid = 0u;
    snapshot->debug_regs.last_status = SW3538_OK;
    return SW3538_OK;
}

static volatile SW3538_Status_t g_sw3538_init_status;
static volatile SW3538_Status_t g_sw3538_last_status;
static SW3538_RuntimeSnapshot_t g_sw3538_snapshot;

static void SW3538_PrintDebugRegs(const SW3538_DebugRegs_t *regs)
{
    if (regs == 0)
    {
        return;
    }

    if (regs->dpdm_valid != 0u)
    {
        rt_kprintf("DBG DPDM 116:%02X 117:%02X 118:%02X 119:%02X 11A:%02X\r\n",
                          regs->dpdm_protocol_setting[0],
                          regs->dpdm_protocol_setting[1],
                          regs->dpdm_protocol_setting[2],
                          regs->dpdm_protocol_setting[3],
                          regs->dpdm_protocol_setting[4]);
    }

    if (regs->port_valid != 0u)
    {
        rt_kprintf("DBG PORT_PROTOCOL 11B:%02X\r\n", regs->port_protocol_setting);
    }

    if (regs->pd_id_valid != 0u)
    {
        rt_kprintf("DBG PD_ID VID:0x%04X PID:0x%04X SVID:0x%04X\r\n",
                          regs->pd_vid,
                          regs->pd_pid,
                          regs->pd_svid);
    }

    if (regs->last_status != SW3538_OK)
    {
        rt_kprintf("DBG high-reg status:%d (raw may be invalid)\r\n", (int)regs->last_status);
    }
}

static void SW3538_PrintData(void)
{
    uint8_t comm_status;

    rt_kprintf("\r\nSW3538 status:%d\r\n", (int)g_sw3538_last_status);

    if (g_sw3538_last_status != SW3538_OK)
    {
        rt_kprintf("Read SW3538 error, init:%d last:%d\r\n",
                          (int)g_sw3538_init_status,
                          (int)g_sw3538_last_status);
        return;
    }

    comm_status = g_sw3538_snapshot.protocol.comm_status;

    rt_kprintf("ID:0x%02X CfgMaxPowerReg:0x%02X (cap/cfg)\r\n",
                      g_sw3538_snapshot.version,
                      g_sw3538_snapshot.max_power_reg);
    rt_kprintf("RAW sys0:0x%02X sys1:0x%02X int:0x%02X qc:0x%02X ntc:0x%02X\r\n",
                      g_sw3538_snapshot.sys_status0_raw,
                      g_sw3538_snapshot.sys_status1_raw,
                      g_sw3538_snapshot.int_status_raw,
                      g_sw3538_snapshot.protocol.qc_status_raw,
                      g_sw3538_snapshot.ntc_status_raw);
    rt_kprintf("PORT comm:0x%02X %s%s%s\r\n",
                      comm_status,
                      (comm_status & SW3538_PORT_USB_A) ? "USBA " : "",
                      (comm_status & SW3538_PORT_USB_C) ? "USBC " : "",
                      (comm_status == 0u) ? "None" : "");
    if ((comm_status & (SW3538_PORT_USB_A | SW3538_PORT_USB_C)) ==
        (SW3538_PORT_USB_A | SW3538_PORT_USB_C))
    {
        rt_kprintf("PORT note:Dual-port active, expect 5V-only behavior\r\n");
    }

    rt_kprintf("PROTO PDver:%s(code=%u) Sub:%s(code=%u)\r\n",
                      g_sw3538_snapshot.protocol.pd_version_name,
                      g_sw3538_snapshot.protocol.pd_version_code,
                      g_sw3538_snapshot.protocol.sub_protocol_name,
                      g_sw3538_snapshot.protocol.sub_protocol_code);
    rt_kprintf("MEAS VIN:%ldmV VOUT:%ldmV IA:%ldmA IC:%ldmA TEMP:%ldC\r\n",
                      (long)g_sw3538_snapshot.vin_mv,
                      (long)g_sw3538_snapshot.vout_mv,
                      (long)g_sw3538_snapshot.iout_usba_ma,
                      (long)g_sw3538_snapshot.iout_usbc_ma,
                      (long)g_sw3538_snapshot.temp_c);
    rt_kprintf("POWER_EST A:%ldmW C:%ldmW Total:%ldmW\r\n",
                      (long)g_sw3538_snapshot.pout_usba_mw,
                      (long)g_sw3538_snapshot.pout_usbc_mw,
                      (long)g_sw3538_snapshot.pout_total_mw);
    SW3538_PrintDebugRegs(&g_sw3538_snapshot.debug_regs);
}


#define SW3538_I2C_CHAN "i2c0"

SW3538_Status_t SW3538_Init(uint8_t *version)
{
    uint8_t local_version;
    SW3538_Status_t status;

    g_sw3538_client.bus = (struct rt_i2c_bus_device *)rt_device_find(SW3538_I2C_CHAN);
    if (g_sw3538_client.bus == RT_NULL) {
        LOG_E("Can't find %s device", SW3538_I2C_CHAN);
        return -RT_ERROR;
    }

    if (rt_device_open((rt_device_t)g_sw3538_client.bus, RT_DEVICE_FLAG_RDWR) != RT_EOK) {
        LOG_E("open %s device failed", SW3538_I2C_CHAN);
        return -RT_ERROR;
    }

    g_sw3538_client.client_addr = SW3538_I2C_ADDR_7BIT;

    if (version == 0)
    {
        version = &local_version;
    }

    status = SW3538_GetVersion(version);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_IicEnable(SW3538_IIC_EN);
    if (status != SW3538_OK)
    {
        return status;
    }

    status = SW3538_ForceOpEnable();
    if (status != SW3538_OK)
    {
        return status;
    }

    return SW3538_SetAdcEnable(ENABLE);
}

static SW3538_Status_t SW3538_UpdateData(void)
{
    SW3538_Status_t status;

    status = SW3538_ReadRuntimeSnapshot(&g_sw3538_snapshot);
    g_sw3538_last_status = status;
    return status;
}

// GUI

/* ══════════════════════════════════════════════════════════════════
 *  Color Palette
 * ══════════════════════════════════════════════════════════════════ */

#define CLR_BG          0x0B0F15
#define CLR_CARD        0x141A22
#define CLR_CARD_BORDER 0x1C2633
#define CLR_BAR         0x0D1219
#define CLR_CYAN        0x22D3EE
#define CLR_CYAN_DIM    0x155E75
#define CLR_GREEN       0x10B981
#define CLR_AMBER       0xF59E0B
#define CLR_PINK        0xF472B6
#define CLR_WHITE       0xFFFFFF
#define CLR_GRAY        0x94A3B8
#define CLR_DIM         0x475569
#define CLR_RED         0xEF4444

/* ══════════════════════════════════════════════════════════════════
 *  Font helpers — guard against missing symbols at link time
 * ══════════════════════════════════════════════════════════════════ */

/* Montserrat 28 may not be linked in embedded builds.
 * Fall back to default if the symbol doesn't exist.
 * To check: look for LV_FONT_MONTSERRAT_28 in your lv_conf.h.
 * If it's disabled, add:  #define LV_FONT_MONTSERRAT_28 1
 * or remove the references below.                               */

static const lv_font_t *font_big(void)
{
#if LV_FONT_MONTSERRAT_28
    return &lv_font_montserrat_28;
#else
    return LV_FONT_DEFAULT;
#endif
}

static const lv_font_t *font_mid(void)
{
#if LV_FONT_MONTSERRAT_18
    return &lv_font_montserrat_18;
#else
    return LV_FONT_DEFAULT;
#endif
}

static const lv_font_t *font_sm(void)
{
#if LV_FONT_MONTSERRAT_14
    return &lv_font_montserrat_14;
#else
    return LV_FONT_DEFAULT;
#endif
}

/* ══════════════════════════════════════════════════════════════════
 *  UI State
 * ══════════════════════════════════════════════════════════════════ */

#define CARD_COUNT 6

typedef struct {
    lv_obj_t *card_bg;      /* the single card object (background + border-left accent) */
    lv_obj_t *lbl_title;
    lv_obj_t *lbl_value;
} ui_card_t;

typedef struct {
    /* Voltage dialog */
    lv_obj_t *dlg;
    lv_obj_t *roller;
    lv_obj_t *btn_ok;
    lv_obj_t *btn_no;
    uint8_t   vsel;
    uint8_t   vtmp;

    /* Top bar */
    lv_obj_t *dot;
    lv_obj_t *lbl_sta;
    lv_obj_t *lbl_temp;

    /* Cards: 0=VIN 1=VOUT 2=Temp 3=IIN 4=IA 5=IC */
    ui_card_t cards[CARD_COUNT];

    /* Info rows */
    lv_obj_t *lbl_pd;
    lv_obj_t *lbl_proto;
    lv_obj_t *lbl_port;
    lv_obj_t *lbl_pwr_a;
    lv_obj_t *lbl_pwr_c;
    lv_obj_t *lbl_pwr_t;

    /* Footer */
    lv_obj_t *lbl_id;
} ui_t;

static ui_t g_ui;

/* ══════════════════════════════════════════════════════════════════
 *  Voltage Dialog
 * ══════════════════════════════════════════════════════════════════ */

static const char *voltage_options = "5V\n9V\n12V\n15V\n20V\n28V";
#define VOLTAGE_NUM 6

static void dlg_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    static const uint8_t map[VOLTAGE_NUM] = {5, 9, 12, 15, 20, 28};
    if (lv_event_get_target(e) == g_ui.btn_ok)
    {
        uint8_t sel = (uint8_t)lv_roller_get_selected(g_ui.roller);
        g_ui.vsel = sel;
        if (sel < VOLTAGE_NUM) ui_voltage_change_callback(map[sel]);
    }

    if (g_ui.dlg)
    {
        lv_obj_delete(g_ui.dlg);
        g_ui.dlg    = NULL;
        g_ui.roller = NULL;
        g_ui.btn_ok = NULL;
        g_ui.btn_no = NULL;
    }
}

static void open_dlg(void)
{
    if (g_ui.dlg) return;
    g_ui.vtmp = g_ui.vsel;

    lv_obj_t *d = lv_obj_create(lv_layer_top());
    if (!d) return;
    lv_obj_set_size(d, 300, 240);
    lv_obj_center(d);
    lv_obj_set_style_radius(d, 14, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(CLR_CARD), 0);
    lv_obj_set_style_border_color(d, lv_color_hex(CLR_CYAN), 0);
    lv_obj_set_style_border_width(d, 2, 0);
    lv_obj_set_style_pad_all(d, 18, 0);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE);
    g_ui.dlg = d;

    lv_obj_t *t = lv_label_create(d);
    if (t) {
        lv_label_set_text(t, "OUTPUT VOLTAGE");
        lv_obj_set_style_text_color(t, lv_color_hex(CLR_CYAN), 0);
        lv_obj_set_style_text_font(t, font_sm(), 0);
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 0);
    }

    g_ui.roller = lv_roller_create(d);
    if (g_ui.roller) {
        lv_roller_set_options(g_ui.roller, voltage_options, LV_ROLLER_MODE_NORMAL);
        lv_roller_set_visible_row_count(g_ui.roller, 3);
        lv_obj_set_width(g_ui.roller, 120);
        lv_obj_align(g_ui.roller, LV_ALIGN_TOP_MID, 0, 32);
        lv_obj_set_style_bg_color(g_ui.roller, lv_color_hex(0x1A2433), 0);
        lv_obj_set_style_text_font(g_ui.roller, font_mid(), 0);
        lv_obj_set_style_bg_color(g_ui.roller, lv_color_hex(CLR_CYAN_DIM), LV_PART_SELECTED);
        lv_obj_set_style_text_color(g_ui.roller, lv_color_white(), LV_PART_SELECTED);
        if (g_ui.vsel >= VOLTAGE_NUM) g_ui.vsel = 0;
        lv_roller_set_selected(g_ui.roller, g_ui.vsel, LV_ANIM_OFF);
    }

    g_ui.btn_no = lv_button_create(d);
    if (g_ui.btn_no) {
        lv_obj_set_size(g_ui.btn_no, 90, 38);
        lv_obj_align(g_ui.btn_no, LV_ALIGN_BOTTOM_LEFT, 0, 0);
        lv_obj_set_style_bg_color(g_ui.btn_no, lv_color_hex(0x1A2433), 0);
        lv_obj_set_style_radius(g_ui.btn_no, 8, 0);
        lv_obj_add_event_cb(g_ui.btn_no, dlg_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *l = lv_label_create(g_ui.btn_no);
        if (l) { lv_label_set_text(l, "Cancel"); lv_obj_center(l); }
    }

    g_ui.btn_ok = lv_button_create(d);
    if (g_ui.btn_ok) {
        lv_obj_set_size(g_ui.btn_ok, 90, 38);
        lv_obj_align(g_ui.btn_ok, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
        lv_obj_set_style_bg_color(g_ui.btn_ok, lv_color_hex(CLR_CYAN), 0);
        lv_obj_set_style_radius(g_ui.btn_ok, 8, 0);
        lv_obj_add_event_cb(g_ui.btn_ok, dlg_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *l = lv_label_create(g_ui.btn_ok);
        if (l) {
            lv_label_set_text(l, "Confirm");
            lv_obj_set_style_text_color(l, lv_color_hex(CLR_BG), 0);
            lv_obj_center(l);
        }
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  UI Build Helpers
 * ══════════════════════════════════════════════════════════════════ */

/* Create a card (3 objects total: bg, title label, value label).
 * accent_clr = left-border color.  Stores result in *out.
 * Returns 0 on success, -1 if any allocation fails. */
static int make_card(lv_obj_t *parent, uint32_t accent_clr,
                     const char *title, ui_card_t *out)
{
    lv_obj_t *bg = lv_obj_create(parent);
    if (!bg) return -1;

    /* Card background + left accent border */
    lv_obj_set_size(bg, LV_PCT(31), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(bg, lv_color_hex(CLR_CARD), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bg, 8, 0);
    lv_obj_set_style_border_color(bg, lv_color_hex(accent_clr), 0);
    lv_obj_set_style_border_width(bg, 3, 0);
    lv_obj_set_style_border_side(bg, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_pad_all(bg, 12, 0);
    lv_obj_set_style_pad_row(bg, 4, 0);
    lv_obj_clear_flag(bg, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(bg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bg, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    out->card_bg = bg;

    /* Title */
    lv_obj_t *t = lv_label_create(bg);
    if (!t) return -1;
    lv_label_set_text(t, title);
    lv_obj_set_style_text_color(t, lv_color_hex(CLR_GRAY), 0);
    lv_obj_set_style_text_font(t, font_sm(), 0);
    lv_obj_set_style_text_letter_space(t, 1, 0);
    out->lbl_title = t;

    /* Value */
    lv_obj_t *v = lv_label_create(bg);
    if (!v) return -1;
    lv_label_set_text(v, "---");
    lv_obj_set_style_text_color(v, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_style_text_font(v, font_big(), 0);
    out->lbl_value = v;

    return 0;
}

/* Create an info row: [key] ............... [value]
 * 2 objects.  Returns 0 / -1. */
static int make_info(lv_obj_t *parent, const char *key, lv_obj_t **out_val)
{
    lv_obj_t *row = lv_obj_create(parent);
    if (!row) return -1;
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *k = lv_label_create(row);
    if (!k) return -1;
    lv_label_set_text(k, key);
    lv_obj_set_style_text_color(k, lv_color_hex(CLR_GRAY), 0);
    lv_obj_set_style_text_font(k, font_sm(), 0);

    lv_obj_t *v = lv_label_create(row);
    if (!v) return -1;
    lv_label_set_text(v, "---");
    lv_obj_set_style_text_color(v, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_style_text_font(v, font_sm(), 0);
    if (out_val) *out_val = v;
    return 0;
}

/* Thin separator line.  1 object. */
static void make_sep(lv_obj_t *parent)
{
    lv_obj_t *s = lv_obj_create(parent);
    if (!s) return;
    lv_obj_set_size(s, LV_PCT(100), 1);
    lv_obj_set_style_bg_color(s, lv_color_hex(CLR_CARD_BORDER), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_radius(s, 0, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
}

static void qc_btn_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) open_dlg();
}

/* ══════════════════════════════════════════════════════════════════
 *  Build Dashboard
 *
 *  Object budget (~46 objects total):
 *    root              1
 *    topbar            4  (bar, dot, status, temp+btn row)
 *    cards 6×3        18  (bg+title+value each)
 *    info_grid         1
 *    info rows 6×2    12
 *    separator 2       2
 *    footer            2
 *    misc labels       6
 *                    --------
 *                    ~46 objects  (vs ~120+ in the previous version)
 * ══════════════════════════════════════════════════════════════════ */

static int charger_ui_build(void)
{
    /* ── Root (flex column, full screen) ── */
    lv_obj_t *root = lv_obj_create(lv_screen_active());
    if (!root) { rt_kprintf("UI: root alloc fail\n"); return -1; }

    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(root, 12, 0);
    lv_obj_set_style_pad_row(root, 8, 0);
    lv_obj_set_style_bg_color(root, lv_color_hex(CLR_BG), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(root, 0, 0);
    lv_obj_set_style_radius(root, 0, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    /* ── Top Bar ── */
    lv_obj_t *bar = lv_obj_create(root);
    if (!bar) return -1;
    lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 10, 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(CLR_BAR), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 8, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    /* Status dot + text (left) */
    g_ui.dot = lv_obj_create(bar);
    if (g_ui.dot) {
        lv_obj_set_size(g_ui.dot, 10, 10);
        lv_obj_set_style_radius(g_ui.dot, 5, 0);
        lv_obj_set_style_bg_color(g_ui.dot, lv_color_hex(CLR_RED), 0);
        lv_obj_set_style_bg_opa(g_ui.dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(g_ui.dot, 0, 0);
        lv_obj_clear_flag(g_ui.dot, LV_OBJ_FLAG_SCROLLABLE);
    }

    g_ui.lbl_sta = lv_label_create(bar);
    if (g_ui.lbl_sta) {
        lv_label_set_text(g_ui.lbl_sta, "OFFLINE");
        lv_obj_set_style_text_color(g_ui.lbl_sta, lv_color_hex(CLR_GRAY), 0);
        lv_obj_set_style_text_font(g_ui.lbl_sta, font_sm(), 0);
    }

    /* Temp reading (center) */
    g_ui.lbl_temp = lv_label_create(bar);
    if (g_ui.lbl_temp) {
        lv_label_set_text(g_ui.lbl_temp, "-- \u00B0C");
        lv_obj_set_style_text_color(g_ui.lbl_temp, lv_color_hex(CLR_AMBER), 0);
        lv_obj_set_style_text_font(g_ui.lbl_temp, font_mid(), 0);
    }

    /* QC button (right) */
    lv_obj_t *qc = lv_button_create(bar);
    if (qc) {
        lv_obj_set_size(qc, 110, 34);
        lv_obj_set_style_bg_color(qc, lv_color_hex(CLR_CYAN), 0);
        lv_obj_set_style_radius(qc, 8, 0);
        lv_obj_add_event_cb(qc, qc_btn_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *ql = lv_label_create(qc);
        if (ql) {
            lv_label_set_text(ql, "VOLTAGE");
            lv_obj_set_style_text_color(ql, lv_color_hex(CLR_BG), 0);
            lv_obj_set_style_text_font(ql, font_sm(), 0);
            lv_obj_center(ql);
        }
    }

    /* ══════════════════════════════════════════════════════════════
     *  Cards Grid — flex row-wrap, 3 per row
     * ══════════════════════════════════════════════════════════════ */

    lv_obj_t *grid = lv_obj_create(root);
    if (!grid) return -1;
    lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(grid, 0, 0);
    lv_obj_set_style_pad_row(grid, 6, 0);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);

    /* Card layout:  31% × 3 + 2×3.5% gap ≈ 100%
     * Row 1: VIN (green) | VOUT (cyan) | Temp (amber)
     * Row 2: IIN  (green) | IA   (cyan) | IC   (cyan) */
    static const struct { uint32_t color; const char *title; } card_def[CARD_COUNT] = {
        { CLR_GREEN,  "INPUT VOLTAGE"  },
        { CLR_CYAN,   "OUTPUT VOLTAGE" },
        { CLR_AMBER,  "CHIP TEMP"      },
        { CLR_GREEN,  "INPUT CURRENT"  },
        { CLR_CYAN,   "USB-A CURRENT"  },
        { CLR_CYAN,   "USB-C CURRENT"  }
    };

    for (int i = 0; i < CARD_COUNT; i++)
    {
        if (make_card(grid, card_def[i].color, card_def[i].title, &g_ui.cards[i]) != 0)
        {
            rt_kprintf("UI: card[%d] alloc fail\n", i);
            return -1;
        }
    }

    make_sep(root);

    /* ══════════════════════════════════════════════════════════════
     *  Protocol & Power Info (flex column)
     * ══════════════════════════════════════════════════════════════ */

    lv_obj_t *info = lv_obj_create(root);
    if (!info) return -1;
    lv_obj_set_width(info, LV_PCT(100));
    lv_obj_set_height(info, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(info, 14, 0);
    lv_obj_set_style_pad_row(info, 6, 0);
    lv_obj_set_style_bg_color(info, lv_color_hex(CLR_CARD), 0);
    lv_obj_set_style_bg_opa(info, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(info, 8, 0);
    lv_obj_set_style_border_width(info, 0, 0);
    lv_obj_clear_flag(info, LV_OBJ_FLAG_SCROLLABLE);

    make_info(info, "PD Version",     &g_ui.lbl_pd);
    make_info(info, "Sub-Protocol",   &g_ui.lbl_proto);
    make_info(info, "Active Ports",   &g_ui.lbl_port);
    make_info(info, "USB-A Power",    &g_ui.lbl_pwr_a);
    make_info(info, "USB-C Power",    &g_ui.lbl_pwr_c);
    make_info(info, "Total Power",    &g_ui.lbl_pwr_t);

    make_sep(root);

    /* ── Footer ── */
    lv_obj_t *foot = lv_obj_create(root);
    if (!foot) return -1;
    lv_obj_set_size(foot, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(foot, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(foot, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(foot, 0, 0);
    lv_obj_set_style_bg_opa(foot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(foot, 0, 0);
    lv_obj_clear_flag(foot, LV_OBJ_FLAG_SCROLLABLE);

    g_ui.lbl_id = lv_label_create(foot);
    if (g_ui.lbl_id) {
        lv_label_set_text(g_ui.lbl_id, "SW3538 v--");
        lv_obj_set_style_text_color(g_ui.lbl_id, lv_color_hex(CLR_DIM), 0);
        lv_obj_set_style_text_font(g_ui.lbl_id, font_sm(), 0);
    }

    lv_obj_t *brand = lv_label_create(foot);
    if (brand) {
        lv_label_set_text(brand, "CHARGER MONITOR");
        lv_obj_set_style_text_color(brand, lv_color_hex(CLR_CYAN_DIM), 0);
        lv_obj_set_style_text_font(brand, font_sm(), 0);
    }

    return 0;
}

/* ══════════════════════════════════════════════════════════════════
 *  Refresh UI labels from snapshot
 * ══════════════════════════════════════════════════════════════════ */

static void safe_set(lv_obj_t *lbl, const char *txt)
{
    if (lbl) lv_label_set_text(lbl, txt);
}

static void charger_ui_refresh(void)
{
    char buf[24];
    const SW3538_RuntimeSnapshot_t *s = &g_sw3538_snapshot;

    if (g_sw3538_last_status != SW3538_OK)
    {
        if (g_ui.dot)     lv_obj_set_style_bg_color(g_ui.dot, lv_color_hex(CLR_RED), 0);
        safe_set(g_ui.lbl_sta,  "OFFLINE");
        safe_set(g_ui.lbl_temp, "-- \u00B0C");

        for (int i = 0; i < CARD_COUNT; i++)
            safe_set(g_ui.cards[i].lbl_value, "---");

        safe_set(g_ui.lbl_pd,     "---");
        safe_set(g_ui.lbl_proto,  "---");
        safe_set(g_ui.lbl_port,   "---");
        safe_set(g_ui.lbl_pwr_a,  "---");
        safe_set(g_ui.lbl_pwr_c,  "---");
        safe_set(g_ui.lbl_pwr_t,  "---");
        safe_set(g_ui.lbl_id,     "SW3538 ERR");
        return;
    }

    /* Top bar status */
    uint8_t cs = s->protocol.comm_status;
    if ((cs & SW3538_PORT_USB_A) && (cs & SW3538_PORT_USB_C))
    {
        if (g_ui.dot) lv_obj_set_style_bg_color(g_ui.dot, lv_color_hex(CLR_CYAN), 0);
        safe_set(g_ui.lbl_sta, "DUAL PORT");
    }
    else if (cs & (SW3538_PORT_USB_A | SW3538_PORT_USB_C))
    {
        if (g_ui.dot) lv_obj_set_style_bg_color(g_ui.dot, lv_color_hex(CLR_GREEN), 0);
        safe_set(g_ui.lbl_sta, "CHARGING");
    }
    else
    {
        if (g_ui.dot) lv_obj_set_style_bg_color(g_ui.dot, lv_color_hex(CLR_AMBER), 0);
        safe_set(g_ui.lbl_sta, "STANDBY");
    }

    rt_snprintf(buf, sizeof(buf), "%ld \u00B0C", (long)s->temp_c);
    safe_set(g_ui.lbl_temp, buf);

    /* Cards: VIN, VOUT, Temp, IIN, IA, IC */
    rt_snprintf(buf, sizeof(buf), "%ld", (long)s->vin_mv);
    safe_set(g_ui.cards[0].lbl_value, buf);

    rt_snprintf(buf, sizeof(buf), "%ld", (long)s->vout_mv);
    safe_set(g_ui.cards[1].lbl_value, buf);

    rt_snprintf(buf, sizeof(buf), "%ld", (long)s->temp_c);
    safe_set(g_ui.cards[2].lbl_value, buf);

    rt_snprintf(buf, sizeof(buf), "%ld", (long)(s->iout_usba_ma + s->iout_usbc_ma));
    safe_set(g_ui.cards[3].lbl_value, buf);

    rt_snprintf(buf, sizeof(buf), "%ld", (long)s->iout_usba_ma);
    safe_set(g_ui.cards[4].lbl_value, buf);

    rt_snprintf(buf, sizeof(buf), "%ld", (long)s->iout_usbc_ma);
    safe_set(g_ui.cards[5].lbl_value, buf);

    /* Info rows */
    safe_set(g_ui.lbl_pd,    s->protocol.pd_version_name);
    safe_set(g_ui.lbl_proto, s->protocol.sub_protocol_name);

    if ((cs & SW3538_PORT_USB_A) && (cs & SW3538_PORT_USB_C))
        safe_set(g_ui.lbl_port, "USB-A + USB-C");
    else if (cs & SW3538_PORT_USB_A)
        safe_set(g_ui.lbl_port, "USB-A");
    else if (cs & SW3538_PORT_USB_C)
        safe_set(g_ui.lbl_port, "USB-C");
    else
        safe_set(g_ui.lbl_port, "None");

    rt_snprintf(buf, sizeof(buf), "%ld mW", (long)s->pout_usba_mw);
    safe_set(g_ui.lbl_pwr_a, buf);

    rt_snprintf(buf, sizeof(buf), "%ld mW", (long)s->pout_usbc_mw);
    safe_set(g_ui.lbl_pwr_c, buf);

    rt_snprintf(buf, sizeof(buf), "%ld mW", (long)s->pout_total_mw);
    safe_set(g_ui.lbl_pwr_t, buf);

    /* Footer */
    rt_snprintf(buf, sizeof(buf), "SW3538 ID:0x%02X", s->version);
    safe_set(g_ui.lbl_id, buf);
}

/* ══════════════════════════════════════════════════════════════════
 *  Timer
 * ══════════════════════════════════════════════════════════════════ */

static void timer_cb(lv_timer_t *tmr)
{
    (void)tmr;

    if (g_sw3538_init_status != SW3538_OK)
    {
        g_sw3538_init_status = SW3538_Init(&g_sw3538_snapshot.version);
        g_sw3538_last_status = g_sw3538_init_status;
    }

    if (g_sw3538_init_status == SW3538_OK)
    {
        SW3538_UpdateData();
    }

    charger_ui_refresh();
}

/* ══════════════════════════════════════════════════════════════════
 *  Public Entry
 * ══════════════════════════════════════════════════════════════════ */

void charger_ui_init(void)
{
    memset(&g_ui, 0, sizeof(g_ui));
    g_ui.vsel = 4;  /* default 20V */

    mod_pins_init();
    ui_voltage_change_callback(20);

    /* Hardware init */
    g_sw3538_init_status = SW3538_Init(&g_sw3538_snapshot.version);
    g_sw3538_last_status = g_sw3538_init_status;
    rt_kprintf("SW3538 init:%d  ID:0x%02X\r\n",
               (int)g_sw3538_init_status, g_sw3538_snapshot.version);

    if (g_sw3538_init_status == SW3538_OK)
        SW3538_UpdateData();

    /* Build UI — with error reporting */
    if (charger_ui_build() != 0)
    {
        rt_kprintf("UI build failed! Check LVGL heap size (LV_MEM_SIZE).\n");
        return;
    }

    /* Data + refresh timer: 1 s */
    lv_timer_create(timer_cb, 1000, NULL);
}


void ui_init(void)
{
    charger_ui_init();
}
