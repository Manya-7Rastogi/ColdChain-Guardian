#include "nvs.h"
#include <inttypes.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "ds18b20_gpio.h"
#include "alarm.h"
#include "storage.h"

#define SENSOR_GPIO GPIO_NUM_4

#define MIN_SAFE_TEMP 2.0
#define MAX_SAFE_TEMP 8.0

#define LOW_ALARM_CLEAR_TEMP 2.3
#define HIGH_ALARM_CLEAR_TEMP 7.7

#define HISTORY_SIZE 10

float temperature_history[HISTORY_SIZE];
int history_index = 0;
int history_count = 0;

float max_temperature = -1000.0;
float min_temperature = 1000.0;

int excursion_count = 0;
bool previous_excursion = false;
bool excursion_paused_by_sensor_fault = false;

bool high_alarm_active = false;
bool low_alarm_active = false;

int64_t excursion_start_time = 0;
int64_t last_valid_reading_time = 0;
int64_t accumulated_excursion_duration = 0;
int64_t total_excursion_duration = 0;

int sensor_fault_count = 0;

static const char *TAG = "COLDCHAIN";

void app_main(void)
{
    ESP_LOGI(TAG, "Testing NVS persistence...");
    int64_t start_time = esp_timer_get_time();
    ESP_ERROR_CHECK(storage_init());

    int32_t saved_excursion_count = 0;
    int64_t saved_total_duration = 0;

    esp_err_t storage_result = storage_load(
        &saved_excursion_count,
        &saved_total_duration);

    if (storage_result == ESP_OK)
    {
        excursion_count = saved_excursion_count;
        total_excursion_duration = saved_total_duration;

        ESP_LOGI(TAG, "Previous records restored from NVS.");
        ESP_LOGI(TAG, "Restored Excursion Count: %" PRId32,
                 excursion_count);
        ESP_LOGI(TAG, "Restored Total Excursion Duration: %" PRId64 " seconds",
                 total_excursion_duration);
    }
    else if (storage_result == ESP_ERR_NVS_NOT_FOUND)
    {
        ESP_LOGI(TAG, "No previous records found. Starting fresh.");
    }
    else
    {
        ESP_LOGE(TAG, "Failed to load records: %s",
                 esp_err_to_name(storage_result));
    }

    ESP_ERROR_CHECK(alarm_init());

    ESP_ERROR_CHECK(ds18b20_init(SENSOR_GPIO));

    ESP_LOGI(TAG, "One-Wire bus initialized on GPIO %d", SENSOR_GPIO);

    uint64_t address = 0;
    esp_err_t result = ds18b20_find(&address);

    if (result == ESP_OK)
    {
        ESP_LOGI(TAG, "DS18B20 detected, address: %016" PRIX64, address);
    }
    else
    {
        ESP_LOGE(TAG, "DS18B20 not found at startup: %s",
                 esp_err_to_name(result));

        ESP_LOGW(TAG, "Continuing without sensor. Will retry during monitoring.");
    }

    while (1)
    {
        float temperature = 0;

        if (sensor_fault_count > 0)
        {
            uint64_t recovered_address = 0;

            esp_err_t reconnect_result =
                ds18b20_find(&recovered_address);

            ESP_LOGI(TAG, "Reconnect search result: %s",
                     esp_err_to_name(reconnect_result));

            if (reconnect_result == ESP_OK)
            {
                ESP_LOGI(TAG,
                         "DS18B20 detected again. Resuming monitoring.");
            }
        }

        int64_t elapsed_time =
            (esp_timer_get_time() - start_time) / 1000000;

        result = ds18b20_start_conversion();

        if (result == ESP_OK)
        {
            vTaskDelay(pdMS_TO_TICKS(800));
            result = ds18b20_read_temperature(&temperature);
        }

        if (result == ESP_OK)
        {
            int64_t current_time =
                esp_timer_get_time() / 1000000;

            last_valid_reading_time = current_time;

            if (sensor_fault_count > 0)
            {
                ESP_LOGI(TAG,
                         "Sensor connection restored. Previous consecutive faults: %d",
                         sensor_fault_count);

                history_count = 0;
                history_index = 0;

                for (int i = 0; i < HISTORY_SIZE; i++)
                {
                    temperature_history[i] = 0.0;
                }

                sensor_fault_count = 0;
            }

            ESP_LOGI(TAG,
                     "Time: %" PRId64 " sec | Temperature: %.2f C",
                     elapsed_time, temperature);

            // Update high-temperature hysteresis.
            if (high_alarm_active)
            {
                if (temperature < HIGH_ALARM_CLEAR_TEMP)
                {
                    high_alarm_active = false;

                    ESP_LOGI(TAG,
                             "High temperature alarm cleared.");
                }
            }
            else if (temperature > MAX_SAFE_TEMP)
            {
                high_alarm_active = true;

                ESP_LOGW(TAG,
                         "High temperature alarm activated!");
            }

            // Update low-temperature hysteresis.
            if (low_alarm_active)
            {
                if (temperature > LOW_ALARM_CLEAR_TEMP)
                {
                    low_alarm_active = false;

                    ESP_LOGI(TAG,
                             "Low temperature alarm cleared.");
                }
            }
            else if (temperature < MIN_SAFE_TEMP)
            {
                low_alarm_active = true;

                ESP_LOGW(TAG,
                         "Low temperature alarm activated!");
            }

            bool current_excursion =
                high_alarm_active || low_alarm_active;

            // Track temperature excursions.
            if (current_excursion)
            {
                if (!previous_excursion)
                {
                    excursion_count++;

                    accumulated_excursion_duration = 0;
                    excursion_start_time = current_time;

                    previous_excursion = true;
                    excursion_paused_by_sensor_fault = false;

                    ESP_LOGW(TAG,
                             "NEW TEMPERATURE EXCURSION DETECTED! Total events: %d",
                             excursion_count);
                }
                else if (excursion_paused_by_sensor_fault)
                {
                    excursion_start_time = current_time;
                    excursion_paused_by_sensor_fault = false;

                    ESP_LOGW(TAG,
                             "Temperature excursion resumed after sensor recovery.");
                }

                int64_t current_duration =
                    accumulated_excursion_duration +
                    (current_time - excursion_start_time);

                ESP_LOGW(TAG,
                         "Current Excursion Duration: %" PRId64 " sec",
                         current_duration);
            }
            else if (previous_excursion)
            {
                if (!excursion_paused_by_sensor_fault)
                {
                    accumulated_excursion_duration +=
                        current_time - excursion_start_time;
                }

                total_excursion_duration +=
                    accumulated_excursion_duration;

                esp_err_t save_result = storage_save(
                    excursion_count,
                    total_excursion_duration);

                if (save_result == ESP_OK)
                {
                    ESP_LOGI(TAG, "Excursion records saved to NVS.");
                }
                else
                {
                    ESP_LOGE(TAG, "Failed to save records: %s",
                             esp_err_to_name(save_result));
                }

                ESP_LOGI(TAG,
                         "Temperature returned to SAFE range.");

                ESP_LOGI(TAG,
                         "Last Excursion Duration: %" PRId64 " sec",
                         accumulated_excursion_duration);

                ESP_LOGI(TAG,
                         "Total Excursion Duration: %" PRId64 " sec",
                         total_excursion_duration);

                previous_excursion = false;
                excursion_paused_by_sensor_fault = false;
                accumulated_excursion_duration = 0;
                        }

            // Update maximum and minimum temperatures.
            if (temperature > max_temperature)
            {
                max_temperature = temperature;
            }

            if (temperature < min_temperature)
            {
                min_temperature = temperature;
            }

            ESP_LOGI(TAG,
                     "Maximum Temperature: %.2f C",
                     max_temperature);

            ESP_LOGI(TAG,
                     "Minimum Temperature: %.2f C",
                     min_temperature);

            // Store temperature in history.
            temperature_history[history_index] = temperature;

            history_index = (history_index + 1) % HISTORY_SIZE;

            if (history_count < HISTORY_SIZE)
            {
                history_count++;
            }

            ESP_LOGI(TAG, "---- TEMPERATURE HISTORY ----");

            for (int i = 0; i < history_count; i++)
            {
                int index =
                    (history_index - history_count + i + HISTORY_SIZE) % HISTORY_SIZE;

                ESP_LOGI(TAG,
                         "Reading %d: %.2f C",
                         i + 1,
                         temperature_history[index]);
            }

            // Calculate average temperature.
            float average_temperature = 0.0;

            for (int i = 0; i < history_count; i++)
            {
                int index =
                    (history_index - history_count + i + HISTORY_SIZE) % HISTORY_SIZE;

                average_temperature += temperature_history[index];
            }

            average_temperature /= history_count;

            ESP_LOGI(TAG,
                     "Average Temperature: %.2f C",
                     average_temperature);

            // Display temperature status.
            if (high_alarm_active)
            {
                ESP_LOGW(TAG, "WARNING: Temperature too HIGH!");
            }
            else if (low_alarm_active)
            {
                ESP_LOGW(TAG, "WARNING: Temperature too LOW!");
            }
            else
            {
                ESP_LOGI(TAG, "STATUS: Temperature is SAFE");
            }

            alarm_set(high_alarm_active || low_alarm_active);
        }
        else
        {
            if (previous_excursion &&
                !excursion_paused_by_sensor_fault)
            {
                accumulated_excursion_duration +=
                    last_valid_reading_time - excursion_start_time;

                excursion_paused_by_sensor_fault = true;

                ESP_LOGW(TAG,
                         "Excursion paused due to sensor failure.");

                ESP_LOGI(TAG,
                         "Accumulated valid excursion duration: %" PRId64 " sec",
                         accumulated_excursion_duration);
            }

            ESP_LOGE(TAG,
                     "Sensor fault: %s",
                     esp_err_to_name(result));

            sensor_fault_count++;

            ESP_LOGW(TAG,
                     "Consecutive sensor faults: %d",
                     sensor_fault_count);

            if (sensor_fault_count == 3)
            {
                ESP_LOGE(TAG,
                         "CRITICAL: Repeated sensor failure! Check sensor wiring.");
            }

            alarm_set(true);
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
