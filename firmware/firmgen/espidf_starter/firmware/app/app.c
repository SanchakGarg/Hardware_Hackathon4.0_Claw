/* Gripper startup delegates hardware lifetime to the platform runtime. */
#include "app.h"
#include "gripper_runtime.h"
void app_start(void)
{
    gripper_runtime_run();
}
