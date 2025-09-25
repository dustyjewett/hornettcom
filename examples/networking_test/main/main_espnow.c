/**
 * @file main_espnow.c
 * @brief Hornettcom ESP-NOW implementation for real-time speech communication
 *
 * Single host broadcasts to multiple clients with target <20ms latency
 * Migration from ESP-MESH (226ms average) to ESP-NOW (4-7ms target)
 */

#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include "led_strip.h"
#include "esp_random.h"

#include "espnow_hornett.h"
#include "audio_integration.h"
#include "metrics_json.h"

static const char *TAG = "HORNETT_ESPNOW_MAIN";

// Device identification based on configuration
#ifdef CONFIG_DEVICE_ESP32_S3_128
    #define DEVICE_NAME "ESP32S3-128-Test"
    #define DEVICE_TYPE "ESP32-S3-1.28-LCD"
    #define LED_PIN 21
    #define BUTTON_PIN 0
    #define HAS_RGB_LED 0
#elif CONFIG_DEVICE_ESP32_C3_2424S012
    #define DEVICE_NAME "ESP32C3-2424S012-Test"
    #define DEVICE_TYPE "ESP32-C3-2424S012-LCD"
    #define LED_PIN 8
    #define BUTTON_PIN 9
    #define HAS_RGB_LED 0
#elif CONFIG_DEVICE_WAVESHARE_ESP32_S3_MINI
    #define DEVICE_NAME "Waveshare-S3-Mini-Test"
    #define DEVICE_TYPE "Waveshare-ESP32-S3-Mini"
    #define LED_PIN 2
    #define BUTTON_PIN 0
    #define HAS_RGB_LED 0
#elif CONFIG_DEVICE_ESP32_S3_ZERO
    #define DEVICE_NAME "ESP32S3-Zero-Test"
    #define DEVICE_TYPE "ESP32-S3-Zero"
    #define LED_PIN 21
    #define BUTTON_PIN 0
    #define HAS_RGB_LED 1
    #define RGB_LED_PIN 21
    #define RGB_LED_COUNT 1
#elif CONFIG_DEVICE_ESP32_S3_TFT_FEATHER
    #define DEVICE_NAME "ESP32S3-TFT-Feather-Test"
    #define DEVICE_TYPE "ESP32-S3-TFT-Feather"
    #define LED_PIN 13  // ESP32-S3 Reverse TFT Feather built-in LED
    #define BUTTON_PIN 0  // ESP32-S3 common boot button
    #define HAS_RGB_LED 1
    #define RGB_LED_PIN 33  // ESP32-S3 Reverse TFT Feather NeoPixel
    #define RGB_LED_COUNT 1
    #define HAS_TFT_DISPLAY 1
    #define TFT_WIDTH 135
    #define TFT_HEIGHT 240
#else
    #define DEVICE_NAME "ESP32-Generic-Test"
    #define DEVICE_TYPE "ESP32-Generic"
    #define LED_PIN 2
    #define BUTTON_PIN 0
    #define HAS_RGB_LED 0
#endif

// LED colors for status indication
typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} rgb_color_t;

// Colors adjusted for GRB LED format used by ESP32-S3-Zero WS2812
static const rgb_color_t COLOR_OFF = {0, 0, 0};
static const rgb_color_t COLOR_BLUE = {0, 0, 255};      // ESP-NOW initializing (Blue stays same)
static const rgb_color_t COLOR_GREEN = {255, 0, 0};     // Connected and ready (GRB: R=255 shows as Green)
// static const rgb_color_t COLOR_YELLOW = {255, 255, 0};  // Sending/receiving data (GRB: RG=255 shows as Yellow)
static const rgb_color_t COLOR_RED = {0, 255, 0};       // Error or disconnected (GRB: G=255 shows as Red)
static const rgb_color_t COLOR_PURPLE = {128, 255, 128};  // Discovery mode (GRB: RB=128,G=255 shows as Purple)
// static const rgb_color_t COLOR_CYAN = {255, 0, 255};    // PONG response (GRB: RB=255 shows as Cyan)

// Global variables
#if HAS_RGB_LED
static led_strip_handle_t led_strip = NULL;
#endif

static volatile bool button_pressed = false;
static EventGroupHandle_t espnow_event_group;
static TaskHandle_t network_test_task_handle = NULL;

// Event bits
#define ESPNOW_READY_BIT BIT0
#define AUDIO_STREAMING_BIT BIT1

