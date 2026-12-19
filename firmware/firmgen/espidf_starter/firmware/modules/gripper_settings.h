/* Persistent setup payload; validation has no SDK dependencies. */
#ifndef GRIPPER_SETTINGS_H
#define GRIPPER_SETTINGS_H
#include <stdbool.h>
#include <stdint.h>
typedef struct
{
    uint32_t version;
    uint32_t open_us;
    uint32_t closed_us;
    uint32_t travel_ms;
    uint32_t trip_ma;
    uint32_t brightness;
    uint32_t buzzer_enabled;
} gripper_settings_t;
/** @brief Returns first-boot defaults: 1000 us open, 2000 us closed, 2 s travel, 1.5 A trip.
 * @return Candidate setup values with format version 1.
 */
gripper_settings_t gripper_settings_defaults(void);
/** @brief Validates the complete setup payload without modifying it.
 * @param[in] settings Borrowed payload, NULL rejected.
 * @return true for supported version, distinct 500..2500 us endpoints (either order),
 * 500..10000 ms travel, 0..5000 mA trip, 0..25 brightness and Boolean buzzer.
 */
bool gripper_settings_valid(const gripper_settings_t *settings);
#endif
