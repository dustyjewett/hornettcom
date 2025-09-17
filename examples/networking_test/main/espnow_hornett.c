/**
 * @file espnow_hornett.c
 * @brief ESP-NOW implementation for Hornettcom real-time speech communication
 *
 * Single host broadcasts to multiple clients with <20ms latency target
 */

#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_random.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "espnow_hornett.h"

static const char *TAG = "HORNETT_ESPNOW";

// Global variables
static void (*message_handler)(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len) = NULL;
static uint8_t current_sequence = 0;
static uint32_t device_id = 0;

// Broadcast MAC address (FF:FF:FF:FF:FF:FF)
uint8_t hornett_broadcast_mac[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Device role (set by configuration)
hornett_device_role_t hornett_device_role = HORNETT_DEVICE_CLIENT;

// Forward declarations
static void hornett_espnow_send_cb(const esp_now_send_info_t *tx_info, esp_now_send_status_t status);
static void hornett_espnow_recv_cb(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len);

/**
 * Initialize WiFi for ESP-NOW operation
 */
static esp_err_t hornett_wifi_init(void)
{
    ESP_LOGI(TAG, "🌐 Initializing WiFi for ESP-NOW");

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(HORNETT_WIFI_MODE));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_channel(HORNETT_ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE));

    // Set WiFi power save to none for minimum latency
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    ESP_LOGI(TAG, "✅ WiFi initialized (Channel: %d, Mode: %s)",
             HORNETT_ESPNOW_CHANNEL,
             (HORNETT_WIFI_MODE == WIFI_MODE_AP) ? "AP" : "STA");

    return ESP_OK;
}

/**
 * ESP-NOW send callback - called when data transmission completes
 * Process directly to avoid queue overflow
 */
static void hornett_espnow_send_cb(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    if (tx_info == NULL) {
        ESP_LOGE(TAG, "Send cb arg error");
        return;
    }

    // Process directly instead of queuing to avoid overflow
    if (status == ESP_NOW_SEND_SUCCESS) {
        ESP_LOGD(TAG, "✅ Send success to " MACSTR, MAC2STR(tx_info->des_addr));
    } else {
        ESP_LOGW(TAG, "❌ Send failed to " MACSTR ", status: %d",
                MAC2STR(tx_info->des_addr), status);
    }
}

/**
 * ESP-NOW receive callback - called when data is received
 * Process directly to avoid queue overflow
 */
static void hornett_espnow_recv_cb(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len)
{
    if (rx_info == NULL || data == NULL || len <= 0) {
        ESP_LOGE(TAG, "Receive cb arg error");
        return;
    }

    ESP_LOGD(TAG, "📩 Received %d bytes from " MACSTR, len, MAC2STR(rx_info->src_addr));

    // Process received message directly
    if (len >= sizeof(hornett_espnow_header_t)) {
        const hornett_espnow_header_t *header = (const hornett_espnow_header_t *)data;
        const uint8_t *payload = data + sizeof(hornett_espnow_header_t);
        size_t payload_len = len - sizeof(hornett_espnow_header_t);

        // Call message handler directly if registered
        if (message_handler) {
            message_handler(header, payload, payload_len);
        } else {
            ESP_LOGD(TAG, "📨 Message type: %d, sequence: %d, device: 0x%08X",
                    header->msg_type, header->sequence, header->device_id);
        }
    }
}

// Note: ESP-NOW task removed - callbacks processed directly for better performance

/**
 * Initialize ESP-NOW for Hornettcom
 */
