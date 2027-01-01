#ifndef ONENET_H
#define ONENET_H

#include <stddef.h>
#include <stdbool.h>
#include "esp_err.h"

/*
 * OneNET 物联网平台（新版物模型 / OneJSON）接入模块
 * 基于 ESP-IDF 内置 esp-mqtt 组件，设备端自动计算 token 完成鉴权。
 *
 * 物模型属性（全部为 int32 只读）：
 *   humi  湿度      0 ~ 100   %RH
 *   light 光照强度  1 ~ 100   %
 *   ntc   热敏      1 ~ 1000  ℃
 *   temp  温度      1 ~ 50    ℃
 */

/* ======================== 设备配置区（烧录前必须修改） ======================== */
#define ONENET_PROID            "YOUR_ONENET_PRODUCT_ID"        /* OneNET 控制台 -> 产品管理 -> 产品ID */
#define ONENET_DEVNAME          "YOUR_ONENET_DEVICE_NAME"      /* OneNET 控制台 -> 设备管理 -> 设备名称 */
#define ONENET_DEVKEY           "YOUR_ONENET_DEVICE_KEY"       /* OneNET 控制台 -> 设备管理 -> 设备key（Base64 串） */
#define ONENET_TOKEN_ET         2000000000ULL   /* token 过期时间(Unix秒,约2033年)，必须大于当前时间 */

/* 若已在平台/工具上算好 token，可将 ONENET_USE_FIXED_TOKEN 置 1 并填入下方 */
#define ONENET_USE_FIXED_TOKEN  0
#define ONENET_FIXED_TOKEN      ""

/* ======================== 连接参数 ======================== */
#define ONENET_MQTT_URI         "mqtt://mqtts.heclouds.com:1883"   /* 非加密；TLS 用 mqtts://mqttstls.heclouds.com:8883 */
#define ONENET_KEEPALIVE_SEC    120                                 /* OneNET 要求 10~1800 秒 */
#define ONENET_RECONNECT_MS     5000

/* ======================== 物模型主题 ======================== */
#define ONENET_TOPIC_POST        "$sys/" ONENET_PROID "/" ONENET_DEVNAME "/thing/property/post"
#define ONENET_TOPIC_POST_REPLY  "$sys/" ONENET_PROID "/" ONENET_DEVNAME "/thing/property/post/reply"
#define ONENET_TOPIC_SET         "$sys/" ONENET_PROID "/" ONENET_DEVNAME "/thing/property/set"
#define ONENET_TOPIC_SET_REPLY   "$sys/" ONENET_PROID "/" ONENET_DEVNAME "/thing/property/set_reply"

/**
 * @brief 按 OneNET token 算法生成 MQTT 连接密码
 * @param buf      输出缓冲区
 * @param buf_size 缓冲区大小（建议 >= 256）
 * @return ESP_OK 成功
 */
esp_err_t onenet_generate_token(char *buf, size_t buf_size);

/**
 * @brief 初始化并启动 OneNET MQTT 客户端（含自动重连、订阅上报回复主题）
 * @return ESP_OK 成功
 */
esp_err_t onenet_init(void);

/**
 * @brief 查询 MQTT 是否已连接 OneNET
 */
bool onenet_is_connected(void);

/**
 * @brief 上报物模型属性（OneJSON 格式，属性值用 {"value":...} 包装）
 * @param humi  湿度 0~100，<0 表示本轮该项无效、跳过
 * @param light 光照强度 1~100，<0 表示跳过
 * @param ntc   热敏 1~1000，<0 表示跳过
 * @param temp  温度 1~50，<0 表示跳过
 * @return ESP_OK 已发布；其它值表示未发布（未连接 / 全部无效 / 组包失败）
 */
esp_err_t onenet_report_properties(int humi, int light, int ntc, int temp);

#endif /* ONENET_H */
