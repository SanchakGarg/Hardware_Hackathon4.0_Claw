/* Portable grip state and servo position; caller owns time and physical outputs. */
#ifndef GRIPPER_CONTROL_H
#define GRIPPER_CONTROL_H
#include <stdbool.h>
#include <stdint.h>
typedef enum
{
    GRIPPER_OFF,     /* servo unpowered */
    GRIPPER_IDLE,    /* powered, holding a position short of closed */
    GRIPPER_MOVING,  /* closing */
    GRIPPER_GRABBED, /* powered and fully closed */
    GRIPPER_OPENING, /* opening */
    GRIPPER_FAULT,   /* unpowered: over-current while opening or open */
    GRIPPER_HOLDING  /* grabbed: fingers stalled on the object, servo unpowered, the worm holds */
} gripper_state_t;
typedef struct
{
    gripper_state_t state;
    float position;   /* 0 = open, 1 = closed */
    float target;
    uint32_t last_ms;
} gripper_control_t;
/** @brief Advances the state and slews position toward the target.
 * @param[in,out] control Non-null caller-owned state, initially zero initialized (open, off).
 * @param[in] now_ms Wrapping 32-bit milliseconds.
 * @param[in] command 't' toggles power, 'g' closes, 'r' opens (powering on if needed),
 * 'f' reports over-current: a stall while closing or closed is the grab (HOLDING),
 * anywhere else it is a FAULT. Anything else only advances motion.
 * @param[in] travel_ms Time for a full open-to-closed move.
 */
void gripper_control_step(gripper_control_t *control, uint32_t now_ms, char command, uint32_t travel_ms);
/** @brief True while the servo should be powered and receiving pulses. */
bool gripper_control_powered(const gripper_control_t *control);
#endif
