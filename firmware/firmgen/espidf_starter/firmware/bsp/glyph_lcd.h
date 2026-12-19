/* Glyph S3 Lucid LCD facts, grounded in the user-supplied PCBCupid mapping. */
#ifndef GLYPH_LCD_H
#define GLYPH_LCD_H
#include "app_config.h"
#define BOARD_LCD_SCLK APP_LCD_SCLK_GPIO
#define BOARD_LCD_MOSI APP_LCD_MOSI_GPIO
#define BOARD_LCD_CS APP_LCD_CS_GPIO
#define BOARD_LCD_DC APP_LCD_DC_GPIO
#define BOARD_LCD_RST APP_LCD_RST_GPIO
#define BOARD_LCD_BACKLIGHT APP_LCD_BL_GPIO
/* Active-high as reported by the supplied Glyph-Hop example; visual check pending. */
#define BOARD_LCD_BACKLIGHT_ACTIVE_LEVEL (1U)
#endif /* GLYPH_LCD_H */
