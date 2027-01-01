#ifndef NTC_H
#define NTC_H

#include <stdint.h>
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

/*
 * NTC 热敏电阻模块驱动（NTC + 分压电阻，模拟量 AO 输出）
 * 接线：VCC→3.3V, GND→GND, AO→GPIO6 (ADC1_CH5)
 * 温度换算采用 B 值公式：1/T = 1/T0 + ln(R/R0)/B，T 为开尔文温度
 */

/* ============ 硬件引脚配置（按实际接线修改） ============ */
#define NTC_ADC_CH          ADC_CHANNEL_5   /* GPIO6 对应 ADC1_CH5 */
#define NTC_SAMPLE_TIMES    8               /* 多次采样平均，抑制抖动 */

/* ============ NTC 参数（按模块规格书修改） ============ */
#define NTC_R_NOMINAL       10000.0f    /* 25℃ 时的标称阻值 R0，单位 Ω（10k NTC） */
#define NTC_R_PULLUP        10000.0f    /* 模块分压电阻阻值，单位 Ω（常见 10k） */
#define NTC_BETA            3950.0f     /* B 值，单位 K（10k B3950 常见） */
#define NTC_T_NOMINAL_C     25.0f       /* 标称阻值对应的参考温度，单位 ℃ */
#define NTC_DIVIDER_MODE    0           /* 分压方式：0-上拉分压(常见)，1-下拉分压，见 .c 说明 */

typedef struct {
    int raw;                /* 12 位 ADC 原始值 0~4095 */
    int voltage_mv;         /* AO 电压，单位 mV */
    float resistance_ohm;   /* 换算得到的 NTC 阻值，单位 Ω */
    float temperature_c;    /* 换算得到的温度，单位 ℃ */
} ntc_data_t;

/*
 * 函数名：ntc_init
 * 描述  ：初始化 NTC 模块（初始化共享 ADC1 单元）
 * 输入  ：无
 * 输出  ：无
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_init(void);

/*
 * 函数名：ntc_set_params
 * 描述  ：运行时设置 NTC 标定参数（不同模块/需校准时调用，不调用则用上面宏默认值）
 * 输入  ：r0-25℃标称阻值(Ω), r_pullup-分压电阻(Ω), beta-B值(K)
 * 输出  ：无
 * 返回  ：无
 */
void ntc_set_params(float r0, float r_pullup, float beta);

/*
 * 函数名：ntc_read_raw
 * 描述  ：读取多次采样平均后的 ADC 原始值
 * 输入  ：无
 * 输出  ：raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_read_raw(int *raw);

/*
 * 函数名：ntc_read
 * 描述  ：读取 NTC 完整数据（原始值、电压、阻值、温度）
 * 输入  ：无
 * 输出  ：data-NTC 数据结构体
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_read(ntc_data_t *data);

#endif /* NTC_H */
