#include "photosensor.h"
#include "bsp_adc1.h"
#include "esp_log.h"

static const char *TAG = "PHOTOSENSOR";

/*
 * 函数名：photosensor_init
 * 描述  ：初始化光敏传感器（初始化共享 ADC1 单元）
 * 输入  ：无
 * 输出  ：无
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_init(void)
{
    esp_err_t ret = bsp_adc1_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADC1 init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    return ESP_OK;
}

/*
 * 函数名：photosensor_read_raw
 * 描述  ：读取多次采样平均后的 ADC 原始值
 * 输入  ：无
 * 输出  ：raw-原始值 0~4095
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_read_raw(int *raw)
{
    if (raw == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int64_t sum = 0;
    for (int i = 0; i < PHOTOSENSOR_SAMPLE_TIMES; i++) {
        int v = 0;
        esp_err_t ret = bsp_adc1_read_raw(PHOTOSENSOR_ADC_CH, &v);
        if (ret != ESP_OK) {
            return ret;
        }
        sum += v;
    }
    *raw = (int)(sum / PHOTOSENSOR_SAMPLE_TIMES);
    return ESP_OK;
}

/*
 * 函数名：photosensor_read
 * 描述  ：读取光照强度完整数据（原始值、电压、百分比）
 * 输入  ：无
 * 输出  ：data-光照数据结构体
 * 返回  ：ESP_OK 成功
 */
esp_err_t photosensor_read(photosensor_data_t *data)
{
    if (data == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw = 0;
    esp_err_t ret = photosensor_read_raw(&raw);
    if (ret != ESP_OK) {
        return ret;
    }

    data->raw = raw;
    data->voltage_mv = (int)((int64_t)raw * BSP_ADC1_VREF_MV / BSP_ADC1_MAX_RAW);

    /* 百分比 = 原始值 / 满量程 * 100%；AO 随光照增强而降低时翻转，
       使遮光时数值变小、有光照时数值变大 */
    float pct = (float)raw / (float)BSP_ADC1_MAX_RAW * 100.0f;
#if PHOTOSENSOR_INVERT
    pct = 100.0f - pct;
#endif
    if (pct < 0.0f) {
        pct = 0.0f;
    } else if (pct > 100.0f) {
        pct = 100.0f;
    }
    data->percent = pct;

    return ESP_OK;
}
