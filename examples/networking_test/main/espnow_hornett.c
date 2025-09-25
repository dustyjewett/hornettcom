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
#include "freertos/semphr.h"
#include "espnow_hornett.h"

// Math utility macros
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

static const char *TAG = "HORNETT_ESPNOW";

// Send synchronization
static SemaphoreHandle_t send_mutex = NULL;
static SemaphoreHandle_t send_complete_semaphore = NULL;
static volatile esp_now_send_status_t last_send_status;

// Dynamic backpressure management
static uint32_t consecutive_no_mem_errors = 0;
static int64_t last_no_mem_time = 0;
static uint32_t current_backpressure_delay_ms = 2; // Start with 2ms minimal delay (QuickESPNow strategy)

// Peer management - Optimized for Phase 5: 5-device network
#define MAX_PEERS 10
#define EXPECTED_NETWORK_SIZE 5                   // Target network size for discovery optimization
#define DISCOVERY_TIMEOUT_US 15000000            // 15 second discovery timeout for 5 devices
// ITERATION 2: Circuit breaker and health management constants
#define CIRCUIT_BREAKER_FAILURE_THRESHOLD 5      // Break after 5 consecutive failures
#define CIRCUIT_BREAKER_TIMEOUT_MS 10000         // 10 second timeout before retry
#define PEER_HEALTH_MIN_SCORE 20                 // Minimum score to consider peer healthy
#define MESSAGE_PRIORITY_AUDIO 3                 // Highest priority
#define MESSAGE_PRIORITY_HEARTBEAT 2             // Medium priority
#define MESSAGE_PRIORITY_DISCOVERY 1             // Lowest priority
// ITERATION 2: Enhanced peer health tracking
typedef struct {
    uint8_t mac[ESP_NOW_ETH_ALEN];
    uint32_t device_id;
    hornett_device_role_t role;
    uint32_t last_seen_us;
    bool is_active;
    // Iteration 2: Enhanced health tracking
    uint32_t send_failures;          // Total send failures to this peer
    uint32_t consecutive_failures;   // Current consecutive failure streak
    uint32_t total_sends;           // Total send attempts to this peer
    int64_t last_failure_time;      // Last failure timestamp for recovery detection
    bool circuit_broken;            // Circuit breaker: temporarily skip this peer
    int64_t circuit_break_time;     // When circuit was broken
    uint8_t health_score;           // 0-100 health score (higher = better)
} hornett_peer_t;

static hornett_peer_t peer_list[MAX_PEERS];
static uint8_t peer_count = 0;
static bool discovery_active = false;
static int64_t discovery_start_time = 0;

// Global variables
static void (*message_handler)(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len) = NULL;
static uint8_t current_sequence = 0;
static uint32_t device_id = 0;

