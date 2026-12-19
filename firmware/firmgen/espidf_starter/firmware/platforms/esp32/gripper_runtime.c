/* Single-owner gripper simulation runtime. PWM is held low until mechanical commissioning. */
#include "gripper_runtime.h"
#include "gripper_web.h"
#include "gripper_control.h"
#include "app_config.h"
#include "lcd_test.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "led_strip.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stddef.h>
#include <fcntl.h>
#include <unistd.h>

static const char *TAG = "gripper";
static gripper_settings_t runtime_settings;

/* Report SDK failures without rebooting or silently continuing. */
static bool runtime_check(esp_err_t status)
{
    if (status != ESP_OK)
    {
        ESP_LOGE(TAG, "output failed: %s", esp_err_to_name(status));
        return false;
    }
    return true;
}

/* Decode complete bounded lines only; no prefix or single-character actions. */
static char runtime_console(gripper_state_t state, uint32_t now_ms)
{
    static char line[APP_CONSOLE_LINE_SIZE];
    static size_t length;
    static bool discard;
    static uint32_t last_input_ms;
    unsigned char input = 0;
    ssize_t received = read(STDIN_FILENO, &input, 1);
    if (received == 1)
    {
        last_input_ms = now_ms;
    }
    else
    {
        /* Unsigned elapsed arithmetic supports millisecond counter wrap.
         * Idle submission also clears rejected lines without requiring Enter. */
        if (((length == 0U) && !discard) ||
            ((uint32_t)(now_ms - last_input_ms) < APP_CONSOLE_IDLE_MS))
        {
            return 0;
        }
        input = '\n';
    }
    if ((input != '\r') && (input != '\n'))
    {
        if (discard) { return 0; }
        if ((input == 8U) || (input == 127U))
        {
            if (length > 0U) { --length; }
            return 0;
        }
        if ((input < 32U) || (input > 126U) || (length >= sizeof(line) - 1U))
        {
            discard = true;
            return 0;
        }
        if ((input >= 'A') && (input <= 'Z')) { input = (unsigned char)(input + ('a' - 'A')); }
        line[length++] = (char)input;
        return 0;
    }
    if (discard)
    {
        length = 0; discard = false;
        ESP_LOGW(TAG, "Rejected oversized or invalid command; no action");
        return 0;
    }
    while ((length > 0U) && (line[length - 1U] == ' ')) { --length; }
    line[length] = '\0';
    char *text = line;
    while (*text == ' ') { ++text; }
    length = 0;
    if (*text == '\0') { return 0; }
    if (strcmp(text, "help") == 0)
    {
        ESP_LOGI(TAG, "Commands: enable disable grip ungrip status help; Enter or 300 ms idle executes. Motion LOCKED; grip is simulation only.");
        return 0;
    }
    if (strcmp(text, "status") == 0)
    {
        const char *name = "INVALID";
        switch (state)
        {
            case GRIPPER_OFF: name = "OFF"; break;
            case GRIPPER_IDLE: name = "IDLE"; break;
            case GRIPPER_MOVING: name = "MOVING_SIM"; break;
            case GRIPPER_GRABBED: name = "GRABBED_SIM"; break;
            default: break;
        }
        ESP_LOGI(TAG, "state=%s power=%s motion=LOCKED contact=SIMULATED", name, state == GRIPPER_OFF ? "OFF" : "ON");
        return 0;
    }
    if (strcmp(text, "enable") == 0)
    {
        ESP_LOGI(TAG, "enable: %s", state == GRIPPER_OFF ? "power requested ON; no movement" : "already enabled");
        return state == GRIPPER_OFF ? 't' : 0;
    }
    if (strcmp(text, "disable") == 0)
    {
        ESP_LOGI(TAG, "disable: power requested OFF; this does not mechanically open the gripper");
        return state != GRIPPER_OFF ? 't' : 0;
    }
    if (strcmp(text, "grip") == 0)
    {
        if (state != GRIPPER_IDLE)
        {
            ESP_LOGW(TAG, "grip rejected: enable first and return to idle; repeated grip does not restart timer");
            return 0;
        }
        ESP_LOGI(TAG, "grip: five-second SIMULATION started; servo will not move");
        return 'g';
    }
    if (strcmp(text, "ungrip") == 0)
    {
        ESP_LOGI(TAG, "ungrip: %s", state == GRIPPER_OFF ? "already off; no action" : "simulation cleared; power stays ON; no servo movement");
        return state == GRIPPER_OFF ? 0 : 'r';
    }
    ESP_LOGW(TAG, "Unknown command; send help (Enter optional)");
    return 0;
}

/* Draw one bounded ring frame; caller is its sole owner. */
static bool runtime_ring(led_strip_handle_t ring, gripper_state_t state, uint32_t now_ms)
{
    for (uint32_t index = 0; index < APP_RING_COUNT; ++index)
    {
        uint32_t red = 0;
        uint32_t green = 0;
        if ((state == GRIPPER_OFF) || (state == GRIPPER_GRABBED)) { red = runtime_settings.brightness; }
        if ((state == GRIPPER_IDLE) || (state == GRIPPER_GRABBED) ||
            ((state == GRIPPER_MOVING) && (index == ((now_ms / APP_RING_STEP_MS) % APP_RING_COUNT))))
        { green = runtime_settings.brightness; }
        if (!runtime_check(led_strip_set_pixel(ring, index, red, green, 0))) { return false; }
    }
    return runtime_check(led_strip_refresh(ring));
}

