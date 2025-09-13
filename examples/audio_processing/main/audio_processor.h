/**
 * @file audio_processor.h
 * @brief Audio processing framework for Hornettcom
 *
 * Phase 4: Audio Implementation
 * - Full-duplex audio processing
 * - Multiple codec support (G.711, G.722, Opus)
 * - Real-time audio pipeline
 */

#pragma once

#include "esp_err.h"
#include "esp_log.h"
#include "driver/i2s.h"

#ifdef __cplusplus
extern "C" {
#endif

// Audio configuration constants
#define AUDIO_SAMPLE_RATE_8K    8000
#define AUDIO_SAMPLE_RATE_16K   16000
#define AUDIO_SAMPLE_RATE_48K   48000
#define AUDIO_BUFFER_SIZE       1024
#define AUDIO_FRAME_SIZE        160    // 20ms @ 8kHz
#define MAX_AUDIO_DEVICES       32

// Supported audio codecs
typedef enum {
    CODEC_G711_PCMU = 0,    // μ-law, 64 kbps
    CODEC_G711_PCMA = 1,    // A-law, 64 kbps
    CODEC_G722 = 2,         // Wideband, 64 kbps
    CODEC_OPUS = 3,         // Variable 6-510 kbps
    CODEC_COUNT
} audio_codec_t;

// Audio quality settings
typedef enum {
    AUDIO_QUALITY_LOW = 0,      // 8 kHz, G.711
    AUDIO_QUALITY_STANDARD = 1, // 16 kHz, G.722
    AUDIO_QUALITY_HIGH = 2,     // 48 kHz, Opus
} audio_quality_t;

// Audio processing pipeline state
typedef struct {
    bool initialized;
    bool recording;
    bool playing;
    audio_codec_t codec;
    audio_quality_t quality;
    uint32_t sample_rate;
    size_t buffer_size;
    i2s_port_t i2s_port;
    void* codec_handle;
} audio_processor_t;

// Audio frame structure for network transmission
typedef struct {
    uint32_t sequence_number;
    uint32_t timestamp;
    audio_codec_t codec;
    uint16_t frame_size;
    uint8_t data[AUDIO_FRAME_SIZE * 2]; // Max stereo 16-bit
} audio_frame_t;

/**
 * @brief Initialize audio processing system
 *
 * @param processor Audio processor instance
 * @param codec Initial codec selection
 * @param quality Audio quality setting
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_init(audio_processor_t* processor,
                              audio_codec_t codec,
                              audio_quality_t quality);

/**
 * @brief Start audio recording (microphone input)
 *
 * @param processor Audio processor instance
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_start_recording(audio_processor_t* processor);

/**
 * @brief Start audio playback (speaker/headphone output)
 *
 * @param processor Audio processor instance
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_start_playback(audio_processor_t* processor);

/**
 * @brief Read audio frame from microphone
 *
 * @param processor Audio processor instance
 * @param frame Output audio frame
 * @param timeout_ms Read timeout in milliseconds
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_read_frame(audio_processor_t* processor,
                                    audio_frame_t* frame,
                                    uint32_t timeout_ms);

/**
 * @brief Write audio frame to speaker/headphones
 *
 * @param processor Audio processor instance
 * @param frame Input audio frame
 * @param timeout_ms Write timeout in milliseconds
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_write_frame(audio_processor_t* processor,
                                     const audio_frame_t* frame,
                                     uint32_t timeout_ms);

/**
 * @brief Stop audio processing
 *
 * @param processor Audio processor instance
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_stop(audio_processor_t* processor);

/**
 * @brief Deinitialize audio processing system
 *
 * @param processor Audio processor instance
 * @return esp_err_t ESP_OK on success
 */
esp_err_t audio_processor_deinit(audio_processor_t* processor);

/**
 * @brief Get supported codecs list
 *
 * @return const char* Comma-separated codec list
 */
const char* audio_processor_get_supported_codecs(void);

/**
 * @brief Get codec name string
 *
 * @param codec Codec type
 * @return const char* Codec name
 */
const char* audio_processor_get_codec_name(audio_codec_t codec);

#ifdef __cplusplus
}
#endif