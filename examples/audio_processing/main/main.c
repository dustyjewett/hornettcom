/**
 * @file main.c
 * @brief Audio Processing Example - Phase 4 Implementation
 *
 * Demonstrates full-duplex audio processing with mesh networking
 * - Multi-codec support (G.711, G.722, Opus)
 * - TLV320DAC3100 professional audio DAC integration
 * - Real-time audio streaming over mesh network
 */

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "audio_processor.h"
#include "codec_manager.h"
#include "tlv320_driver.h"

static const char *TAG = "HORNETT_AUDIO";

// Audio processing configuration
#define AUDIO_TASK_STACK_SIZE   8192
#define AUDIO_TASK_PRIORITY     5
#define NETWORK_TASK_PRIORITY   4

// Event group bits
#define WIFI_CONNECTED_BIT      BIT0
#define MESH_CONNECTED_BIT      BIT1
#define AUDIO_READY_BIT         BIT2

// Global state
static audio_processor_t g_audio_processor;
static EventGroupHandle_t g_event_group;
static bool g_intercom_active = false;

// Task handles
static TaskHandle_t audio_task_handle = NULL;
static TaskHandle_t network_task_handle = NULL;

// Forward declarations
static void audio_processing_task(void* pvParameters);
static void network_management_task(void* pvParameters);
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data);
static esp_err_t init_wifi(void);
static esp_err_t init_audio_system(void);
static void print_system_info(void);

void app_main(void)
{
    ESP_LOGI(TAG, "Starting Hornettcom Audio Processing Example");
    ESP_LOGI(TAG, "Phase 4: Audio Implementation");

    print_system_info();

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create event group
    g_event_group = xEventGroupCreate();
    if (!g_event_group) {
        ESP_LOGE(TAG, "Failed to create event group");
        return;
    }

    // Initialize WiFi
    ret = init_wifi();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "WiFi initialization failed: %s", esp_err_to_name(ret));
        return;
    }

    // Initialize audio system
    ret = init_audio_system();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Audio system initialization failed: %s", esp_err_to_name(ret));
        return;
    }

    // Create audio processing task
    BaseType_t task_ret = xTaskCreate(audio_processing_task,
                                     "audio_task",
                                     AUDIO_TASK_STACK_SIZE,
                                     NULL,
                                     AUDIO_TASK_PRIORITY,
                                     &audio_task_handle);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create audio processing task");
        return;
    }

    // Create network management task
    task_ret = xTaskCreate(network_management_task,
                          "network_task",
                          4096,
                          NULL,
                          NETWORK_TASK_PRIORITY,
                          &network_task_handle);
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create network management task");
        return;
    }

    ESP_LOGI(TAG, "All systems initialized successfully");
    ESP_LOGI(TAG, "Waiting for network connection and audio readiness...");

    // Wait for systems to be ready
    EventBits_t bits = xEventGroupWaitBits(g_event_group,
                                          WIFI_CONNECTED_BIT | AUDIO_READY_BIT,
                                          false, true, portMAX_DELAY);

    if ((bits & (WIFI_CONNECTED_BIT | AUDIO_READY_BIT)) ==
        (WIFI_CONNECTED_BIT | AUDIO_READY_BIT)) {
        ESP_LOGI(TAG, "System ready for audio communication");
        g_intercom_active = true;
    }

    // Main loop
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(5000));

        // Print status every 5 seconds
        ESP_LOGI(TAG, "Status: WiFi=%s Audio=%s Intercom=%s",
                (bits & WIFI_CONNECTED_BIT) ? "Connected" : "Disconnected",
                (bits & AUDIO_READY_BIT) ? "Ready" : "Not Ready",
                g_intercom_active ? "Active" : "Inactive");

        // Check for audio levels if TLV320 is available
        tlv320_audio_levels_t levels;
        if (tlv320_get_audio_levels(&levels) == ESP_OK) {
            ESP_LOGI(TAG, "Audio Levels - Left: %.2f dB, Right: %.2f dB, Mic: %.2f dB %s",
                    levels.left_level / 100.0,
                    levels.right_level / 100.0,
                    levels.mic_level / 100.0,
                    levels.clipping ? "(CLIPPING)" : "");
        }
    }
}

