/* Simulated contact transition independent of SDK and hardware. */
#include "gripper_control.h"
#include "app_config.h"
#include <stddef.h>
void gripper_control_step(gripper_control_t *control, uint32_t now_ms, char command)
{
    if (control == NULL) { return; }
    if (command == 't')
    {
        control->state = (control->state == GRIPPER_OFF) ? GRIPPER_IDLE : GRIPPER_OFF;
        control->started_ms = now_ms;
    }
    else if ((command == 'g') && (control->state == GRIPPER_IDLE))
    {
        control->state = GRIPPER_MOVING;
        control->started_ms = now_ms;
    }
    else if ((command == 'r') && (control->state != GRIPPER_OFF))
    {
        control->state = GRIPPER_IDLE;
    }
    else if ((control->state == GRIPPER_MOVING) &&
             ((uint32_t)(now_ms - control->started_ms) >= APP_GRIP_SIM_MS))
    {
        control->state = GRIPPER_GRABBED;
    }
    else { /* Unrecognized or inapplicable commands leave the state unchanged. */ }
}
