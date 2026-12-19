/* Single-owner gripper runtime: drives the servo, watches its current, and owns every output. */
#include "gripper_runtime.h"
#include "gripper_web.h"
#include "gripper_control.h"
#include "app_config.h"
#include "lcd_test.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "led_strip.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <fcntl.h>
#include <unistd.h>

#define SERVO_CHANNEL LEDC_CHANNEL_0
#define SERVO_PERIOD_US (20000U)  /* 50 Hz */
#define SERVO_DUTY_FULL (16384U)  /* 14-bit */

static const char *TAG = "gripper";
static gripper_settings_t runtime_settings;
static adc_oneshot_unit_handle_t adc;
static adc_channel_t adc_channel;
static adc_cali_handle_t adc_cali;
static float isense_zero_mv;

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

static const char *state_name(gripper_state_t state)
{
    switch (state)
    {
        case GRIPPER_OFF: return "OFF";
        case GRIPPER_IDLE: return "READY";
        case GRIPPER_MOVING: return "CLOSING";
        case GRIPPER_GRABBED: return "GRABBED";
        case GRIPPER_OPENING: return "OPENING";
        case GRIPPER_FAULT: return "FAULT";
        case GRIPPER_HOLDING: return "GRABBED";
        default: return "INVALID";
    }
}

/* Pulse width for a position: open_us at 0, closed_us at 1. */
static uint32_t servo_us(float position)
{
    float span = (float)runtime_settings.closed_us - (float)runtime_settings.open_us;
    return (uint32_t)lroundf((float)runtime_settings.open_us + span * position);
}

/* ---- Current sense (ADC1, works alongside Wi-Fi) ------------------------------------- */
static bool isense_start(void)
{
    adc_unit_t unit;
    if (!runtime_check(adc_oneshot_io_to_channel(APP_ISENSE_GPIO, &unit, &adc_channel))) { return false; }
    const adc_oneshot_unit_init_cfg_t unit_config = {.unit_id = unit};
    if (!runtime_check(adc_oneshot_new_unit(&unit_config, &adc))) { return false; }
    const adc_oneshot_chan_cfg_t channel_config = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    if (!runtime_check(adc_oneshot_config_channel(adc, adc_channel, &channel_config))) { return false; }
    const adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = unit, .chan = adc_channel, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12,
    };
    if (adc_cali_create_scheme_curve_fitting(&cali_config, &adc_cali) != ESP_OK)
    {
        adc_cali = NULL;
        ESP_LOGW(TAG, "ADC calibration unavailable; current is approximate");
    }
    return true;
}

static float isense_read_mv(void)
{
    int raw = 0;
    int mv = 0;
    if (adc_oneshot_read(adc, adc_channel, &raw) != ESP_OK) { return isense_zero_mv; }
    if ((adc_cali == NULL) || (adc_cali_raw_to_voltage(adc_cali, raw, &mv) != ESP_OK))
    {
        mv = raw * 3100 / 4095;
    }
    return (float)mv;
}

/* Servo current in amps, averaged over a few reads. */
static float isense_read_a(void)
{
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) { sum += isense_read_mv(); }
    return (sum / 4.0f - isense_zero_mv) / APP_ISENSE_MV_PER_A;
}

/* Decode complete bounded lines only; no prefix or single-character actions. */
static char runtime_console(const gripper_control_t *control, float current_a, uint32_t now_ms)
{
    static char line[APP_CONSOLE_LINE_SIZE];
    static size_t length;
    static bool discard;
    static uint32_t last_input_ms;
    gripper_state_t state = control->state;
    bool powered = gripper_control_powered(control);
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
        ESP_LOGI(TAG, "Commands: enable disable grip ungrip status help (Enter or 300 ms idle executes)");
        return 0;
    }
    if (strcmp(text, "status") == 0)
    {
        ESP_LOGI(TAG, "state=%s power=%s position=%d%% pulse=%" PRIu32 "us range=%" PRIu32 "..%" PRIu32 "us current=%.2fA trip=%.2fA",
                 state_name(state), powered ? "ON" : "OFF", (int)lroundf(control->position * 100.0f),
                 powered ? servo_us(control->position) : 0U, runtime_settings.open_us, runtime_settings.closed_us,
                 (double)current_a, (double)runtime_settings.trip_ma / 1000.0);
        return 0;
    }
    if (strcmp(text, "enable") == 0)
    {
        ESP_LOGI(TAG, "enable: %s", powered ? "already on" : "servo power on, holding position");
        return powered ? 0 : 't';
    }
    if (strcmp(text, "disable") == 0)
    {
        ESP_LOGI(TAG, "disable: %s", powered ? "servo power off; the worm holds the grip" : "already off");
        return powered ? 't' : 0;
    }
    if (strcmp(text, "grip") == 0)
    {
        if (!powered)
        {
            ESP_LOGW(TAG, "grip rejected: send enable first");
            return 0;
        }
        ESP_LOGI(TAG, "grip: closing");
        return 'g';
    }
    if (strcmp(text, "ungrip") == 0)
    {
        ESP_LOGI(TAG, "ungrip: %s", control->position > 0.0f ? "opening" : "already open");
        return 'r';
    }
    ESP_LOGW(TAG, "Unknown command; send help (Enter optional)");
    return 0;
}

