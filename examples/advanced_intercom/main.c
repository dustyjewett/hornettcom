/**
 * @file main.c
 * @brief Advanced Hornettcom example with ESP32-S3 Reverse TFT Feather + TLV320DAC3100
 * 
 * Demonstrates full-featured intercom with visual status display, professional audio,
 * mesh networking, and battery management.
 */

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "../../src/main/hornett_main.h"
#include "../../src/hardware/tlv320dac3100.h"
#include "../../src/hardware/tft_display.h"
#include "../../src/network/mesh_discovery.h"

static const char *TAG = "HORNETT_ADVANCED";

#define DEVICE_NAME "Hornett-Advanced"
#define MAIN_TASK_STACK_SIZE 8192
#define AUDIO_TASK_STACK_SIZE 4096
#define DISPLAY_TASK_STACK_SIZE 4096

// GPIO pin definitions for ESP32-S3 Reverse TFT Feather
#define TFT_CS_PIN    7   // TFT chip select
#define TFT_DC_PIN    39  // TFT data/command
#define TFT_RST_PIN   40  // TFT reset
#define TFT_BL_PIN    45  // TFT backlight

#define I2S_BCK_PIN   17  // I2S bit clock
#define I2S_WS_PIN    18  // I2S word select
#define I2S_DO_PIN    8   // I2S data out to DAC
#define I2S_DI_PIN    9   // I2S data in from ADC

#define I2C_SDA_PIN   41  // I2C data
#define I2C_SCL_PIN   42  // I2C clock

static EventGroupHandle_t system_event_group;
static const int SYSTEM_READY_BIT = BIT0;
static const int MESH_CONNECTED_BIT = BIT1;
static const int AUDIO_READY_BIT = BIT2;

static void system_event_handler(void *arg, esp_event_base_t event_base,
                                int32_t event_id, void *event_data)
{
    hornett_app_state_t* app_state = hornett_get_app_state();
    
    switch (event_id) {
    case MESH_EVENT_STARTED:
        ESP_LOGI(TAG, "Mesh network started");
        tft_display_splash("Hornettcom v" HORNETT_VERSION);
        break;
        
    case MESH_EVENT_PARENT_CONNECTED:
        ESP_LOGI(TAG, "Mesh connected - ready for calls");
        xEventGroupSetBits(system_event_group, MESH_CONNECTED_BIT);
        app_state->mesh.connected = true;
        break;
        
    case MESH_EVENT_PARENT_DISCONNECTED:
        ESP_LOGI(TAG, "Mesh disconnected");
        xEventGroupClearBits(system_event_group, MESH_CONNECTED_BIT);
        app_state->mesh.connected = false;
        break;
        
    case MESH_EVENT_CHILD_CONNECTED:
        app_state->mesh.device_count++;
        ESP_LOGI(TAG, "Device joined mesh (total: %d)", app_state->mesh.device_count);
        break;
        
    case MESH_EVENT_CHILD_DISCONNECTED:
        if (app_state->mesh.device_count > 0) {
            app_state->mesh.device_count--;
        }
        ESP_LOGI(TAG, "Device left mesh (total: %d)", app_state->mesh.device_count);
        break;
    }
}

static void audio_monitoring_task(void *pvParameters)
{
    hornett_app_state_t* app_state = hornett_get_app_state();
    tlv320_status_t tlv_status;
    
    // Wait for audio system to be ready
    xEventGroupWaitBits(system_event_group, AUDIO_READY_BIT, 
                       false, false, portMAX_DELAY);
    
    ESP_LOGI(TAG, "Audio monitoring task started");
    
    while (1) {
        // Get current audio status from TLV320DAC3100
        if (tlv320_get_status(&tlv_status) == ESP_OK) {
            // Update application state
            app_state->audio.mic_level = tlv_status.mic_level;
            app_state->audio.output_level = tlv_status.output_level;
            app_state->audio.volume = tlv_status.current_volume;
            app_state->audio.headphones_connected = tlv_status.headphones_connected;
            
            // Update display if on audio screen
            if (app_state->current_screen == HORNETT_SCREEN_AUDIO) {
                tft_display_audio_levels(app_state->audio.mic_level, 
                                       app_state->audio.output_level,
                                       app_state->audio.volume);
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(50)); // 20 Hz update rate for smooth VU meters
    }
}

static void display_update_task(void *pvParameters)
{
    hornett_app_state_t* app_state = hornett_get_app_state();
    TickType_t last_wake_time = xTaskGetTickCount();
    
    // Wait for system to be ready
    xEventGroupWaitBits(system_event_group, SYSTEM_READY_BIT, 
                       false, false, portMAX_DELAY);
    
    ESP_LOGI(TAG, "Display update task started");
    
    while (1) {
        // Update battery status
        uint8_t battery_percent;
        bool charging;
        float voltage;
        
        if (hornett_get_battery_status(&battery_percent, &charging, &voltage) == ESP_OK) {
            app_state->device.battery_percent = battery_percent;
            app_state->device.charging = charging;
            app_state->device.battery_voltage = voltage;
            
            // Update battery indicator on display
            tft_update_battery_indicator(battery_percent, charging);
        }
        
        // Update main screen with current status
        if (app_state->current_screen == HORNETT_SCREEN_MAIN) {
            tft_update_main_screen(&app_state->audio, &app_state->mesh, &app_state->device);
        }
        
        // Handle call duration updates
        if (app_state->current_state == HORNETT_STATE_CONNECTED) {
            uint32_t current_time = esp_timer_get_time() / 1000000; // seconds
            app_state->call_duration = current_time - app_state->call_start_time;
            
            // Update call display
            hornett_mesh_device_t remote_device;
            if (hornett_mesh_find_device_by_id(app_state->active_call_device, 
                                              &remote_device) == ESP_OK) {
                uint8_t signal_quality = (remote_device.rssi + 100) / 20; // Convert RSSI to 0-4 scale
                tft_display_active_call(app_state->call_duration, 
                                       remote_device.device_id, 
                                       signal_quality);
            }
        }
        
        // Update uptime
        app_state->device.uptime_seconds = esp_timer_get_time() / 1000000;
        
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(HORNETT_DISPLAY_UPDATE_MS));
    }
}

