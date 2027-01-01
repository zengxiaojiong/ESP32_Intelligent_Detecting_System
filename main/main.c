/**
 * @brief  基于 ESP32-S3-N16R8 的多传感器环境监测与 OneNET 上云终端
 *         WiFi-STA 连接部分参照 14_WiFi_STA_ST7735s/main.c
 */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_err.h"

#include "st7735s.h"
#include "dht11.h"
#include "photosensor.h"
#include "ntc.h"
#include "onenet.h"

/* ======================== WiFi 配置（按实际路由器修改） ======================== */
#define DEFAULT_SSID        "YOUR_WIFI_SSID"
#define DEFAULT_PWD         "YOUR_WIFI_PASSWORD"

/* 传感器采集与 OneNET 上报周期：DHT11 两次读取间隔建议 >= 2s */
#define SENSOR_PERIOD_MS    2000

static const char *TAG = "MAIN";
static EventGroupHandle_t s_wifi_event;
#define WIFI_CONNECTED_BIT  BIT0
#define WIFI_FAIL_BIT       BIT1

#define WIFICONFIG()   {                            \
    .sta = {                                        \
        .ssid = DEFAULT_SSID,                       \
        .password = DEFAULT_PWD,                    \
        .threshold.authmode = WIFI_AUTH_WPA2_PSK,   \
    },                                              \
}

/* ======================== WiFi 加载界面（蓝色，仅连接阶段显示） ======================== */
/* 与红色主界面分时显示：进入前整屏清屏，两者绝不同屏，避免红蓝字体冲突 */
static void wifi_loading_display(uint8_t flag)
{
    st7735s_clear();
    st7735s_set_text_color(ST7735S_BLUE);
    st7735s_show_string(0, 8,  "WiFi Loading", 8);
    st7735s_show_string(0, 24, "ssid:" DEFAULT_SSID, 8);

    if (flag == 2) {
        st7735s_show_string(0, 48, "Connected!", 8);
    } else if (flag == 1) {
        st7735s_show_string(0, 48, "Connect Fail", 8);
    } else {
        st7735s_show_string(0, 48, "Connecting...", 8);
    }
    st7735s_refresh();
}


/* ======================== 主界面（红色，WiFi 连上后显示） ======================== */
static void main_ui_init(bool wifi_ok)
{
    st7735s_clear();                       /* 清掉 WiFi 加载界面 */
    st7735s_set_text_color(ST7735S_RED);   /* 主界面统一红色字体 */
    st7735s_show_string(0, 4,  "Temp: --.- C", 8);
    st7735s_show_string(0, 16, "Humi: --.- %", 8);
    st7735s_show_string(0, 28, "Light: --.- %", 8);
    st7735s_show_string(0, 40, "NTC: --.- C", 8);
    st7735s_show_string(0, 52, wifi_ok ? "WiFi: OK" : "WiFi: FAIL", 8);
    st7735s_show_string(0, 64, "OneNET: wait", 8);
    st7735s_refresh();
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    static int s_retry_num = 0;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        wifi_loading_display(0);
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_CONNECTED) {
        wifi_loading_display(2);
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < 20) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG, "connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event, WIFI_CONNECTED_BIT);
    }
}

static bool wifi_sta_init(void)
{
    esp_netif_t *sta_netif = NULL;
    s_wifi_event = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    sta_netif = esp_netif_create_default_wifi_sta();
    assert(sta_netif);

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                               &wifi_event_handler, NULL));

    wifi_config_t wifi_config = WIFICONFIG();
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_wifi_event,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE, pdFALSE, portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s", DEFAULT_SSID);
        return true;
    } else if (bits & WIFI_FAIL_BIT) {
        wifi_loading_display(1);
        ESP_LOGI(TAG, "Failed to connect to SSID:%s", DEFAULT_SSID);
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
    return false;
}

/* ======================== 主程序 ======================== */
void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    st7735s_init();
    dht11_init();
    photosensor_init();
    ntc_init();

    bool wifi_ok = wifi_sta_init();   /* 阻塞等待 WiFi：期间仅显示蓝色 WiFi 加载界面 */
    onenet_init();                    /* 启动 OneNET MQTT 客户端（自动重连） */
    main_ui_init(wifi_ok);            /* 清屏后切到红色主界面，与加载界面互斥 */

    dht11_data_t data;
    photosensor_data_t light;
    ntc_data_t ntc;
    char line[32];

    while (1) {
        /* -1 表示本轮该项读取失败，上报时自动跳过，避免上传无效值 */
        int humi = -1, temp = -1, light_pct = -1, ntc_temp = -1;

        if (dht11_read(&data) == ESP_OK) {
            humi = data.humidity;
            temp = data.temperature;

            snprintf(line, sizeof(line), "Temp: %u.%u C",
                     data.temperature, data.temperature_dec);
            st7735s_clear_area(0, 4, ST7735S_WIDTH, 8);
            st7735s_show_string(0, 4, line, 8);

            snprintf(line, sizeof(line), "Humi: %u.%u %%",
                     data.humidity, data.humidity_dec);
            st7735s_clear_area(0, 16, ST7735S_WIDTH, 8);
            st7735s_show_string(0, 16, line, 8);
        } else {
            ESP_LOGW(TAG, "DHT11 read failed");
        }

        if (photosensor_read(&light) == ESP_OK) {
            light_pct = (int)(light.percent + 0.5f);

            snprintf(line, sizeof(line), "Light: %.1f %%", light.percent);
            st7735s_clear_area(0, 28, ST7735S_WIDTH, 8);
            st7735s_show_string(0, 28, line, 8);
        }

        if (ntc_read(&ntc) == ESP_OK) {
            ntc_temp = (int)(ntc.temperature_c + 0.5f);

            snprintf(line, sizeof(line), "NTC: %.1f C", ntc.temperature_c);
            st7735s_clear_area(0, 40, ST7735S_WIDTH, 8);
            st7735s_show_string(0, 40, line, 8);
        }

        st7735s_clear_area(0, 64, ST7735S_WIDTH, 8);
        st7735s_show_string(0, 64,
                            onenet_is_connected() ? "OneNET: online" : "OneNET: offline", 8);
        st7735s_refresh();

        /* 物模型属性上报：{"id":"1","version":"1.0","params":{"humi":{"value":..},...}} */
        onenet_report_properties(humi, light_pct, ntc_temp, temp);

        vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
