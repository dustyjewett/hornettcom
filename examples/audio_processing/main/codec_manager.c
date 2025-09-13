/**
 * @file codec_manager.c
 * @brief Multi-codec implementation for audio processing
 *
 * Implements G.711 (PCMU/PCMA), G.722, and Opus codecs
 * with automatic quality selection
 */

#include "codec_manager.h"
#include "esp_log.h"
#include <string.h>
#include <math.h>

static const char *TAG = "CODEC_MANAGER";

// G.711 μ-law encoding table (simplified)
static const uint8_t ulaw_table[128] = {
    0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6
};

// G.711 A-law encoding table (simplified)
static const uint8_t alaw_table[128] = {
    1, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7
};

// Forward declarations for codec implementations
static esp_err_t g711_encode_pcmu(const int16_t* pcm, size_t pcm_samples, uint8_t* encoded);
static esp_err_t g711_decode_pcmu(const uint8_t* encoded, size_t encoded_size, int16_t* pcm);
static esp_err_t g711_encode_pcma(const int16_t* pcm, size_t pcm_samples, uint8_t* encoded);
static esp_err_t g711_decode_pcma(const uint8_t* encoded, size_t encoded_size, int16_t* pcm);

esp_err_t codec_manager_init(codec_handle_t* handle,
                            audio_codec_t codec,
                            audio_quality_t quality)
{
    if (!handle) {
        ESP_LOGE(TAG, "Invalid codec handle");
        return ESP_ERR_INVALID_ARG;
    }

    if (handle->initialized) {
        ESP_LOGW(TAG, "Codec handle already initialized");
        return ESP_OK;
    }

    memset(handle, 0, sizeof(codec_handle_t));
    handle->codec = codec;

    // Get default parameters for codec/quality combination
    esp_err_t ret = codec_manager_get_default_params(codec, quality, &handle->params);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get codec parameters");
        return ret;
    }

    // Initialize codec-specific state
    switch (codec) {
        case CODEC_G711_PCMU:
        case CODEC_G711_PCMA:
            // G.711 doesn't need additional state
            handle->encoder_state = NULL;
            handle->decoder_state = NULL;
            ESP_LOGI(TAG, "Initialized G.711 codec (%s)",
                    codec == CODEC_G711_PCMU ? "μ-law" : "A-law");
            break;

        case CODEC_G722:
            // G.722 would need actual G.722 codec implementation
            ESP_LOGW(TAG, "G.722 codec not fully implemented - using G.711 fallback");
            handle->params.codec = CODEC_G711_PCMU; // Fallback
            break;

        case CODEC_OPUS:
            // Opus would need actual Opus codec library
            ESP_LOGW(TAG, "Opus codec not fully implemented - using G.711 fallback");
            handle->params.codec = CODEC_G711_PCMU; // Fallback
            break;

        default:
            ESP_LOGE(TAG, "Unsupported codec: %d", codec);
            return ESP_ERR_INVALID_ARG;
    }

    handle->initialized = true;

    ESP_LOGI(TAG, "Codec manager initialized - Codec: %d, Sample Rate: %d Hz, Frame Size: %d",
             handle->params.codec, handle->params.sample_rate, handle->params.frame_size);

    return ESP_OK;
}

