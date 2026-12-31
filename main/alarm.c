#include "alarm.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

#define BUZZER_FREQUENCY 2000
#define BUZZER_DUTY 128

#define GREEN_LED_GPIO GPIO_NUM_18
#define RED_LED_GPIO GPIO_NUM_19
#define BUZZER_GPIO GPIO_NUM_21

esp_err_t alarm_init(void)
{
    gpio_reset_pin(GREEN_LED_GPIO);
    gpio_set_direction(GREEN_LED_GPIO, GPIO_MODE_OUTPUT);

    gpio_reset_pin(RED_LED_GPIO);
    gpio_set_direction(RED_LED_GPIO, GPIO_MODE_OUTPUT);

    gpio_set_level(GREEN_LED_GPIO, 0);
    gpio_set_level(RED_LED_GPIO, 0);

    ledc_timer_config_t buzzer_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = BUZZER_FREQUENCY,
        .clk_cfg = LEDC_AUTO_CLK};

    esp_err_t result = ledc_timer_config(&buzzer_timer);

    if (result != ESP_OK)
        return result;

    ledc_channel_config_t buzzer_channel = {
        .gpio_num = BUZZER_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0};

    return ledc_channel_config(&buzzer_channel);
}

void alarm_set(bool alarm_active)
{
    gpio_set_level(GREEN_LED_GPIO, alarm_active ? 0 : 1);
    gpio_set_level(RED_LED_GPIO, alarm_active ? 1 : 0);

    ledc_set_duty(
        LEDC_LOW_SPEED_MODE,
        LEDC_CHANNEL_0,
        alarm_active ? BUZZER_DUTY : 0);

    ledc_update_duty(
        LEDC_LOW_SPEED_MODE,
        LEDC_CHANNEL_0);
}