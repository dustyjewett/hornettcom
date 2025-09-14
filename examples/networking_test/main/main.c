/**
 * @file main.c
 * @brief Hornettcom networking stack test using ESP32 hardware
 * 
 * Tests mesh networking and device discovery using:
 * - ESP32 Feather V2 devices
 * - ESP32-S3-1.28 Round LCD Display devices
 * 
 * No audio hardware required - focuses on mesh communication validation.
 */

#include <string.h>
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_mesh.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"

#include "mesh_discovery.h"

static const char *TAG = "HORNETT_NET_TEST";

// Device identification based on configuration
#ifdef CONFIG_DEVICE_ESP32_S3_128
    #define DEVICE_NAME "ESP32S3-128-Test"
    #define DEVICE_TYPE "ESP32-S3-1.28-LCD"
    #define LED_PIN 21         // Common LED pin on ESP32-S3 dev boards
    #define BUTTON_PIN 0       // Boot button (GPIO0)
#elif CONFIG_DEVICE_ESP32_C3_2424S012
    #define DEVICE_NAME "ESP32C3-2424S012-Test"
    #define DEVICE_TYPE "ESP32-C3-2424S012-LCD"
    #define LED_PIN 8          // GPIO8 commonly used for LED on ESP32-C3
    #define BUTTON_PIN 9       // GPIO9 commonly used for button on ESP32-C3
#elif CONFIG_DEVICE_WAVESHARE_ESP32_S3_MINI
    #define DEVICE_NAME "Waveshare-S3-Mini-Test"
    #define DEVICE_TYPE "Waveshare-ESP32-S3-Mini"
    #define LED_PIN 2          // GPIO2 commonly used for LED on ESP32-S3 Mini boards
    #define BUTTON_PIN 0       // Boot button (GPIO0) - standard on ESP32-S3
#elif CONFIG_DEVICE_ESP32_S3_ZERO
    #define DEVICE_NAME "ESP32S3-Zero-Test"
    #define DEVICE_TYPE "ESP32-S3-Zero"
    #define LED_PIN 21         // GPIO21 commonly used for LED on ESP32-S3-Zero
    #define BUTTON_PIN 0       // Boot button (GPIO0) - standard on ESP32-S3
#else
    #define DEVICE_NAME "Feather-Test"
    #define DEVICE_TYPE "ESP32-Feather-V2"
    #define LED_PIN 13         // Built-in LED on Feather
    #define BUTTON_PIN 38      // Boot button on Feather V2
#endif

#define MESH_ID_SIZE 6
#define MESH_CHANNEL 6
#define TEST_MESSAGE_INTERVAL_MS 5000
#define MAX_DEVICES 10

// Test message types for networking validation
typedef enum {
    NET_MSG_PING = 1,
    NET_MSG_PONG = 2,
    NET_MSG_DISCOVERY = 3,
    NET_MSG_HEARTBEAT = 4,
    NET_MSG_PERFORMANCE_TEST = 5
} net_message_type_t;

typedef struct {
    net_message_type_t type;
    uint32_t sequence;
    uint32_t timestamp;
    uint16_t payload_size;
    char device_type[32];
    uint8_t payload[];
} __attribute__((packed)) net_test_message_t;

// Mesh configuration - will be initialized in app_main()
static mesh_cfg_t mesh_cfg;

static EventGroupHandle_t mesh_event_group;
static const int MESH_CONNECTED_BIT = BIT0;

// Network statistics
static uint32_t messages_sent = 0;
static uint32_t messages_received = 0;
static uint32_t ping_responses = 0;
static uint32_t discovery_responses = 0;
static uint32_t sequence_number = 0;

