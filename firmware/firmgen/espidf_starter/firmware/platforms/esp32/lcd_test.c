/* Glyph LCD startup; owns SPI2 and panel resources until reset, without USB-OTG BSP calls. */
#include "lcd_test.h"
#include "app_config.h"
#include "glyph_lcd.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_st7735.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lvgl_port.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "glyph_lcd";
static lv_obj_t *status_label;

/* Preserve the failing operation in logs; caller stops startup without retry. */
static bool lcd_check(esp_err_t status, const char *operation)
{
    if (status != ESP_OK)
    {
        ESP_LOGE(TAG, "%s failed: %s", operation, esp_err_to_name(status));
        return false;
    }
    return true;
}

bool lcd_test_start(void)
{
    const gpio_config_t backlight = {
        .pin_bit_mask = 1ULL << BOARD_LCD_BACKLIGHT,
        .mode = GPIO_MODE_OUTPUT,
    };
    if (!lcd_check(gpio_config(&backlight), "backlight configure") ||
        !lcd_check(gpio_set_level(BOARD_LCD_BACKLIGHT, !BOARD_LCD_BACKLIGHT_ACTIVE_LEVEL), "backlight off"))
    {
        return false;
    }
    const spi_bus_config_t bus = {
        .sclk_io_num = BOARD_LCD_SCLK, .mosi_io_num = BOARD_LCD_MOSI,
        .miso_io_num = -1, .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = APP_LCD_BUFFER_PIXELS * sizeof(uint16_t),
    };
    if (!lcd_check(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), "SPI init"))
    {
        return false;
    }
    esp_lcd_panel_io_handle_t io = NULL;
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = BOARD_LCD_DC, .cs_gpio_num = BOARD_LCD_CS,
        .pclk_hz = APP_LCD_CLOCK_HZ, .spi_mode = 0,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8, .trans_queue_depth = 10,
    };
    if (!lcd_check(esp_lcd_new_panel_io_spi(SPI2_HOST, &io_config, &io), "panel IO"))
    {
        return false;
    }
    esp_lcd_panel_handle_t panel = NULL;
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BOARD_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR, .bits_per_pixel = 16,
    };
    if (!lcd_check(esp_lcd_new_panel_st7735(io, &panel_config, &panel), "ST7735 create") ||
        !lcd_check(esp_lcd_panel_reset(panel), "panel reset") ||
        !lcd_check(esp_lcd_panel_init(panel), "panel init") ||
        !lcd_check(esp_lcd_panel_swap_xy(panel, true), "landscape") ||
        !lcd_check(esp_lcd_panel_mirror(panel, false, true), "rotation") ||
        !lcd_check(esp_lcd_panel_set_gap(panel, APP_LCD_X_GAP, APP_LCD_Y_GAP), "panel offset") ||
        !lcd_check(esp_lcd_panel_disp_on_off(panel, true), "display on"))
    {
        return false;
    }
    const lvgl_port_cfg_t port = ESP_LVGL_PORT_INIT_CONFIG();
    if (!lcd_check(lvgl_port_init(&port), "LVGL init"))
    {
        return false;
    }
    const lvgl_port_display_cfg_t display_config = {
        .io_handle = io, .panel_handle = panel,
        .buffer_size = APP_LCD_BUFFER_PIXELS, .double_buffer = false,
        .hres = APP_LCD_WIDTH, .vres = APP_LCD_HEIGHT,
        .rotation = {.swap_xy = true, .mirror_x = false, .mirror_y = true},
        .flags = {.buff_dma = true, .swap_bytes = true},
    };
    lv_display_t *display = lvgl_port_add_disp(&display_config);
    if (display == NULL)
    {
        ESP_LOGE(TAG, "LVGL display allocation failed");
        return false;
    }
    if (!lvgl_port_lock(APP_LCD_LOCK_TIMEOUT_MS))
    {
        ESP_LOGE(TAG, "LVGL lock timed out");
        return false;
    }
    lv_obj_t *screen = lv_display_get_screen_active(display);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_text_color(screen, lv_color_make(0, 255, 0), LV_PART_MAIN);
    lv_obj_t *label = lv_label_create(screen);
    if (label == NULL)
    {
        lvgl_port_unlock();
        ESP_LOGE(TAG, "label allocation failed");
        return false;
    }
    status_label = label;
    lv_label_set_text(label, "GRIPPER OFF\nMotion locked");
    lv_obj_center(label);
    lvgl_port_unlock();
    if (!lcd_check(gpio_set_level(BOARD_LCD_BACKLIGHT, BOARD_LCD_BACKLIGHT_ACTIVE_LEVEL), "backlight on"))
    {
        return false;
    }
    ESP_LOGI(TAG, "Glyph ST7735 160x80 text submitted: CLK=%d MOSI=%d CS=%d DC=%d RST=%d BL=%d; visual result pending",
             BOARD_LCD_SCLK, BOARD_LCD_MOSI, BOARD_LCD_CS, BOARD_LCD_DC,
             BOARD_LCD_RST, BOARD_LCD_BACKLIGHT);
    return true;
}

void lcd_test_status(const char *text)
{
    if ((text == NULL) || (status_label == NULL)) { return; }
    if (!lvgl_port_lock(APP_LCD_LOCK_TIMEOUT_MS))
    {
        ESP_LOGW(TAG, "status update lock timeout");
        return;
    }
    lv_label_set_text(status_label, text);
    lv_obj_center(status_label);
    lvgl_port_unlock();
}