static void audio_processing_task(void* pvParameters)
{
    ESP_LOGI(TAG, "Audio processing task started");

    // Wait for audio system to be ready
    xEventGroupWaitBits(g_event_group, AUDIO_READY_BIT, false, true, portMAX_DELAY);

    audio_frame_t tx_frame;
    audio_frame_t rx_frame;

    ESP_LOGI(TAG, "Starting audio recording and playback");

    esp_err_t ret = audio_processor_start_recording(&g_audio_processor);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start recording: %s", esp_err_to_name(ret));
        goto task_exit;
    }

    ret = audio_processor_start_playback(&g_audio_processor);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start playback: %s", esp_err_to_name(ret));
        goto task_exit;
    }

    uint32_t frame_count = 0;

    while (g_intercom_active) {
        // Read audio frame from microphone
        ret = audio_processor_read_frame(&g_audio_processor, &tx_frame, 100);
        if (ret == ESP_OK) {
            frame_count++;

            // Log every 100 frames (about 2 seconds at 8kHz)
            if (frame_count % 100 == 0) {
                ESP_LOGI(TAG, "Processed %d audio frames - Codec: %s, Size: %d bytes",
                        frame_count,
                        audio_processor_get_codec_name(tx_frame.codec),
                        tx_frame.frame_size);
            }

            // In a real implementation, this frame would be sent over mesh network
            // For now, we'll just echo it back for testing
            ret = audio_processor_write_frame(&g_audio_processor, &tx_frame, 100);
            if (ret != ESP_OK && ret != ESP_ERR_TIMEOUT) {
                ESP_LOGW(TAG, "Failed to write audio frame: %s", esp_err_to_name(ret));
            }
        } else if (ret != ESP_ERR_TIMEOUT) {
            ESP_LOGW(TAG, "Failed to read audio frame: %s", esp_err_to_name(ret));
        }

        // Small delay to prevent watchdog triggers
        vTaskDelay(pdMS_TO_TICKS(1));
    }

task_exit:
    ESP_LOGI(TAG, "Audio processing task exiting");
    vTaskDelete(NULL);
}

static void network_management_task(void* pvParameters)
{
    ESP_LOGI(TAG, "Network management task started");

    // Wait for WiFi connection
    xEventGroupWaitBits(g_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);

    ESP_LOGI(TAG, "WiFi connected - initializing mesh network");

    // TODO: Initialize mesh networking (integrate with mesh_discovery from networking_test)
    // This would include:
    // - Mesh network initialization
    // - Device discovery
    // - Audio streaming protocols
    // - RTP/RTCP implementation

    // For now, simulate mesh connectivity
    vTaskDelay(pdMS_TO_TICKS(2000));
    xEventGroupSetBits(g_event_group, MESH_CONNECTED_BIT);

    ESP_LOGI(TAG, "Mesh network ready");

    // Network monitoring loop
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "Network monitoring - Mesh status: Active");
    }
}

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                esp_wifi_connect();
                ESP_LOGI(TAG, "WiFi station started");
                break;

            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI(TAG, "WiFi connected");
                xEventGroupSetBits(g_event_group, WIFI_CONNECTED_BIT);
                break;

            case WIFI_EVENT_STA_DISCONNECTED:
                ESP_LOGI(TAG, "WiFi disconnected - reconnecting");
                xEventGroupClearBits(g_event_group, WIFI_CONNECTED_BIT);
                esp_wifi_connect();
                break;

            default:
                break;
        }
    }
}

static esp_err_t init_wifi(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                              &wifi_event_handler, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = "HornettcomMesh",
            .password = "hornett123",
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(ESP_IF_WIFI_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi initialization complete");
    return ESP_OK;
}

static esp_err_t init_audio_system(void)
{
    ESP_LOGI(TAG, "Initializing audio system...");

    // Initialize audio processor with G.711 PCMU codec (most compatible)
    esp_err_t ret = audio_processor_init(&g_audio_processor,
                                        CODEC_G711_PCMU,
                                        AUDIO_QUALITY_LOW);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Audio processor initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Audio system initialized successfully");
    ESP_LOGI(TAG, "Supported codecs: %s", audio_processor_get_supported_codecs());

    xEventGroupSetBits(g_event_group, AUDIO_READY_BIT);
    return ESP_OK;
}

static void print_system_info(void)
{
    ESP_LOGI(TAG, "=== Hornettcom Audio Processing System ===");
    ESP_LOGI(TAG, "Phase: 4 - Audio Implementation");
    ESP_LOGI(TAG, "Features:");
    ESP_LOGI(TAG, "  - Multi-codec support (G.711, G.722, Opus)");
    ESP_LOGI(TAG, "  - Full-duplex audio processing");
    ESP_LOGI(TAG, "  - TLV320DAC3100 professional DAC support");
    ESP_LOGI(TAG, "  - Mesh network integration");
    ESP_LOGI(TAG, "  - Real-time audio streaming");
    ESP_LOGI(TAG, "Build: %s %s", __DATE__, __TIME__);
    ESP_LOGI(TAG, "========================================");
}