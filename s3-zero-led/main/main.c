#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "led_strip.h"
#include "sdkconfig.h"

static const char *TAG = "s3-zero-led";

#define LED_GPIO 21

static led_strip_handle_t led_strip;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    const char *name;
} color_state_t;

// State transition order: white-red-green-blue-dim
static const color_state_t color_states[] = {
    {100, 100, 100, "White"},
    {100, 0,   0,   "Red"},
    {0,   100, 0,   "Green"},
    {0,   0,   100, "Blue"},
    {0,   0,   0,   "Dim"}
};

#define NUM_STATES (sizeof(color_states) / sizeof(color_states[0]))

void led_flash_task(void *pvParameters) {
    int state_idx = 0;
    while (1) {
        const color_state_t *state = &color_states[state_idx];
        ESP_LOGI(TAG, "LED State change: %s (R:%d, G:%d, B:%d)", state->name, state->r, state->g, state->b);
        
        // WS2812 onboard LED has 1 pixel at index 0
        esp_err_t err = led_strip_set_pixel(led_strip, 0, state->r, state->g, state->b);
        if (err == ESP_OK) {
            led_strip_refresh(led_strip);
        } else {
            ESP_LOGE(TAG, "Failed to set pixel color");
        }
        
        state_idx = (state_idx + 1) % NUM_STATES;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Initializing Waveshare S3-Zero onboard WS2812 LED...");

    /* LED strip common configuration */
    led_strip_config_t strip_config = {
        .strip_gpio_num = LED_GPIO,
        .max_leds = 1, // 1 onboard WS2812
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
        .flags.invert_out = false,
    };

    /* RMT backend specific configuration */
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };

    esp_err_t err = led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize RMT device: %d", err);
        return;
    }
    
    // Clear LED strip (turn off initially)
    led_strip_clear(led_strip);

    // Create the LED flashing task asynchronously.
    // It runs in the background, allowing main thread to handle other tasks or go to sleep.
    xTaskCreate(led_flash_task, "led_flash_task", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "LED flashing task started successfully (Asynchronous Mode).");

    // In the future, this main thread or another task will monitor and respond to BLE tasks.
    // For now, it will just yield/sleep.
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
