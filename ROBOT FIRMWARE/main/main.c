#include <stdint.h>
#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define I2C_PORT               I2C_NUM_0
#define I2C_SDA_GPIO           21
#define I2C_SCL_GPIO           22
#define I2C_FREQUENCY_HZ       100000

#define PCA9685_ADDRESS        0x40
#define PCA9685_MODE1          0x00
#define PCA9685_PRESCALE       0xFE
#define PCA9685_LED0_ON_L      0x06

#define SERVO_FREQUENCY_HZ     50
#define SERVO_MIN_US           1000
#define SERVO_MAX_US           2000
#define SERVO_COUNT            8

static const char *TAG = "robot_firmware";
static i2c_master_bus_handle_t i2c_bus;
static i2c_master_dev_handle_t pca9685;

static esp_err_t pca_write_register(uint8_t reg, uint8_t value)
{
    uint8_t data[2] = { reg, value };
    return i2c_master_transmit(pca9685, data, sizeof(data), 100);
}

static esp_err_t pca_read_register(uint8_t reg, uint8_t *value)
{
    return i2c_master_transmit_receive(pca9685, &reg, 1, value, 1, 100);
}

static esp_err_t pca_set_pwm(uint8_t channel, uint16_t on, uint16_t off)
{
    if (channel >= 16 || on > 4095 || off > 4095) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint8_t reg = PCA9685_LED0_ON_L + (uint8_t)(4U * channel);
    const uint8_t data[5] = {
        reg,
        (uint8_t)(on & 0xFF),
        (uint8_t)(on >> 8),
        (uint8_t)(off & 0xFF),
        (uint8_t)(off >> 8)
    };

    return i2c_master_transmit(pca9685, data, sizeof(data), 100);
}

static esp_err_t pca_set_servo_us(uint8_t channel, uint16_t pulse_us)
{
    if (pulse_us < 500 || pulse_us > 2500) {
        return ESP_ERR_INVALID_ARG;
    }

    // At 50 Hz, one PWM period is 20,000 microseconds.
    const uint32_t ticks = ((uint32_t)pulse_us * 4096U + 10000U) / 20000U;
    return pca_set_pwm(channel, 0, (uint16_t)ticks);
}

static esp_err_t pca_set_servo_angle(uint8_t channel, uint8_t angle)
{
    if (angle > 180) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint32_t pulse = SERVO_MIN_US +
        (((uint32_t)(SERVO_MAX_US - SERVO_MIN_US) * angle) / 180U);

    return pca_set_servo_us(channel, (uint16_t)pulse);
}

static esp_err_t pca9685_init(void)
{
    uint8_t old_mode = 0;
    esp_err_t err = pca_read_register(PCA9685_MODE1, &old_mode);
    if (err != ESP_OK) {
        return err;
    }

    // Prescale = round(25 MHz / (4096 * 50 Hz)) - 1 = 121.
    // Assumes the PCA9685's nominal 25 MHz oscillator.
    err = pca_write_register(PCA9685_MODE1, (uint8_t)(old_mode | 0x10U));
    if (err != ESP_OK) return err;

    err = pca_write_register(PCA9685_PRESCALE, 121);
    if (err != ESP_OK) return err;

    err = pca_write_register(PCA9685_MODE1, (uint8_t)(old_mode & (uint8_t)~0x10U));
    if (err != ESP_OK) return err;

    vTaskDelay(pdMS_TO_TICKS(5));

    // Restart oscillator and enable auto-increment.
    err = pca_write_register(PCA9685_MODE1, (uint8_t)((old_mode & (uint8_t)~0x10U) | 0xA0U));
    if (err != ESP_OK) return err;

    return ESP_OK;
}

static esp_err_t i2c_and_pca9685_init(void)
{
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_PORT,
        .sda_io_num = I2C_SDA_GPIO,
        .scl_io_num = I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };

    esp_err_t err = i2c_new_master_bus(&bus_config, &i2c_bus);
    if (err != ESP_OK) return err;

    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = PCA9685_ADDRESS,
        .scl_speed_hz = I2C_FREQUENCY_HZ
    };

    err = i2c_master_bus_add_device(i2c_bus, &device_config, &pca9685);
    if (err != ESP_OK) return err;

    return pca9685_init();
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting ESP32 robot firmware");

    ESP_ERROR_CHECK(i2c_and_pca9685_init());
    ESP_LOGI(TAG, "PCA9685 detected and configured at 0x%02X", PCA9685_ADDRESS);

    // Safe initial target: command all eight servos to their midpoint.
    // Test with servo horns/linkages disconnected first.
    for (uint8_t channel = 0; channel < SERVO_COUNT; ++channel) {
        ESP_ERROR_CHECK(pca_set_servo_angle(channel, 90));
    }

    ESP_LOGI(TAG, "Eight servo channels initialized at 50 Hz");

    while (true) {
        // Non-blocking robot tasks and command handling will be added here.
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