// Broadcast MAC address (FF:FF:FF:FF:FF:FF)
uint8_t hornett_broadcast_mac[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Device role (set dynamically during discovery)
hornett_device_role_t hornett_device_role = HORNETT_DEVICE_CLIENT;

// Forward declarations
static void hornett_espnow_send_cb(const esp_now_send_info_t *tx_info, esp_now_send_status_t status);
static void hornett_espnow_recv_cb(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len);
static esp_err_t add_peer_if_new(const uint8_t *mac, uint32_t peer_device_id, hornett_device_role_t role);
static void start_discovery_process(void);
static void assign_device_role(void);

// ITERATION 2: Enhanced peer health management functions
static void update_peer_health(hornett_peer_t *peer, bool send_success);
static bool is_peer_circuit_broken(const hornett_peer_t *peer);
static void try_circuit_recovery(hornett_peer_t *peer);
static uint8_t calculate_message_priority(hornett_message_type_t msg_type);
static hornett_peer_t* select_best_peer_for_transmission(void);

/**
 * Add peer if not already in list and configure ESP-NOW peer
 */
static esp_err_t add_peer_if_new(const uint8_t *mac, uint32_t peer_device_id, hornett_device_role_t role)
{
    // Check if peer already exists
    for (int i = 0; i < peer_count; i++) {
        if (memcmp(peer_list[i].mac, mac, ESP_NOW_ETH_ALEN) == 0) {
            // Update existing peer
            peer_list[i].last_seen_us = (uint32_t)esp_timer_get_time();
            peer_list[i].role = role;
            peer_list[i].is_active = true;
            // ITERATION 2: Try circuit recovery on peer update
            try_circuit_recovery(&peer_list[i]);
            ESP_LOGD(TAG, "🔄 Updated peer " MACSTR " (ID: 0x%08X)", MAC2STR(mac), peer_device_id);
            return ESP_OK;
        }
    }

    // Add new peer if space available
    if (peer_count < MAX_PEERS) {
        memcpy(peer_list[peer_count].mac, mac, ESP_NOW_ETH_ALEN);
        peer_list[peer_count].device_id = peer_device_id;
        peer_list[peer_count].role = role;
        peer_list[peer_count].last_seen_us = (uint32_t)esp_timer_get_time();
        peer_list[peer_count].is_active = true;
        // ITERATION 2: Initialize health tracking fields
        peer_list[peer_count].send_failures = 0;
        peer_list[peer_count].consecutive_failures = 0;
        peer_list[peer_count].total_sends = 0;
        peer_list[peer_count].last_failure_time = 0;
        peer_list[peer_count].circuit_broken = false;
        peer_list[peer_count].circuit_break_time = 0;
        peer_list[peer_count].health_score = 100; // Start with perfect health

        // Add ESP-NOW peer for direct communication
        esp_now_peer_info_t peer_info;
        memset(&peer_info, 0, sizeof(esp_now_peer_info_t));
        memcpy(peer_info.peer_addr, mac, ESP_NOW_ETH_ALEN);
        peer_info.channel = HORNETT_ESPNOW_CHANNEL;
        peer_info.ifidx = HORNETT_WIFI_IF;
        peer_info.encrypt = false;

        esp_err_t ret = esp_now_add_peer(&peer_info);
        if (ret == ESP_OK) {
            peer_count++;
            ESP_LOGI(TAG, "✅ Added peer " MACSTR " (ID: 0x%08X, Role: %s)",
                    MAC2STR(mac), peer_device_id,
                    role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT");
        } else {
            ESP_LOGW(TAG, "❌ Failed to add ESP-NOW peer " MACSTR ": %s", MAC2STR(mac), esp_err_to_name(ret));
        }
        return ret;
    } else {
        ESP_LOGW(TAG, "⚠️ Peer list full, cannot add " MACSTR, MAC2STR(mac));
        return ESP_ERR_NO_MEM;
    }
}

/**
 * Check if discovery should timeout and assign roles
 * Enhanced for Phase 5: 5-device network optimization
 */
void hornett_espnow_check_discovery_timeout(void)
{
    if (!discovery_active) {
        return;
    }

    int64_t elapsed_time = esp_timer_get_time() - discovery_start_time;

    // Early role assignment if we have the expected network size
    if (peer_count >= (EXPECTED_NETWORK_SIZE - 1) && elapsed_time > 3000000) { // 3 seconds minimum
        discovery_active = false;
        assign_device_role();
        ESP_LOGI(TAG, "🏁 Early discovery completion. Found %d/%d expected peers. Role: %s",
                peer_count, EXPECTED_NETWORK_SIZE - 1,
                hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT");
    }
    // Timeout-based completion
    else if (elapsed_time > DISCOVERY_TIMEOUT_US) {
        discovery_active = false;
        assign_device_role();
        ESP_LOGI(TAG, "🏁 Discovery timeout. Final role: %s with %d/%d peers",
                hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT",
                peer_count, EXPECTED_NETWORK_SIZE - 1);
    }
}

/**
 * Start discovery process - send discovery broadcasts
 */
static void start_discovery_process(void)
{
    ESP_LOGI(TAG, "🔍 Starting device discovery process");
    discovery_active = true;
    discovery_start_time = esp_timer_get_time();

    // Send initial discovery broadcast
    hornett_espnow_send_discovery();
}

/**
 * Assign device role based on discovered peers
 * Device with lowest MAC address becomes HOST, others become CLIENT
 */
static void assign_device_role(void)
{
    uint8_t my_mac[6];
    esp_wifi_get_mac(HORNETT_WIFI_IF, my_mac);

    // Start with assumption we are HOST
    hornett_device_role = HORNETT_DEVICE_HOST;

    // Check if any peer has a lower MAC address
    for (int i = 0; i < peer_count; i++) {
        if (peer_list[i].is_active) {
            // Compare MAC addresses byte by byte
            int cmp = memcmp(my_mac, peer_list[i].mac, ESP_NOW_ETH_ALEN);
            if (cmp > 0) {
                // We have higher MAC, this peer should be HOST
                hornett_device_role = HORNETT_DEVICE_CLIENT;
                ESP_LOGI(TAG, "🎤 Assigned role: CLIENT (peer " MACSTR " has lower MAC)", MAC2STR(peer_list[i].mac));
                return;
            }
        }
    }

    ESP_LOGI(TAG, "🎧 Assigned role: HOST (lowest MAC address)");
}

// ITERATION 2: Enhanced peer health management implementations
/**
 * Update peer health based on send success/failure
 */
static void update_peer_health(hornett_peer_t *peer, bool send_success)
{
    peer->total_sends++;

    if (send_success) {
        // Reset consecutive failure counter on success
        peer->consecutive_failures = 0;
        // Gradually improve health score (capped at 100)
        if (peer->health_score < 100) {
            peer->health_score = MIN(100, peer->health_score + 2);
        }
    } else {
        peer->send_failures++;
        peer->consecutive_failures++;
        peer->last_failure_time = esp_timer_get_time();

        // Decrease health score more aggressively for failures
        peer->health_score = MAX(0, peer->health_score - 5);

        // Check if circuit should be broken
        if (peer->consecutive_failures >= CIRCUIT_BREAKER_FAILURE_THRESHOLD && !peer->circuit_broken) {
            peer->circuit_broken = true;
            peer->circuit_break_time = esp_timer_get_time();
            ESP_LOGW(TAG, "🚫 Circuit breaker activated for peer " MACSTR " after %d failures",
                    MAC2STR(peer->mac), peer->consecutive_failures);
        }
    }
}

/**
 * Check if peer's circuit breaker is active
 */
static bool is_peer_circuit_broken(const hornett_peer_t *peer)
{
    return peer->circuit_broken;
}

/**
 * Try to recover a peer's circuit breaker after timeout
 */
static void try_circuit_recovery(hornett_peer_t *peer)
{
    if (peer->circuit_broken) {
        int64_t current_time = esp_timer_get_time();
        if ((current_time - peer->circuit_break_time) > (CIRCUIT_BREAKER_TIMEOUT_MS * 1000)) {
            peer->circuit_broken = false;
            peer->consecutive_failures = 0;
            peer->health_score = 50; // Start with moderate health
            ESP_LOGI(TAG, "🔄 Circuit breaker reset for peer " MACSTR " - attempting recovery",
                    MAC2STR(peer->mac));
        }
    }
}

/**
 * Calculate message priority based on type
 */
static uint8_t calculate_message_priority(hornett_message_type_t msg_type)
{
    switch (msg_type) {
        case HORNETT_MSG_AUDIO_DATA:
            return MESSAGE_PRIORITY_AUDIO;
        case HORNETT_MSG_HEARTBEAT:
            return MESSAGE_PRIORITY_HEARTBEAT;
        case HORNETT_MSG_DISCOVERY:
        case HORNETT_MSG_PING:
        case HORNETT_MSG_PONG:
            return MESSAGE_PRIORITY_DISCOVERY;
        default:
            return MESSAGE_PRIORITY_DISCOVERY;
    }
}

/**
 * Select the best peer for transmission based on health scores
 */
static hornett_peer_t* select_best_peer_for_transmission(void)
{
    hornett_peer_t *best_peer = NULL;
    uint8_t best_score = 0;

    for (int i = 0; i < peer_count; i++) {
        if (!peer_list[i].is_active || is_peer_circuit_broken(&peer_list[i])) {
            continue;
        }

        if (peer_list[i].health_score > best_score) {
            best_score = peer_list[i].health_score;
            best_peer = &peer_list[i];
        }
    }

    return best_peer;
}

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

    // Store result for sender
    last_send_status = status;

    // Process directly instead of queuing to avoid overflow
    if (status == ESP_NOW_SEND_SUCCESS) {
        ESP_LOGV(TAG, "✅ Send success to " MACSTR, MAC2STR(tx_info->des_addr));
    } else {
        ESP_LOGD(TAG, "❌ Send failed to " MACSTR ", status: %d",
                MAC2STR(tx_info->des_addr), status);
    }

    // ITERATION 2: Update peer health based on send result
    // Skip health updates for broadcast messages
    if (memcmp(tx_info->des_addr, hornett_broadcast_mac, ESP_NOW_ETH_ALEN) != 0) {
        for (int i = 0; i < peer_count; i++) {
            if (memcmp(peer_list[i].mac, tx_info->des_addr, ESP_NOW_ETH_ALEN) == 0) {
                update_peer_health(&peer_list[i], status == ESP_NOW_SEND_SUCCESS);
                break;
            }
        }
    }

    // Signal send completion to unblock waiting sender
    if (send_complete_semaphore != NULL) {
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;
        xSemaphoreGiveFromISR(send_complete_semaphore, &xHigherPriorityTaskWoken);
        if (xHigherPriorityTaskWoken == pdTRUE) {
            portYIELD_FROM_ISR();
        }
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

        // Handle discovery messages for automatic peer addition
        if (header->msg_type == HORNETT_MSG_DISCOVERY && len >= sizeof(hornett_discovery_message_t)) {
            const hornett_discovery_message_t *disc_msg = (const hornett_discovery_message_t *)data;
            ESP_LOGI(TAG, "🔍 Discovery from %s (ID: 0x%08X, Role: %s)",
                    disc_msg->device_name, disc_msg->header.device_id,
                    disc_msg->device_type == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT");

            // Add peer automatically
            add_peer_if_new(rx_info->src_addr, disc_msg->header.device_id, disc_msg->device_type);

            // If we're in discovery mode, send response but don't assign roles yet
            if (discovery_active) {
                // Send our own discovery response
                hornett_espnow_send_discovery();

                // End discovery after 10 seconds and THEN assign roles
                if ((esp_timer_get_time() - discovery_start_time) > 10000000) {
                    discovery_active = false;
                    // Now assign final roles based on all discovered peers
                    assign_device_role();
                    ESP_LOGI(TAG, "🏁 Discovery process completed. Final role: %s with %d peers",
                            hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT", peer_count);
                }
            }
        }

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

    ESP_LOGI(TAG, "📱 Device ready for discovery - Device ID: 0x%08X", device_id);

    // Initialize peer list
    memset(peer_list, 0, sizeof(peer_list));
    peer_count = 0;

    // Initialize send synchronization semaphores
    send_mutex = xSemaphoreCreateMutex();
    send_complete_semaphore = xSemaphoreCreateBinary();
    if (send_mutex == NULL || send_complete_semaphore == NULL) {
        ESP_LOGE(TAG, "Failed to create ESP-NOW send synchronization semaphores");
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "🔒 Send synchronization initialized for callback-based flow control");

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
    ESP_LOGI(TAG, "🌐 Broadcast peer added for discovery");

    // Note: ESP-NOW task removed - callbacks processed directly for efficiency

    ESP_LOGI(TAG, "✅ Hornettcom ESP-NOW initialized successfully");

    // Start discovery process to find peers and assign roles
    start_discovery_process();

    return ESP_OK;
}

/**
 * Deinitialize ESP-NOW
 */
esp_err_t hornett_espnow_deinit(void)
{
    ESP_LOGI(TAG, "🔌 Deinitializing ESP-NOW");
    esp_now_deinit();

    // Clean up semaphores
    if (send_mutex != NULL) {
        vSemaphoreDelete(send_mutex);
        send_mutex = NULL;
    }
    if (send_complete_semaphore != NULL) {
        vSemaphoreDelete(send_complete_semaphore);
        send_complete_semaphore = NULL;
    }

    return ESP_OK;
}

/**
 * Send audio data via ESP-NOW with proper callback synchronization and rate limiting
 * Follows ESP-IDF best practice: wait for previous transmission to complete
 */
esp_err_t hornett_espnow_send_audio_data(const uint8_t *audio_data, size_t len)
{
    if (!audio_data || len == 0 || len > HORNETT_ESPNOW_AUDIO_PAYLOAD) {
        return ESP_ERR_INVALID_ARG;
    }

    // Iteration 2: Priority-based backpressure for audio messages (highest priority)
    // Audio gets longer timeout to ensure real-time performance
    int priority_timeout_ms = calculate_message_priority(HORNETT_MSG_AUDIO_DATA);

    // Wait for any previous transmission to complete first (proper backpressure)
    // This prevents buffer overflow by throttling send rate to ESP-NOW capacity
    if (xSemaphoreTake(send_mutex, pdMS_TO_TICKS(priority_timeout_ms)) != pdTRUE) {
        ESP_LOGD(TAG, "Send rate limited - previous transmission still active (audio priority: %dms)", priority_timeout_ms);
        return ESP_ERR_ESPNOW_NO_MEM; // Signal backpressure to caller
    }

    esp_err_t result = ESP_OK;

    // Create audio message
    hornett_audio_message_t msg;
    msg.header.msg_type = HORNETT_MSG_AUDIO_DATA;
    msg.header.sequence = current_sequence++;
    msg.header.timestamp_us = (uint32_t)esp_timer_get_time();
    msg.header.device_id = device_id;

    memcpy(msg.audio_data, audio_data, len);
    size_t total_len = sizeof(hornett_espnow_header_t) + len;

    // Iteration 2: Circuit breaker integration - select best peer for transmission
    hornett_peer_t* best_peer = select_best_peer_for_transmission();

    // Send with guaranteed buffer availability due to rate limiting above
    esp_err_t ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, total_len);

    // Iteration 2: Basic peer health tracking (simplified for initial implementation)
    if (best_peer != NULL) {
        best_peer->total_sends++;

        if (ret != ESP_OK) {
            best_peer->send_failures++;
            best_peer->consecutive_failures++;
            best_peer->last_failure_time = esp_timer_get_time();

            // Break circuit if too many consecutive failures
            if (best_peer->consecutive_failures >= CIRCUIT_BREAKER_FAILURE_THRESHOLD) {
                best_peer->circuit_broken = true;
                best_peer->circuit_break_time = esp_timer_get_time();
                ESP_LOGW(TAG, "Circuit breaker activated for peer 0x%08X after %u failures",
                         best_peer->device_id, best_peer->consecutive_failures);
            }

            update_peer_health(best_peer, false);
        }
    }

    if (ret == ESP_OK) {
        // Wait for send callback completion (max 100ms to handle congested networks)
        if (xSemaphoreTake(send_complete_semaphore, pdMS_TO_TICKS(100)) == pdTRUE) {
            // Check callback result and update peer health
            if (last_send_status != ESP_NOW_SEND_SUCCESS) {
                ESP_LOGD(TAG, "Send callback reported failure: %d", last_send_status);
                result = ESP_FAIL;

                // Update peer health for callback failure
                if (best_peer != NULL) {
                    best_peer->send_failures++;
                    best_peer->consecutive_failures++;
                    update_peer_health(best_peer, false);
                }
            } else {
                // Success - reset consecutive failures for this peer
                if (best_peer != NULL) {
                    best_peer->consecutive_failures = 0;
                    update_peer_health(best_peer, true);
                }
            }
            // Successfully sent - release mutex immediately
        } else {
            ESP_LOGW(TAG, "Send callback timeout - ESP-NOW transmission stalled");
            result = ESP_ERR_TIMEOUT;

            // Update peer health for timeout
            if (best_peer != NULL) {
                best_peer->send_failures++;
                best_peer->consecutive_failures++;
                update_peer_health(best_peer, false);
            }
        }
    } else {
        ESP_LOGW(TAG, "esp_now_send failed immediately: %s", esp_err_to_name(ret));
        result = ret;

        // ENHANCED FIX: Dynamic backpressure with exponential backoff
        if (ret == ESP_ERR_ESPNOW_NO_MEM) {
            int64_t current_time = esp_timer_get_time();

            // Track consecutive ESP_ERR_ESPNOW_NO_MEM errors for exponential backoff
            if (current_time - last_no_mem_time < 500000) { // Within 500ms of last error
                consecutive_no_mem_errors++;
                // Exponential backoff: 50ms -> 100ms -> 200ms -> 400ms (max)
                current_backpressure_delay_ms = 50 << (consecutive_no_mem_errors > 3 ? 3 : consecutive_no_mem_errors);
            } else {
                // Reset if errors are spaced out (system recovering)
                consecutive_no_mem_errors = 1;
                current_backpressure_delay_ms = 2; // Reset to minimal delay (QuickESPNow strategy)
            }

            last_no_mem_time = current_time;

            ESP_LOGI(TAG, "⏳ ESP-NOW buffer exhausted (#%d) - applying %dms exponential backpressure delay",
                    consecutive_no_mem_errors, current_backpressure_delay_ms);

            // Hold the mutex for calculated delay to throttle transmission rate
            // This prevents the fast retry loop that causes continuous buffer overflow
            vTaskDelay(pdMS_TO_TICKS(current_backpressure_delay_ms));
        } else if (ret == ESP_OK) {
            // Reset backpressure tracking on successful send
            if (consecutive_no_mem_errors > 0) {
                ESP_LOGI(TAG, "✅ ESP-NOW transmission recovered - resetting backpressure (was %dms)",
                        current_backpressure_delay_ms);
                consecutive_no_mem_errors = 0;
                current_backpressure_delay_ms = 2; // Reset to minimal delay (QuickESPNow strategy)
            }
        }
    }

    xSemaphoreGive(send_mutex);
    return result;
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

    // Iteration 2: Priority-based timeout for discovery messages (low priority)
    int priority_timeout_ms = calculate_message_priority(HORNETT_MSG_DISCOVERY);

    // Send with callback synchronization for discovery messages
    if (xSemaphoreTake(send_mutex, pdMS_TO_TICKS(priority_timeout_ms)) != pdTRUE) {
        ESP_LOGW(TAG, "Send mutex timeout for discovery (priority timeout: %dms)", priority_timeout_ms);
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
    esp_err_t result = ret;

    if (ret == ESP_OK) {
        // Wait for send callback completion
        if (xSemaphoreTake(send_complete_semaphore, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (last_send_status == ESP_NOW_SEND_SUCCESS) {
                ESP_LOGI(TAG, "🔍 Discovery sent: %s (%s)",
                        msg.device_name,
                        (hornett_device_role == HORNETT_DEVICE_HOST) ? "HOST" : "CLIENT");
            } else {
                ESP_LOGD(TAG, "Discovery send callback failed: %d", last_send_status);
                result = ESP_FAIL;
            }
        } else {
            ESP_LOGW(TAG, "Discovery send callback timeout");
            result = ESP_ERR_TIMEOUT;
        }
    } else {
        ESP_LOGD(TAG, "Discovery send failed immediately: %s", esp_err_to_name(ret));
    }

    xSemaphoreGive(send_mutex);
    return result;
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

    // Iteration 2: Priority-based retry logic for heartbeat messages (medium priority)
    // Heartbeat gets fewer retries and shorter delays than audio but more than discovery
    int priority_timeout_ms = calculate_message_priority(HORNETT_MSG_HEARTBEAT);
    esp_err_t ret;
    int retry_count = 0;
    const int max_retries = 2; // Reduced retries for heartbeat vs audio

    do {
        ret = esp_now_send(hornett_broadcast_mac, (uint8_t *)&msg, sizeof(msg));
        if (ret == ESP_ERR_ESPNOW_NO_MEM) {
            ESP_LOGD(TAG, "ESP-NOW out of memory (heartbeat), retrying... (%d/%d) priority: %dms",
                    retry_count + 1, max_retries, priority_timeout_ms);
            vTaskDelay(pdMS_TO_TICKS(priority_timeout_ms / 10)); // Shorter delay based on priority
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
 * Iteration 2: Circuit breaker recovery task
 * Periodically checks for broken circuits and attempts recovery
 */
static void circuit_breaker_recovery_task(void *pvParameters)
{
    ESP_LOGI(TAG, "🔄 Circuit breaker recovery task started");

    while (true) {
        // TODO: Implement full peer tracking and recovery system
        // For now, this is a placeholder for circuit breaker recovery
        ESP_LOGD(TAG, "🔄 Circuit breaker recovery check (simplified implementation)");

        // Check every 5 seconds for recovery opportunities
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

/**
 * Initialize circuit breaker recovery task
 */
esp_err_t hornett_espnow_start_recovery_task()
{
    BaseType_t ret = xTaskCreate(
        circuit_breaker_recovery_task,
        "circuit_recovery",
        2048,                    // Small stack for simple recovery logic
        NULL,
        1,                       // Low priority background task
        NULL
    );

    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create circuit breaker recovery task");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "✅ Circuit breaker recovery task created successfully");
    return ESP_OK;
}

/**
 * Set message handler callback
 */
void hornett_espnow_set_message_handler(void (*handler)(const hornett_espnow_header_t *header, const uint8_t *payload, size_t payload_len))
{
    message_handler = handler;
    ESP_LOGI(TAG, "📬 Message handler %s", handler ? "registered" : "cleared");
}