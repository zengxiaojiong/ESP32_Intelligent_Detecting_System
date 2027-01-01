#ifndef __ST7735S_H
#define __ST7735S_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/spi_master.h"

/* ============ 硬件引脚配置（按实际接线修改） ============ */
#define ST7735S_SPI_HOST        SPI2_HOST
#define ST7735S_SCLK_GPIO       12      /* SCL / SCK */
#define ST7735S_MOSI_GPIO       11      /* SDA / DIN */
#define ST7735S_CS_GPIO         10      /* 片选，低电平有效 */
#define ST7735S_DC_GPIO         9       /* 命令/数据选择：0=命令 1=数据 */
#define ST7735S_RST_GPIO        14      /* 复位，低电平有效 */
#define ST7735S_BLK_GPIO        13      /* 背光，高电平点亮（若接反可改为 0） */
#define ST7735S_SPI_CLK_HZ      40000000

/* ============ 屏幕参数 ============ */
#define ST7735S_WIDTH           128
#define ST7735S_HEIGHT          128
/* 128x128 ST7735S 模块的 GRAM 边框偏移（避开屏幕边缘不可见像素） */
#define ST7735S_XSTART          2
#define ST7735S_YSTART          3
/*
 * 显示方向 MADCTL (0x36)：MY=0x80(上下翻转) MX=0x40(左右翻转) RGB=0x08(BGR/RGB)
 *   0x00 正常(正向)   0xC0 旋转180°   0x40 上下镜像   0x80 左右镜像
 * 屏幕反着插时用 0x00 补偿 180°；若颜色红蓝互换可再 |0x08
 */
#define ST7735S_MADCTL_VALUE    0x00

/* ============ 常用 RGB565 颜色 ============ */
#define ST7735S_BLACK           0x0000
#define ST7735S_WHITE           0xFFFF
#define ST7735S_RED             0xF800
#define ST7735S_GREEN           0x07E0
#define ST7735S_BLUE            0x001F
#define ST7735S_YELLOW          0xFFE0
#define ST7735S_CYAN            0x07FF
#define ST7735S_MAGENTA         0xF81F

/* ============ API（与原 OLED 接口对齐） ============ */

/** 初始化 SPI 总线、GPIO 及 ST7735S 控制器 */
esp_err_t st7735s_init(void);

/** 用背景色清屏（仅改显存，需调用 st7735s_refresh 才会显示） */
void st7735s_clear(void);

/** 将整屏显存刷新到 LCD */
void st7735s_refresh(void);

/** 设置字符前景色，默认 ST7735S_WHITE */
void st7735s_set_text_color(uint16_t color);

/** 设置清屏/清区域背景色，默认 ST7735S_BLACK */
void st7735s_set_bg_color(uint16_t color);

/** 在 (x, y) 画一个 RGB565 颜色的点 */
void st7735s_draw_point(uint16_t x, uint16_t y, uint16_t color);

/** 用指定颜色填充矩形区域 */
void st7735s_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);

/** 用背景色清除矩形区域 */
void st7735s_clear_area(uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/** 显示单个 ASCII 字符，size 支持 8（5x7）或 16（2 倍放大） */
void st7735s_show_char(uint16_t x, uint16_t y, char ch, uint8_t size);

/** 显示 ASCII 字符串，超出行宽自动换行 */
void st7735s_show_string(uint16_t x, uint16_t y, const char *str, uint8_t size);

/** 显示 len 位数字（不足前补 0） */
void st7735s_show_num(uint16_t x, uint16_t y, uint32_t num, uint8_t len, uint8_t size);

#endif