// Statistics
static uint32_t messages_sent = 0;
static uint32_t messages_received = 0;
static uint32_t latency_samples = 0;
static uint32_t latency_sum_us = 0;
static uint32_t latency_max_us = 0;
static uint32_t latest_latency_us = 0;  // Most recent valid latency measurement

// Function prototypes
static void setup_gpio(void);
static void setup_led(void);
static void set_led_color(const rgb_color_t* color);
static void blink_led(const rgb_color_t* color, int count);
static void button_task(void *pvParameters);
static void network_test_task(void *pvParameters);
static void status_monitor_task(void *pvParameters);
static void audio_test_task(void *pvParameters);
static void message_handler(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len);

/**
 * Initialize GPIO pins
 */
static void setup_gpio(void)
{
    // Configure button pin
    gpio_config_t button_config = {
        .pin_bit_mask = (1ULL << BUTTON_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&button_config);

    ESP_LOGI(TAG, "✅ GPIO configured (Button: %d, LED: %d)", BUTTON_PIN, LED_PIN);
}

/**
 * Initialize LED (RGB or regular)
 */
static void setup_led(void)
{
#if HAS_RGB_LED
    led_strip_config_t strip_config = {
        .strip_gpio_num = RGB_LED_PIN,
        .max_leds = RGB_LED_COUNT,
    };

    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000, // 10MHz
        .flags.with_dma = false,
    };

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &led_strip));
    set_led_color(&COLOR_OFF);
    ESP_LOGI(TAG, "✅ RGB LED initialized (Pin: %d)", RGB_LED_PIN);
#else
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << LED_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&led_config);
    gpio_set_level(LED_PIN, 0);
    ESP_LOGI(TAG, "✅ Regular LED initialized (Pin: %d)", LED_PIN);
#endif
}

/**
 * Set LED color
 */
static void set_led_color(const rgb_color_t* color)
{
#if HAS_RGB_LED
    if (led_strip) {
        ESP_ERROR_CHECK(led_strip_set_pixel(led_strip, 0, color->red, color->green, color->blue));
        ESP_ERROR_CHECK(led_strip_refresh(led_strip));
    }
#else
    // For regular LED, use brightness based on color intensity
    int brightness = (color->red + color->green + color->blue) > 0 ? 1 : 0;
    gpio_set_level(LED_PIN, brightness);
#endif
}

/**
 * Blink LED with specified color and count
 */
static void blink_led(const rgb_color_t* color, int count)
{
    for (int i = 0; i < count; i++) {
        set_led_color(color);
        vTaskDelay(pdMS_TO_TICKS(150));
        set_led_color(&COLOR_OFF);
        if (i < count - 1) {
            vTaskDelay(pdMS_TO_TICKS(150));
        }
    }
}

/**
 * ESP-NOW message handler with detailed logging for ESP32-debugger compatibility
 */
