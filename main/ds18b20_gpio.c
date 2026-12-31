#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "esp_rom_sys.h"
#include "ds18b20_gpio.h"

// DS18B20 commands
#define CMD_READ_ROM 0x33
#define CMD_SKIP_ROM 0xCC
#define CMD_CONVERT_T 0x44
#define CMD_READ_SCRATCHPAD 0xBE

#define FAMILY_CODE 0x28 // first address byte of every DS18B20

static gpio_num_t s_pin;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

// The pin is open-drain: 0 pulls the wire LOW, 1 lets the pull-up raise it.
static inline void wire_low(void) { gpio_set_level(s_pin, 0); }
static inline void wire_release(void) { gpio_set_level(s_pin, 1); }

// Reset the bus. Returns ESP_OK if a sensor sends a presence pulse.
static esp_err_t bus_reset(void)
{
    if (gpio_get_level(s_pin) == 0)
    {
        return ESP_ERR_INVALID_STATE;
    }

    wire_low();
    esp_rom_delay_us(480);

    portENTER_CRITICAL(&s_lock);
    wire_release();
    esp_rom_delay_us(70);
    int reply = gpio_get_level(s_pin);
    portEXIT_CRITICAL(&s_lock);

    esp_rom_delay_us(410);

    if (reply != 0)
    {
        return ESP_ERR_NOT_FOUND;
    }

    return gpio_get_level(s_pin) ? ESP_OK : ESP_ERR_INVALID_STATE;
}
static void write_bit(int bit)
{
    portENTER_CRITICAL(&s_lock);
    wire_low();
    esp_rom_delay_us(bit ? 6 : 60); // short LOW = 1, long LOW = 0
    wire_release();
    esp_rom_delay_us(bit ? 64 : 10); // finish the time slot
    portEXIT_CRITICAL(&s_lock);
}

static int read_bit(void)
{
    portENTER_CRITICAL(&s_lock);
    wire_low();
    esp_rom_delay_us(2); // start the time slot
    wire_release();
    esp_rom_delay_us(8);
    int bit = gpio_get_level(s_pin); // must be sampled within 15 us
    esp_rom_delay_us(60);
    portEXIT_CRITICAL(&s_lock);
    return bit;
}

// Bytes are sent and received lowest bit first.
static void write_byte(uint8_t value)
{
    for (int i = 0; i < 8; i++)
    {
        write_bit((value >> i) & 1);
    }
}

static uint8_t read_byte(void)
{
    uint8_t value = 0;
    for (int i = 0; i < 8; i++)
    {
        value |= read_bit() << i;
    }
    return value;
}

// Dallas/Maxim CRC-8, used to detect corrupted data.
static uint8_t crc8(const uint8_t *data, int length)
{
    uint8_t crc = 0;
    for (int i = 0; i < length; i++)
    {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
        {
            crc = (crc & 1) ? (crc >> 1) ^ 0x8C : crc >> 1;
        }
    }
    return crc;
}

esp_err_t ds18b20_init(gpio_num_t pin)
{
    s_pin = pin;

    gpio_config_t config = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    esp_err_t result = gpio_config(&config);
    if (result == ESP_OK)
    {
        wire_release();
    }
    return result;
}

esp_err_t ds18b20_find(uint64_t *address)
{
    if (address == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t result = bus_reset();
    if (result != ESP_OK)
    {
        return result;
    }

    // Read ROM works only when there is exactly one device on the wire.
    write_byte(CMD_READ_ROM);
    uint8_t rom[8];
    for (int i = 0; i < 8; i++)
    {
        rom[i] = read_byte();
    }

    if (crc8(rom, 7) != rom[7])
    {
        return ESP_ERR_INVALID_CRC;
    }
    if (rom[0] != FAMILY_CODE)
    {
        return ESP_ERR_NOT_SUPPORTED;
    }

    *address = 0;
    for (int i = 0; i < 8; i++)
    {
        *address |= (uint64_t)rom[i] << (8 * i);
    }
    return ESP_OK;
}

esp_err_t ds18b20_start_conversion(void)
{
    esp_err_t result = bus_reset();
    if (result == ESP_OK)
    {
        write_byte(CMD_SKIP_ROM);
        write_byte(CMD_CONVERT_T);
    }
    return result;
}

esp_err_t ds18b20_read_temperature(float *celsius)
{
    if (celsius == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t result = bus_reset();
    if (result != ESP_OK)
    {
        return result;
    }

    write_byte(CMD_SKIP_ROM);
    write_byte(CMD_READ_SCRATCHPAD);

    uint8_t data[9];
    for (int i = 0; i < 9; i++)
    {
        data[i] = read_byte();
    }

    if (crc8(data, 8) != data[8])
    {
        return ESP_ERR_INVALID_CRC;
    }
    // Byte 4 has fixed bits. This also rejects all-zero data, which passes the CRC.
    if ((data[4] & 0x9F) != 0x1F)
    {
        return ESP_ERR_INVALID_RESPONSE;
    }

    int16_t raw = (int16_t)((data[1] << 8) | data[0]);
    *celsius = raw / 16.0f; // default 12-bit: 0.0625 C per step
    return ESP_OK;
}
