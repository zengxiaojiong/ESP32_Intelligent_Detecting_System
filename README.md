# 基于 ESP32-S3-N16R8 的智能检测系统

一个基于 ESP-IDF 的多传感器环境监测与 OneNET 上云终端：采集 DHT11 温湿度、光敏光照强度、NTC 温度，在 ST7735S 屏幕上本地实时显示，并通过 WiFi + MQTT 上报至中国移动 OneNET 云平台。

系统定位为**纯数据采集与监测**，不含按键交互、阈值报警与执行器控制。

## 功能特性

- **DHT11 温湿度采集**：单总线读取，采集周期 2 秒；读取失败时保留有效值并跳过本轮无效上报
- **光敏传感器光照采集**：ADC1 多次采样（8 次平均）滤波，转换为相对亮度百分比
- **NTC 热敏电阻温度采集**：ADC1 多次采样平均，按 B 值公式换算（默认 10kΩ / B3950），与 DHT11 形成双路温度对照
- **ST7735S 本地显示**：128×128 SPI 屏幕（40MHz），分区刷新 Temp / Humi / Light / NTC / WiFi / OneNET 状态；WiFi 连接阶段显示红色加载界面，连上后切换为蓝色主界面
- **WiFi STA 联网**：上电自动连接，断线自动重连（最多重试 20 次）
- **OneNET 云端上传**：基于 `esp-mqtt` 接入新版物模型（OneJSON），设备端自动计算 token 鉴权，支持保活（120s）与断线重连（5s）

## 硬件组成与接线

| 模块 | 型号 / 说明 | 接口 | ESP32-S3 引脚 |
| --- | --- | --- | --- |
| 主控 | ESP32-S3-N16R8（16MB Flash / 8MB PSRAM） | — | — |
| 温湿度 | DHT11 | 单总线（内部上拉） | GPIO4（DATA） |
| 显示屏 | ST7735S 128×128 | SPI2，40MHz | GPIO12 SCLK、GPIO11 MOSI、GPIO10 CS、GPIO9 DC、GPIO14 RST、GPIO13 BLK |
| 光照 | 光敏传感器模块（AO） | ADC1_CH4 | GPIO5 |
| 温度 | NTC 热敏电阻模块（AO） | ADC1_CH5 | GPIO6 |

各模块 `VCC` 统一接 **3.3V**、`GND` 共地；光敏与 NTC 的 `DO` 悬空（仅用模拟量 AO）。

接线注意事项：

- **ADC 输入严禁超过 3.3V**，光敏与 NTC 的 VCC 不要接 5V
- 模拟采集一律使用 **ADC1（GPIO1~10）**：ESP32-S3 开启 WiFi 后 ADC2 与 WiFi 冲突，切勿把光敏 / NTC 接到 GPIO11~20
- 所有 GND 必须共地；信号线尽量短（< 20cm）；不要带电拔插
- DHT11 与 ST7735S 的引脚由驱动宏固定（`DHT11_GPIO`、`ST7735S_*_GPIO`），改动接线需同步改代码
- WiFi 发射瞬态电流可达 300~500mA，USB 供电建议 ≥ 1A

## 软件环境

- **开发环境**：VS Code + **ESP-IDF 扩展**（`espressif.esp-idf-extension`）；仓库附带 `.devcontainer/` 配置，也可在 Dev Container 中使用
- **ESP-IDF 5.4.0**（`main/idf_component.yml` 要求 `idf >= 4.1.0`）
- 目标芯片：`esp32s3`，分区表 `partitions-16MiB.csv`
- 组件依赖：无需外部组件，全部使用 ESP-IDF 内置组件（`esp-mqtt`、`mbedtls`、`esp_wifi`、`esp_event`、`nvs_flash`、`esp_netif`、`driver`、`esp_adc`、`esp_timer` 等；`CMakeLists.txt` 显式引入 `esp-mqtt`）
- 自定义 BSP 驱动位于 `components/BSP/`：`ADC`（共享 ADC1 单元）、`DHT11`、`PHOTOSENSOR`、`NTC`、`ST7735S`

## 目录结构