/* Draw one bounded ring frame; caller is its sole owner. */
static bool runtime_ring(led_strip_handle_t ring, const gripper_control_t *control, uint32_t now_ms)
{
    gripper_state_t state = control->state;
    uint32_t level = runtime_settings.brightness;
    uint32_t step = (now_ms / APP_RING_STEP_MS) % APP_RING_COUNT;
    uint32_t lit = (uint32_t)lroundf(control->position * (float)APP_RING_COUNT);
    for (uint32_t index = 0; index < APP_RING_COUNT; ++index)
    {
        uint32_t red = 0;
        uint32_t green = 0;
        uint32_t blue = 0;
        switch (state)
        {
            case GRIPPER_OFF: red = level; break;
            case GRIPPER_IDLE: green = level; break;
            case GRIPPER_GRABBED:
            case GRIPPER_HOLDING: red = level; green = level * 2U / 3U; break;
            case GRIPPER_FAULT: red = ((now_ms / 250U) % 2U == 0U) ? level : 0U; break;
            case GRIPPER_MOVING:
            case GRIPPER_OPENING:
            {
                /* Filled share shows position; a bright head runs clockwise closing, anticlockwise opening. */
                uint32_t head = (state == GRIPPER_MOVING) ? step : (APP_RING_COUNT - step) % APP_RING_COUNT;
                if (index < lit) { green = level / 3U; blue = level / 3U; }
                if (index == head) { green = level; blue = level; }
                break;
            }
            default: break;
        }
        if (!runtime_check(led_strip_set_pixel(ring, index, red, green, blue))) { return false; }
    }
    return runtime_check(led_strip_refresh(ring));
}

