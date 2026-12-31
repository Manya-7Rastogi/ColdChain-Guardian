#include "storage.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

#define STORAGE_NAMESPACE "coldchain"

esp_err_t storage_init(void)
{
    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES ||
        result == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    ESP_LOGI("STORAGE", "NVS initialization result: %s",
             esp_err_to_name(result));

    return result;
}

esp_err_t storage_save(
    int32_t excursion_count,
    int64_t total_excursion_duration)
{
    nvs_handle_t handle;

    esp_err_t result =
        nvs_open(STORAGE_NAMESPACE, NVS_READWRITE, &handle);

    if (result != ESP_OK)
        return result;

    result = nvs_set_i32(handle, "events", excursion_count);

    if (result == ESP_OK)
    {
        result = nvs_set_i64(
            handle,
            "duration",
            total_excursion_duration);
    }

    if (result == ESP_OK)
        result = nvs_commit(handle);

    nvs_close(handle);

    return result;
}

esp_err_t storage_load(
    int32_t *excursion_count,
    int64_t *total_excursion_duration)
{
    nvs_handle_t handle;

    esp_err_t result =
        nvs_open(STORAGE_NAMESPACE, NVS_READONLY, &handle);

    ESP_LOGI("STORAGE", "NVS open result: %s",
             esp_err_to_name(result));

    if (result != ESP_OK)
        return result;

    result = nvs_get_i32(handle, "events", excursion_count);

    ESP_LOGI("STORAGE", "Events read result: %s",
             esp_err_to_name(result));

    if (result == ESP_OK)
    {
        result = nvs_get_i64(
            handle,
            "duration",
            total_excursion_duration);

        ESP_LOGI("STORAGE", "Duration read result: %s",
                 esp_err_to_name(result));
    }

    nvs_close(handle);

    return result;
}