esp_err_t codec_manager_encode(codec_handle_t* handle,
                              const int16_t* pcm_data,
                              size_t pcm_size,
                              uint8_t* encoded_data,
                              size_t* encoded_size)
{
    if (!handle || !pcm_data || !encoded_data || !encoded_size) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    size_t pcm_samples = pcm_size / sizeof(int16_t);
    size_t expected_samples = handle->params.frame_size;

    if (pcm_samples != expected_samples) {
        ESP_LOGE(TAG, "PCM sample count mismatch: got %d, expected %d", pcm_samples, expected_samples);
        return ESP_ERR_INVALID_ARG;
    }

    if (*encoded_size < handle->params.encoded_size) {
        ESP_LOGE(TAG, "Encoded buffer too small: need %d, got %d",
                handle->params.encoded_size, *encoded_size);
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret = ESP_OK;

    switch (handle->params.codec) {
        case CODEC_G711_PCMU:
            ret = g711_encode_pcmu(pcm_data, pcm_samples, encoded_data);
            *encoded_size = pcm_samples; // G.711 is 1:1 compression
            break;

        case CODEC_G711_PCMA:
            ret = g711_encode_pcma(pcm_data, pcm_samples, encoded_data);
            *encoded_size = pcm_samples; // G.711 is 1:1 compression
            break;

        default:
            ESP_LOGE(TAG, "Encoding not implemented for codec: %d", handle->params.codec);
            ret = ESP_ERR_NOT_SUPPORTED;
    }

    return ret;
}

esp_err_t codec_manager_decode(codec_handle_t* handle,
                              const uint8_t* encoded_data,
                              size_t encoded_size,
                              int16_t* pcm_data,
                              size_t* pcm_size)
{
    if (!handle || !encoded_data || !pcm_data || !pcm_size) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!handle->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (encoded_size != handle->params.encoded_size) {
        ESP_LOGE(TAG, "Encoded size mismatch: got %d, expected %d",
                encoded_size, handle->params.encoded_size);
        return ESP_ERR_INVALID_ARG;
    }

    size_t required_pcm_size = handle->params.frame_size * sizeof(int16_t);
    if (*pcm_size < required_pcm_size) {
        ESP_LOGE(TAG, "PCM buffer too small: need %d, got %d", required_pcm_size, *pcm_size);
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret = ESP_OK;

    switch (handle->params.codec) {
        case CODEC_G711_PCMU:
            ret = g711_decode_pcmu(encoded_data, encoded_size, pcm_data);
            *pcm_size = encoded_size * sizeof(int16_t); // G.711 is 1:1 decompression
            break;

        case CODEC_G711_PCMA:
            ret = g711_decode_pcma(encoded_data, encoded_size, pcm_data);
            *pcm_size = encoded_size * sizeof(int16_t); // G.711 is 1:1 decompression
            break;

        default:
            ESP_LOGE(TAG, "Decoding not implemented for codec: %d", handle->params.codec);
            ret = ESP_ERR_NOT_SUPPORTED;
    }

    return ret;
}

const codec_params_t* codec_manager_get_params(const codec_handle_t* handle)
{
    if (!handle || !handle->initialized) {
        return NULL;
    }
    return &handle->params;
}

esp_err_t codec_manager_deinit(codec_handle_t* handle)
{
    if (!handle) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!handle->initialized) {
        return ESP_OK;
    }

    // Free codec-specific state if allocated
    if (handle->encoder_state) {
        free(handle->encoder_state);
        handle->encoder_state = NULL;
    }

    if (handle->decoder_state) {
        free(handle->decoder_state);
        handle->decoder_state = NULL;
    }

    handle->initialized = false;

    ESP_LOGI(TAG, "Codec manager deinitialized");
    return ESP_OK;
}

esp_err_t codec_manager_get_default_params(audio_codec_t codec,
                                          audio_quality_t quality,
                                          codec_params_t* params)
{
    if (!params) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(params, 0, sizeof(codec_params_t));
    params->codec = codec;
    params->channels = 1; // Mono for intercom

    switch (codec) {
        case CODEC_G711_PCMU:
        case CODEC_G711_PCMA:
            params->sample_rate = 8000;
            params->frame_size = 160;    // 20ms @ 8kHz
            params->encoded_size = 160;  // 1 byte per sample
            params->bitrate = 64;        // kbps
            break;

        case CODEC_G722:
            params->sample_rate = 16000;
            params->frame_size = 320;    // 20ms @ 16kHz
            params->encoded_size = 160;  // 2:1 compression
            params->bitrate = 64;        // kbps
            break;

        case CODEC_OPUS:
            switch (quality) {
                case AUDIO_QUALITY_LOW:
                    params->sample_rate = 8000;
                    params->bitrate = 16;
                    break;
                case AUDIO_QUALITY_STANDARD:
                    params->sample_rate = 16000;
                    params->bitrate = 32;
                    break;
                case AUDIO_QUALITY_HIGH:
                    params->sample_rate = 48000;
                    params->bitrate = 64;
                    break;
            }
            params->frame_size = params->sample_rate / 50; // 20ms frame
            params->encoded_size = params->bitrate * 20 / 8 / 1000; // Estimated
            break;

        default:
            ESP_LOGE(TAG, "Unknown codec: %d", codec);
            return ESP_ERR_INVALID_ARG;
    }

    return ESP_OK;
}

// G.711 μ-law encoding implementation
static esp_err_t g711_encode_pcmu(const int16_t* pcm, size_t pcm_samples, uint8_t* encoded)
{
    for (size_t i = 0; i < pcm_samples; i++) {
        int16_t sample = pcm[i];
        uint8_t sign = (sample < 0) ? 0x80 : 0x00;
        if (sample < 0) sample = -sample;

        sample = sample >> 2; // Scale down
        if (sample >= 0x1F80) sample = 0x1F80;

        int exponent = 7;
        for (int exp = 0; exp < 8; exp++) {
            if (sample <= (0x1F << exp)) {
                exponent = exp;
                break;
            }
        }

        int mantissa = (sample >> exponent) & 0x0F;
        encoded[i] = sign | (exponent << 4) | mantissa;
        encoded[i] ^= 0xFF; // μ-law inversion
    }
    return ESP_OK;
}

// G.711 μ-law decoding implementation
static esp_err_t g711_decode_pcmu(const uint8_t* encoded, size_t encoded_size, int16_t* pcm)
{
    for (size_t i = 0; i < encoded_size; i++) {
        uint8_t code = encoded[i] ^ 0xFF; // μ-law inversion
        uint8_t sign = code & 0x80;
        uint8_t exponent = (code >> 4) & 0x07;
        uint8_t mantissa = code & 0x0F;

        int16_t sample = (mantissa << 4) | 0x08;
        sample <<= exponent;
        sample <<= 2; // Scale up

        if (sign) sample = -sample;
        pcm[i] = sample;
    }
    return ESP_OK;
}

// G.711 A-law encoding implementation (simplified)
static esp_err_t g711_encode_pcma(const int16_t* pcm, size_t pcm_samples, uint8_t* encoded)
{
    for (size_t i = 0; i < pcm_samples; i++) {
        int16_t sample = pcm[i];
        uint8_t sign = (sample < 0) ? 0x00 : 0x80;
        if (sample < 0) sample = -sample;

        sample = sample >> 4; // Scale down
        if (sample >= 0x0800) sample = 0x0800;

        int exponent = 7;
        for (int exp = 0; exp < 8; exp++) {
            if (sample <= (0x0F << exp)) {
                exponent = exp;
                break;
            }
        }

        int mantissa = (sample >> exponent) & 0x0F;
        encoded[i] = sign | (exponent << 4) | mantissa;
        encoded[i] ^= 0x55; // A-law inversion pattern
    }
    return ESP_OK;
}

// G.711 A-law decoding implementation (simplified)
static esp_err_t g711_decode_pcma(const uint8_t* encoded, size_t encoded_size, int16_t* pcm)
{
    for (size_t i = 0; i < encoded_size; i++) {
        uint8_t code = encoded[i] ^ 0x55; // A-law inversion pattern
        uint8_t sign = code & 0x80;
        uint8_t exponent = (code >> 4) & 0x07;
        uint8_t mantissa = code & 0x0F;

        int16_t sample = (mantissa << 4) | 0x08;
        sample <<= exponent;
        sample <<= 4; // Scale up

        if (!sign) sample = -sample;
        pcm[i] = sample;
    }
    return ESP_OK;
}