static void message_handler(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len)
{
    int64_t current_time = esp_timer_get_time();
    messages_received++;

    // Calculate latency for all timestamped messages using proper unsigned arithmetic
    uint32_t latency_us = 0;
    bool latency_valid = false;

    uint32_t current_timestamp_us = (uint32_t)current_time;
    uint32_t sent_timestamp_us = header->timestamp_us;

    // Use unsigned subtraction to handle rollover automatically
    uint32_t timestamp_diff_us = current_timestamp_us - sent_timestamp_us;

    if (timestamp_diff_us < 100000000) { // Relaxed sanity check: ignore >100s latencies (handles clock skew)
        latency_us = timestamp_diff_us;
        latency_valid = true;

        latency_samples++;
        latency_sum_us += latency_us;
        if (latency_us > latency_max_us) {
            latency_max_us = latency_us;
        }
    } else {
        // Log why latency measurement failed for debugging
        ESP_LOGD(TAG, "⚠️ Latency >1s rejected: sent=%lu current=%lu diff=%lu",
                 sent_timestamp_us, current_timestamp_us, timestamp_diff_us);
    }

    // Convert device_id to MAC-like format for compatibility
    char device_mac_str[18];
    uint8_t *mac_bytes = (uint8_t*)&header->device_id;
    snprintf(device_mac_str, sizeof(device_mac_str), "%02x:%02x:%02x:%02x:%02x:%02x",
             mac_bytes[0], mac_bytes[1], mac_bytes[2], mac_bytes[3], mac_bytes[4], mac_bytes[5]);

    switch (header->msg_type) {
        case HORNETT_MSG_DISCOVERY:
            if (latency_valid) {
                ESP_LOGI(TAG, "📥 Received DISCOVERY from %s (0x%08X) seq:%u latency:%luus",
                         DEVICE_NAME, header->device_id, header->sequence, latency_us);
            } else {
                ESP_LOGI(TAG, "📥 Received DISCOVERY from %s (0x%08X) seq:%u [no timestamp]",
                         DEVICE_NAME, header->device_id, header->sequence);
            }
            // Temporarily disable LED blinking to avoid RMT interference
            // blink_led(&COLOR_PURPLE, 2);
            break;

        case HORNETT_MSG_HEARTBEAT:
            if (latency_valid) {
                ESP_LOGI(TAG, "📥 Received HEARTBEAT from %s (%s) seq:%u latency:%luus",
                         DEVICE_NAME, device_mac_str, header->sequence, latency_us);
            } else {
                ESP_LOGI(TAG, "📥 Received HEARTBEAT from %s (%s) seq:%u",
                         DEVICE_NAME, device_mac_str, header->sequence);
            }
            // blink_led(&COLOR_GREEN, 1);  // Disabled to avoid RMT interference
            break;

        case HORNETT_MSG_AUDIO_DATA:
            // Check if this is a stress test message (legacy format)
            bool is_stress_test = (payload_len >= 8 && payload_len != sizeof(audio_frame_payload_t));
            uint32_t stress_msg_id = 0;
            uint32_t original_timestamp = 0;

            if (is_stress_test) {
                memcpy(&original_timestamp, &payload[0], 4);
                memcpy(&stress_msg_id, &payload[4], 4);

                // Calculate end-to-end latency for stress test
                uint32_t current_timestamp = (uint32_t)esp_timer_get_time();
                uint32_t e2e_latency_us = current_timestamp - original_timestamp;

                ESP_LOGI(TAG, "📥 STRESS_TEST_RECV msg:%lu from:0x%08X seq:%u size:%zu e2e_latency:%luus",
                         stress_msg_id, header->device_id, header->sequence, payload_len, e2e_latency_us);

                // Track message loss by checking sequence gaps
                static uint32_t last_stress_msg_id = 0;
                if (stress_msg_id > last_stress_msg_id + 1 && last_stress_msg_id > 0) {
                    uint32_t lost_messages = stress_msg_id - last_stress_msg_id - 1;
                    ESP_LOGW(TAG, "⚠️ STRESS_TEST_LOSS: %lu messages lost (gap: %lu -> %lu)",
                             lost_messages, last_stress_msg_id, stress_msg_id);
                }
                last_stress_msg_id = stress_msg_id;

            } else if (payload_len == sizeof(audio_frame_payload_t)) {
                // Real audio frame - process with audio integration
                esp_err_t ret = audio_integration_handle_frame((const audio_frame_payload_t*)payload, payload_len);
                if (ret == ESP_OK) {
                    if (latency_valid) {
                        ESP_LOGI(TAG, "🎧 AUDIO_FRAME from:0x%08X seq:%u latency:%luus",
                                 header->device_id, header->sequence, latency_us);
                        // Store latest valid latency for periodic metrics
                        latest_latency_us = latency_us;
                        // Output structured JSON for parsing
                        metrics_json_output_audio_frame(header->device_id, header->sequence, latency_us);
                    } else {
                        ESP_LOGI(TAG, "🎧 AUDIO_FRAME from:0x%08X seq:%u latency:INVALID",
                                 header->device_id, header->sequence);
                    }
                } else {
                    ESP_LOGE(TAG, "Failed to handle audio frame: %s", esp_err_to_name(ret));
                }
            } else {
                // Unknown audio data format
                ESP_LOGW(TAG, "📥 Unknown AUDIO_DATA format from:0x%08X seq:%u size:%zu",
                         header->device_id, header->sequence, payload_len);
            }
            // blink_led(&COLOR_YELLOW, 1);  // Disabled to avoid RMT interference
            break;

        case HORNETT_MSG_SYNC:
            ESP_LOGI(TAG, "📥 Received SYNC from %s (%s) seq:%u%s",
                     DEVICE_NAME, device_mac_str, header->sequence,
                     latency_valid ? "" : "");
            if (latency_valid) {
                ESP_LOGI(TAG, "🕐 Time sync from 0x%08X seq:%u latency:%luus",
                         header->device_id, header->sequence, latency_us);
            }
            break;

        case HORNETT_MSG_CONTROL:
            ESP_LOGI(TAG, "📥 Received CONTROL from %s (%s) seq:%u%s",
                     DEVICE_NAME, device_mac_str, header->sequence,
                     latency_valid ? "" : "");
            if (latency_valid) {
                ESP_LOGI(TAG, "🎮 Control message from 0x%08X seq:%u latency:%luus",
                         header->device_id, header->sequence, latency_us);
            }
            break;

        case HORNETT_MSG_PING:
            if (latency_valid) {
                ESP_LOGI(TAG, "📥 Received PING from %s (%s) seq:%u latency:%luus",
                         DEVICE_NAME, device_mac_str, header->sequence, latency_us);
            } else {
                ESP_LOGI(TAG, "📥 Received PING from %s (%s) seq:%u [no timestamp]",
                         DEVICE_NAME, device_mac_str, header->sequence);
            }
            // Send PONG response with small random delay to avoid collision
            vTaskDelay(pdMS_TO_TICKS(esp_random() % 10)); // 0-10ms random delay
            hornett_espnow_send_pong(header->device_id, header->sequence);
            // blink_led(&COLOR_BLUE, 1);  // Disabled to avoid RMT interference
            break;

        case HORNETT_MSG_PONG:
            if (latency_valid) {
                ESP_LOGI(TAG, "📥 Received PONG from %s (%s) seq:%u latency:%luus",
                         DEVICE_NAME, device_mac_str, header->sequence, latency_us);
            } else {
                ESP_LOGI(TAG, "📥 Received PONG from %s (%s) seq:%u [no timestamp]",
                         DEVICE_NAME, device_mac_str, header->sequence);
            }
            // blink_led(&COLOR_CYAN, 1);  // Disabled to avoid RMT interference
            break;

        default:
            ESP_LOGW(TAG, "❓ Unknown message type %d from 0x%08X seq:%u",
                     header->msg_type, header->device_id, header->sequence);
            break;
    }
}

