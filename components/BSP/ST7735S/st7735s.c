#include "st7735s.h"
#include <string.h>
#include <stdio.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ST7735S";

#define ST7735S_TX_CHUNK    4096    /* 单次 SPI DMA 传输字节数 */

/* 全帧缓冲，RGB565 大端存储：每像素 2 字节 [高字节, 低字节] */
static uint8_t s_gram[ST7735S_HEIGHT][ST7735S_WIDTH * 2];
static uint16_t s_text_color = ST7735S_WHITE;
static uint16_t s_bg_color   = ST7735S_BLACK;
static spi_device_handle_t s_spi = NULL;

/* 5x7 ASCII 字库 0x20~0x7E (95个字符，每字符5列) */
static const uint8_t font5x7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // space
    {0x00,0x00,0x5F,0x00,0x00}, // !
    {0x00,0x07,0x00,0x07,0x00}, // "
    {0x14,0x7F,0x14,0x7F,0x14}, // #
    {0x24,0x2A,0x7F,0x2A,0x12}, // $
    {0x23,0x13,0x08,0x64,0x62}, // %
    {0x36,0x49,0x55,0x22,0x50}, // &
    {0x00,0x05,0x03,0x00,0x00}, // '
    {0x00,0x1C,0x22,0x41,0x00}, // (
    {0x00,0x41,0x22,0x1C,0x00}, // )
    {0x14,0x08,0x3E,0x08,0x14}, // *
    {0x08,0x08,0x3E,0x08,0x08}, // +
    {0x00,0x50,0x30,0x00,0x00}, // ,
    {0x08,0x08,0x08,0x08,0x08}, // -
    {0x00,0x60,0x60,0x00,0x00}, // .
    {0x20,0x10,0x08,0x04,0x02}, // /
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
    {0x00,0x36,0x36,0x00,0x00}, // :
    {0x00,0x56,0x36,0x00,0x00}, // ;
    {0x08,0x14,0x22,0x41,0x00}, // <
    {0x14,0x14,0x14,0x14,0x14}, // =
    {0x00,0x41,0x22,0x14,0x08}, // >
    {0x02,0x01,0x51,0x09,0x06}, // ?
    {0x32,0x49,0x79,0x41,0x3E}, // @
    {0x7E,0x11,0x11,0x11,0x7E}, // A
    {0x7F,0x49,0x49,0x49,0x36}, // B
    {0x3E,0x41,0x41,0x41,0x22}, // C
    {0x7F,0x41,0x41,0x22,0x1C}, // D
    {0x7F,0x49,0x49,0x49,0x41}, // E
    {0x7F,0x09,0x09,0x09,0x01}, // F
    {0x3E,0x41,0x49,0x49,0x7A}, // G
    {0x7F,0x08,0x08,0x08,0x7F}, // H
    {0x00,0x41,0x7F,0x41,0x00}, // I
    {0x20,0x40,0x41,0x3F,0x01}, // J
    {0x7F,0x08,0x14,0x22,0x41}, // K
    {0x7F,0x40,0x40,0x40,0x40}, // L
    {0x7F,0x02,0x0C,0x02,0x7F}, // M
    {0x7F,0x04,0x08,0x10,0x7F}, // N
    {0x3E,0x41,0x41,0x41,0x3E}, // O
    {0x7F,0x09,0x09,0x09,0x06}, // P
    {0x3E,0x41,0x51,0x21,0x5E}, // Q
    {0x7F,0x09,0x19,0x29,0x46}, // R
    {0x46,0x49,0x49,0x49,0x31}, // S
    {0x01,0x01,0x7F,0x01,0x01}, // T
    {0x3F,0x40,0x40,0x40,0x3F}, // U
    {0x1F,0x20,0x40,0x20,0x1F}, // V
    {0x3F,0x40,0x38,0x40,0x3F}, // W
    {0x63,0x14,0x08,0x14,0x63}, // X
    {0x07,0x08,0x70,0x08,0x07}, // Y
    {0x61,0x51,0x49,0x45,0x43}, // Z
    {0x00,0x7F,0x41,0x41,0x00}, // [
    {0x02,0x04,0x08,0x10,0x20}, // backslash
    {0x00,0x41,0x41,0x7F,0x00}, // ]
    {0x04,0x02,0x01,0x02,0x04}, // ^
    {0x40,0x40,0x40,0x40,0x40}, // _
    {0x00,0x01,0x02,0x04,0x00}, // `
    {0x20,0x54,0x54,0x54,0x78}, // a
    {0x7F,0x48,0x44,0x44,0x38}, // b
    {0x38,0x44,0x44,0x44,0x20}, // c
    {0x38,0x44,0x44,0x48,0x7F}, // d
    {0x38,0x54,0x54,0x54,0x18}, // e
    {0x08,0x7E,0x09,0x01,0x02}, // f
    {0x0C,0x52,0x52,0x52,0x3E}, // g
    {0x7F,0x08,0x04,0x04,0x78}, // h
    {0x00,0x44,0x7D,0x40,0x00}, // i
    {0x20,0x40,0x44,0x3D,0x00}, // j
    {0x7F,0x10,0x28,0x44,0x00}, // k
    {0x00,0x41,0x7F,0x40,0x00}, // l
    {0x7C,0x04,0x18,0x04,0x78}, // m
    {0x7C,0x08,0x04,0x04,0x78}, // n
    {0x38,0x44,0x44,0x44,0x38}, // o
    {0x7C,0x14,0x14,0x14,0x08}, // p
    {0x08,0x14,0x14,0x18,0x7C}, // q
    {0x7C,0x08,0x04,0x04,0x08}, // r
    {0x48,0x54,0x54,0x54,0x20}, // s
    {0x04,0x3F,0x44,0x40,0x20}, // t
    {0x3C,0x40,0x40,0x20,0x7C}, // u
    {0x1C,0x20,0x40,0x20,0x1C}, // v
    {0x3C,0x40,0x30,0x40,0x3C}, // w
    {0x44,0x28,0x10,0x28,0x44}, // x
    {0x0C,0x50,0x50,0x50,0x3C}, // y
    {0x44,0x64,0x54,0x4C,0x44}, // z
    {0x00,0x08,0x36,0x41,0x00}, // {
    {0x00,0x00,0x7F,0x00,0x00}, // |
    {0x00,0x41,0x36,0x08,0x00}, // }
    {0x08,0x04,0x08,0x10,0x08}, // ~
};

