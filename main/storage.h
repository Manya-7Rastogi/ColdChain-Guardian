#pragma once

#include <stdint.h>
#include "esp_err.h"

esp_err_t storage_init(void);

esp_err_t storage_save(
    int32_t excursion_count,
    int64_t total_excursion_duration
);

esp_err_t storage_load(
    int32_t *excursion_count,
    int64_t *total_excursion_duration
);