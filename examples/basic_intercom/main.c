/**
 * @file main.c
 * @brief Basic two-device intercom example using ESP-WIFI-MESH
 * 
 * Demonstrates device discovery, pairing, and basic audio communication
 * between two Hornettcom devices using established ESP-IDF libraries.
 */

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

// Hornettcom modules
#include "../../src/network/sip_signaling.h"
#include "../../src/network/rtp_protocol.h"
#include "../../src/audio/codecs.h"

static const char *TAG = "HORNETT_BASIC";

#define MESH_ID_SIZE 6
#define MESH_CHANNEL 6
#define MESH_MAX_LAYER 6
#define MESH_AP_CONNECTIONS 6

// Device configuration
static uint8_t mesh_id[MESH_ID_SIZE] = { 0x77, 0x77, 0x77, 0x77, 0x77, 0x77 };
static mesh_cfg_t mesh_cfg = {
    .channel = MESH_CHANNEL,
    .mesh_id = mesh_id,
    .mesh_ap = {
        .max_connection = MESH_AP_CONNECTIONS,
        .ssid_len = 0,
        .ssid = "",
        .password = "",
    },
    .mesh_sta = {
        .ssid = "",
        .password = "",
    },
    .crypto_funcs = &g_wifi_default_mesh_crypto_funcs,
};

static EventGroupHandle_t mesh_event_group;
static const int MESH_CONNECTED_BIT = BIT0;
static const int DEVICE_DISCOVERED_BIT = BIT1;

static void mesh_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    mesh_addr_t id = {0,};
    static uint16_t last_layer = 0;

    switch (event_id) {
    case MESH_EVENT_STARTED:
        esp_mesh_get_id(&id);
        ESP_LOGI(TAG, "Mesh started, ID: " MACSTR "", MAC2STR(id.addr));
        break;

    case MESH_EVENT_STOPPED:
        ESP_LOGI(TAG, "Mesh stopped");
        xEventGroupClearBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;

    case MESH_EVENT_CHILD_CONNECTED:
        ESP_LOGI(TAG, "Child connected");
        break;

    case MESH_EVENT_CHILD_DISCONNECTED:
        ESP_LOGI(TAG, "Child disconnected");
        break;

    case MESH_EVENT_ROUTING_TABLE_ADD: {
        mesh_event_routing_table_change_t *routing_table = 
            (mesh_event_routing_table_change_t *)event_data;
        ESP_LOGI(TAG, "Device discovered: " MACSTR ", layer: %d", 
                MAC2STR(routing_table->rt_size_new), routing_table->rt_size_new);
        xEventGroupSetBits(mesh_event_group, DEVICE_DISCOVERED_BIT);
        break;
    }

    case MESH_EVENT_ROOT_ADDRESS:
        ESP_LOGI(TAG, "Root address updated");
        xEventGroupSetBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;

    case MESH_EVENT_PARENT_CONNECTED: {
        mesh_event_connected_t *connected = (mesh_event_connected_t *)event_data;
        esp_mesh_get_id(&id);
        last_layer = connected->self_layer;
        ESP_LOGI(TAG, "Parent connected, layer: %d, parent: " MACSTR "",
                 last_layer, MAC2STR(connected->connected.bssid));
        xEventGroupSetBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;
    }

    case MESH_EVENT_PARENT_DISCONNECTED: {
        mesh_event_disconnected_t *disconnected = 
            (mesh_event_disconnected_t *)event_data;
        ESP_LOGI(TAG, "Parent disconnected, reason: %d", disconnected->reason);
        xEventGroupClearBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;
    }

    default:
        break;
    }
}

static esp_err_t mesh_init(void)
{
    ESP_ERROR_CHECK(esp_mesh_init());
    ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID, 
                                              &mesh_event_handler, NULL));
    
    // Configure mesh network
    ESP_ERROR_CHECK(esp_mesh_set_config(&mesh_cfg));
    ESP_ERROR_CHECK(esp_mesh_set_max_layer(MESH_MAX_LAYER));
    ESP_ERROR_CHECK(esp_mesh_set_vote_percentage(1));
    ESP_ERROR_CHECK(esp_mesh_set_ap_assoc_expire(10));
    ESP_ERROR_CHECK(esp_mesh_fix_root(false));
    ESP_ERROR_CHECK(esp_mesh_set_self_organized(true, false));
    
    ESP_ERROR_CHECK(esp_mesh_start());
    ESP_LOGI(TAG, "Mesh network started");
    
    return ESP_OK;
}