void gripper_runtime_run(void)
{
    /* Servo power off first, then a silent servo output. */
    const gpio_config_t outputs = {.pin_bit_mask = 1ULL << APP_POWER_GPIO, .mode = GPIO_MODE_OUTPUT};
    if (!runtime_check(gpio_config(&outputs))) { return; }
    if (!runtime_check(gpio_set_level(APP_POWER_GPIO, 0))) { return; }
    const ledc_timer_config_t servo_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_14_BIT, .freq_hz = 1000000U / SERVO_PERIOD_US,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t servo = {
        .gpio_num = APP_SERVO_GPIO, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = SERVO_CHANNEL, .timer_sel = LEDC_TIMER_0, .duty = 0,
    };
    if (!runtime_check(ledc_timer_config(&servo_timer)) || !runtime_check(ledc_channel_config(&servo))) { return; }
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
    if (!isense_start())
    {
        ESP_LOGE(TAG, "Current sense unavailable; power remains off");
        return;
    }
    /* Zero the current sensor while the servo is unpowered. */
    float zero_sum = 0.0f;
    for (int i = 0; i < 64; ++i) { zero_sum += isense_read_mv(); }
    isense_zero_mv = zero_sum / 64.0f;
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
    uint32_t over_since_ms = 0;
    bool over = false;
    bool beeping = false;
    bool stuck_opening = false;
    uint32_t servo_duty = 0;
    float current_a = 0.0f;
    gripper_state_t displayed = GRIPPER_GRABBED;
    ESP_LOGI(TAG, "Ready, current zero %.0f mV. Commands: enable disable grip ungrip status help.", (double)isense_zero_mv);
    for (;;)
    {
        uint32_t now_ms = (uint32_t)((uint64_t)esp_timer_get_time() / 1000U);
        /* Light smoothing: the servo draws current in 50 Hz bursts. */
        current_a += (isense_read_a() - current_a) * 0.25f;
        bool pressed = gpio_get_level(APP_BUTTON_GPIO) == 0;
        if (pressed != raw_pressed) { raw_pressed = pressed; changed_ms = now_ms; }
        bool powered = gripper_control_powered(&control);
        char command = runtime_console(&control, current_a, now_ms);
        char web_command = gripper_web_poll(control.state, control.position, current_a, &runtime_settings);
        if (web_command == 'd') { command = powered ? 't' : 0; }
        else if (web_command == 'e') { command = powered ? 0 : 't'; }
        else if ((web_command == 'g') || (web_command == 'r')) { command = web_command; }
        if ((uint32_t)(now_ms - changed_ms) >= APP_BUTTON_DEBOUNCE_MS)
        {
            if (!raw_pressed) { armed = true; }
            if (raw_pressed && !stable_pressed && armed) { command = 't'; armed = false; }
            stable_pressed = raw_pressed;
        }
        /* Over-current: cut servo power if it stays above the trip level (0 = off). */
        bool above = powered && (runtime_settings.trip_ma > 0U) &&
                     (fabsf(current_a) * 1000.0f >= (float)runtime_settings.trip_ma);
        if (!above) { over = false; }
        else if (!over) { over = true; over_since_ms = now_ms; }
        else if ((uint32_t)(now_ms - over_since_ms) >= APP_TRIP_HOLD_MS)
        {
            command = 'f';
            over = false;
        }
        gripper_state_t previous = control.state;
        gripper_control_step(&control, now_ms, command, runtime_settings.travel_ms);
        if (control.state == GRIPPER_HOLDING && previous != GRIPPER_HOLDING)
        {
            ESP_LOGI(TAG, "Grabbed: fingers stalled at %.2f A, %d%% closed; servo off, the worm holds the grip",
                     (double)current_a, (int)lroundf(control.position * 100.0f));
        }
        if (control.state == GRIPPER_FAULT && previous != GRIPPER_FAULT)
        {
            stuck_opening = (previous == GRIPPER_OPENING);
            ESP_LOGE(TAG, "%s: %.2f A, servo power cut", stuck_opening ? "Stuck while opening" : "Over-current",
                     (double)current_a);
        }
        powered = gripper_control_powered(&control);
        /* Power before pulses when turning on; pulses stop before power when turning off. */
        uint32_t duty = powered ? servo_us(control.position) * SERVO_DUTY_FULL / SERVO_PERIOD_US : 0U;
        if (powered && !runtime_check(gpio_set_level(APP_POWER_GPIO, 1))) { break; }
        if (duty != servo_duty)
        {
            if (!runtime_check(ledc_set_duty(LEDC_LOW_SPEED_MODE, SERVO_CHANNEL, duty)) ||
                !runtime_check(ledc_update_duty(LEDC_LOW_SPEED_MODE, SERVO_CHANNEL))) { break; }
            servo_duty = duty;
        }
        if (!powered && !runtime_check(gpio_set_level(APP_POWER_GPIO, 0))) { break; }
        if ((control.state != previous) &&
            ((control.state == GRIPPER_GRABBED) || (control.state == GRIPPER_HOLDING) || (control.state == GRIPPER_FAULT) ||
             ((control.state == GRIPPER_IDLE) && (previous == GRIPPER_OPENING))))
        {
            beep_started_ms = now_ms;
            beeping = true;
        }
        uint32_t beep_age_ms = (uint32_t)(now_ms - beep_started_ms);
        uint32_t beep_duty = (beeping && (runtime_settings.buzzer_enabled != 0U) && (beep_age_ms < APP_BEEP_MS)) ? 512U : 0U;
        if (beep_age_ms >= APP_BEEP_MS) { beeping = false; }
        if (!runtime_check(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, beep_duty)) ||
            !runtime_check(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2))) { break; }
        if ((control.state != displayed) || ((uint32_t)(now_ms - last_frame_ms) >= APP_RING_STEP_MS))
        {
            if (!runtime_ring(ring, &control, now_ms)) { break; }
            last_frame_ms = now_ms;
        }
        if (control.state != displayed)
        {
            const char *text = "OFF\nPress to power on";
            switch (control.state)
            {
                case GRIPPER_OFF: break;
                case GRIPPER_IDLE: text = "READY\nServo powered"; break;
                case GRIPPER_MOVING: text = "CLOSING"; break;
                case GRIPPER_GRABBED: text = "GRABBED\nHolding"; break;
                case GRIPPER_OPENING: text = "OPENING"; break;
                case GRIPPER_HOLDING: text = "GRABBED\nWorm holding"; break;
                case GRIPPER_FAULT: text = stuck_opening ? "FAULT\nStuck opening" : "FAULT\nOver-current"; break;
                default: text = "FAULT"; break;
            }
            ESP_LOGI(TAG, "%s", state_name(control.state));
            if (display_ready) { lcd_test_status(text); }
            displayed = control.state;
        }
        vTaskDelay(pdMS_TO_TICKS(APP_CONTROL_PERIOD_MS));
    }
    bool pulses_off_ok = runtime_check(ledc_stop(LEDC_LOW_SPEED_MODE, SERVO_CHANNEL, 0));
    bool off_ok = runtime_check(gpio_set_level(APP_POWER_GPIO, 0));
    bool beep_off_ok = runtime_check(ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, 0));
    ESP_LOGE(TAG, "FAULT: pulses-off=%d power-off=%d buzzer-off=%d; reset required", pulses_off_ok, off_ok, beep_off_ok);
    if (display_ready) { lcd_test_status("FAULT\nReset required"); }
}
