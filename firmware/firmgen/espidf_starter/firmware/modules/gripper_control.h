/* Portable simulated grip state; caller owns time and physical outputs. */
#ifndef GRIPPER_CONTROL_H
#define GRIPPER_CONTROL_H
#include <stdint.h>
typedef enum { GRIPPER_OFF, GRIPPER_IDLE, GRIPPER_MOVING, GRIPPER_GRABBED } gripper_state_t;
typedef struct { gripper_state_t state; uint32_t started_ms; } gripper_control_t;
/** @brief Advances simulation. Toggle has priority over grip/release.
 * @param[in,out] control Non-null caller-owned state, initially zero initialized.
 * @param[in] now_ms Wrapping 32-bit milliseconds, polled within 2^31 ms.
 * @param[in] command 't' toggles power, 'g' simulates grip, 'r' releases; otherwise tick only.
 * @note No actuator motion or contact measurement is performed. Repeated grip does not restart time.
 */
void gripper_control_step(gripper_control_t *control, uint32_t now_ms, char command);
#endif