static void st7735s_cs_select(void)
{
    gpio_set_level(ST7735S_CS_GPIO, 0);
}

static void st7735s_cs_deselect(void)
{
    gpio_set_level(ST7735S_CS_GPIO, 1);
}

static esp_err_t st7735s_spi_tx(const uint8_t *data, size_t len)
{
    spi_transaction_t t = {
        .length = len * 8,
        .tx_buffer = data,
    };
    return spi_device_transmit(s_spi, &t);
}

static esp_err_t st7735s_write_cmd(uint8_t cmd)
{
    gpio_set_level(ST7735S_DC_GPIO, 0);
    st7735s_cs_select();
    esp_err_t ret = st7735s_spi_tx(&cmd, 1);
    st7735s_cs_deselect();
    return ret;
}

static esp_err_t st7735s_write_data(const uint8_t *data, size_t len)
{
    gpio_set_level(ST7735S_DC_GPIO, 1);
    st7735s_cs_select();
    esp_err_t ret = st7735s_spi_tx(data, len);
    st7735s_cs_deselect();
    return ret;
}

static void st7735s_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint8_t buf[4];

    x0 += ST7735S_XSTART;
    x1 += ST7735S_XSTART;
    y0 += ST7735S_YSTART;
    y1 += ST7735S_YSTART;

    buf[0] = x0 >> 8; buf[1] = x0 & 0xFF;
    buf[2] = x1 >> 8; buf[3] = x1 & 0xFF;
    st7735s_write_cmd(0x2A);      /* CASET */
    st7735s_write_data(buf, 4);

    buf[0] = y0 >> 8; buf[1] = y0 & 0xFF;
    buf[2] = y1 >> 8; buf[3] = y1 & 0xFF;
    st7735s_write_cmd(0x2B);      /* RASET */
    st7735s_write_data(buf, 4);
}

