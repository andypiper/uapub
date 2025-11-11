# μAPub Examples

Example projects and use cases for the micro ActivityPub server.

## Example 1: Weather Station Bot

Post weather updates to the Fediverse every hour.

```c
#include "dht.h"  // Add DHT sensor library

#define DHT_PIN 4

void weather_bot_task(void *pvParameters) {
    while (1) {
        float temperature, humidity;

        if (dht_read_float_data(DHT_TYPE_DHT22, DHT_PIN, &humidity, &temperature) == ESP_OK) {
            char msg[280];
            snprintf(msg, sizeof(msg),
                "🌡️ Weather Update\n"
                "Temperature: %.1f°C\n"
                "Humidity: %.1f%%",
                temperature, humidity);

            uapub_create_note(msg, true);
            ESP_LOGI("weather", "Posted update: %.1fC, %.1f%%", temperature, humidity);
        }

        // Post every hour
        vTaskDelay(pdMS_TO_TICKS(3600000));
    }
}

void app_main(void) {
    // ... standard initialization ...

    // Start weather bot task
    xTaskCreate(weather_bot_task, "weather_bot", 4096, NULL, 5, NULL);
}
```

## Example 2: Doorbell Notification Bot

Post when someone rings the doorbell.

```c
#define DOORBELL_PIN 5

static void IRAM_ATTR doorbell_isr_handler(void* arg) {
    // Post from task, not ISR
    xTaskNotifyFromISR(doorbell_task_handle, 0, eNoAction, NULL);
}

void doorbell_task(void *pvParameters) {
    while (1) {
        // Wait for doorbell press
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Debounce
        vTaskDelay(pdMS_TO_TICKS(500));

        char timestamp[32];
        uapub_get_timestamp(timestamp, sizeof(timestamp));

        char msg[280];
        snprintf(msg, sizeof(msg), "🔔 Doorbell pressed at %s", timestamp);

        uapub_create_note(msg, true);
        ESP_LOGI("doorbell", "Posted doorbell notification");
    }
}

void app_main(void) {
    // ... standard initialization ...

    // Configure doorbell button
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << DOORBELL_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&io_conf);

    // Create task and install ISR
    xTaskCreate(doorbell_task, "doorbell", 4096, NULL, 10, &doorbell_task_handle);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(DOORBELL_PIN, doorbell_isr_handler, NULL);
}
```

## Example 3: Plant Monitor Bot

Monitor soil moisture and alert when plants need watering.

```c
#include "driver/adc.h"

#define MOISTURE_PIN ADC1_CHANNEL_0
#define MOISTURE_THRESHOLD 30  // Percentage

void plant_monitor_task(void *pvParameters) {
    bool alert_sent = false;

    while (1) {
        // Read soil moisture (0-100%)
        int raw = adc1_get_raw(MOISTURE_PIN);
        int moisture = (raw * 100) / 4095;

        ESP_LOGI("plant", "Soil moisture: %d%%", moisture);

        if (moisture < MOISTURE_THRESHOLD && !alert_sent) {
            char msg[280];
            snprintf(msg, sizeof(msg),
                "🌱 Plant Alert!\n"
                "Soil moisture is low: %d%%\n"
                "Please water me! 💧",
                moisture);

            uapub_create_note(msg, true);
            alert_sent = true;
        } else if (moisture >= MOISTURE_THRESHOLD + 10) {
            // Reset alert when watered
            alert_sent = false;

            if (moisture >= 80) {
                uapub_create_note("🌱 Thank you for watering me! I'm happy now! 😊", true);
            }
        }

        // Check every 30 minutes
        vTaskDelay(pdMS_TO_TICKS(1800000));
    }
}

void app_main(void) {
    // ... standard initialization ...

    // Configure ADC
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(MOISTURE_PIN, ADC_ATTEN_DB_11);

    xTaskCreate(plant_monitor_task, "plant_monitor", 4096, NULL, 5, NULL);
}
```

## Example 4: Air Quality Monitor

Post air quality readings using a sensor.

```c
#include "mq135.h"  // Air quality sensor

#define MQ135_PIN 36

void air_quality_task(void *pvParameters) {
    while (1) {
        int ppm = mq135_read_ppm(MQ135_PIN);

        const char* quality;
        const char* emoji;

        if (ppm < 50) {
            quality = "Excellent";
            emoji = "🟢";
        } else if (ppm < 100) {
            quality = "Good";
            emoji = "🟡";
        } else if (ppm < 150) {
            quality = "Moderate";
            emoji = "🟠";
        } else {
            quality = "Poor";
            emoji = "🔴";
        }

        char msg[280];
        snprintf(msg, sizeof(msg),
            "%s Air Quality Report\n"
            "Status: %s\n"
            "PPM: %d",
            emoji, quality, ppm);

        uapub_create_note(msg, true);

        // Post every 2 hours
        vTaskDelay(pdMS_TO_TICKS(7200000));
    }
}
```

## Example 5: Scheduled Status Bot

Post different messages at different times of day.

