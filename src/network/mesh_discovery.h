/**
 * @file mesh_discovery.h
 * @brief ESP-WIFI-MESH device discovery and pairing interface
 * 
 * Provides high-level API for device discovery and mesh network management
 * using established ESP-IDF mesh networking capabilities.
 */

#ifndef HORNETTCOM_MESH_DISCOVERY_H
#define HORNETTCOM_MESH_DISCOVERY_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define HORNETT_MAX_MESH_DEVICES 32
#define HORNETT_DEVICE_ID_LEN 32
#define HORNETT_DEVICE_TIMEOUT_MS 60000  // 60 seconds

typedef struct {
    char device_id[HORNETT_DEVICE_ID_LEN];
    uint8_t mac_address[6];
    int8_t rssi;
    uint8_t layer;                    // Mesh layer depth
    uint64_t last_seen;              // Timestamp in milliseconds
} hornett_mesh_device_t;

/**
 * Callback function for device discovery events
 */
typedef void (*mesh_discovery_cb_t)(const hornett_mesh_device_t* device);

/**
 * Initialize mesh discovery system
 * 
 * @param callback Function to call when new device is discovered
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_discovery_init(mesh_discovery_cb_t callback);

/**
 * Start active device discovery
 * 
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_start_discovery(void);

/**
 * Add a discovered device to the device list
 * Called internally by mesh event handlers
 * 
 * @param mac_addr MAC address of discovered device
 * @param rssi Signal strength
 * @param layer Mesh layer of the device
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_add_discovered_device(const uint8_t* mac_addr, 
                                            int8_t rssi, uint8_t layer);

/**
 * Get list of all discovered devices
 * 
 * @param devices Buffer to store device list
 * @param count Input: buffer size, Output: actual device count
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_get_discovered_devices(hornett_mesh_device_t* devices, 
                                             size_t* count);

/**
 * Find a specific device by ID
 * 
 * @param device_id Device identifier to search for
 * @param device Output buffer for device information
 * @return ESP_OK if found, ESP_ERR_NOT_FOUND if not found
 */
esp_err_t hornett_mesh_find_device_by_id(const char* device_id, 
                                         hornett_mesh_device_t* device);

/**
 * Remove devices that haven't been seen recently
 * 
 * @param timeout_ms Timeout in milliseconds for device expiration
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_cleanup_stale_devices(uint32_t timeout_ms);

/**
 * Send data to a specific device via mesh network
 * 
 * @param mac_addr Target device MAC address
 * @param data Data to send
 * @param data_len Length of data
 * @return ESP_OK on success
 */
esp_err_t hornett_mesh_send_to_device(const uint8_t* mac_addr, 
                                     const uint8_t* data, size_t data_len);

/**
 * Get current number of discovered devices
 * 
 * @return Number of devices in discovery list
 */
size_t hornett_mesh_get_device_count(void);

#endif // HORNETTCOM_MESH_DISCOVERY_H