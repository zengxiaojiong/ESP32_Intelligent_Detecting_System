#include "ntc.h"
#include "bsp_adc1.h"
#include "esp_log.h"
#include <math.h>

static const char *TAG = "NTC";

/* 运行时标定参数，默认取 .h 宏定义 */
static float s_r0 = NTC_R_NOMINAL;
static float s_r_pullup = NTC_R_PULLUP;
static float s_beta = NTC_BETA;

/*
 * 函数名：ntc_init
 * 描述  ：初始化 NTC 模块（初始化共享 ADC1 单元）
 * 输入  ：无
 * 输出  ：无
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_init(void)
{
    esp_err_t ret = bsp_adc1_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADC1 init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    return ESP_OK;
}

/*
 * 函数名：ntc_set_params
 * 描述  ：运行时设置 NTC 标定参数
 * 输入  ：r0-25℃标称阻值(Ω), r_pullup-分压电阻(Ω), beta-B值(K)
 * 输出  ：无
 * 返回  ：无
 */
void ntc_set_params(float r0, float r_pullup, float beta)
{
    if (r0 > 0.0f) {
        s_r0 = r0;
    }
    if (r_pullup > 0.0f) {
        s_r_pullup = r_pullup;
    }
    if (beta > 0.0f) {
        s_beta = beta;
    }
}

/*
 * 函数名：ntc_read_raw
 * 描述  ：读取多次采样平均后的 ADC 原始值
 * 输入  ：无
 * 输出  ：raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_read_raw(int *raw)
{
    if (raw == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int64_t sum = 0;
    for (int i = 0; i < NTC_SAMPLE_TIMES; i++) {
        int v = 0;
        esp_err_t ret = bsp_adc1_read_raw(NTC_ADC_CH, &v);
        if (ret != ESP_OK) {
            return ret;
        }
        sum += v;
    }
    *raw = (int)(sum / NTC_SAMPLE_TIMES);
    return ESP_OK;
}

/*
 * 函数名：ntc_read
 * 描述  ：读取 NTC 完整数据（原始值、电压、阻值、温度）
 * 输入  ：无
 * 输出  ：data-NTC 数据结构体
 * 返回  ：ESP_OK 成功
 */
esp_err_t ntc_read(ntc_data_t *data)
{
    if (data == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw = 0;
    esp_err_t ret = ntc_read_raw(&raw);
    if (ret != ESP_OK) {
        return ret;
    }

    int v_mv = (int)((int64_t)raw * BSP_ADC1_VREF_MV / BSP_ADC1_MAX_RAW);
    float v = (float)v_mv / 1000.0f;        /* AO 电压，单位 V */
    float vcc = (float)BSP_ADC1_VREF_MV / 1000.0f; /* 供电电压，单位 V */
    float r_ntc = 0.0f;

    /* 由分压关系反推 NTC 阻值：
     *   NTC_DIVIDER_MODE=0（上拉分压，最常见）：
     *     VCC ─ R_pullup ─ AO ─ NTC ─ GND
     *     V_AO = VCC * R_ntc / (R_pullup + R_ntc)
     *     => R_ntc = R_pullup * V_AO / (VCC - V_AO)
     *   NTC_DIVIDER_MODE=1（下拉分压）：
     *     VCC ─ NTC ─ AO ─ R_pullup ─ GND
     *     V_AO = VCC * R_pullup / (R_ntc + R_pullup)
     *     => R_ntc = R_pullup * (VCC - V_AO) / V_AO
     */
#if NTC_DIVIDER_MODE
    if (v <= 0.001f) {
        return ESP_ERR_INVALID_STATE;       /* 防止除零：AO 接近 0V */
    }
    r_ntc = s_r_pullup * (vcc - v) / v;
#else
    if (v >= vcc - 0.001f) {
        return ESP_ERR_INVALID_STATE;       /* 防止除零：AO 接近 VCC */
    }
    r_ntc = s_r_pullup * v / (vcc - v);
#endif

    /* B 值公式：1/T = 1/T0 + ln(R_ntc/R0)/B，T 为开尔文温度 */
    float t0_k = NTC_T_NOMINAL_C + 273.15f;
    float inv_t = 1.0f / t0_k + logf(r_ntc / s_r0) / s_beta;
    float temp_c = (inv_t > 0.0f) ? (1.0f / inv_t - 273.15f) : -273.15f;

    data->raw = raw;
    data->voltage_mv = v_mv;
    data->resistance_ohm = r_ntc;
    data->temperature_c = temp_c;

    return ESP_OK;
}
