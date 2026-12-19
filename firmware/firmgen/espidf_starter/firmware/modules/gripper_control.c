/* Grip state machine and position slew, independent of SDK and hardware. */
#include "gripper_control.h"
#include <stddef.h>

/* Where a powered gripper settles when it is not moving. */
static gripper_state_t resting(const gripper_control_t *control)
{
    return (control->position >= 1.0f) ? GRIPPER_GRABBED : GRIPPER_IDLE;
}

bool gripper_control_powered(const gripper_control_t *control)
{
    return (control != NULL) && (control->state != GRIPPER_OFF) && (control->state != GRIPPER_FAULT) &&
           (control->state != GRIPPER_HOLDING);
}

void gripper_control_step(gripper_control_t *control, uint32_t now_ms, char command, uint32_t travel_ms)
{
    if (control == NULL) { return; }
    uint32_t elapsed_ms = (uint32_t)(now_ms - control->last_ms);
    control->last_ms = now_ms;
    bool powered = gripper_control_powered(control);
    if (command == 't')
    {
        /* Power on holds the current position; power off leaves the worm holding the grip. */
        control->state = powered ? GRIPPER_OFF : resting(control);
        control->target = control->position;
    }
    else if ((command == 'g') && powered && (control->position < 1.0f))
    {
        control->target = 1.0f;
        control->state = GRIPPER_MOVING;
    }
    else if ((command == 'r') && (control->position > 0.0f))
    {
        /* Release works from OFF and FAULT too, so a jammed grip can always be opened. */
        control->target = 0.0f;
        control->state = GRIPPER_OPENING;
    }
    else if ((command == 'f') && powered)
    {
        /* Stalling while closing means the fingers are tight on the object: that is the grab. */
        bool gripping = (control->state == GRIPPER_MOVING) || (control->state == GRIPPER_GRABBED);
        control->state = gripping ? GRIPPER_HOLDING : GRIPPER_FAULT;
        control->target = control->position;
    }
    else { /* Unrecognized or inapplicable commands leave the state unchanged. */ }

    if ((control->state == GRIPPER_MOVING) || (control->state == GRIPPER_OPENING))
    {
        float step = (travel_ms == 0U) ? 1.0f : (float)elapsed_ms / (float)travel_ms;
        if (control->position < control->target)
        {
            control->position = (control->position + step > control->target) ? control->target : control->position + step;
        }
        else
        {
            control->position = (control->position - step < control->target) ? control->target : control->position - step;
        }
        if (control->position == control->target) { control->state = resting(control); }
    }
}