esp_err_t hornett_espnow_init(void)
{
    ESP_LOGI(TAG, "🚀 Initializing Hornettcom ESP-NOW");

    // Generate unique device ID from MAC address
    uint8_t mac[6];
    esp_wifi_get_mac(HORNETT_WIFI_IF, mac);
    device_id = (mac[2] << 24) | (mac[3] << 16) | (mac[4] << 8) | mac[5];

    ESP_LOGI(TAG, "📱 Device ID: 0x%08X, MAC: " MACSTR, device_id, MAC2STR(mac));

    // Set device role dynamically based on MAC address
    // Only ONE device becomes HOST (receives audio streams from all CLIENTs)
    // All other devices become CLIENTs (stream audio to HOST)
    uint32_t mac_combined = (mac[2] << 24) | (mac[3] << 16) | (mac[4] << 8) | mac[5];

    // Make only the device ending in 0x00007C42 the HOST (based on capture analysis)
    // All other devices become CLIENTs that stream TO the HOST
    if (mac_combined == 0x00007C42) {
        hornett_device_role = HORNETT_DEVICE_HOST;
        ESP_LOGI(TAG, "🎧 Device role: HOST (audio receiver) - Device ID: 0x%08X", device_id);
    } else {
        hornett_device_role = HORNETT_DEVICE_CLIENT;
        ESP_LOGI(TAG, "🎤 Device role: CLIENT (audio transmitter) - Device ID: 0x%08X", device_id);
    }

    // Initialize WiFi
    ESP_ERROR_CHECK(hornett_wifi_init());

    // Note: Queue-based processing removed - using direct callback processing for efficiency

    // Initialize ESP-NOW
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_send_cb(hornett_espnow_send_cb));
    ESP_ERROR_CHECK(esp_now_register_recv_cb(hornett_espnow_recv_cb));

    // Note: ESP-NOW rate configuration optimized automatically by ESP-IDF
    ESP_LOGI(TAG, "⚡ ESP-NOW using optimized rate configuration for latency and reliability");

    // Set primary master key for encryption
    ESP_ERROR_CHECK(esp_now_set_pmk((uint8_t *)HORNETT_ESPNOW_PMK));

    // Add broadcast peer (needed for all devices to send messages)
    esp_now_peer_info_t peer;
    memset(&peer, 0, sizeof(esp_now_peer_info_t));
    peer.channel = HORNETT_ESPNOW_CHANNEL;
    peer.ifidx = HORNETT_WIFI_IF;
    peer.encrypt = false;  // Broadcast can't be encrypted
    memcpy(peer.peer_addr, hornett_broadcast_mac, ESP_NOW_ETH_ALEN);

    ESP_ERROR_CHECK(esp_now_add_peer(&peer));
    ESP_LOGI(TAG, "🌐 Broadcast peer added for %s mode",
             (hornett_device_role == HORNETT_DEVICE_HOST) ? "HOST" : "CLIENT");

    // Note: ESP-NOW task removed - callbacks processed directly for efficiency

    ESP_LOGI(TAG, "✅ Hornettcom ESP-NOW initialized successfully");
    return ESP_OK;
}

/**
 * Deinitialize ESP-NOW
 */
esp_err_t hornett_espnow_deinit(void)
{
    ESP_LOGI(TAG, "🔌 Deinitializing ESP-NOW");
    esp_now_deinit();
    return ESP_OK;
}

/**
 * Send audio data via ESP-NOW with proper timing and retry logic
 */
esp_err_t hornett_espnow_send_audio_data(const uint8_t *audio_data, size_t len)
{
    if (!audio_data || len == 0 || len > HORNETT_ESPNOW_AUDIO_PAYLOAD) {
        return ESP_ERR_INVALID_ARG;
    }

    // Create audio message
    hornett_audio_message_t msg;
    msg.header.msg_type = HORNETT_MSG_AUDIO_DATA;
    msg.header.sequence = current_sequence++;
    msg.header.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.header.device_id = device_id;

    memcpy(msg.audio_data, audio_data, len);
    size_t total_len = sizeof(hornett_espnow_header_t) + len;

    // Send with retry logic for memory issues
    esp_err_t ret;
    int retry_count = 0;
    const int max_retries = 3;

    do {
        ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, total_len);
        if (ret == ESP_ERR_ESPNOW_NO_MEM) {
            ESP_LOGD(TAG, "ESP-NOW out of memory, retrying... (%d/%d)", retry_count + 1, max_retries);
            // Wait longer if memory is full - increasing delay with retries
            vTaskDelay(pdMS_TO_TICKS(5 + retry_count * 2));
            retry_count++;
        } else if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to send audio data: %s", esp_err_to_name(ret));
            break;
        }
    } while (ret == ESP_ERR_ESPNOW_NO_MEM && retry_count < max_retries);

    // Add mandatory delay between ESP-NOW transmissions (3ms minimum)
    if (ret == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(3)); // 3ms delay to prevent buffer overflow
    }

    return ret;
}

/**
 * Send device discovery message
 */
