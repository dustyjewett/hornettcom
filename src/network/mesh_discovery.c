/**
 * @file mesh_discovery.c
 * @brief ESP-WIFI-MESH device discovery and pairing implementation
 * 
 * Uses established ESP-IDF mesh networking APIs for automatic device
 * discovery and network formation in Hornettcom intercom system.
 */

#include "mesh_discovery.h"
#include "esp_log.h"
#include "esp_mesh.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "string.h"

static const char *TAG = "HORNETT_MESH";

static mesh_discovery_cb_t discovery_callback = NULL;
static hornett_mesh_device_t discovered_devices[HORNETT_MAX_MESH_DEVICES];
static size_t device_count = 0;
static SemaphoreHandle_t device_list_mutex = NULL;

esp_err_t hornett_mesh_discovery_init(mesh_discovery_cb_t callback)
{
    if (device_list_mutex == NULL) {
        device_list_mutex = xSemaphoreCreateMutex();
        if (device_list_mutex == NULL) {
            return ESP_ERR_NO_MEM;
        }
    }
    
    discovery_callback = callback;
    device_count = 0;
    
    ESP_LOGI(TAG, "Mesh discovery initialized");
    return ESP_OK;
}

esp_err_t hornett_mesh_start_discovery(void)
{
    // ESP-WIFI-MESH handles discovery automatically once started
    // This function can be used to trigger active scanning if needed
    
    mesh_addr_t id;
    if (esp_mesh_get_id(&id) == ESP_OK) {
        ESP_LOGI(TAG, "Starting discovery, local ID: %02x:%02x:%02x:%02x:%02x:%02x", 
                MAC2STR(id.addr));
    }
    
    return ESP_OK;
}

esp_err_t hornett_mesh_add_discovered_device(const uint8_t* mac_addr, 
                                            int8_t rssi, uint8_t layer)
{
    if (mac_addr == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (xSemaphoreTake(device_list_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Check if device already exists
    bool found = false;
    for (size_t i = 0; i < device_count; i++) {
        if (memcmp(discovered_devices[i].mac_address, mac_addr, 6) == 0) {
            // Update existing device
            discovered_devices[i].rssi = rssi;
            discovered_devices[i].layer = layer;
            discovered_devices[i].last_seen = esp_timer_get_time() / 1000;
            found = true;
            break;
        }
    }
    
    if (!found && device_count < HORNETT_MAX_MESH_DEVICES) {
        // Add new device
        memcpy(discovered_devices[device_count].mac_address, mac_addr, 6);
        discovered_devices[device_count].rssi = rssi;
        discovered_devices[device_count].layer = layer;
        discovered_devices[device_count].last_seen = esp_timer_get_time() / 1000;
        
        // Generate device ID from MAC address
        snprintf(discovered_devices[device_count].device_id, 
                sizeof(discovered_devices[device_count].device_id),
                "HORNETT_%02X%02X%02X", mac_addr[3], mac_addr[4], mac_addr[5]);
        
        device_count++;
        
        ESP_LOGI(TAG, "New device discovered: %s (%02x:%02x:%02x:%02x:%02x:%02x), RSSI: %d, Layer: %d",
                discovered_devices[device_count-1].device_id, MAC2STR(mac_addr), rssi, layer);
        
        // Notify callback
        if (discovery_callback) {
            discovery_callback(&discovered_devices[device_count-1]);
        }
    }
    
    xSemaphoreGive(device_list_mutex);
    return ESP_OK;
}

esp_err_t hornett_mesh_get_discovered_devices(hornett_mesh_device_t* devices, 
                                             size_t* count)
{
    if (devices == NULL || count == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (xSemaphoreTake(device_list_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    size_t copy_count = (*count < device_count) ? *count : device_count;
    memcpy(devices, discovered_devices, copy_count * sizeof(hornett_mesh_device_t));
    *count = copy_count;
    
    xSemaphoreGive(device_list_mutex);
    return ESP_OK;
}

esp_err_t hornett_mesh_find_device_by_id(const char* device_id, 
                                         hornett_mesh_device_t* device)
{
    if (device_id == NULL || device == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    if (xSemaphoreTake(device_list_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    esp_err_t result = ESP_ERR_NOT_FOUND;
    for (size_t i = 0; i < device_count; i++) {
        if (strcmp(discovered_devices[i].device_id, device_id) == 0) {
            memcpy(device, &discovered_devices[i], sizeof(hornett_mesh_device_t));
            result = ESP_OK;
            break;
        }
    }
    
    xSemaphoreGive(device_list_mutex);
    return result;
}

esp_err_t hornett_mesh_cleanup_stale_devices(uint32_t timeout_ms)
{
    if (xSemaphoreTake(device_list_mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    uint64_t current_time = esp_timer_get_time() / 1000;
    size_t new_count = 0;
    
    for (size_t i = 0; i < device_count; i++) {
        if (current_time - discovered_devices[i].last_seen < timeout_ms) {
            if (new_count != i) {
                memcpy(&discovered_devices[new_count], &discovered_devices[i], 
                       sizeof(hornett_mesh_device_t));
            }
            new_count++;
        } else {
            ESP_LOGI(TAG, "Removing stale device: %s", discovered_devices[i].device_id);
        }
    }
    
    device_count = new_count;
    
    xSemaphoreGive(device_list_mutex);
    return ESP_OK;
}

esp_err_t hornett_mesh_send_to_device(const uint8_t* mac_addr, 
                                     const uint8_t* data, size_t data_len)
{
    if (mac_addr == NULL || data == NULL || data_len == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    
    mesh_addr_t dest_addr;
    memcpy(dest_addr.addr, mac_addr, 6);
    
    mesh_data_t mesh_data = {
        .data = (uint8_t*)data,
        .size = data_len,
        .proto = MESH_PROTO_BIN,
        .tos = MESH_TOS_P2P,
    };
    
    esp_err_t err = esp_mesh_send(&dest_addr, &mesh_data, MESH_DATA_P2P, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to send data to %02x:%02x:%02x:%02x:%02x:%02x: %s", 
                MAC2STR(mac_addr), esp_err_to_name(err));
        return err;
    }
    
    ESP_LOGD(TAG, "Sent %d bytes to %02x:%02x:%02x:%02x:%02x:%02x", data_len, MAC2STR(mac_addr));
    return ESP_OK;
}

size_t hornett_mesh_get_device_count(void)
{
    if (xSemaphoreTake(device_list_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return 0;
    }
    
    size_t count = device_count;
    xSemaphoreGive(device_list_mutex);
    return count;
}