esp_err_t st7735s_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << ST7735S_CS_GPIO) |
                        (1ULL << ST7735S_DC_GPIO) |
                        (1ULL << ST7735S_RST_GPIO) |
                        (1ULL << ST7735S_BLK_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    st7735s_cs_deselect();
    gpio_set_level(ST7735S_BLK_GPIO, 1);

    /* 硬件复位 */
    gpio_set_level(ST7735S_RST_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(ST7735S_RST_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    /* SPI2 总线初始化（DMA 通道自动分配） */
    spi_bus_config_t buscfg = {
        .mosi_io_num = ST7735S_MOSI_GPIO,
        .miso_io_num = -1,
        .sclk_io_num = ST7735S_SCLK_GPIO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = ST7735S_TX_CHUNK,
    };
    esp_err_t ret = spi_bus_initialize(ST7735S_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* CS 由 GPIO 手动控制，确保命令/数据分帧时序可靠 */
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = ST7735S_SPI_CLK_HZ,
        .mode = 0,
        .spics_io_num = -1,
        .queue_size = 1,
        .flags = SPI_DEVICE_NO_DUMMY,
    };
    ret = spi_bus_add_device(ST7735S_SPI_HOST, &devcfg, &s_spi);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_add_device failed: %s", esp_err_to_name(ret));
        spi_bus_free(ST7735S_SPI_HOST);
        return ret;
    }

    /* ST7735S 初始化命令表：命令, 参数个数, 参数... */
    static const uint8_t init_cmds[] = {
        0x01, 0,                                                                    /* SWRESET  */
        0x11, 0,                                                                    /* SLPOUT   */
        0xB1, 3, 0x01, 0x2C, 0x2D,                                                  /* FRMCTR1  */
        0xB2, 3, 0x01, 0x2C, 0x2D,                                                  /* FRMCTR2  */
        0xB3, 6, 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D,                                /* FRMCTR3  */
        0xB4, 1, 0x07,                                                              /* INVCTR   */
        0xC0, 3, 0xA2, 0x02, 0x84,                                                  /* PWCTR1   */
        0xC1, 1, 0xC5,                                                              /* PWCTR2   */
        0xC2, 2, 0x0A, 0x00,                                                        /* PWCTR3   */
        0xC3, 2, 0x8A, 0x2A,                                                        /* PWCTR4   */
        0xC4, 2, 0x8A, 0xEE,                                                        /* PWCTR5   */
        0xC5, 1, 0x0E,                                                              /* VMCTR1   */
        0x20, 0,                                                                    /* INVOFF   */
        0x36, 1, ST7735S_MADCTL_VALUE,                                              /* MADCTL   */
        0x3A, 1, 0x55,                                                              /* COLMOD: RGB565 */
        0xE0, 16, 0x0F,0x1A,0x0F,0x18,0x2F,0x28,0x20,0x24,0x20,0x20,0x26,0x2B,0x30,0x28,0x0F,0x01, /* GMCTRP1 */
        0xE1, 16, 0x0F,0x1B,0x0F,0x17,0x33,0x2C,0x25,0x2E,0x24,0x22,0x26,0x33,0x3B,0x30,0x1F,0x01, /* GMCTRN1 */
        0x13, 0,                                                                    /* NORON    */
        0x29, 0,                                                                    /* DISPON   */
    };

    size_t i = 0;
    while (i < sizeof(init_cmds)) {
        uint8_t cmd = init_cmds[i++];
        uint8_t n   = init_cmds[i++];
        ret = st7735s_write_cmd(cmd);
        if (ret == ESP_OK && n > 0) {
            ret = st7735s_write_data(&init_cmds[i], n);
        }
        i += n;
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Init failed at cmd 0x%02X: %s", cmd, esp_err_to_name(ret));
            return ret;
        }
        if (cmd == 0x01 || cmd == 0x11) {
            vTaskDelay(pdMS_TO_TICKS(150));
        } else if (cmd == 0x13) {
            vTaskDelay(pdMS_TO_TICKS(10));
        } else if (cmd == 0x29) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    st7735s_clear();
    st7735s_refresh();
    ESP_LOGI(TAG, "ST7735S init done (%dx%d)", ST7735S_WIDTH, ST7735S_HEIGHT);
    return ESP_OK;
}

void st7735s_set_text_color(uint16_t color)
{
    s_text_color = color;
}

void st7735s_set_bg_color(uint16_t color)
{
    s_bg_color = color;
}

void st7735s_draw_point(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= ST7735S_WIDTH || y >= ST7735S_HEIGHT) return;
    s_gram[y][x * 2]     = color >> 8;
    s_gram[y][x * 2 + 1] = color & 0xFF;
}

