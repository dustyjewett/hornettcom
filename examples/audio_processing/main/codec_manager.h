/**
 * @file codec_manager.h
 * @brief Multi-codec support for audio processing
 *
 * Supports G.711 (PCMU/PCMA), G.722, and Opus codecs
 * as specified in PROJECT_PLAN.md Phase 4
 */

#pragma once

#include "esp_err.h"
#include "audio_processor.h"

#ifdef __cplusplus
extern "C" {
#endif

// Codec-specific parameters
typedef struct {
    audio_codec_t codec;
    uint32_t sample_rate;
    uint16_t frame_size;        // Samples per frame
    uint16_t encoded_size;      // Bytes per encoded frame
    uint8_t channels;           // 1=mono, 2=stereo
    uint16_t bitrate;          // kbps
} codec_params_t;

// Codec handle for encoding/decoding operations
typedef struct {
    audio_codec_t codec;
    void* encoder_state;
    void* decoder_state;
    codec_params_t params;
    bool initialized;
} codec_handle_t;

/**
 * @brief Initialize codec manager
 *
 * @param handle Codec handle to initialize
 * @param codec Codec type to use
 * @param quality Audio quality setting
 * @return esp_err_t ESP_OK on success
 */
esp_err_t codec_manager_init(codec_handle_t* handle,
                            audio_codec_t codec,
                            audio_quality_t quality);

/**
 * @brief Encode PCM audio data
 *
 * @param handle Codec handle
 * @param pcm_data Input PCM data (16-bit signed)
 * @param pcm_size Size of PCM data in bytes
 * @param encoded_data Output encoded data buffer
 * @param encoded_size Size of encoded data (in/out)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t codec_manager_encode(codec_handle_t* handle,
                              const int16_t* pcm_data,
                              size_t pcm_size,
                              uint8_t* encoded_data,
                              size_t* encoded_size);

/**
 * @brief Decode audio data to PCM
 *
 * @param handle Codec handle
 * @param encoded_data Input encoded data
 * @param encoded_size Size of encoded data in bytes
 * @param pcm_data Output PCM data buffer (16-bit signed)
 * @param pcm_size Size of PCM data (in/out)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t codec_manager_decode(codec_handle_t* handle,
                              const uint8_t* encoded_data,
                              size_t encoded_size,
                              int16_t* pcm_data,
                              size_t* pcm_size);

/**
 * @brief Get codec parameters
 *
 * @param handle Codec handle
 * @return const codec_params_t* Codec parameters (NULL if not initialized)
 */
const codec_params_t* codec_manager_get_params(const codec_handle_t* handle);

/**
 * @brief Deinitialize codec manager
 *
 * @param handle Codec handle to deinitialize
 * @return esp_err_t ESP_OK on success
 */
esp_err_t codec_manager_deinit(codec_handle_t* handle);

/**
 * @brief Get default parameters for codec
 *
 * @param codec Codec type
 * @param quality Quality setting
 * @param params Output parameters structure
 * @return esp_err_t ESP_OK on success
 */
esp_err_t codec_manager_get_default_params(audio_codec_t codec,
                                          audio_quality_t quality,
                                          codec_params_t* params);

#ifdef __cplusplus
}
#endif