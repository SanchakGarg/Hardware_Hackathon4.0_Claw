/* Local web setup bridge; actuator ownership remains with the runtime. */
#ifndef GRIPPER_WEB_H
#define GRIPPER_WEB_H
#include <stdbool.h>
#include "gripper_settings.h"
#include "gripper_control.h"
/** @brief Starts the open local AP and setup server once after outputs are off.
 * @return true on startup success, false on failure; no NVS erase is attempted.
 */
bool gripper_web_start(void);
/** @brief Publishes runtime state and consumes at most one queued web command.
 * @param[in] state Current actuator-owner state.
 * @param[out] settings Non-null destination for a coherent settings snapshot.
 * @return Internal command e=enable, d=disable, g=simulate grip, r=ungrip, or zero.
 * @note Called only by runtime; short bounded mutex waits, no hardware operations.
 */
char gripper_web_poll(gripper_state_t state, gripper_settings_t *settings);
#endif