void st7735s_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= ST7735S_WIDTH || y >= ST7735S_HEIGHT || w == 0 || h == 0) return;

    uint8_t hi = color >> 8;
    uint8_t lo = color & 0xFF;
    uint16_t x_end = (x + w < ST7735S_WIDTH)  ? (x + w)  : ST7735S_WIDTH;
    uint16_t y_end = (y + h < ST7735S_HEIGHT) ? (y + h)  : ST7735S_HEIGHT;

    for (uint16_t row = y; row < y_end; row++) {
        for (uint16_t col = x; col < x_end; col++) {
            s_gram[row][col * 2]     = hi;
            s_gram[row][col * 2 + 1] = lo;
        }
    }
}

void st7735s_clear(void)
{
    st7735s_fill_rect(0, 0, ST7735S_WIDTH, ST7735S_HEIGHT, s_bg_color);
}

void st7735s_clear_area(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    st7735s_fill_rect(x, y, w, h, s_bg_color);
}

void st7735s_refresh(void)
{
    if (s_spi == NULL) return;

    st7735s_set_window(0, 0, ST7735S_WIDTH - 1, ST7735S_HEIGHT - 1);
    st7735s_write_cmd(0x2C);      /* RAMWR */

    gpio_set_level(ST7735S_DC_GPIO, 1);
    st7735s_cs_select();

    const uint8_t *p = (const uint8_t *)s_gram;
    size_t total = sizeof(s_gram);
    while (total > 0) {
        size_t chunk = (total > ST7735S_TX_CHUNK) ? ST7735S_TX_CHUNK : total;
        esp_err_t ret = st7735s_spi_tx(p, chunk);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Refresh failed: %s", esp_err_to_name(ret));
            break;
        }
        p += chunk;
        total -= chunk;
    }

    st7735s_cs_deselect();
}

void st7735s_show_char(uint16_t x, uint16_t y, char ch, uint8_t size)
{
    if (ch < ' ' || ch > '~') ch = ' ';
    uint8_t idx = ch - ' ';
    uint8_t scale = (size == 16) ? 2 : 1;

    for (uint8_t col = 0; col < 5; col++) {
        uint8_t line = font5x7[idx][col];
        for (uint8_t row = 0; row < 7; row++) {
            if ((line >> row) & 0x01) {
                for (uint8_t sx = 0; sx < scale; sx++) {
                    for (uint8_t sy = 0; sy < scale; sy++) {
                        st7735s_draw_point(x + col * scale + sx,
                                           y + row * scale + sy,
                                           s_text_color);
                    }
                }
            }
        }
    }
}

void st7735s_show_string(uint16_t x, uint16_t y, const char *str, uint8_t size)
{
    uint8_t scale = (size == 16) ? 2 : 1;
    while (*str) {
        st7735s_show_char(x, y, *str, size);
        x += 6 * scale;
        if (x + 6 * scale > ST7735S_WIDTH) {
            x = 0;
            y += 8 * scale;
        }
        if (y + 8 * scale > ST7735S_HEIGHT) break;
        str++;
    }
}

void st7735s_show_num(uint16_t x, uint16_t y, uint32_t num, uint8_t len, uint8_t size)
{
    char buf[16];
    snprintf(buf, sizeof(buf), "%0*u", len, (unsigned int)num);
    st7735s_show_string(x, y, buf, size);
}
