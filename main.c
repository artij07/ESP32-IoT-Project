
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_log.h"

#define PIR_PIN       GPIO_NUM_27
#define RED_LED       GPIO_NUM_25
#define GREEN_LED     GPIO_NUM_26
#define BUZZER        GPIO_NUM_18
#define AUTH_BUTTON   GPIO_NUM_32
#define UNAUTH_BUTTON GPIO_NUM_33

#define OLED_SDA      GPIO_NUM_21
#define OLED_SCL      GPIO_NUM_22
#define OLED_ADDR     0x3C

static const char *TAG = "IOT_SECURITY";

static bool alarm_active = false;

// OLED I2C initialization
static void oled_init(void)
{
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = OLED_SDA,
        .scl_io_num = OLED_SCL,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000
    };

    ESP_ERROR_CHECK(i2c_param_config(I2C_NUM_0, &conf));

    ESP_ERROR_CHECK(i2c_driver_install(
        I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0
    ));

    uint8_t init_commands[] = {
        0x00, 0xAE, 0xD5, 0x80, 0xA8, 0x3F,
        0xD3, 0x00, 0x40, 0x8D, 0x14,
        0x20, 0x00, 0xA1, 0xC8, 0xDA,
        0x12, 0x81, 0x7F, 0xD9, 0xF1,
        0xDB, 0x40, 0xA4, 0xA6, 0xAF
    };

    ESP_ERROR_CHECK(i2c_master_write_to_device(
        I2C_NUM_0, OLED_ADDR,
        init_commands, sizeof(init_commands),
        pdMS_TO_TICKS(100)
    ));

    ESP_LOGI(TAG, "OLED initialized");
}

// GPIO initialization
static void gpio_init_all(void)
{
    gpio_config_t output_conf = {
        .pin_bit_mask =
            (1ULL << RED_LED) |
            (1ULL << GREEN_LED) |
            (1ULL << BUZZER),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&output_conf));

    gpio_config_t input_conf = {
        .pin_bit_mask =
            (1ULL << PIR_PIN) |
            (1ULL << AUTH_BUTTON) |
            (1ULL << UNAUTH_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&input_conf));

    gpio_set_level(RED_LED, 0);
    gpio_set_level(GREEN_LED, 1);
    gpio_set_level(BUZZER, 0);
}

// Security alert
static void trigger_alarm(const char *reason)
{
    alarm_active = true;

    ESP_LOGW(TAG, "SECURITY ALERT: %s", reason);

    gpio_set_level(GREEN_LED, 0);
    gpio_set_level(RED_LED, 1);
    gpio_set_level(BUZZER, 1);
}

// Reset alarm
static void reset_alarm(void)
{
    alarm_active = false;

    gpio_set_level(RED_LED, 0);
    gpio_set_level(GREEN_LED, 1);
    gpio_set_level(BUZZER, 0);

    ESP_LOGI(TAG, "Security status: NORMAL");
}

void app_main(void)
{
    ESP_LOGI(TAG, "IoT Security Monitor Starting...");

    gpio_init_all();
    oled_init();

    reset_alarm();

    ESP_LOGI(TAG, "System Ready");
    ESP_LOGI(TAG, "Waiting for security events...");

    int previous_motion = 0;
    int previous_auth = 1;
    int previous_unauth = 1;

    while (1)
    {
        int motion = gpio_get_level(PIR_PIN);
        int auth = gpio_get_level(AUTH_BUTTON);
        int unauth = gpio_get_level(UNAUTH_BUTTON);

        // Motion detection
        if (motion == 1 && previous_motion == 0)
        {
            trigger_alarm("Motion detected");
        }

        // Authorized access
        if (auth == 0 && previous_auth == 1)
        {
            ESP_LOGI(TAG, "Authorized access button pressed");
            reset_alarm();
        }

        // Unauthorized access
        if (unauth == 0 && previous_unauth == 1)
        {
            trigger_alarm("Unauthorized access attempt");
        }

        previous_motion = motion;
        previous_auth = auth;
        previous_unauth = unauth;

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