/**
 * Button monitoring task
 */
static void button_task(void *pvParameters)
{
    bool last_button_state = true; // Pulled up = true
    bool button_state;

    ESP_LOGI(TAG, "🔘 Button monitor task started");

    while (1) {
        button_state = gpio_get_level(BUTTON_PIN);

        // Detect button press (falling edge)
        if (last_button_state && !button_state) {
            ESP_LOGI(TAG, "🔘 Button pressed!");
            button_pressed = true;

            // Trigger discovery broadcast
            hornett_espnow_send_discovery();
            blink_led(&COLOR_PURPLE, 3);
        }

        last_button_state = button_state;
        vTaskDelay(pdMS_TO_TICKS(50)); // 50ms button debounce
    }
}

/**
 * Network test task - sends periodic messages for testing
 */
static void network_test_task(void *pvParameters)
{
    TickType_t last_heartbeat_time = 0;
    TickType_t last_discovery_time = 0;
    TickType_t last_stats_time = 0;

    ESP_LOGI(TAG, "🧪 Network test task started for %s", DEVICE_NAME);

    while (1) {
        // Wait for ESP-NOW to be ready
        xEventGroupWaitBits(espnow_event_group, ESPNOW_READY_BIT, false, false, portMAX_DELAY);

        TickType_t current_time = xTaskGetTickCount();

        // Send heartbeat every 30 seconds (very reduced frequency for testing)
        if (current_time - last_heartbeat_time > pdMS_TO_TICKS(30000)) {
            hornett_espnow_send_heartbeat();
            messages_sent++;
            last_heartbeat_time = current_time;

            // Quick blink on heartbeat
            // blink_led(&COLOR_GREEN, 1);  // Disabled to avoid RMT interference
        }

        // Send PING messages every 60 seconds with random offset to avoid broadcast storm
        static TickType_t last_ping_time = 0;
        static uint32_t ping_interval = 0;

        // Initialize random ping interval once (60-90 seconds range)
        if (ping_interval == 0) {
            ping_interval = 60000 + (esp_random() % 30000); // 60-90 second range
        }

        if (current_time - last_ping_time > pdMS_TO_TICKS(ping_interval)) {
            hornett_espnow_send_ping();
            messages_sent++;
            last_ping_time = current_time;
            // Randomize next interval to avoid synchronization
            ping_interval = 60000 + (esp_random() % 30000);
        }

        // Send discovery every 120-180 seconds with random offset to avoid broadcast storm
        static uint32_t discovery_interval = 0;
        if (discovery_interval == 0) {
            discovery_interval = 120000 + (esp_random() % 60000); // 2-3 minute range
        }

        if (current_time - last_discovery_time > pdMS_TO_TICKS(discovery_interval)) {
            hornett_espnow_send_discovery();
            messages_sent++;
            last_discovery_time = current_time;
            // Randomize next interval
            discovery_interval = 120000 + (esp_random() % 60000);
        }

        // Print statistics every 10 seconds during stress test
        if (current_time - last_stats_time > pdMS_TO_TICKS(10000)) {
            uint32_t avg_latency_us = (latency_samples > 0) ? (latency_sum_us / latency_samples) : 0;
            uint32_t elapsed_seconds = (current_time - last_stats_time) / pdMS_TO_TICKS(1000);
            uint32_t messages_per_second = (elapsed_seconds > 0) ? (messages_sent / elapsed_seconds) : 0;

            ESP_LOGI(TAG, "📊 STRESS_STATS: Sent: %lu, Received: %lu", messages_sent, messages_received);
            ESP_LOGI(TAG, "📊 THROUGHPUT: %lu msg/sec, %lu bytes/sec",
                     messages_per_second, messages_per_second * 240);
            ESP_LOGI(TAG, "⏱️ Latency: Avg: %lu µs, Max: %lu µs, Samples: %lu",
                     avg_latency_us, latency_max_us, latency_samples);

            if (avg_latency_us > 0) {
                ESP_LOGI(TAG, "⚡ Performance: %.1f ms average (target: <20 ms)",
                         avg_latency_us / 1000.0);
            }

            // Calculate packet loss rate
            if (messages_received > 0 && messages_sent > 0) {
                float packet_loss_rate = ((float)(messages_sent - messages_received) / messages_sent) * 100.0f;
                ESP_LOGI(TAG, "📉 Packet Loss: %.2f%% (%lu/%lu)",
                         packet_loss_rate, messages_sent - messages_received, messages_sent);
            }

            // Memory utilization
            size_t free_heap = esp_get_free_heap_size();
            ESP_LOGI(TAG, "🧠 Memory: %zu bytes free", free_heap);

            last_stats_time = current_time;
        }

        // STRESS TEST MODE: Maximum throughput testing
        static bool stress_test_mode = false; // Disabled for audio streaming testing

        if (stress_test_mode) {
            // High-frequency data transmission for stress testing
            static TickType_t last_stress_time = 0;
            static uint32_t stress_message_count = 0;

            // Send messages every 5ms (200 Hz) to test maximum throughput
            if (current_time - last_stress_time > pdMS_TO_TICKS(5)) {
                uint8_t stress_payload[240]; // Maximum ESP-NOW payload

                // Create identifiable test pattern
                uint32_t timestamp = (uint32_t)esp_timer_get_time();
                memcpy(&stress_payload[0], &timestamp, 4);
                memcpy(&stress_payload[4], &stress_message_count, 4);

                // Fill remaining payload with test pattern
                for (int i = 8; i < sizeof(stress_payload); i++) {
                    stress_payload[i] = (uint8_t)(i ^ stress_message_count ^ timestamp);
                }

                esp_err_t ret = hornett_espnow_send_audio_data(stress_payload, sizeof(stress_payload));
                if (ret == ESP_OK) {
                    messages_sent++;
                    ESP_LOGI(TAG, "📤 STRESS_TEST msg:%lu size:%zu latency_test_marker",
                             stress_message_count, sizeof(stress_payload));
                } else {
                    ESP_LOGW(TAG, "❌ STRESS_TEST FAILED msg:%lu error:%s",
                             stress_message_count, esp_err_to_name(ret));
                }

                stress_message_count++;
                last_stress_time = current_time;
            }
        } else {
            // Normal audio data simulation for CLIENT mode (CLIENTs stream TO HOST)
            if (hornett_device_role == HORNETT_DEVICE_CLIENT) {
                // CLIENTs continuously stream audio to HOST every 20ms (50 Hz - real-time speech)
                static TickType_t last_audio_time = 0;
                if (current_time - last_audio_time > pdMS_TO_TICKS(20)) {
                    uint8_t dummy_audio[160]; // 160 bytes = 20ms at 8 kHz mono

                    // Fill with dummy audio pattern unique to each device
                    // Use a simple pattern based on device role and time
                    uint8_t device_pattern = (uint8_t)((uintptr_t)&dummy_audio & 0xFF); // Simple device identifier
                    for (int i = 0; i < sizeof(dummy_audio); i++) {
                        dummy_audio[i] = (uint8_t)(i + (current_time & 0xFF) + device_pattern);
                    }

                    esp_err_t ret = hornett_espnow_send_audio_data(dummy_audio, sizeof(dummy_audio));
                    if (ret == ESP_OK) {
                        messages_sent++;
                    }
                    last_audio_time = current_time;
                }
            }
        }

        // HOST mode: Only receives and processes audio (no transmission in this test)

        vTaskDelay(pdMS_TO_TICKS(100)); // 100ms task loop
    }
}