```text
.
├── CMakeLists.txt                 # 顶层工程配置（项目名 A_oled）
├── partitions-16MiB.csv           # 16MB Flash 分区表
├── sdkconfig                      # 工程配置
├── main/
│   ├── CMakeLists.txt
│   ├── idf_component.yml          # 组件依赖清单
│   ├── main.c                     # 主程序：外设初始化、WiFi STA、采集循环、显示
│   └── onenet.c / onenet.h        # OneNET MQTT / token 鉴权 / OneJSON 上报
├── components/BSP/                # 硬件驱动
│   ├── ADC/                       # 共享 ADC1 底层驱动
│   ├── DHT11/
│   ├── PHOTOSENSOR/
│   ├── NTC/
│   └── ST7735S/
└── .gitignore
```

## 快速开始

### 1. 配置 WiFi 与 OneNET 凭据

烧录前**必须**把占位符替换为自己的实际配置：

- `main/main.c:23-24` — WiFi 名称与密码：
  ```c
  #define DEFAULT_SSID        "YOUR_WIFI_SSID"
  #define DEFAULT_PWD         "YOUR_WIFI_PASSWORD"
  ```
- `main/onenet.h:20-22` — OneNET 设备三元组（产品 ID、设备名称、设备 key）：
  ```c
  #define ONENET_PROID            "YOUR_ONENET_PRODUCT_ID"
  #define ONENET_DEVNAME          "YOUR_ONENET_DEVICE_NAME"
  #define ONENET_DEVKEY           "YOUR_ONENET_DEVICE_KEY"
  ```

NTC 校准参数（标称阻值、分压电阻、B 值）在 `components/BSP/NTC/ntc.h` 中，若模块参数不同可同步调整。

> 安全提示：本仓库源码中的凭据已脱敏为占位符。请勿将真实 WiFi 密码与设备 key 提交到公开仓库；如曾公开过，请在 OneNET 控制台重置设备 key（仅修改当前代码无法作废旧密钥）。

### 2. OneNET 物模型

在 OneNET 控制台创建产品与设备，并定义以下 **int32 只读**属性（与 `onenet.h` 中的上报格式一致）：

| 标识符 | 含义 | 范围 |
| --- | --- | --- |
| `temp` | DHT11 温度 | 1 ~ 50 ℃ |
| `humi` | DHT11 湿度 | 0 ~ 100 %RH |
| `light` | 光照强度 | 1 ~ 100 % |
| `ntc` | NTC 温度 | 1 ~ 1000 ℃ |

设备上报 OneJSON 格式，例如：
`{"id":"1","version":"1.0","params":{"humi":{"value":55},"light":{"value":60},"ntc":{"value":25},"temp":{"value":26}}}`

读取失败的项（值为 `-1`）会跳过，不上传无效值。默认通过非加密 MQTT（`mqtt://mqtts.heclouds.com:1883`）接入，如需 TLS 可在 `onenet.h` 中改为 `mqtts://mqttstls.heclouds.com:8883`。

### 3. 编译与烧录（VS Code）

使用 VS Code 的 **ESP-IDF 扩展**（`espressif.esp-idf-extension`）：

1. 用 VS Code 打开本工程根目录，安装 ESP-IDF 扩展并按向导配置 ESP-IDF 环境（选择已安装的 ESP-IDF 5.4 路径与工具链）。
2. 点击底部状态栏的芯片图标（或命令面板 `Ctrl+Shift+P` → `ESP-IDF: Set Espressif Device Target`），选择 **esp32s3**。
3. 连接开发板 USB，点击底部状态栏的串口图标（或 `ESP-IDF: Select Port to Use`）选择对应串口号。
4. 点击底部状态栏的 **Build / Flash / Monitor** 图标，或使用命令面板执行：
   - `ESP-IDF: Build Your Project` — 编译
   - `ESP-IDF: Flash Your Project` — 烧录
   - `ESP-IDF: Monitor Device` — 打开串口监视（`Ctrl+]` 退出）
   - 也可直接执行 `ESP-IDF: Build, Flash and Monitor` 一步完成编译、烧录与监视

> 若需命令行操作，可在 VS Code 的 ESP-IDF 终端中直接运行 `idf.py build`、`idf.py -p <串口号> flash monitor`。
