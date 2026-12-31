#pragma once
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

// Driver for ONE DS18B20 (externally powered) on a GPIO pin.

// Set up the pin. Call once before the other functions.
esp_err_t ds18b20_init(gpio_num_t pin);

// Check that a DS18B20 answers, and read its 64-bit address.
esp_err_t ds18b20_find(uint64_t *address);

// Start a temperature measurement. Wait at least 750 ms before reading.
esp_err_t ds18b20_start_conversion(void);

// Read the measured temperature in degrees Celsius.
esp_err_t ds18b20_read_temperature(float *celsius);
