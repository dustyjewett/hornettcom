/**
 * @file sip_signaling.h
 * @brief SIP signaling protocol for Hornettcom device discovery and session management
 *
 * Implements lightweight SIP stack for mesh intercom communication.
 * Based on ESP-RTC SIP implementation with mesh networking adaptations.
 */

#ifndef HORNETTCOM_SIP_SIGNALING_H
#define HORNETTCOM_SIP_SIGNALING_H

#include "esp_err.h"
#include "codecs.h"

#define HORNETT_SIP_MAX_URI_LEN 128
#define HORNETT_SIP_MAX_CALL_ID_LEN 64
#define HORNETT_SIP_MAX_DEVICES 32

typedef enum {
    HORNETT_SIP_IDLE,
    HORNETT_SIP_CALLING,
    HORNETT_SIP_RINGING,
    HORNETT_SIP_CONNECTED,
    HORNETT_SIP_DISCONNECTING
} hornett_sip_state_t;

typedef enum {
    HORNETT_SIP_METHOD_INVITE,
    HORNETT_SIP_METHOD_ACK,
    HORNETT_SIP_METHOD_BYE,
    HORNETT_SIP_METHOD_CANCEL,
    HORNETT_SIP_METHOD_OPTIONS,
    HORNETT_SIP_METHOD_REGISTER
} hornett_sip_method_t;

typedef struct {
    char device_id[32];           // Unique device identifier
    char display_name[64];        // Human-readable name
    uint8_t mac_address[6];       // MAC address for mesh routing
    hornett_codec_type_t supported_codecs[HORNETT_CODEC_MAX];
    int8_t signal_strength;       // RSSI value
    uint32_t last_seen;          // Timestamp of last activity
} hornett_device_info_t;

typedef struct {
    char call_id[HORNETT_SIP_MAX_CALL_ID_LEN];
    char local_uri[HORNETT_SIP_MAX_URI_LEN]; 
    char remote_uri[HORNETT_SIP_MAX_URI_LEN];
    hornett_sip_state_t state;
    hornett_codec_type_t negotiated_codec;
    uint32_t local_rtp_port;
    uint32_t remote_rtp_port;
} hornett_sip_session_t;

/**
 * Initialize SIP signaling subsystem
 */
esp_err_t hornett_sip_init(const char* device_name);

/**
 * Start device discovery and registration
 */
esp_err_t hornett_sip_start_discovery(void);

/**
 * Get list of discovered devices in mesh network
 */
esp_err_t hornett_sip_get_devices(hornett_device_info_t* devices, size_t* count);

/**
 * Initiate call to target device
 */
esp_err_t hornett_sip_invite(const char* target_device_id, hornett_sip_session_t* session);

/**
 * Accept incoming call
 */
esp_err_t hornett_sip_accept_call(hornett_sip_session_t* session);

/**
 * Terminate active call
 */
esp_err_t hornett_sip_terminate_call(hornett_sip_session_t* session);

/**
 * Generate SDP offer for codec negotiation
 */
esp_err_t hornett_sip_generate_sdp_offer(char* sdp_buffer, size_t buffer_size,
                                         const hornett_codec_type_t* supported_codecs);

/**
 * Process SDP answer and extract codec selection
 */
esp_err_t hornett_sip_process_sdp_answer(const char* sdp, hornett_codec_type_t* selected_codec);

/**
 * Handle incoming SIP message
 */
esp_err_t hornett_sip_handle_message(const uint8_t* message, size_t message_len);

/**
 * Periodic maintenance for device discovery and session management
 */
esp_err_t hornett_sip_maintain_sessions(void);

#endif // HORNETTCOM_SIP_SIGNALING_H