void gripper_runtime_run(void)
{
    const gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << APP_POWER_GPIO) | (1ULL << APP_SERVO_GPIO),
        .mode = GPIO_MODE_OUTPUT,
    };
    if (!runtime_check(gpio_config(&outputs))) { return; }
    if (!runtime_check(gpio_set_level(APP_POWER_GPIO, 0)) ||
        !runtime_check(gpio_set_level(APP_SERVO_GPIO, 0))) { return; }
    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << APP_BUTTON_GPIO, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    if (!runtime_check(gpio_config(&button))) { return; }
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = LEDC_TIMER_2,
        .duty_resolution = LEDC_TIMER_10_BIT, .freq_hz = APP_BUZZER_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t buzzer = {
        .gpio_num = APP_BUZZER_GPIO, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_2, .timer_sel = LEDC_TIMER_2, .duty = 0,
    };
    if (!runtime_check(ledc_timer_config(&timer)) || !runtime_check(ledc_channel_config(&buzzer))) { return; }
    led_strip_handle_t ring = NULL;
    const led_strip_config_t strip_config = {.strip_gpio_num = APP_RING_GPIO, .max_leds = APP_RING_COUNT};
    const led_strip_rmt_config_t rmt = {.resolution_hz = 10000000, .flags.with_dma = false};
    if (!runtime_check(led_strip_new_rmt_device(&strip_config, &rmt, &ring))) { return; }
    int console_flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if ((console_flags < 0) || (fcntl(STDIN_FILENO, F_SETFL, console_flags | O_NONBLOCK) < 0))
    {
        ESP_LOGE(TAG, "Cannot configure nonblocking console; power remains off");
        return;
    }
    bool display_ready = lcd_test_start();
    if (!display_ready) { ESP_LOGW(TAG, "LCD unavailable; controls remain active"); }
    runtime_settings = gripper_settings_defaults();
    if (!gripper_web_start()) { ESP_LOGE(TAG, "Web setup unavailable; serial/button remain active"); }
    gripper_control_t control = {0};
    bool raw_pressed = false;
    bool stable_pressed = false;
    bool armed = false;
    uint32_t changed_ms = 0;
    uint32_t beep_started_ms = 0;
    uint32_t last_frame_ms = 0;
    bool beeping = false;
    gripper_state_t displayed = GRIPPER_GRABBED;
    ESP_LOGI(TAG, "Simulation only; servo PWM locked low. Commands: enable disable grip ungrip status help (Enter or 300 ms idle).");
    for (;;)
    {
        uint32_t now_ms = (uint32_t)((uint64_t)esp_timer_get_time() / 1000U);
        bool pressed = gpio_get_level(APP_BUTTON_GPIO) == 0;
        if (pressed != raw_pressed) { raw_pressed = pressed; changed_ms = now_ms; }
        char command = runtime_console(control.state, now_ms);
        char web_command = gripper_web_poll(control.state, &runtime_settings);
        if (web_command == 'd') { command = control.state == GRIPPER_OFF ? 0 : 't'; }
        else if ((web_command == 'e') && (control.state == GRIPPER_OFF)) { command = 't'; }
        else if ((web_command == 'g') || (web_command == 'r')) { command = web_command; }
        if ((uint32_t)(now_ms - changed_ms) >= APP_BUTTON_DEBOUNCE_MS)
        {
            if (!raw_pressed) { armed = true; }
            if (raw_pressed && !stable_pressed && armed) { command = 't'; armed = false; }
            stable_pressed = raw_pressed;
        }
        gripper_state_t previous = control.state;
        gripper_control_step(&control, now_ms, command);
        if (!runtime_check(gpio_set_level(APP_POWER_GPIO, control.state != GRIPPER_OFF))) { break; }
        if ((control.state != previous) &&
            ((control.state == GRIPPER_GRABBED) || (previous == GRIPPER_GRABBED)))
        {
            beep_started_ms = now_ms;
            beeping = true;
        }
        uint32_t beep_age_ms = (uint32_t)(now_ms - beep_started_ms);
        uint32_t duty = (beeping && (runtime_settings.buzzer_enabled != 0U) && (beep_age_ms < APP_BEEP_MS)) ? 512U : 0U;
        if (beep_age_ms >= APP_BEEP_MS) { beeping = false; }
        if (!runtime_check(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, duty)) ||
            !runtime_check(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2))) { break; }
        if ((control.state != displayed) || ((uint32_t)(now_ms - last_frame_ms) >= APP_RING_STEP_MS))
        {
            if (!runtime_ring(ring, control.state, now_ms)) { break; }
            last_frame_ms = now_ms;
        }
        if (control.state != displayed)
        {
            const char *text = "OFF\nMotion locked";
            switch (control.state)
            {
                case GRIPPER_OFF: break;
                case GRIPPER_IDLE: text = "POWER ON\nMotion locked"; break;
                case GRIPPER_MOVING: text = "MOVING (SIM)\nMotion locked"; break;
                case GRIPPER_GRABBED: text = "GRABBED (SIM)\nMotion locked"; break;
                default: text = "FAULT"; break;
            }
            ESP_LOGI(TAG, "%s", text);
            if (display_ready) { lcd_test_status(text); }
            displayed = control.state;
        }
        vTaskDelay(pdMS_TO_TICKS(APP_CONTROL_PERIOD_MS));
    }
    bool off_ok = runtime_check(gpio_set_level(APP_POWER_GPIO, 0));
    bool beep_off_ok = runtime_check(ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, 0));
    ESP_LOGE(TAG, "FAULT: power-off=%d buzzer-off=%d; reset required", off_ok, beep_off_ok);
    if (display_ready) { lcd_test_status("FAULT\nReset required"); }
}
