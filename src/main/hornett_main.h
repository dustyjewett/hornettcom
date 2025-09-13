/**
 * @file hornett_main.h
 * @brief Main application architecture for ESP32-S3 Reverse TFT Feather + TLV320DAC3100
 * 
 * Integrates mesh networking, professional audio, and visual status display
 * for complete Hornettcom intercom experience.
 */

#ifndef HORNETTCOM_MAIN_H
#define HORNETTCOM_MAIN_H

#include "esp_err.h"
#include "../hardware/tlv320dac3100.h"
#include "../hardware/tft_display.h"
#include "../network/mesh_discovery.h"

#define HORNETT_VERSION "1.0.0-alpha"
#define HORNETT_DEVICE_NAME_MAX 32
#define HORNETT_CALL_TIMEOUT_MS 30000
#define HORNETT_DISPLAY_UPDATE_MS 250

typedef enum {
    HORNETT_STATE_BOOT = 0,          // System starting up
    HORNETT_STATE_IDLE,              // Ready, no active call
    HORNETT_STATE_CALLING,           // Outgoing call in progress
    HORNETT_STATE_RINGING,           // Incoming call
    HORNETT_STATE_CONNECTED,         // Active call
    HORNETT_STATE_ERROR              // Error state
} hornett_state_t;

typedef struct {
    char device_name[HORNETT_DEVICE_NAME_MAX];
    hornett_state_t current_state;
    
    // Audio status
    hornett_audio_status_t audio;
    
    // Mesh network status  
    hornett_mesh_status_t mesh;
    
    // Device status
    hornett_device_status_t device;
    
    // Current call information
    char active_call_device[HORNETT_DEVICE_NAME_MAX];
    uint32_t call_start_time;
    uint32_t call_duration;
    
    // Display state
    hornett_screen_t current_screen;
    uint32_t last_display_update;
    
} hornett_app_state_t;

/**
 * Initialize Hornettcom application with all subsystems
 * 
 * @param device_name Name for this device on mesh network
 * @return ESP_OK on success
 */
esp_err_t hornett_app_init(const char* device_name);

/**
 * Get current application state
 * 
 * @return Pointer to current application state
 */
hornett_app_state_t* hornett_get_app_state(void);

/**
 * Update application state and refresh display
 * Called regularly from main task loop
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_app_update(void);

/**
 * Initiate call to target device
 * 
 * @param target_device_id Device ID to call
 * @return ESP_OK on success, ESP_ERR_INVALID_STATE if busy
 */
esp_err_t hornett_initiate_call(const char* target_device_id);

/**
 * Answer incoming call
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_answer_call(void);

/**
 * Terminate current call
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_terminate_call(void);

/**
 * Handle incoming call notification
 * Called by mesh network layer
 * 
 * @param caller_device_id Device ID of caller
 * @return ESP_OK on success
 */
esp_err_t hornett_handle_incoming_call(const char* caller_device_id);

/**
 * Handle call accepted notification
 * Called by mesh network layer
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_handle_call_accepted(void);

/**
 * Handle call terminated notification
 * Called by mesh network layer
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_handle_call_terminated(void);

/**
 * Adjust audio volume (hardware control)
 * 
 * @param volume_change Volume adjustment (+/- value)
 * @return ESP_OK on success
 */
esp_err_t hornett_adjust_volume(int8_t volume_change);

/**
 * Toggle audio mute state
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_toggle_mute(void);

/**
 * Switch to next display screen
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_next_screen(void);

/**
 * Enter power saving mode
 * Reduces display brightness and CPU usage
 * 
 * @param enable true to enable power saving
 * @return ESP_OK on success
 */
esp_err_t hornett_power_save_mode(bool enable);

/**
 * Get battery status for display
 * 
 * @param battery_percent Output battery percentage (0-100)
 * @param charging Output charging status
 * @param voltage Output battery voltage
 * @return ESP_OK on success
 */
esp_err_t hornett_get_battery_status(uint8_t* battery_percent, bool* charging, 
                                     float* voltage);

/**
 * Update mesh network statistics for display
 * Called periodically by mesh network layer
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_update_mesh_stats(void);

/**
 * Handle display button press (if available)
 * Used for UI navigation
 * 
 * @param button_id Button identifier
 * @return ESP_OK on success
 */
esp_err_t hornett_handle_button_press(uint8_t button_id);

/**
 * Start main application task loop
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_start_main_task(void);

/**
 * Stop main application and cleanup resources
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_shutdown(void);

#endif // HORNETTCOM_MAIN_H