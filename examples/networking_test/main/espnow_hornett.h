/**
 * @file espnow_hornett.h
 * @brief ESP-NOW implementation for Hornettcom real-time speech communication
 *
 * Optimized for single host/multiple clients broadcast architecture
 * Target: <20ms latency for real-time speech requirements
 */

#ifndef ESPNOW_HORNETT_H
#define ESPNOW_HORNETT_H

#include "esp_now.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// Configuration
#define HORNETT_ESPNOW_CHANNEL          1           // WiFi channel (1-13)
#define HORNETT_ESPNOW_QUEUE_SIZE       128         // Higher capacity for real-time audio
#define HORNETT_ESPNOW_MAX_CLIENTS      10          // Maximum clients supported
#define HORNETT_ESPNOW_AUDIO_PAYLOAD    240         // Max audio payload per packet
#define HORNETT_ESPNOW_PMK              "hornett_pmk_2024"  // Primary Master Key

// WiFi Mode Configuration
#ifdef CONFIG_HORNETT_HOST_MODE
    #define HORNETT_WIFI_MODE WIFI_MODE_AP
    #define HORNETT_WIFI_IF   ESP_IF_WIFI_AP
#else
    #define HORNETT_WIFI_MODE WIFI_MODE_STA
    #define HORNETT_WIFI_IF   ESP_IF_WIFI_STA
#endif

// Broadcast MAC address
extern uint8_t hornett_broadcast_mac[ESP_NOW_ETH_ALEN];

// Message types for Hornettcom protocol
typedef enum {
    HORNETT_MSG_DISCOVERY = 0x01,      // Device discovery
    HORNETT_MSG_AUDIO_DATA = 0x02,     // Real-time audio data
    HORNETT_MSG_HEARTBEAT = 0x03,      // Keep-alive heartbeat
    HORNETT_MSG_SYNC = 0x04,           // Time synchronization
    HORNETT_MSG_CONTROL = 0x05,        // Control commands (PTT, etc.)
    HORNETT_MSG_PING = 0x06,           // Network latency test ping
    HORNETT_MSG_PONG = 0x07,           // Network latency test pong response
} hornett_message_type_t;

// ESP-NOW event types
typedef enum {
    HORNETT_ESPNOW_SEND_CB,
    HORNETT_ESPNOW_RECV_CB,
} hornett_espnow_event_id_t;

// Send callback event
typedef struct {
    uint8_t mac_addr[ESP_NOW_ETH_ALEN];
    esp_now_send_status_t status;
} hornett_espnow_send_cb_t;

// Receive callback event
typedef struct {
    uint8_t mac_addr[ESP_NOW_ETH_ALEN];
    uint8_t *data;
    int data_len;
} hornett_espnow_recv_cb_t;

// Event union
typedef union {
    hornett_espnow_send_cb_t send_cb;
    hornett_espnow_recv_cb_t recv_cb;
} hornett_espnow_event_info_t;

// Main event structure
typedef struct {
    hornett_espnow_event_id_t id;
    hornett_espnow_event_info_t info;
} hornett_espnow_event_t;

// Hornettcom ESP-NOW message header
typedef struct {
    uint8_t msg_type;                  // Message type (hornett_message_type_t)
    uint8_t sequence;                  // Sequence number for ordering
    uint32_t timestamp_us;             // Microsecond timestamp for high precision
    uint32_t device_id;                // Unique device identifier
    uint8_t payload[0];                // Variable payload
} __attribute__((packed)) hornett_espnow_header_t;

// Audio data message structure
typedef struct {
    hornett_espnow_header_t header;
    uint8_t audio_data[HORNETT_ESPNOW_AUDIO_PAYLOAD];
} __attribute__((packed)) hornett_audio_message_t;

// Device discovery message
typedef struct {
    hornett_espnow_header_t header;
    char device_name[32];
    uint8_t device_type;               // HOST or CLIENT
    uint8_t capabilities;              // Audio codecs, features, etc.
} __attribute__((packed)) hornett_discovery_message_t;

// Function prototypes
esp_err_t hornett_espnow_init(void);
esp_err_t hornett_espnow_deinit(void);
esp_err_t hornett_espnow_send_audio_data(const uint8_t *audio_data, size_t len);
esp_err_t hornett_espnow_send_discovery(void);
esp_err_t hornett_espnow_send_heartbeat(void);
esp_err_t hornett_espnow_send_ping(void);
esp_err_t hornett_espnow_send_pong(uint32_t target_device_id, uint8_t original_sequence);
esp_err_t hornett_espnow_start_recovery_task(void);
void hornett_espnow_set_message_handler(void (*handler)(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len));

// Device role
typedef enum {
    HORNETT_DEVICE_HOST = 0,
    HORNETT_DEVICE_CLIENT = 1,
} hornett_device_role_t;

extern hornett_device_role_t hornett_device_role;

#endif // ESPNOW_HORNETT_H