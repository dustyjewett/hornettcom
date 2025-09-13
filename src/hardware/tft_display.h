/**
 * @file tft_display.h
 * @brief Hardware abstraction layer for ESP32-S3 Reverse TFT Feather display
 * 
 * 135x240 ST7789 TFT display interface for Hornettcom status, mesh visualization,
 * and audio level monitoring.
 */

#ifndef HORNETTCOM_TFT_DISPLAY_H
#define HORNETTCOM_TFT_DISPLAY_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define TFT_WIDTH 135
#define TFT_HEIGHT 240
#define TFT_ROTATION 0

// Color definitions (RGB565)
#define COLOR_BLACK    0x0000
#define COLOR_WHITE    0xFFFF  
#define COLOR_RED      0xF800
#define COLOR_GREEN    0x07E0
#define COLOR_BLUE     0x001F
#define COLOR_YELLOW   0xFFE0
#define COLOR_ORANGE   0xFD20
#define COLOR_PURPLE   0x8010
#define COLOR_GRAY     0x8410
#define COLOR_DARKGRAY 0x4208

typedef enum {
    HORNETT_SCREEN_SPLASH = 0,       // Boot/startup screen
    HORNETT_SCREEN_MAIN,             // Main status screen
    HORNETT_SCREEN_MESH,             // Mesh network visualization  
    HORNETT_SCREEN_AUDIO,            // Audio levels and settings
    HORNETT_SCREEN_SETTINGS,         // Device settings
    HORNETT_SCREEN_ERROR             // Error/diagnostic screen
} hornett_screen_t;

typedef struct {
    int16_t mic_level;               // -32768 to 32767
    int16_t output_level;            // -32768 to 32767
    uint8_t volume;                  // 0-63
    bool muted;                      // Audio muted state
    bool headphones_connected;       // TRRS jack status
} hornett_audio_status_t;

typedef struct {
    uint8_t device_count;            // Number of devices in mesh
    int8_t signal_strength;          // RSSI value
    bool connected;                  // Mesh connection status
    uint32_t messages_sent;          // Message counter
    uint32_t messages_received;      // Message counter
    char active_call[32];            // Current call target or empty
} hornett_mesh_status_t;

typedef struct {
    uint8_t battery_percent;         // 0-100%
    bool charging;                   // Battery charging status
    float battery_voltage;           // Battery voltage
    uint32_t uptime_seconds;         // Device uptime
    bool power_save_mode;            // Power saving enabled
} hornett_device_status_t;

/**
 * Initialize TFT display and graphics system
 * 
 * @return ESP_OK on success
 */
esp_err_t tft_display_init(void);

/**
 * Set current display screen
 * 
 * @param screen Screen to display
 * @return ESP_OK on success
 */
esp_err_t tft_set_screen(hornett_screen_t screen);

/**
 * Get current active screen
 * 
 * @return Current screen
 */
hornett_screen_t tft_get_current_screen(void);

/**
 * Update main status screen with current system state
 * 
 * @param audio_status Audio system status
 * @param mesh_status Mesh network status  
 * @param device_status Device status
 * @return ESP_OK on success
 */
esp_err_t tft_update_main_screen(const hornett_audio_status_t* audio_status,
                                 const hornett_mesh_status_t* mesh_status,
                                 const hornett_device_status_t* device_status);

/**
 * Display mesh network visualization
 * 
 * @param device_list Array of discovered devices
 * @param device_count Number of devices
 * @return ESP_OK on success
 */
esp_err_t tft_display_mesh_network(const void* device_list, size_t device_count);

/**
 * Display audio levels as VU meters
 * 
 * @param mic_level Microphone input level (-32768 to 32767)
 * @param output_level Audio output level (-32768 to 32767)
 * @param volume Current volume setting (0-63)
 * @return ESP_OK on success
 */
esp_err_t tft_display_audio_levels(int16_t mic_level, int16_t output_level, uint8_t volume);

/**
 * Display startup splash screen with Hornettcom logo
 * 
 * @param version_string Version information to display
 * @return ESP_OK on success
 */
esp_err_t tft_display_splash(const char* version_string);

/**
 * Display error message on screen
 * 
 * @param error_code Error code to display
 * @param error_message Error message string
 * @return ESP_OK on success
 */
esp_err_t tft_display_error(esp_err_t error_code, const char* error_message);

/**
 * Display incoming call notification
 * 
 * @param caller_id Device ID of incoming call
 * @param caller_name Display name of caller
 * @return ESP_OK on success
 */
esp_err_t tft_display_incoming_call(const char* caller_id, const char* caller_name);

/**
 * Display active call information
 * 
 * @param call_duration Duration of current call in seconds
 * @param remote_device Connected device name
 * @param audio_quality Signal quality indicator (0-4)
 * @return ESP_OK on success
 */
esp_err_t tft_display_active_call(uint32_t call_duration, const char* remote_device, 
                                  uint8_t audio_quality);

/**
 * Update battery indicator on all screens
 * 
 * @param battery_percent Battery charge percentage (0-100)
 * @param charging true if battery is charging
 * @return ESP_OK on success
 */
esp_err_t tft_update_battery_indicator(uint8_t battery_percent, bool charging);

/**
 * Set display brightness
 * 
 * @param brightness Brightness level (0-255)
 * @return ESP_OK on success
 */
esp_err_t tft_set_brightness(uint8_t brightness);

/**
 * Enable/disable display for power saving
 * 
 * @param enable true to enable display, false to turn off
 * @return ESP_OK on success
 */
esp_err_t tft_display_enable(bool enable);

/**
 * Clear entire display
 * 
 * @param color Background color to fill
 * @return ESP_OK on success
 */
esp_err_t tft_clear_display(uint16_t color);

/**
 * Start display update task for real-time information
 * 
 * @param update_interval_ms Update interval in milliseconds
 * @return ESP_OK on success
 */
esp_err_t tft_start_update_task(uint32_t update_interval_ms);

/**
 * Stop display update task
 * 
 * @return ESP_OK on success
 */
esp_err_t tft_stop_update_task(void);

#endif // HORNETTCOM_TFT_DISPLAY_H