esp_err_t hornett_espnow_send_discovery(void)
{
    hornett_discovery_message_t msg;
    msg.header.msg_type = HORNETT_MSG_DISCOVERY;
    msg.header.sequence = current_sequence++;
    msg.header.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.header.device_id = device_id;

    // Get device name from configuration or generate from MAC
    #ifdef CONFIG_DEVICE_ESP32_S3_ZERO
        strcpy(msg.device_name, "ESP32-S3-Zero");
    #else
        uint8_t mac[6];
        esp_wifi_get_mac(HORNETT_WIFI_IF, mac);
        snprintf(msg.device_name, sizeof(msg.device_name), "ESP32-%02X%02X", mac[4], mac[5]);
    #endif

    msg.device_type = hornett_device_role;
    msg.capabilities = 0x01; // Basic audio capability

    // Send with retry logic for memory issues
    esp_err_t ret;
    int retry_count = 0;
    const int max_retries = 3;

    do {
        ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
        if (ret == ESP_ERR_ESPNOW_NO_MEM) {
            ESP_LOGD(TAG, "ESP-NOW out of memory (discovery), retrying... (%d/%d)", retry_count + 1, max_retries);
            vTaskDelay(pdMS_TO_TICKS(5 + retry_count * 2));
            retry_count++;
        } else if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to send discovery: %s", esp_err_to_name(ret));
            break;
        }
    } while (ret == ESP_ERR_ESPNOW_NO_MEM && retry_count < max_retries);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "🔍 Discovery sent: %s (%s)",
                msg.device_name,
                (hornett_device_role == HORNETT_DEVICE_HOST) ? "HOST" : "CLIENT");
        // Add mandatory delay between ESP-NOW transmissions
        vTaskDelay(pdMS_TO_TICKS(3));
    }

    return ret;
}

/**
 * Send heartbeat message with proper timing
 */
esp_err_t hornett_espnow_send_heartbeat(void)
{
    hornett_espnow_header_t msg;
    msg.msg_type = HORNETT_MSG_HEARTBEAT;
    msg.sequence = current_sequence++;
    msg.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.device_id = device_id;

    // Send with retry logic for memory issues
    esp_err_t ret;
    int retry_count = 0;
    const int max_retries = 3;

    do {
        ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
        if (ret == ESP_ERR_ESPNOW_NO_MEM) {
            ESP_LOGD(TAG, "ESP-NOW out of memory (heartbeat), retrying... (%d/%d)", retry_count + 1, max_retries);
            vTaskDelay(pdMS_TO_TICKS(5 + retry_count * 2));
            retry_count++;
        } else if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to send heartbeat: %s", esp_err_to_name(ret));
            break;
        }
    } while (ret == ESP_ERR_ESPNOW_NO_MEM && retry_count < max_retries);

    // Add mandatory delay between ESP-NOW transmissions
    if (ret == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(3));
    }

    return ret;
}

/**
 * Send PING message for latency testing
 */
esp_err_t hornett_espnow_send_ping(void)
{
    hornett_espnow_header_t msg;
    msg.msg_type = HORNETT_MSG_PING;
    msg.sequence = current_sequence++;
    msg.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.device_id = device_id;

    esp_err_t ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "📤 Sent PING seq:%u", msg.sequence);
        vTaskDelay(pdMS_TO_TICKS(3)); // Mandatory delay
    } else {
        ESP_LOGW(TAG, "Failed to send PING: %s", esp_err_to_name(ret));
    }

    return ret;
}

/**
 * Send PONG response to a specific device
 */
esp_err_t hornett_espnow_send_pong(uint32_t target_device_id, uint8_t original_sequence)
{
    hornett_espnow_header_t msg;
    msg.msg_type = HORNETT_MSG_PONG;
    msg.sequence = original_sequence; // Echo back original sequence for correlation
    msg.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.device_id = device_id;

    esp_err_t ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "📤 Sent PONG to 0x%08X seq:%u", target_device_id, msg.sequence);
        vTaskDelay(pdMS_TO_TICKS(3)); // Mandatory delay
    } else {
        ESP_LOGW(TAG, "Failed to send PONG: %s", esp_err_to_name(ret));
    }

    return ret;
}

/**
 * Set message handler callback
 */
void hornett_espnow_set_message_handler(void (*handler)(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len))
{
    message_handler = handler;
    ESP_LOGI(TAG, "📬 Message handler %s", handler ? "registered" : "cleared");
}