/**
 * @file main.c
 * @brief Multi-device mesh networking communication test
 * 
 * Tests basic communication between multiple Hornettcom devices
 * using ESP-WIFI-MESH with message passing and acknowledgments.
 */

#include "esp_log.h"
#include "esp_wifi.h" 
#include "esp_mesh.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "../../src/network/mesh_discovery.h"

static const char *TAG = "HORNETT_MESH_TEST";

#define MESH_ID_SIZE 6
#define MESH_CHANNEL 6
#define TEST_MESSAGE_INTERVAL_MS 10000
#define MESH_PAYLOAD_SIZE 1456

// Test message types
typedef enum {
    MSG_TYPE_PING = 1,
    MSG_TYPE_PONG = 2,
    MSG_TYPE_AUDIO_DATA = 3,
    MSG_TYPE_STATUS = 4
} hornett_message_type_t;

typedef struct {
    hornett_message_type_t type;
    uint32_t sequence;
    uint32_t timestamp;
    uint16_t payload_size;
    uint8_t payload[];
} __attribute__((packed)) hornett_test_message_t;

// Mesh configuration
static uint8_t mesh_id[MESH_ID_SIZE] = { 0x48, 0x4F, 0x52, 0x4E, 0x45, 0x54 }; // "HORNET"
static mesh_cfg_t mesh_cfg = {
    .channel = MESH_CHANNEL,
    .mesh_id = mesh_id,
    .mesh_ap = {
        .max_connection = 6,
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

static uint32_t message_sequence = 0;
static uint32_t messages_sent = 0;
static uint32_t messages_received = 0;
static uint32_t ping_responses = 0;

static void device_discovered_callback(const hornett_mesh_device_t* device)
{
    ESP_LOGI(TAG, "Device discovered callback: %s (" MACSTR "), RSSI: %d", 
            device->device_id, MAC2STR(device->mac_address), device->rssi);
}

static void mesh_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    mesh_addr_t id = {0,};
    
    switch (event_id) {
    case MESH_EVENT_STARTED:
        esp_mesh_get_id(&id);
        ESP_LOGI(TAG, "Mesh started, ID: " MACSTR, MAC2STR(id.addr));
        break;

    case MESH_EVENT_STOPPED:
        ESP_LOGI(TAG, "Mesh stopped");
        xEventGroupClearBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;

    case MESH_EVENT_CHILD_CONNECTED: {
        mesh_event_child_connected_t *child_connected = 
            (mesh_event_child_connected_t *)event_data;
        ESP_LOGI(TAG, "Child connected: " MACSTR, 
                MAC2STR(child_connected->mac));
        
        // Add to discovery list
        hornett_mesh_add_discovered_device(child_connected->mac, -50, 0);
        break;
    }

    case MESH_EVENT_CHILD_DISCONNECTED: {
        mesh_event_child_disconnected_t *child_disconnected = 
            (mesh_event_child_disconnected_t *)event_data;
        ESP_LOGI(TAG, "Child disconnected: " MACSTR, 
                MAC2STR(child_disconnected->mac));
        break;
    }

    case MESH_EVENT_ROUTING_TABLE_ADD: {
        mesh_event_routing_table_change_t *routing_table = 
            (mesh_event_routing_table_change_t *)event_data;
        ESP_LOGI(TAG, "Routing table add, new table size: %d", 
                routing_table->rt_size_new);
        break;
    }

    case MESH_EVENT_PARENT_CONNECTED: {
        mesh_event_connected_t *connected = (mesh_event_connected_t *)event_data;
        esp_mesh_get_id(&id);
        ESP_LOGI(TAG, "Parent connected, layer: %d, parent: " MACSTR,
                 connected->self_layer, MAC2STR(connected->connected.bssid));
        xEventGroupSetBits(mesh_event_group, MESH_CONNECTED_BIT);
        
        // Add parent to discovery list
        hornett_mesh_add_discovered_device(connected->connected.bssid, -40, 
                                          connected->self_layer - 1);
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

static esp_err_t send_test_message(const uint8_t* target_mac, 
                                  hornett_message_type_t msg_type,
                                  const uint8_t* payload, uint16_t payload_size)
{
    size_t total_size = sizeof(hornett_test_message_t) + payload_size;
    if (total_size > MESH_PAYLOAD_SIZE) {
        ESP_LOGE(TAG, "Message too large: %d bytes", total_size);
        return ESP_ERR_INVALID_SIZE;
    }
    
    uint8_t* buffer = malloc(total_size);
    if (!buffer) {
        return ESP_ERR_NO_MEM;
    }
    
    hornett_test_message_t* msg = (hornett_test_message_t*)buffer;
    msg->type = msg_type;
    msg->sequence = ++message_sequence;
    msg->timestamp = esp_timer_get_time() / 1000; // milliseconds
    msg->payload_size = payload_size;
    
    if (payload && payload_size > 0) {
        memcpy(msg->payload, payload, payload_size);
    }
    
    esp_err_t err = hornett_mesh_send_to_device(target_mac, buffer, total_size);
    if (err == ESP_OK) {
        messages_sent++;
        ESP_LOGD(TAG, "Sent message type %d, seq %d to " MACSTR, 
                msg_type, msg->sequence, MAC2STR(target_mac));
    }
    
    free(buffer);
    return err;
}

static void handle_received_message(const mesh_addr_t* from, 
                                   const uint8_t* data, size_t data_len)
{
    if (data_len < sizeof(hornett_test_message_t)) {
        ESP_LOGW(TAG, "Received message too small: %d bytes", data_len);
        return;
    }
    
    const hornett_test_message_t* msg = (const hornett_test_message_t*)data;
    messages_received++;
    
    uint32_t current_time = esp_timer_get_time() / 1000;
    uint32_t latency = current_time - msg->timestamp;
    
    ESP_LOGI(TAG, "Received message type %d, seq %d from " MACSTR 
             ", latency: %d ms, payload: %d bytes", 
             msg->type, msg->sequence, MAC2STR(from->addr), 
             latency, msg->payload_size);
    
    // Handle different message types
    switch (msg->type) {
    case MSG_TYPE_PING:
        // Send PONG response
        ESP_LOGI(TAG, "Responding to PING with PONG");
        send_test_message(from->addr, MSG_TYPE_PONG, NULL, 0);
        break;
        
    case MSG_TYPE_PONG:
        ping_responses++;
        ESP_LOGI(TAG, "Received PONG response (total: %d)", ping_responses);
        break;
        
    case MSG_TYPE_AUDIO_DATA:
        ESP_LOGI(TAG, "Received simulated audio data: %d bytes", msg->payload_size);
        break;
        
    case MSG_TYPE_STATUS:
        ESP_LOGI(TAG, "Received status message");
        break;
        
    default:
        ESP_LOGW(TAG, "Unknown message type: %d", msg->type);
        break;
    }
}

static void mesh_receive_task(void *pvParameters)
{
    mesh_addr_t from;
    mesh_data_t data;
    int flag = 0;
    
    while (1) {
        // Wait for mesh to be connected
        xEventGroupWaitBits(mesh_event_group, MESH_CONNECTED_BIT, 
                           false, false, portMAX_DELAY);
        
        data.data = malloc(MESH_PAYLOAD_SIZE);
        if (!data.data) {
            ESP_LOGE(TAG, "Failed to allocate receive buffer");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        
        data.size = MESH_PAYLOAD_SIZE;
        
        esp_err_t err = esp_mesh_recv(&from, &data, portMAX_DELAY, &flag, NULL, 0);
        if (err == ESP_OK) {
            handle_received_message(&from, data.data, data.size);
        } else if (err != ESP_ERR_MESH_TIMEOUT) {
            ESP_LOGE(TAG, "Mesh receive error: %s", esp_err_to_name(err));
        }
        
        free(data.data);
        vTaskDelay(pdMS_TO_TICKS(10)); // Brief yield
    }
}

static void communication_test_task(void *pvParameters)
{
    TickType_t last_test_time = 0;
    TickType_t last_status_time = 0;
    
    while (1) {
        // Wait for mesh to be connected
        xEventGroupWaitBits(mesh_event_group, MESH_CONNECTED_BIT, 
                           false, false, portMAX_DELAY);
        
        TickType_t current_time = xTaskGetTickCount();
        
        // Send test messages every 10 seconds
        if (current_time - last_test_time >= pdMS_TO_TICKS(TEST_MESSAGE_INTERVAL_MS)) {
            hornett_mesh_device_t devices[8];
            size_t device_count = 8;
            
            if (hornett_mesh_get_discovered_devices(devices, &device_count) == ESP_OK) {
                ESP_LOGI(TAG, "Running communication test with %d devices", device_count);
                
                for (size_t i = 0; i < device_count; i++) {
                    // Send PING message
                    ESP_LOGI(TAG, "Sending PING to %s", devices[i].device_id);
                    send_test_message(devices[i].mac_address, MSG_TYPE_PING, NULL, 0);
                    
                    // Send simulated audio data
                    uint8_t audio_data[160]; // 20ms of 8kHz audio
                    memset(audio_data, 0xAA, sizeof(audio_data)); // Test pattern
                    send_test_message(devices[i].mac_address, MSG_TYPE_AUDIO_DATA, 
                                    audio_data, sizeof(audio_data));
                    
                    vTaskDelay(pdMS_TO_TICKS(100)); // Stagger messages
                }
            }
            
            last_test_time = current_time;
        }
        
        // Print status every 30 seconds
        if (current_time - last_status_time >= pdMS_TO_TICKS(30000)) {
            ESP_LOGI(TAG, "Communication Statistics:");
            ESP_LOGI(TAG, "  Devices discovered: %d", hornett_mesh_get_device_count());
            ESP_LOGI(TAG, "  Messages sent: %d", messages_sent);
            ESP_LOGI(TAG, "  Messages received: %d", messages_received);
            ESP_LOGI(TAG, "  PING responses: %d", ping_responses);
            
            // Cleanup stale devices
            hornett_mesh_cleanup_stale_devices(HORNETT_DEVICE_TIMEOUT_MS);
            
            last_status_time = current_time;
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Hornettcom Mesh Network Communication Test");
    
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
    
    // Initialize mesh
    ESP_ERROR_CHECK(esp_mesh_init());
    ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID, 
                                              &mesh_event_handler, NULL));
    
    // Configure mesh network
    ESP_ERROR_CHECK(esp_mesh_set_config(&mesh_cfg));
    ESP_ERROR_CHECK(esp_mesh_set_max_layer(6));
    ESP_ERROR_CHECK(esp_mesh_set_vote_percentage(1));
    ESP_ERROR_CHECK(esp_mesh_fix_root(false));
    ESP_ERROR_CHECK(esp_mesh_set_self_organized(true, false));
    
    // Initialize mesh discovery
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(device_discovered_callback));
    ESP_ERROR_CHECK(hornett_mesh_start_discovery());
    
    // Create event group
    mesh_event_group = xEventGroupCreate();
    
    // Start mesh
    ESP_ERROR_CHECK(esp_mesh_start());
    
    // Create tasks
    xTaskCreate(mesh_receive_task, "mesh_receive", 4096, NULL, 5, NULL);
    xTaskCreate(communication_test_task, "comm_test", 4096, NULL, 4, NULL);
    
    ESP_LOGI(TAG, "Mesh network test started. Device ID: HORNET_%02X%02X", 
             mesh_id[4], mesh_id[5]);
}