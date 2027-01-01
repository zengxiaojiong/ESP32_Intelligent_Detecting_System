#include "bsp_adc1.h"
#include <string.h>
#include "esp_log.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

static const char *TAG = "BSP_ADC1";

static adc_oneshot_unit_handle_t s_adc1_handle = NULL;
static adc_cali_handle_t s_cali_handle = NULL;
static uint32_t s_ch_configured_mask = 0;   /* 已配置过的通道位掩码，避免重复配置 */

/* ======================== 校准方案（可选，失败则回退线性换算） ======================== */
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
static esp_err_t bsp_adc1_cali_init(void)
{
    adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = ADC_UNIT_1,
        .atten = BSP_ADC1_ATTEN,
        .bitwidth = BSP_ADC1_BITWIDTH,
    };
    return adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali_handle);
}
#endif

/*
 * 函数名：bsp_adc1_init
 * 描述  ：初始化共享 ADC1 单次转换单元（幂等，可重复调用）
 * 输入  ：无
 * 输出  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_init(void)
{
    if (s_adc1_handle != NULL) {
        return ESP_OK;      /* 已初始化，直接返回 */
    }

    adc_oneshot_unit_init_cfg_t init_cfg = {
        .unit_id = ADC_UNIT_1,
        .clk_src = ADC_RTC_CLK_SRC_DEFAULT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    esp_err_t ret = adc_oneshot_new_unit(&init_cfg, &s_adc1_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_new_unit failed: %s", esp_err_to_name(ret));
        return ret;
    }

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    ret = bsp_adc1_cali_init();
    if (ret != ESP_OK) {
        /* 未烧录校准数据时不影响使用，电压换算自动回退为线性近似 */
        ESP_LOGW(TAG, "ADC calibration unavailable (%s), use linear conversion",
                 esp_err_to_name(ret));
        s_cali_handle = NULL;
    }
#endif
    return ESP_OK;
}

/*
 * 函数名：bsp_adc1_read_raw
 * 描述  ：读取指定 ADC1 通道的原始值（首次使用自动配置通道）
 * 输入  ：channel-ADC1 通道号
 * 输出  ：out_raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_read_raw(adc_channel_t channel, int *out_raw)
{
    if (out_raw == 0 || s_adc1_handle == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* 首次使用某通道时配置其衰减与位宽 */
    if ((s_ch_configured_mask & (1U << channel)) == 0) {
        adc_oneshot_chan_cfg_t chan_cfg = {
            .atten = BSP_ADC1_ATTEN,
            .bitwidth = BSP_ADC1_BITWIDTH,
        };
        esp_err_t ret = adc_oneshot_config_channel(s_adc1_handle, channel, &chan_cfg);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "config channel %d failed: %s", channel, esp_err_to_name(ret));
            return ret;
        }
        s_ch_configured_mask |= (1U << channel);
    }

    return adc_oneshot_read(s_adc1_handle, channel, out_raw);
}

/*
 * 函数名：bsp_adc1_read_voltage_mv
 * 描述  ：读取指定 ADC1 通道的校准电压（无校准数据时线性换算）
 * 输入  ：channel-ADC1 通道号
 * 输出  ：out_mv-电压值，单位 mV
 * 返回  ：ESP_OK 成功
 */
esp_err_t bsp_adc1_read_voltage_mv(adc_channel_t channel, int *out_mv)
{
    if (out_mv == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw = 0;
    esp_err_t ret = bsp_adc1_read_raw(channel, &raw);
    if (ret != ESP_OK) {
        return ret;
    }

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    if (s_cali_handle != NULL) {
        return adc_cali_raw_to_voltage(s_cali_handle, raw, out_mv);
    }
#endif
    /* 线性回退：raw / 4095 * 3300mV */
    *out_mv = (int)((int64_t)raw * BSP_ADC1_VREF_MV / BSP_ADC1_MAX_RAW);
    return ESP_OK;
}
