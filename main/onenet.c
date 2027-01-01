#include "onenet.h"

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "esp_log.h"
#include "esp_event.h"
#include "mqtt_client.h"
#include "mbedtls/base64.h"
#include "mbedtls/md.h"

static const char *TAG = "ONENET";

static esp_mqtt_client_handle_t s_client = NULL;
static volatile bool s_connected = false;
static char s_token[256] = {0};

/* ======================== OneNET token 生成 ======================== */

/* token 中 value 需要 URL 编码的特殊字符 */
static size_t url_encode(const char *src, char *dst, size_t dst_size)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t j = 0;

    for (size_t i = 0; src[i] != '\0'; i++) {
        unsigned char c = (unsigned char)src[i];
        bool need = (c == '+') || (c == ' ') || (c == '/') || (c == '?') ||
                    (c == '%') || (c == '#') || (c == '&') || (c == '=');
        if (need) {
            if (j + 3 >= dst_size) {
                break;
            }
            dst[j++] = '%';
            dst[j++] = hex[c >> 4];
            dst[j++] = hex[c & 0x0F];
        } else {
            if (j + 1 >= dst_size) {
                break;
            }
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
    return j;
}

esp_err_t onenet_generate_token(char *buf, size_t buf_size)
{
    if (buf == NULL || buf_size < 64) {
        return ESP_ERR_INVALID_ARG;
    }

#if ONENET_USE_FIXED_TOKEN
    snprintf(buf, buf_size, "%s", ONENET_FIXED_TOKEN);
    return ESP_OK;
#else
    /* res: products/{产品ID}/devices/{设备名称}（签名用原始串，传输时 URL 编码） */
    char res[128];
    snprintf(res, sizeof(res), "products/%s/devices/%s", ONENET_PROID, ONENET_DEVNAME);

    /* 参与签名的字符串按参数名排序：et \n method \n res \n version，仅取 value */
    char sig_src[256];
    snprintf(sig_src, sizeof(sig_src), "%llu\nsha1\n%s\n2018-10-31",
             (unsigned long long)ONENET_TOKEN_ET, res);

    /* accessKey 需先 base64 解码 */
    unsigned char key[128];
    size_t key_len = sizeof(key);
    int ret = mbedtls_base64_decode(key, sizeof(key), &key_len,
                                    (const unsigned char *)ONENET_DEVKEY,
                                    strlen(ONENET_DEVKEY));
    if (ret != 0) {
        ESP_LOGW(TAG, "device key base64 decode failed (%d), use raw key", ret);
        size_t raw_len = strlen(ONENET_DEVKEY);
        if (raw_len >= sizeof(key)) {
            raw_len = sizeof(key) - 1;
        }
        memcpy(key, ONENET_DEVKEY, raw_len);
        key_len = raw_len;
    }

    const mbedtls_md_info_t *md_info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA1);
    if (md_info == NULL) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    unsigned char digest[32];
    ret = mbedtls_md_hmac(md_info, key, key_len,
                          (const unsigned char *)sig_src, strlen(sig_src), digest);
    if (ret != 0) {
        ESP_LOGE(TAG, "hmac sha1 failed: %d", ret);
        return ESP_FAIL;
    }

    unsigned char sign_b64[64];
    size_t sign_b64_len = 0;
    ret = mbedtls_base64_encode(sign_b64, sizeof(sign_b64), &sign_b64_len,
                                digest, mbedtls_md_get_size(md_info));
    if (ret != 0) {
        ESP_LOGE(TAG, "base64 encode failed: %d", ret);
        return ESP_FAIL;
    }
    sign_b64[sign_b64_len] = '\0';

    char res_enc[256];
    char sign_enc[128];
    url_encode(res, res_enc, sizeof(res_enc));
    url_encode((const char *)sign_b64, sign_enc, sizeof(sign_enc));

    int n = snprintf(buf, buf_size,
                     "version=2018-10-31&res=%s&et=%llu&method=sha1&sign=%s",
                     res_enc, (unsigned long long)ONENET_TOKEN_ET, sign_enc);
    if (n <= 0 || (size_t)n >= buf_size) {
        return ESP_ERR_INVALID_SIZE;
    }
    return ESP_OK;
#endif
}

/* ======================== MQTT 事件处理 ======================== */

