#ifndef DHT11_H
#define DHT11_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"

/* DHT11 数据引脚（按实际接线修改） */
#define DHT11_GPIO              GPIO_NUM_4
/* 两次读取的最小间隔，DHT11 建议 >= 2s */
#define DHT11_READ_INTERVAL_MS  1000

typedef struct {
    uint8_t humidity;        // 整数湿度 (%)
    uint8_t temperature;     // 整数温度 (°C)
    uint8_t humidity_dec;    // 湿度小数部分（DHT11 通常为 0）
    uint8_t temperature_dec; // 温度小数部分（DHT11 通常为 0）
} dht11_data_t;

/**
 * @brief 初始化 DHT11 驱动（引脚由 DHT11_GPIO 指定）
 * @return ESP_OK 成功
 */
esp_err_t dht11_init(void);

/**
 * @brief 读取温湿度数据
 * @param data 输出数据结构
 * @return ESP_OK 成功，ESP_ERR_TIMEOUT 传感器无响应，ESP_ERR_INVALID_CRC 校验失败
 */
esp_err_t dht11_read(dht11_data_t *data);

#endif
