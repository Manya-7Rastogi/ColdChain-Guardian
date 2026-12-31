#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t alarm_init(void);
void alarm_set(bool alarm_active);