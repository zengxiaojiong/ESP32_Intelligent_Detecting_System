#ifndef BSP_ADC1_H
#define BSP_ADC1_H

#include <stdint.h>
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

/*
 * ADC1 共享底层驱动
 * ESP32-S3 的 ADC1 单次转换单元整个系统只能创建一次，
 * 光敏模块与 NTC 模块共用同一个 ADC1 句柄，避免重复 adc_oneshot_new_unit 失败。
 * 注意：ADC1 可在 WiFi 开启时正常工作；ADC2 与 WiFi 冲突，模拟采集一律用 ADC1。
 */

#define BSP_ADC1_ATTEN      ADC_ATTEN_DB_12     /* 衰减 12dB，量程约 0~3.3V */
#define BSP_ADC1_BITWIDTH   ADC_BITWIDTH_12     /* 12 位精度，原始值 0~4095 */
#define BSP_ADC1_VREF_MV    3300                /* 未校准时的满量程电压(mV) */
#define BSP_ADC1_MAX_RAW    4095                /* 12 位最大值 */

/*
 * 函数名：bsp_adc1_init
 * 描述  ：初始化共享 ADC1 单次转换单元（幂等，可重复调用）
 * 输入  ：无
 * 输出  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_init(void);

/*
 * 函数名：bsp_adc1_read_raw
 * 描述  ：读取指定 ADC1 通道的原始值（首次使用自动配置通道）
 * 输入  ：channel-ADC1 通道号（如 ADC_CHANNEL_4 对应 GPIO5）
 * 输出  ：out_raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_read_raw(adc_channel_t channel, int *out_raw);

/*
 * 函数名：bsp_adc1_read_voltage_mv
 * 描述  ：读取指定 ADC1 通道的校准电压（无校准数据时线性换算）
 * 输入  ：channel-ADC1 通道号
 * 输出  ：out_mv-电压值，单位 mV
 * 返回  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_read_voltage_mv(adc_channel_t channel, int *out_mv);

#endif /* BSP_ADC1_H */
