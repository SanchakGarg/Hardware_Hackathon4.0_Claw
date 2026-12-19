/* Runtime contract; platform owns hardware and the calling task until reset. */
#ifndef GRIPPER_RUNTIME_H
#define GRIPPER_RUNTIME_H
/** @brief Runs fail-off initialization and the simulation control loop.
 * @note Call once in task context. Does not return during normal operation.
 * On initialization failure returns with a logged fault; servo motion stays inactive.
 */
void gripper_runtime_run(void);
#endif
