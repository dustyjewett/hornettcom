/**
 * @file rtp_protocol.h  
 * @brief RTP/RTCP protocol implementation for Hornettcom mesh networking
 *
 * Based on ESP-RTC framework with mesh networking extensions.
 * Supports standard RTP payload formats and RTCP feedback for quality monitoring.
 */

#ifndef HORNETTCOM_RTP_PROTOCOL_H
#define HORNETTCOM_RTP_PROTOCOL_H

#include "esp_err.h"
#include "codecs.h"

#define HORNETT_RTP_VERSION 2
#define HORNETT_RTP_MAX_PAYLOAD 1456  // ESP-WIFI-MESH packet size limit
#define HORNETT_RTCP_INTERVAL_MS 5000  // RTCP reporting interval

typedef struct {
    uint8_t version:2;        // RTP version (2)
    uint8_t padding:1;        // Padding flag
    uint8_t extension:1;      // Extension flag
    uint8_t csrc_count:4;     // CSRC count
    uint8_t marker:1;         // Marker bit
    uint8_t payload_type:7;   // Payload type (codec)
    uint16_t sequence;        // Sequence number
    uint32_t timestamp;       // RTP timestamp
    uint32_t ssrc;           // Synchronization source
} __attribute__((packed)) hornett_rtp_header_t;

typedef struct {
    uint8_t version:2;        // RTCP version (2)
    uint8_t padding:1;        // Padding flag
    uint8_t report_count:5;   // Report count
    uint8_t packet_type;      // RTCP packet type
    uint16_t length;          // Packet length
    uint32_t ssrc;           // Sender SSRC
} __attribute__((packed)) hornett_rtcp_header_t;

typedef struct {
    uint32_t packets_sent;
    uint32_t octets_sent;
    uint32_t packets_lost;
    uint32_t jitter;
    float rtt_ms;             // Round-trip time
    uint8_t signal_level;     // RSSI-based signal strength
} hornett_rtp_stats_t;

/**
 * Initialize RTP/RTCP protocol stack
 */
esp_err_t hornett_rtp_init(void);

/**
 * Create RTP session for peer communication
 */
esp_err_t hornett_rtp_session_create(uint32_t local_ssrc, uint32_t remote_ssrc);

/**
 * Send RTP audio packet over mesh network
 */
esp_err_t hornett_rtp_send_audio(const uint8_t* audio_data, size_t data_len, 
                                 hornett_codec_type_t codec);

/**
 * Receive and process RTP audio packet
 */
esp_err_t hornett_rtp_receive_audio(uint8_t* audio_data, size_t* data_len, 
                                    hornett_codec_type_t* codec);

/**
 * Send RTCP report for quality monitoring
 */
esp_err_t hornett_rtcp_send_report(const hornett_rtp_stats_t* stats);

/**
 * Get current RTP session statistics
 */
esp_err_t hornett_rtp_get_stats(hornett_rtp_stats_t* stats);

/**
 * Handle RTP packet loss and jitter compensation
 */
esp_err_t hornett_rtp_handle_loss_compensation(void);

#endif // HORNETTCOM_RTP_PROTOCOL_H