static void blink_led(int times, int delay_ms)
{
    for (int i = 0; i < times; i++) {
        gpio_set_level(LED_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
        gpio_set_level(LED_PIN, 0);
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

static void device_discovered_callback(const hornett_mesh_device_t* device)
{
    ESP_LOGI(TAG, "🔍 Device discovered: %s (%s) RSSI: %d", 
             device->device_id, DEVICE_TYPE, device->rssi);
    
    // Blink LED to indicate device discovery
    blink_led(2, 100);
}

static void mesh_event_handler(void *arg, esp_event_base_t event_base,
                              int32_t event_id, void *event_data)
{
    mesh_addr_t id = {0,};
    
    switch (event_id) {
    case MESH_EVENT_STARTED:
        esp_mesh_get_id(&id);
        ESP_LOGI(TAG, "🚀 Mesh started - %s, ID: %02x:%02x:%02x:%02x:%02x:%02x", 
                DEVICE_NAME, MAC2STR(id.addr));
        blink_led(3, 200);
        break;

    case MESH_EVENT_STOPPED:
        ESP_LOGI(TAG, "⚠️ Mesh stopped");
        xEventGroupClearBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;

    case MESH_EVENT_CHILD_CONNECTED: {
        mesh_event_child_connected_t *child_connected = 
            (mesh_event_child_connected_t *)event_data;
        ESP_LOGI(TAG, "👶 Child connected: %02x:%02x:%02x:%02x:%02x:%02x", 
                MAC2STR(child_connected->mac));
        
        // Add to discovery list
        hornett_mesh_add_discovered_device(child_connected->mac, -50, 0);
        blink_led(1, 50);
        break;
    }

    case MESH_EVENT_CHILD_DISCONNECTED: {
        mesh_event_child_disconnected_t *child_disconnected = 
            (mesh_event_child_disconnected_t *)event_data;
        ESP_LOGI(TAG, "💔 Child disconnected: %02x:%02x:%02x:%02x:%02x:%02x", 
                MAC2STR(child_disconnected->mac));
        break;
    }

    case MESH_EVENT_PARENT_CONNECTED: {
        mesh_event_connected_t *connected = (mesh_event_connected_t *)event_data;
        esp_mesh_get_id(&id);
        ESP_LOGI(TAG, "🔗 Parent connected - %s, layer: %d, parent: %02x:%02x:%02x:%02x:%02x:%02x",
                 DEVICE_NAME, connected->self_layer, MAC2STR(connected->connected.bssid));
        xEventGroupSetBits(mesh_event_group, MESH_CONNECTED_BIT);
        
        // Add parent to discovery list
        hornett_mesh_add_discovered_device(connected->connected.bssid, -40, 
                                          connected->self_layer - 1);
        
        // Long blink to indicate mesh connection
        blink_led(5, 100);
        break;
    }

    case MESH_EVENT_PARENT_DISCONNECTED: {
        mesh_event_disconnected_t *disconnected = 
            (mesh_event_disconnected_t *)event_data;
        ESP_LOGI(TAG, "💔 Parent disconnected, reason: %d", disconnected->reason);
        xEventGroupClearBits(mesh_event_group, MESH_CONNECTED_BIT);
        break;
    }

    case MESH_EVENT_ROUTING_TABLE_ADD: {
        mesh_event_routing_table_change_t *routing_table = 
            (mesh_event_routing_table_change_t *)event_data;
        ESP_LOGI(TAG, "📊 Routing table updated, size: %d", routing_table->rt_size_new);
        break;
    }

    default:
        break;
    }
}

static esp_err_t send_network_message(const uint8_t* target_mac, 
                                     net_message_type_t msg_type,
                                     const uint8_t* payload, uint16_t payload_size)
{
    size_t total_size = sizeof(net_test_message_t) + payload_size;
    if (total_size > 1456) { // ESP-WIFI-MESH limit
        ESP_LOGE(TAG, "Message too large: %d bytes", total_size);
        return ESP_ERR_INVALID_SIZE;
    }
    
    uint8_t* buffer = malloc(total_size);
    if (!buffer) {
        return ESP_ERR_NO_MEM;
    }
    
    net_test_message_t* msg = (net_test_message_t*)buffer;
    msg->type = msg_type;
    msg->sequence = ++sequence_number;
    msg->timestamp = esp_timer_get_time() / 1000; // milliseconds
    msg->payload_size = payload_size;
    strncpy(msg->device_type, DEVICE_TYPE, sizeof(msg->device_type) - 1);
    
    if (payload && payload_size > 0) {
        memcpy(msg->payload, payload, payload_size);
    }
    
    esp_err_t err = hornett_mesh_send_to_device(target_mac, buffer, total_size);
    if (err == ESP_OK) {
        messages_sent++;
        ESP_LOGI(TAG, "📤 Sent %s message #%d to %02x:%02x:%02x:%02x:%02x:%02x", 
                (msg_type == NET_MSG_PING) ? "PING" :
                (msg_type == NET_MSG_PONG) ? "PONG" :
                (msg_type == NET_MSG_DISCOVERY) ? "DISCOVERY" :
                (msg_type == NET_MSG_HEARTBEAT) ? "HEARTBEAT" : "OTHER",
                msg->sequence, MAC2STR(target_mac));
        
        // Brief LED flash for sent message
        gpio_set_level(LED_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(50));
        gpio_set_level(LED_PIN, 0);
    }
    
    free(buffer);
    return err;
}

static void handle_network_message(const mesh_addr_t* from, 
                                  const uint8_t* data, size_t data_len)
{
    if (data_len < sizeof(net_test_message_t)) {
        ESP_LOGW(TAG, "⚠️ Message too small: %d bytes", data_len);
        return;
    }
    
    const net_test_message_t* msg = (const net_test_message_t*)data;
    messages_received++;
    
    uint32_t current_time = esp_timer_get_time() / 1000;
    uint32_t latency = current_time - msg->timestamp;
    
    ESP_LOGI(TAG, "📥 Received %s from %s (%02x:%02x:%02x:%02x:%02x:%02x) seq:%d latency:%dms", 
             (msg->type == NET_MSG_PING) ? "PING" :
             (msg->type == NET_MSG_PONG) ? "PONG" :
             (msg->type == NET_MSG_DISCOVERY) ? "DISCOVERY" :
             (msg->type == NET_MSG_HEARTBEAT) ? "HEARTBEAT" : "OTHER",
             msg->device_type, MAC2STR(from->addr), msg->sequence, latency);
    
    // Handle different message types
    switch (msg->type) {
    case NET_MSG_PING:
        ESP_LOGI(TAG, "🏓 Responding to PING with PONG");
        send_network_message(from->addr, NET_MSG_PONG, NULL, 0);
        break;
        
    case NET_MSG_PONG:
        ping_responses++;
        ESP_LOGI(TAG, "🏓 PONG received (total: %d)", ping_responses);
        blink_led(1, 25);
        break;
        
    case NET_MSG_DISCOVERY:
        discovery_responses++;
        ESP_LOGI(TAG, "🔍 Discovery message from %s", msg->device_type);
        break;
        
    case NET_MSG_HEARTBEAT:
        ESP_LOGI(TAG, "💓 Heartbeat from %s", msg->device_type);
        break;
        
    default:
        ESP_LOGW(TAG, "❓ Unknown message type: %d", msg->type);
        break;
    }
}

static void mesh_receive_task(void *pvParameters)
{
    mesh_addr_t from;
    mesh_data_t data;
    int flag = 0;
    
    ESP_LOGI(TAG, "📡 Network receive task started");
    
    while (1) {
        // Wait for mesh to be connected
        xEventGroupWaitBits(mesh_event_group, MESH_CONNECTED_BIT, 
                           false, false, portMAX_DELAY);
        
        data.data = malloc(1456);
        if (!data.data) {
            ESP_LOGE(TAG, "Failed to allocate receive buffer");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        
        data.size = 1456;
        
        esp_err_t err = esp_mesh_recv(&from, &data, pdMS_TO_TICKS(1000), &flag, NULL, 0);
        if (err == ESP_OK) {
            handle_network_message(&from, data.data, data.size);
        } else if (err != ESP_ERR_MESH_TIMEOUT) {
            ESP_LOGE(TAG, "Mesh receive error: %s", esp_err_to_name(err));
        }
        
        free(data.data);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void network_test_task(void *pvParameters)
{
    TickType_t last_ping_time = 0;
    TickType_t last_heartbeat_time = 0;
    TickType_t last_stats_time = 0;
    
    ESP_LOGI(TAG, "🧪 Network test task started for %s", DEVICE_NAME);
    
    while (1) {
        // Wait for mesh to be connected
        xEventGroupWaitBits(mesh_event_group, MESH_CONNECTED_BIT, 
                           false, false, portMAX_DELAY);
        
        TickType_t current_time = xTaskGetTickCount();
        
        // Send PING messages every 5 seconds
        if (current_time - last_ping_time >= pdMS_TO_TICKS(TEST_MESSAGE_INTERVAL_MS)) {
            hornett_mesh_device_t devices[MAX_DEVICES];
            size_t device_count = MAX_DEVICES;
            
            if (hornett_mesh_get_discovered_devices(devices, &device_count) == ESP_OK) {
                ESP_LOGI(TAG, "🏓 Running PING test with %d devices", device_count);
                
                for (size_t i = 0; i < device_count; i++) {
                    ESP_LOGI(TAG, "🏓 Sending PING to %s", devices[i].device_id);
                    send_network_message(devices[i].mac_address, NET_MSG_PING, NULL, 0);
                    
                    vTaskDelay(pdMS_TO_TICKS(100)); // Stagger messages
                }
            } else {
                ESP_LOGI(TAG, "🔍 No devices discovered yet - broadcasting discovery");
            }
            
            last_ping_time = current_time;
        }
        
        // Send heartbeat every 10 seconds  
        if (current_time - last_heartbeat_time >= pdMS_TO_TICKS(10000)) {
            hornett_mesh_device_t devices[MAX_DEVICES];
            size_t device_count = MAX_DEVICES;
            
            if (hornett_mesh_get_discovered_devices(devices, &device_count) == ESP_OK) {
                for (size_t i = 0; i < device_count; i++) {
                    send_network_message(devices[i].mac_address, NET_MSG_HEARTBEAT, 
                                        (uint8_t*)DEVICE_NAME, strlen(DEVICE_NAME));
                }
            }
            
            last_heartbeat_time = current_time;
        }
        
        // Print statistics every 30 seconds
        if (current_time - last_stats_time >= pdMS_TO_TICKS(30000)) {
            ESP_LOGI(TAG, "📊 === NETWORK STATISTICS ===");
            ESP_LOGI(TAG, "📊 Device: %s (%s)", DEVICE_NAME, DEVICE_TYPE);
            ESP_LOGI(TAG, "📊 Discovered devices: %d", hornett_mesh_get_device_count());
            ESP_LOGI(TAG, "📊 Messages sent: %d", messages_sent);
            ESP_LOGI(TAG, "📊 Messages received: %d", messages_received);
            ESP_LOGI(TAG, "📊 PING responses: %d", ping_responses);
            ESP_LOGI(TAG, "📊 Discovery responses: %d", discovery_responses);
            ESP_LOGI(TAG, "📊 Success rate: %.1f%%", 
                    messages_sent > 0 ? (float)messages_received / messages_sent * 100 : 0);
            
            // Cleanup stale devices
            hornett_mesh_cleanup_stale_devices(60000);
            
            last_stats_time = current_time;
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void button_monitor_task(void *pvParameters)
{
    bool button_pressed = false;
    int button_count = 0;
    
    while (1) {
        if (gpio_get_level(BUTTON_PIN) == 0) { // Button pressed (active low)
            if (!button_pressed) {
                button_pressed = true;
                button_count++;
                
                ESP_LOGI(TAG, "🔘 Button pressed #%d on %s", button_count, DEVICE_NAME);
                
                // Trigger immediate network test
                hornett_mesh_device_t devices[MAX_DEVICES];
                size_t device_count = MAX_DEVICES;
                
                if (hornett_mesh_get_discovered_devices(devices, &device_count) == ESP_OK && device_count > 0) {
                    ESP_LOGI(TAG, "🔘 Button test - sending messages to %d devices", device_count);
                    for (size_t i = 0; i < device_count; i++) {
                        send_network_message(devices[i].mac_address, NET_MSG_DISCOVERY, 
                                           (uint8_t*)"BUTTON_TEST", 11);
                    }
                    blink_led(3, 150);
                } else {
                    ESP_LOGI(TAG, "🔘 No devices to test - mesh not ready");
                    blink_led(10, 50); // Rapid blink = no mesh
                }
            }
        } else {
            button_pressed = false;
        }
        
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

static void status_monitor_task(void *pvParameters)
{
    ESP_LOGI(TAG, "📊 Status monitor task started");
    TickType_t last_status_time = 0;

    while (1) {
        TickType_t current_time = xTaskGetTickCount();

        // Report status every 15 seconds
        if (current_time - last_status_time >= pdMS_TO_TICKS(15000)) {
            // Get mesh status using available ESP-IDF functions
            bool is_root = esp_mesh_is_root();
            uint8_t layer = esp_mesh_get_layer();

            // Check event group for connection status
            EventBits_t mesh_bits = xEventGroupGetBits(mesh_event_group);
            bool is_connected = (mesh_bits & MESH_CONNECTED_BIT) != 0;

            ESP_LOGI(TAG, "📊 Status: Connected=%s, Root=%s, Layer=%d",
                     is_connected ? "YES" : "NO",
                     is_root ? "YES" : "NO",
                     layer);

            // Get device count
            size_t device_count = hornett_mesh_get_device_count();
            ESP_LOGI(TAG, "📊 Discovered devices: %d", device_count);

            // Get mesh statistics
            ESP_LOGI(TAG, "📊 Messages - Sent: %lu, Received: %lu",
                     messages_sent, messages_received);

            last_status_time = current_time;
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Hornettcom Network Stack Test");
    ESP_LOGI(TAG, "🚀 Device: %s (%s)", DEVICE_NAME, DEVICE_TYPE);
    ESP_LOGI(TAG, "🚀 Testing mesh networking with existing hardware");
    
    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // Initialize GPIO for LED and button
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << LED_PIN),
        .pull_down_en = 0,
        .pull_up_en = 0,
    };
    gpio_config(&io_conf);
    
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << BUTTON_PIN);
    io_conf.pull_up_en = 1;
    gpio_config(&io_conf);
    
    // Startup LED sequence
    blink_led(5, 200);
    
    // Initialize event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(MESH_EVENT, ESP_EVENT_ANY_ID, 
                                              &mesh_event_handler, NULL));
    
    // Initialize WiFi
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    // Initialize mesh
    ESP_ERROR_CHECK(esp_mesh_init());
    ESP_ERROR_CHECK(esp_mesh_set_max_layer(6));
    ESP_ERROR_CHECK(esp_mesh_set_vote_percentage(1));

    // Configure fixed root or automatic election
#ifdef CONFIG_MESH_FIXED_ROOT
    ESP_LOGI(TAG, "👑 Configuring as FIXED ROOT - this device will always be mesh leader");
    ESP_ERROR_CHECK(esp_mesh_set_type(MESH_ROOT)); // Set as permanent root node
    ESP_ERROR_CHECK(esp_mesh_fix_root(true)); // Prevent root switching
    ESP_ERROR_CHECK(esp_mesh_set_self_organized(false, false)); // Disable self-organization for fixed root
#else
    ESP_LOGI(TAG, "🗳️  Configuring for AUTOMATIC ROOT ELECTION - will join existing mesh");
    ESP_ERROR_CHECK(esp_mesh_fix_root(false));
    ESP_ERROR_CHECK(esp_mesh_set_self_organized(true, false)); // Enable self-organization for child nodes
#endif

    // Configure mesh for standalone operation
    ESP_LOGI(TAG, "🔧 Configuring mesh for standalone operation...");

    // Initialize mesh configuration using ESP-IDF pattern
    mesh_cfg = (mesh_cfg_t)MESH_INIT_CONFIG_DEFAULT();

    // Set mesh network ID
    mesh_cfg.mesh_id.addr[0] = 0x48; // 'H'
    mesh_cfg.mesh_id.addr[1] = 0x4F; // 'O'
    mesh_cfg.mesh_id.addr[2] = 0x52; // 'R'
    mesh_cfg.mesh_id.addr[3] = 0x4E; // 'N'
    mesh_cfg.mesh_id.addr[4] = 0x45; // 'E'
    mesh_cfg.mesh_id.addr[5] = 0x54; // 'T'

    // Configure channel
    mesh_cfg.channel = MESH_CHANNEL;
    mesh_cfg.allow_channel_switch = true;

    // Configure router settings based on device type
#ifdef CONFIG_MESH_FIXED_ROOT
    // Fixed root: minimal router config for standalone operation
    ESP_LOGI(TAG, "🔧 Fixed root: clearing router config for standalone mesh");
    memset(&mesh_cfg.router, 0, sizeof(mesh_cfg.router)); // Clear router config
    mesh_cfg.router.allow_router_switch = false;
#else
    // Child nodes: configure to find mesh network
    ESP_LOGI(TAG, "🔧 Child node: configuring to find HORNETT_MESH");
    const char* mesh_router_ssid = "HORNETT_MESH";
    mesh_cfg.router.ssid_len = strlen(mesh_router_ssid);
    memcpy((uint8_t *) &mesh_cfg.router.ssid, mesh_router_ssid, mesh_cfg.router.ssid_len);
    mesh_cfg.router.password[0] = '\0'; // Empty password
    mesh_cfg.router.allow_router_switch = false;
#endif

    // Configure mesh AP settings
    mesh_cfg.mesh_ap.password[0] = '\0'; // Empty password
    mesh_cfg.mesh_ap.max_connection = 6;
    mesh_cfg.mesh_ap.nonmesh_max_connection = 0;

    // Set mesh configuration
    esp_err_t mesh_config_err = esp_mesh_set_config(&mesh_cfg);
    if (mesh_config_err != ESP_OK) {
        ESP_LOGW(TAG, "⚠️  Mesh config failed (0x%x), running in WiFi-only mode", mesh_config_err);
        ESP_LOGI(TAG, "📶 WiFi networking available for basic connectivity");
    } else {
        ESP_LOGI(TAG, "✅ Mesh configuration successful");
    }

    // Start mesh if any configuration succeeded
    if (mesh_config_err == ESP_OK) {
        // Initialize mesh discovery
        ESP_ERROR_CHECK(hornett_mesh_discovery_init(device_discovered_callback));
        ESP_ERROR_CHECK(hornett_mesh_start_discovery());

        // Create event group
        mesh_event_group = xEventGroupCreate();

        // Start mesh
        ESP_LOGI(TAG, "🚀 Starting mesh network...");
        ESP_ERROR_CHECK(esp_mesh_start());
        ESP_LOGI(TAG, "✅ Mesh network started successfully");

        // Create mesh tasks only if mesh is configured
        xTaskCreate(mesh_receive_task, "mesh_receive", 4096, NULL, 5, NULL);
        xTaskCreate(network_test_task, "network_test", 4096, NULL, 4, NULL);

        ESP_LOGI(TAG, "💡 Watch LED for visual feedback:");
        ESP_LOGI(TAG, "   - 3 blinks: Mesh started");
        ESP_LOGI(TAG, "   - 5 blinks: Connected to mesh");
        ESP_LOGI(TAG, "   - 2 blinks: Device discovered");
        ESP_LOGI(TAG, "   - 1 blink: Message sent/received");
    }

    // Always create button monitor task and status task
    xTaskCreate(button_monitor_task, "button_monitor", 2048, NULL, 3, NULL);
    xTaskCreate(status_monitor_task, "status_monitor", 2048, NULL, 2, NULL);

    ESP_LOGI(TAG, "✅ Network test started successfully");
    if (mesh_config_err != ESP_OK) {
        ESP_LOGI(TAG, "📶 WiFi is running - devices can still be detected via WiFi scan");
        ESP_LOGI(TAG, "💡 Press boot button to test WiFi connectivity");
    } else {
        ESP_LOGI(TAG, "💡 Press boot button for immediate network test");
    }
}