static void onenet_mqtt_event_handler(void *handler_args, esp_event_base_t base,
                                      int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        s_connected = true;
        ESP_LOGI(TAG, "OneNET MQTT connected");
        /* 订阅属性上报回复（可看到平台校验结果）与属性设置主题，均用 QoS1 */
        esp_mqtt_client_subscribe(event->client, ONENET_TOPIC_POST_REPLY, 1);
        esp_mqtt_client_subscribe(event->client, ONENET_TOPIC_SET, 1);
        break;

    case MQTT_EVENT_DISCONNECTED:
        s_connected = false;
        ESP_LOGW(TAG, "OneNET MQTT disconnected");
        break;

    case MQTT_EVENT_DATA: {
        char topic[160];
        char payload[256];
        int tlen = event->topic_len;
        int dlen = event->data_len;
        if (tlen >= (int)sizeof(topic)) {
            tlen = (int)sizeof(topic) - 1;
        }
        if (dlen >= (int)sizeof(payload)) {
            dlen = (int)sizeof(payload) - 1;
        }
        memcpy(topic, event->topic, tlen);
        topic[tlen] = '\0';
        memcpy(payload, event->data, dlen);
        payload[dlen] = '\0';

        ESP_LOGI(TAG, "MQTT RX topic=%s", topic);
        ESP_LOGI(TAG, "MQTT RX data=%s", payload);
        if (strstr(topic, "/thing/property/post/reply") != NULL) {
            /* 平台校验结果：code=200 表示属性已写入物模型 */
            ESP_LOGI(TAG, "OneNET property post reply: %s", payload);
        }
        break;
    }

    case MQTT_EVENT_ERROR:
        if (event->error_handle != NULL) {
            ESP_LOGE(TAG, "OneNET MQTT error, type=%d, tcp_connect=%d, tls_handshake=%d",
                     event->error_handle->error_type,
                     event->error_handle->esp_tls_last_esp_err,
                     event->error_handle->esp_tls_stack_err);
        } else {
            ESP_LOGE(TAG, "OneNET MQTT error");
        }
        break;

    default:
        break;
    }
}

esp_err_t onenet_init(void)
{
    esp_err_t ret = onenet_generate_token(s_token, sizeof(s_token));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "generate token failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "OneNET token: %s", s_token);

    esp_mqtt_client_config_t mqtt_cfg = {0};
    mqtt_cfg.broker.address.uri = ONENET_MQTT_URI;
    mqtt_cfg.credentials.client_id = ONENET_DEVNAME;     /* 设备名称 */
    mqtt_cfg.credentials.username = ONENET_PROID;        /* 产品ID */
    mqtt_cfg.credentials.authentication.password = s_token;
    mqtt_cfg.session.keepalive = ONENET_KEEPALIVE_SEC;
    mqtt_cfg.network.reconnect_timeout_ms = ONENET_RECONNECT_MS;

    s_client = esp_mqtt_client_init(&mqtt_cfg);
    if (s_client == NULL) {
        ESP_LOGE(TAG, "esp_mqtt_client_init failed");
        return ESP_FAIL;
    }
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID,
                                   onenet_mqtt_event_handler, NULL);
    ret = esp_mqtt_client_start(s_client);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_mqtt_client_start failed: %s", esp_err_to_name(ret));
        return ret;
    }
    return ESP_OK;
}

bool onenet_is_connected(void)
{
    return s_connected;
}

/* 把属性整数值钳制到物模型取值范围，避免越界导致整包校验失败 */
static int clamp_prop(int value, int min_val, int max_val)
{
    if (value < min_val) {
        return min_val;
    }
    if (value > max_val) {
        return max_val;
    }
    return value;
}

esp_err_t onenet_report_properties(int humi, int light, int ntc, int temp)
{
    if (!s_connected || s_client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    char msg[256];
    int pos = snprintf(msg, sizeof(msg),
                       "{\"id\":\"1\",\"version\":\"1.0\",\"params\":{");
    int items = 0;

    /* OneNET 新版物模型：每个属性值必须包裹在 {"value":...} 中，整型用 %d */
    if (humi >= 0) {
        pos += snprintf(msg + pos, sizeof(msg) - pos, "%s\"humi\":{\"value\":%d}",
                        items ? "," : "", clamp_prop(humi, 0, 100));
        items++;
    }
    if (light >= 0) {
        pos += snprintf(msg + pos, sizeof(msg) - pos, "%s\"light\":{\"value\":%d}",
                        items ? "," : "", clamp_prop(light, 1, 100));
        items++;
    }
    if (ntc >= 0) {
        pos += snprintf(msg + pos, sizeof(msg) - pos, "%s\"ntc\":{\"value\":%d}",
                        items ? "," : "", clamp_prop(ntc, 1, 1000));
        items++;
    }
    if (temp >= 0) {
        pos += snprintf(msg + pos, sizeof(msg) - pos, "%s\"temp\":{\"value\":%d}",
                        items ? "," : "", clamp_prop(temp, 1, 50));
        items++;
    }
    if (items == 0 || pos <= 0 || pos >= (int)sizeof(msg)) {
        return ESP_ERR_INVALID_SIZE;
    }
    snprintf(msg + pos, sizeof(msg) - pos, "}}");

    ESP_LOGI(TAG, "Upload: %s", msg);
    /* 属性上报必须 QoS1，QoS0 会被 OneNET 平台丢弃 */
    int msg_id = esp_mqtt_client_publish(s_client, ONENET_TOPIC_POST,
                                         msg, 0, 1, 0);
    if (msg_id < 0) {
        ESP_LOGE(TAG, "OneNET publish failed");
        return ESP_FAIL;
    }
    return ESP_OK;
}
