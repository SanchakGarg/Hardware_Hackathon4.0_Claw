/* Bounds for servo setup values. Open may be above closed, for a servo mounted the other way round. */
#include "gripper_settings.h"
#include <stddef.h>
gripper_settings_t gripper_settings_defaults(void)
{
    const gripper_settings_t settings = {1U, 1000U, 2000U, 2000U, 1500U, 25U, 1U};
    return settings;
}
bool gripper_settings_valid(const gripper_settings_t *settings)
{
    if (settings == NULL) { return false; }
    return (settings->version == 1U) && (settings->open_us >= 500U) &&
        (settings->open_us <= 2500U) && (settings->closed_us >= 500U) &&
        (settings->closed_us <= 2500U) && (settings->open_us != settings->closed_us) &&
        (settings->travel_ms >= 500U) && (settings->travel_ms <= 10000U) &&
        (settings->trip_ma <= 5000U) && (settings->brightness <= 25U) &&
        (settings->buzzer_enabled <= 1U);
}