```c
void scheduled_post_task(void *pvParameters) {
    while (1) {
        time_t now;
        struct tm timeinfo;

        time(&now);
        localtime_r(&now, &timeinfo);

        int hour = timeinfo.tm_hour;
        const char* msg = NULL;

        if (hour == 6) {
            msg = "☀️ Good morning, Fediverse! Time to wake up!";
        } else if (hour == 12) {
            msg = "🍽️ Lunch time! Don't forget to eat!";
        } else if (hour == 18) {
            msg = "🌅 Good evening! Hope you had a productive day!";
        } else if (hour == 22) {
            msg = "🌙 Good night! Sweet dreams!";
        }

        if (msg) {
            uapub_create_note(msg, true);
            // Wait 1 hour to avoid duplicate posts
            vTaskDelay(pdMS_TO_TICKS(3600000));
        } else {
            // Check every 10 minutes
            vTaskDelay(pdMS_TO_TICKS(600000));
        }
    }
}
```

## Example 6: Device Status Monitor

Post when device events occur (boot, shutdown, errors).

```c
void status_monitor_task(void *pvParameters) {
    // Post startup message
    char msg[280];
    snprintf(msg, sizeof(msg),
        "⚡ System Online\n"
        "Device: ESP32\n"
        "Firmware: v1.0.0\n"
        "Free RAM: %d KB",
        esp_get_free_heap_size() / 1024);

    uapub_create_note(msg, true);

    while (1) {
        // Monitor heap memory
        int free_heap = esp_get_free_heap_size();

        if (free_heap < 50000) {  // Less than 50KB free
            snprintf(msg, sizeof(msg),
                "⚠️ Warning: Low memory!\n"
                "Free RAM: %d KB",
                free_heap / 1024);

            uapub_create_note(msg, true);
        }

        vTaskDelay(pdMS_TO_TICKS(300000));  // Check every 5 minutes
    }
}
```

## Example 7: Simple LED Control via Mentions

Respond to mentions to control an LED (requires parsing mentions).

```c
#define LED_PIN 2

// This is a simplified example - full mention parsing requires more code
void check_commands_task(void *pvParameters) {
    while (1) {
        // In a real implementation, you'd parse inbox activities for mentions
        // and check for commands like "@mybot on" or "@mybot off"

        // Example: Simple command via outbox (for demonstration)
        // In practice, you'd check inbox for mentions from followers

        // This is placeholder code - implement based on your needs
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

// Example command processing
void process_command(const char* command) {
    if (strstr(command, "led on") || strstr(command, "lights on")) {
        gpio_set_level(LED_PIN, 1);
        uapub_create_note("💡 LED turned ON", true);
    } else if (strstr(command, "led off") || strstr(command, "lights off")) {
        gpio_set_level(LED_PIN, 0);
        uapub_create_note("💡 LED turned OFF", true);
    } else if (strstr(command, "status")) {
        char msg[280];
        snprintf(msg, sizeof(msg),
            "📊 Device Status\n"
            "LED: %s\n"
            "Free RAM: %d KB\n"
            "Uptime: %lu seconds",
            gpio_get_level(LED_PIN) ? "ON" : "OFF",
            esp_get_free_heap_size() / 1024,
            esp_timer_get_time() / 1000000);
        uapub_create_note(msg, true);
    }
}
```

## Example 8: Heartbeat Bot

Simple keep-alive posts every N hours.

```c
void heartbeat_task(void *pvParameters) {
    uint32_t heartbeat_count = 0;

    while (1) {
        heartbeat_count++;

        char msg[280];
        snprintf(msg, sizeof(msg),
            "💓 Heartbeat #%u\n"
            "Status: Online\n"
            "Uptime: %lu hours",
            heartbeat_count,
            (esp_timer_get_time() / 1000000) / 3600);

        uapub_create_note(msg, true);

        // Every 6 hours
        vTaskDelay(pdMS_TO_TICKS(21600000));
    }
}
```

## Tips for Creating Your Own Bot

1. **Keep messages under 280 characters** (like Twitter) for best compatibility
2. **Use emojis** to make posts more visual and engaging
3. **Don't spam** - respect the Fediverse community
4. **Test locally** before deploying
5. **Handle errors gracefully** - network can be unreliable
6. **Consider deep sleep** between posts to save power
7. **Monitor memory usage** - ESP32 has limited RAM
8. **Use FreeRTOS tasks** for concurrent operations

## Memory Management Tips

```c
// Good: Stack allocation for small buffers
char msg[280];
snprintf(msg, sizeof(msg), "Hello!");

// Good: Reuse buffers in loops
void periodic_task(void *pvParameters) {
    char buffer[512];  // Allocated once on task stack

    while (1) {
        // Reuse buffer each iteration
        snprintf(buffer, sizeof(buffer), "...");
        // ...
    }
}

// Avoid: Frequent heap allocations in loops
// Bad example - don't do this:
while (1) {
    char* msg = malloc(512);  // Memory leak if you forget to free!
    // ...
    free(msg);
}
```

## Community Examples

Share your μAPub bot creations! Some ideas:

- 🏠 Home automation status
- 🚗 Garage door monitor
- 📬 Mailbox notification
- 🎵 Now playing from music system
- 🏃 Fitness tracker integration
- ☕ Coffee machine status ("Fresh pot!")
- 🔋 UPS/battery monitor
- 🌐 Network uptime monitor
- 📡 Ham radio activity logger
- 🎮 Game server status

Built something cool? Share it with the community!