/**
 * Status monitoring task - monitors system health
 */
static void status_monitor_task(void *pvParameters)
{
    ESP_LOGI(TAG, "📈 Status monitor task started");

    while (1) {
        // Check ESP-NOW status
        if (xEventGroupGetBits(espnow_event_group) & ESPNOW_READY_BIT) {
            set_led_color(&COLOR_GREEN);
        } else {
            set_led_color(&COLOR_RED);
        }

        // Monitor memory and system health
        size_t free_heap = esp_get_free_heap_size();
        if (free_heap < 10000) { // Less than 10KB free
            ESP_LOGW(TAG, "⚠️ Low memory: %zu bytes free", free_heap);
            blink_led(&COLOR_RED, 2);
        }

        // Monitor system health (JSON_METRICS are output by audio_test_task every ~1 second)

        vTaskDelay(pdMS_TO_TICKS(10000)); // Check every 10 seconds
    }
}

/**
 * Audio test task - generates test tones and streams them over ESP-NOW
 */
static void audio_test_task(void *pvParameters)
{
    ESP_LOGI(TAG, "🎵 Audio test task started");

    // Wait for ESP-NOW and audio systems to be ready
    xEventGroupWaitBits(espnow_event_group,
                       ESPNOW_READY_BIT | AUDIO_STREAMING_BIT,
                       pdFALSE, pdTRUE, portMAX_DELAY);

    ESP_LOGI(TAG, "🎵 Starting audio streaming test");

    int16_t pcm_buffer[AUDIO_FRAME_SIZE_8K];
    uint32_t frame_counter = 0;
    float frequency = 440.0f; // A4 note (440 Hz)

    while (1) {
        // Wait for audio streaming to be enabled
        if (!(xEventGroupGetBits(espnow_event_group) & AUDIO_STREAMING_BIT)) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        // Generate test tone (20ms frame at 8kHz = 160 samples)
        esp_err_t ret = audio_generate_test_tone(pcm_buffer, frequency, 0.3f);
        if (ret == ESP_OK) {
            // Send audio frame over ESP-NOW
            ret = audio_integration_send_frame(pcm_buffer);
            if (ret == ESP_OK) {
                frame_counter++;

                // Log periodically to avoid spam
                if (frame_counter % 50 == 0) { // Every ~1 second (50 * 20ms)
                    ESP_LOGI(TAG, "🎵 Audio frames sent: %lu (%.1f Hz tone)",
                             frame_counter, frequency);

                    // Get and log audio statistics
                    audio_stream_config_t stats;
                    if (audio_integration_get_stats(&stats) == ESP_OK) {
                        ESP_LOGI(TAG, "📊 Audio Stats: Sent: %lu, Received: %lu, Role: %s",
                                 stats.frames_sent, stats.frames_received,
                                 hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT");

                        // Output structured JSON metrics for parsing
                        uint32_t heap_free = esp_get_free_heap_size();

                        // Get device MAC address for device ID
                        uint8_t mac_addr[6];
                        esp_wifi_get_mac(ESP_IF_WIFI_STA, mac_addr);
                        uint32_t device_id = (mac_addr[4] << 8) | mac_addr[5]; // Use last 2 bytes as device ID

                        metrics_json_output_performance(
                            device_id, // Use actual device MAC-based ID
                            stats.frames_sent,
                            stats.frames_received,
                            latest_latency_us, // Use most recent valid latency measurement
                            heap_free,
                            0,  // errors - could track error count
                            hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT"
                        );

                        // Output comprehensive system summary every 5 seconds (250 frames)
                        if (frame_counter % 250 == 0) {
                            // TODO: Get actual peer count and circuit breaker status
                            uint32_t peers_connected = 1; // Placeholder - should count actual connected peers
                            bool circuit_breaker_active = false; // Placeholder - should check circuit breaker state
                            uint32_t uptime_ms = esp_timer_get_time() / 1000;

                            metrics_json_output_system_summary(
                                device_id,
                                hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT",
                                stats.frames_sent,
                                stats.frames_received,
                                heap_free,
                                0, // errors
                                peers_connected,
                                circuit_breaker_active,
                                uptime_ms
                            );
                        }
                    }
                }

                // Change frequency occasionally for testing
                if (frame_counter % 250 == 0) { // Every ~5 seconds
                    frequency = (frequency == 440.0f) ? 880.0f : 440.0f; // Toggle between A4 and A5
                    ESP_LOGI(TAG, "🎵 Changing test tone to %.1f Hz", frequency);
                }
            } else {
                ESP_LOGE(TAG, "Failed to send audio frame: %s", esp_err_to_name(ret));
            }
        } else {
            ESP_LOGE(TAG, "Failed to generate test tone: %s", esp_err_to_name(ret));
        }

        // 50Hz audio rate (20ms between frames) - sustainable rate based on stress test
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

/**
 * Main application entry point
 */
void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Starting Hornettcom ESP-NOW Application");
    ESP_LOGI(TAG, "📱 Device: %s (%s)", DEVICE_NAME, DEVICE_TYPE);

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create event group
    espnow_event_group = xEventGroupCreate();
    if (!espnow_event_group) {
        ESP_LOGE(TAG, "Failed to create event group");
        return;
    }

    // Initialize hardware
    setup_gpio();
    setup_led();

    // Show initialization status
    blink_led(&COLOR_BLUE, 3);
    ESP_LOGI(TAG, "🔧 Hardware initialized");

    // Initialize ESP-NOW
    ret = hornett_espnow_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ ESP-NOW initialization failed: %s", esp_err_to_name(ret));
        blink_led(&COLOR_RED, 5);
        return;
    }

    // Set message handler
    hornett_espnow_set_message_handler(message_handler);

    // Iteration 2: Start circuit breaker recovery task for enhanced error handling
    ret = hornett_espnow_start_recovery_task();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️ Circuit breaker recovery task failed to start: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "✅ Circuit breaker recovery system initialized");
    }

    // Initialize audio integration system
    esp_err_t audio_ret = audio_integration_init(AUDIO_CODEC_G711_PCMU);
    if (audio_ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ Audio integration initialized (G.711 μ-law)");
        audio_integration_start();
        xEventGroupSetBits(espnow_event_group, AUDIO_STREAMING_BIT);
    } else {
        ESP_LOGE(TAG, "❌ Failed to initialize audio integration: %s", esp_err_to_name(audio_ret));
    }

    // Signal that ESP-NOW is ready
    xEventGroupSetBits(espnow_event_group, ESPNOW_READY_BIT);

    ESP_LOGI(TAG, "✅ ESP-NOW initialized successfully");
    blink_led(&COLOR_GREEN, 5);

    // Create application tasks with high priorities for low latency
    xTaskCreate(button_task, "button_task", 2048, NULL, 10, NULL);
    xTaskCreate(network_test_task, "network_test", 4096, NULL, 20, &network_test_task_handle);
    xTaskCreate(status_monitor_task, "status_monitor", 2048, NULL, 5, NULL);
    xTaskCreate(audio_test_task, "audio_test", 4096, NULL, 15, NULL);

    ESP_LOGI(TAG, "💡 Visual feedback:");
    ESP_LOGI(TAG, "   - Blue: ESP-NOW initializing");
    ESP_LOGI(TAG, "   - Green: Connected and ready");
    ESP_LOGI(TAG, "   - Yellow: Sending/receiving data");
    ESP_LOGI(TAG, "   - Purple: Discovery mode");
    ESP_LOGI(TAG, "   - Red: Error or disconnected");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🔘 Press boot button to trigger discovery broadcast");

    // Send initial discovery
    vTaskDelay(pdMS_TO_TICKS(1000));
    hornett_espnow_send_discovery();

    ESP_LOGI(TAG, "✅ Hornettcom ESP-NOW application started successfully");
    ESP_LOGI(TAG, "🎯 Target latency: <20ms (vs 226ms with ESP-MESH)");
}