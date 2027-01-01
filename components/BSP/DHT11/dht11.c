#include "dht11.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static gpio_num_t s_gpio = DHT11_GPIO;

/* 微秒级延时（基于 esp_timer，精度 1us） */
static void dht11_delay_us(uint32_t us)
{
    int64_t start = esp_timer_get_time();
    while ((esp_timer_get_time() - start) < (int64_t)us) {
    }
}

/* 等待总线到达指定电平，带超时保护防止死等 */
static esp_err_t dht11_wait_level(uint8_t level, uint32_t timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(s_gpio) != level) {
        if ((esp_timer_get_time() - start) >= (int64_t)timeout_us) {
            return ESP_ERR_TIMEOUT;
        }
    }
    return ESP_OK;
}

esp_err_t dht11_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << s_gpio,
        .mode = GPIO_MODE_OUTPUT_OD,   /* 开漏输出，配合内部上拉 */
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        return ret;
    }

    gpio_set_level(s_gpio, 1);
    vTaskDelay(pdMS_TO_TICKS(100));    /* 上电稳定 */
    return ESP_OK;
}

esp_err_t dht11_read(dht11_data_t *data)
{
    if (data == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    /* 主机发送开始信号：拉低 >=18ms，再拉高 20~40us */
    gpio_set_direction(s_gpio, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(s_gpio, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(s_gpio, 1);
    dht11_delay_us(30);
    gpio_set_direction(s_gpio, GPIO_MODE_INPUT);

    /* 等待 DHT11 响应：80us 低 + 80us 高 */
    if (dht11_wait_level(0, 100) != ESP_OK ||
        dht11_wait_level(1, 100) != ESP_OK ||
        dht11_wait_level(0, 100) != ESP_OK) {
        return ESP_ERR_TIMEOUT;
    }

    /* 读取 40bit：每 bit 为 50us 低 + 高电平宽度（26~28us 为 0，70us 为 1） */
    uint8_t bytes[5] = {0};
    for (int i = 0; i < 40; i++) {
        if (dht11_wait_level(1, 100) != ESP_OK) {
            return ESP_ERR_TIMEOUT;
        }
        int64_t high_start = esp_timer_get_time();
        while (gpio_get_level(s_gpio) == 1 &&
               (esp_timer_get_time() - high_start) < 100) {
        }
        uint8_t bit = ((esp_timer_get_time() - high_start) > 50) ? 1 : 0;
        bytes[i / 8] = (bytes[i / 8] << 1) | bit;
    }

    /* 校验和 = 前 4 字节之和的低 8 位 */
    if ((uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]) != bytes[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    data->humidity = bytes[0];
    data->humidity_dec = bytes[1];
    data->temperature = bytes[2];
    data->temperature_dec = bytes[3];
    return ESP_OK;
}
