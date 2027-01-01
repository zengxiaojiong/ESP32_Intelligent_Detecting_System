#ifndef PHOTOSENSOR_H
#define PHOTOSENSOR_H

#include <stdint.h>
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

/*
 * 光敏传感器模块驱动（光敏电阻 + 分压，模拟量 AO 输出）
 * 接线：VCC→3.3V, GND→GND, AO→GPIO5 (ADC1_CH4)
 * 说明：光敏电阻阻值随光照增强而减小，AO 电压变化方向取决于模块分压方式。
 *       本模块 AO 随光照增强而降低（遮光时 raw 偏大、有光照时 raw 偏小），
 *       因此翻转百分比换算，使遮光时数值变小、有光照时数值变大；
 *       若实测方向相反，将 PHOTOSENSOR_INVERT 置 0 即可改回。
 */

/* ============ 硬件引脚配置（按实际接线修改） ============ */
#define PHOTOSENSOR_ADC_CH      ADC_CHANNEL_4   /* GPIO5 对应 ADC1_CH4 */
#define PHOTOSENSOR_SAMPLE_TIMES 8              /* 多次采样平均，抑制抖动 */
#define PHOTOSENSOR_INVERT      1               /* 1-遮光数值小、有光照数值大；0-方向翻转 */

typedef struct {
    int raw;        /* 12 位 ADC 原始值 0~4095 */
    int voltage_mv; /* AO 电压，单位 mV */
    float percent;  /* 相对光照强度 0~100% */
} photosensor_data_t;

/*
 * 函数名：photosensor_init
 * 描述  ：初始化光敏传感器（初始化共享 ADC1 单元）
 * 输入  ：无
 * 输出  ：无
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_init(void);

/*
 * 函数名：photosensor_read_raw
 * 描述  ：读取多次采样平均后的 ADC 原始值
 * 输入  ：无
 * 输出  ：raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_read_raw(int *raw);

/*
 * 函数名：photosensor_read
 * 描述  ：读取光照强度完整数据（原始值、电压、百分比）
 * 输入  ：无
 * 输出  ：data-光照数据结构体
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_read(photosensor_data_t *data);

#endif /* PHOTOSENSOR_H */