static void device_discovery_callback(const hornett_mesh_device_t* device)
{
    hornett_app_state_t* app_state = hornett_get_app_state();
    
    ESP_LOGI(TAG, "Device discovered: %s (RSSI: %d)", 
             device->device_id, device->rssi);
    
    // Update mesh statistics
    hornett_update_mesh_stats();
    
    // If on mesh screen, update display
    if (app_state->current_screen == HORNETT_SCREEN_MESH) {
        hornett_mesh_device_t devices[8];
        size_t count = 8;
        if (hornett_mesh_get_discovered_devices(devices, &count) == ESP_OK) {
            tft_display_mesh_network(devices, count);
        }
    }
}

static esp_err_t initialize_hardware(void)
{
    ESP_LOGI(TAG, "Initializing TFT display...");
    
    // Initialize TFT display
    if (tft_display_init() != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize TFT display");
        return ESP_FAIL;
    }
    
    // Show splash screen
    tft_display_splash("Starting Hornettcom...");
    
    ESP_LOGI(TAG, "Initializing TLV320DAC3100...");
    
    // Configure I2S for TLV320DAC3100
    i2s_std_config_t i2s_config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(48000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCK_PIN,
            .ws = I2S_WS_PIN,
            .dout = I2S_DO_PIN,
            .din = I2S_DI_PIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    
    // Configure I2C for TLV320DAC3100 control
    i2c_config_t i2c_config = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 400000,
    };
    
    // Initialize TLV320DAC3100
    if (tlv320_init(&i2s_config, &i2c_config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize TLV320DAC3100");
        tft_display_error(ESP_FAIL, "Audio Init Failed");
        return ESP_FAIL;
    }
    
    // Configure audio settings
    tlv320_config_t audio_config = {
        .headphone_volume = 40,     // Moderate volume
        .line_out_volume = 45,      // Slightly higher for speakers
        .mic_gain = 20,             // +20dB microphone gain
        .agc_enabled = true,        // Enable automatic gain control
        .noise_gate_enabled = true, // Enable noise gate
        .input_source = TLV320_INPUT_MIC_BUILTIN,
        .output_target = TLV320_OUTPUT_BOTH
    };
    
    if (tlv320_configure(&audio_config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure TLV320DAC3100");
        return ESP_FAIL;
    }
    
    xEventGroupSetBits(system_event_group, AUDIO_READY_BIT);
    ESP_LOGI(TAG, "Hardware initialization complete");
    
    return ESP_OK;
}

void app_main(void)
{
    ESP_LOGI(TAG, "Hornettcom Advanced Intercom Example");
    ESP_LOGI(TAG, "Hardware: ESP32-S3 Reverse TFT Feather + TLV320DAC3100");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Create event groups
    system_event_group = xEventGroupCreate();
    
    // Initialize event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID, 
                                              &system_event_handler, NULL));
    
    // Initialize hardware
    if (initialize_hardware() != ESP_OK) {
        ESP_LOGE(TAG, "Hardware initialization failed - stopping");
        return;
    }
    
    // Initialize Hornettcom application
    ESP_LOGI(TAG, "Initializing Hornettcom application...");
    if (hornett_app_init(DEVICE_NAME) != ESP_OK) {
        ESP_LOGE(TAG, "Application initialization failed");
        tft_display_error(ESP_FAIL, "App Init Failed");
        return;
    }
    
    // Initialize mesh discovery with callback
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(device_discovery_callback));
    
    // Set initial display screen
    tft_set_screen(HORNETT_SCREEN_MAIN);
    
    // Create application tasks
    xTaskCreate(audio_monitoring_task, "audio_monitor", AUDIO_TASK_STACK_SIZE, 
                NULL, 6, NULL);
    xTaskCreate(display_update_task, "display_update", DISPLAY_TASK_STACK_SIZE, 
                NULL, 4, NULL);
    
    // Start main application task
    ESP_ERROR_CHECK(hornett_start_main_task());
    
    // Signal system ready
    xEventGroupSetBits(system_event_group, SYSTEM_READY_BIT);
    
    ESP_LOGI(TAG, "Advanced Hornettcom intercom started successfully");
    ESP_LOGI(TAG, "Features: Professional Audio + Visual Display + Mesh Networking");
}