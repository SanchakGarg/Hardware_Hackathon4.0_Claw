/* Glyph display lifecycle and status presentation; resources persist until reset. */
#ifndef LCD_TEST_H
#define LCD_TEST_H
#include <stdbool.h>
/** @brief Initializes ST7735 and rotated status label once in task context.
 * @return true on successful initialization; false on initialization failure.
 * @note Blocks during initialization. Call once; no concurrent startup calls.
 */
bool lcd_test_start(void);
/** @brief Copies status into the display label under the graphics lock.
 * @param[in] text Borrowed null-terminated string; NULL is ignored, not retained.
 * @note Requires successful startup. May wait up to APP_LCD_LOCK_TIMEOUT_MS;
 * timeout is logged and leaves the previous label unchanged.
 */
void lcd_test_status(const char *text);
#endif
