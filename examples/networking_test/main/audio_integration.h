/**
 * @file audio_integration.h
 * @brief Audio streaming integration for ESP-NOW network
 *
 * Simplified audio implementation for real-time voice communication
 * Based on Phase 4 audio_processing framework, optimized for ESP-NOW
 */

#pragma once

#include "esp_err.h"
#include "espnow_hornett.h"

#ifdef __cplusplus
extern "C" {
#endif

// Audio configuration optimized for ESP-NOW
#define AUDIO_SAMPLE_RATE_8K    8000
#define AUDIO_FRAME_SIZE_8K     160    // 20ms @ 8kHz = 160 samples
#define AUDIO_FRAME_BYTES_8K    320    // 160 samples * 2 bytes per sample
#define AUDIO_CODEC_FRAME_SIZE  160    // G.711 encoded frame size (160 bytes)

// Audio codec types (simplified for ESP-NOW)
typedef enum {
    AUDIO_CODEC_G711_PCMU = 0,    // μ-law, 64 kbps
    AUDIO_CODEC_G711_PCMA = 1,    // A-law, 64 kbps
} audio_codec_type_t;

// Audio frame structure for ESP-NOW transmission
typedef struct {
    uint8_t codec;                              // audio_codec_type_t
    uint8_t sequence;                           // Frame sequence number
    uint16_t frame_size;                        // Size of encoded data
    uint8_t data[AUDIO_CODEC_FRAME_SIZE];      // Encoded audio data
} __attribute__((packed)) audio_frame_payload_t;

// Audio streaming configuration
typedef struct {
    bool initialized;
    bool streaming;
    audio_codec_type_t codec;
    uint32_t sample_rate;
    uint8_t audio_sequence;
    uint32_t frames_sent;
    uint32_t frames_received;
} audio_stream_config_t;

/**
 * @brief Initialize audio streaming system
 *
 * @param codec Audio codec to use
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_init(audio_codec_type_t codec);

/**
 * @brief Start audio streaming
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_start(void);

/**
 * @brief Stop audio streaming
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_stop(void);

/**
 * @brief Encode PCM audio data using G.711
 *
 * @param pcm_data Input PCM data (16-bit signed)
 * @param pcm_samples Number of PCM samples
 * @param encoded_data Output encoded data buffer
 * @param codec Codec type (PCMU or PCMA)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_encode_g711(const int16_t* pcm_data, size_t pcm_samples,
                           uint8_t* encoded_data, audio_codec_type_t codec);

/**
 * @brief Decode G.711 audio data to PCM
 *
 * @param encoded_data Input encoded data
 * @param encoded_size Size of encoded data
 * @param pcm_data Output PCM data buffer
 * @param codec Codec type (PCMU or PCMA)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_decode_g711(const uint8_t* encoded_data, size_t encoded_size,
                           int16_t* pcm_data, audio_codec_type_t codec);

/**
 * @brief Send audio frame over ESP-NOW network
 *
 * @param pcm_data PCM audio data (160 samples, 16-bit)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_send_frame(const int16_t* pcm_data);

/**
 * @brief Handle received audio frame from ESP-NOW network
 *
 * @param audio_payload Received audio frame payload
 * @param payload_size Size of payload
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_handle_frame(const audio_frame_payload_t* audio_payload, size_t payload_size);

/**
 * @brief Get audio streaming statistics
 *
 * @param config Output configuration structure with statistics
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_integration_get_stats(audio_stream_config_t* config);

/**
 * @brief Generate test audio tone for testing
 *
 * @param pcm_buffer Output PCM buffer (160 samples)
 * @param frequency Tone frequency in Hz
 * @param amplitude Amplitude (0.0 to 1.0)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_generate_test_tone(int16_t* pcm_buffer, float frequency, float amplitude);

#ifdef __cplusplus
}
#endif