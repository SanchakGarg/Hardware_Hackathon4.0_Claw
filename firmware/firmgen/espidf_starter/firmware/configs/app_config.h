/* Glyph S3 Lucid LCD wiring supplied by the user from PCBCupid examples. */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H
#define APP_LCD_SCLK_GPIO (35)
#define APP_LCD_MOSI_GPIO (36)
#define APP_LCD_CS_GPIO (21)
#define APP_LCD_DC_GPIO (12)
#define APP_LCD_RST_GPIO (42)
#define APP_LCD_BL_GPIO (41)
#define APP_LCD_WIDTH (160)
#define APP_LCD_HEIGHT (80)
#define APP_LCD_CLOCK_HZ (10000000)
#define APP_LCD_LOCK_TIMEOUT_MS (1000U)
#define APP_LCD_BUFFER_PIXELS (160U * 20U)
/* MINI160x80 rotation 1: portrait column offset becomes landscape Y offset. */
#define APP_LCD_X_GAP (0)
#define APP_LCD_Y_GAP (24)
#define APP_POWER_GPIO (8)
#define APP_BUTTON_GPIO (5)
#define APP_SERVO_GPIO (1)
#define APP_RING_GPIO (2)
#define APP_BUZZER_GPIO (6)
#define APP_RING_COUNT (16U)
#define APP_RING_BRIGHTNESS (25U)
#define APP_GRIP_SIM_MS (5000U)
#define APP_BUTTON_DEBOUNCE_MS (30U)
#define APP_CONTROL_PERIOD_MS (10U)
#define APP_RING_STEP_MS (100U)
#define APP_BUZZER_HZ (2000U)
#define APP_BEEP_MS (100U)
/* Includes the terminating NUL; overlong lines are discarded through Enter. */
#define APP_CONSOLE_LINE_SIZE (32U)
/* No-line-ending terminals submit after this inter-character idle interval. */
#define APP_CONSOLE_IDLE_MS (300U)
#define APP_WEB_SSID "Gripper-Wrist"
#define APP_WEB_BODY_SIZE (96U)
#define APP_WEB_QUEUE_DEPTH (4U)
#endif /* APP_CONFIG_H */