static void device_discovery_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Starting device discovery...");
    
    // Initialize SIP signaling for device discovery
    ESP_ERROR_CHECK(hornett_sip_init("Basic-Intercom"));
    ESP_ERROR_CHECK(hornett_sip_start_discovery());
    
    while (1) {
        // Wait for mesh to be connected
        xEventGroupWaitBits(mesh_event_group, MESH_CONNECTED_BIT, 
                           false, false, portMAX_DELAY);
        
        // Perform device discovery
        hornett_device_info_t devices[8];
        size_t device_count = 8;
        
        if (hornett_sip_get_devices(devices, &device_count) == ESP_OK) {
            ESP_LOGI(TAG, "Found %d devices:", device_count);
            for (size_t i = 0; i < device_count; i++) {
                ESP_LOGI(TAG, "  Device: %s (%s), RSSI: %d", 
                        devices[i].device_id, devices[i].display_name,
                        devices[i].signal_strength);
            }
        }
        
        // Maintain sessions and discovery
        hornett_sip_maintain_sessions();
        
        vTaskDelay(pdMS_TO_TICKS(5000)); // Discovery every 5 seconds
    }
}

static void intercom_demo_task(void *pvParameters)
{
    hornett_sip_session_t session = {0};
    
    // Wait for devices to be discovered
    xEventGroupWaitBits(mesh_event_group, 
                       MESH_CONNECTED_BIT | DEVICE_DISCOVERED_BIT,
                       false, false, portMAX_DELAY);
    
    ESP_LOGI(TAG, "Starting intercom demo...");
    
    // Initialize audio codecs and RTP
    ESP_ERROR_CHECK(hornett_codec_init());
    ESP_ERROR_CHECK(hornett_rtp_init());
    
    while (1) {
        // Get available devices
        hornett_device_info_t devices[8];
        size_t device_count = 8;
        
        if (hornett_sip_get_devices(devices, &device_count) == ESP_OK && 
            device_count > 0) {
            
            // Try to initiate call to first discovered device
            ESP_LOGI(TAG, "Initiating call to device: %s", devices[0].device_id);
            
            if (hornett_sip_invite(devices[0].device_id, &session) == ESP_OK) {
                ESP_LOGI(TAG, "Call established, codec: %d", session.negotiated_codec);
                
                // Configure audio codec for the session
                ESP_ERROR_CHECK(hornett_codec_configure(session.negotiated_codec));
                
                // Simulate audio communication for 10 seconds
                for (int i = 0; i < 100; i++) {
                    // In real implementation, this would process actual audio
                    uint8_t dummy_audio[160] = {0}; // 20ms of audio at 8kHz
                    hornett_rtp_send_audio(dummy_audio, sizeof(dummy_audio), 
                                          session.negotiated_codec);
                    
                    vTaskDelay(pdMS_TO_TICKS(20)); // 20ms intervals
                }
                
                // Terminate call
                ESP_ERROR_CHECK(hornett_sip_terminate_call(&session));
                ESP_LOGI(TAG, "Call terminated");
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(30000)); // Try again in 30 seconds
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Hornettcom Basic Intercom Example");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Initialize event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    // Initialize WiFi
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    // Create event group
    mesh_event_group = xEventGroupCreate();
    
    // Initialize mesh network
    ESP_ERROR_CHECK(mesh_init());
    
    // Create tasks
    xTaskCreate(device_discovery_task, "device_discovery", 4096, NULL, 5, NULL);
    xTaskCreate(intercom_demo_task, "intercom_demo", 4096, NULL, 4, NULL);
    
    ESP_LOGI(TAG, "Basic intercom example started. Waiting for mesh connection...");
}