/**
 * @file codecs.h
 * @brief Audio codec definitions and configuration for Hornettcom
 * 
 * Supports multiple codecs for interoperability and quality optimization:
 * - G.711 (PCMU/PCMA): Maximum compatibility, 64 kbps
 * - G.722: Wideband HD audio, 64 kbps  
 * - Opus: Variable bitrate, advanced features, 6-510 kbps
 */

#ifndef HORNETTCOM_CODECS_H
#define HORNETTCOM_CODECS_H

#include "esp_err.h"

typedef enum {
    HORNETT_CODEC_G711_PCMU = 0,  // μ-law (US/Japan)
    HORNETT_CODEC_G711_PCMA = 8,  // A-law (Europe)
    HORNETT_CODEC_G722 = 9,       // Wideband HD audio
    HORNETT_CODEC_OPUS = 111,     // Variable rate, advanced features
    HORNETT_CODEC_MAX
} hornett_codec_type_t;

typedef struct {
    hornett_codec_type_t codec;
    uint32_t sample_rate;         // Actual sampling rate
    uint32_t clock_rate;          // RTP clock rate
    uint8_t channels;
    uint32_t bitrate;             // Bits per second
    const char* sdp_name;         // SDP identifier
    const char* fmtp;             // Format parameters
} hornett_codec_config_t;

// Codec configurations following ESP-RTC and RFC standards
extern const hornett_codec_config_t hornett_codec_configs[];

/**
 * Initialize audio codec subsystem
 */
esp_err_t hornett_codec_init(void);

/**
 * Configure codec for encoding/decoding
 */
esp_err_t hornett_codec_configure(hornett_codec_type_t codec);

/**
 * Get preferred codec based on network conditions
 */
hornett_codec_type_t hornett_codec_select_optimal(void);

/**
 * Generate SDP media line for codec negotiation
 */
esp_err_t hornett_codec_generate_sdp(char* sdp_buffer, size_t buffer_size);

#endif // HORNETTCOM_CODECS_H