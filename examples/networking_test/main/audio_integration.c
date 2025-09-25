/**
 * @file audio_integration.c
 * @brief Audio streaming implementation for ESP-NOW network
 *
 * Real-time audio streaming with G.711 codec optimized for ESP-NOW
 */

#include "audio_integration.h"
#include "metrics_json.h"
#include "espnow_hornett.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <math.h>

static const char *TAG = "AUDIO_INTEGRATION";

// Global audio configuration
static audio_stream_config_t g_audio_config = {0};

// G.711 μ-law encoding lookup table (unused but kept for completeness)
static const uint8_t ulaw_encode_table[128] __attribute__((unused)) = {
    0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6
};

// G.711 μ-law decoding lookup table
static const int16_t ulaw_decode_table[256] = {
    -32124,-31100,-30076,-29052,-28028,-27004,-25980,-24956,
    -23932,-22908,-21884,-20860,-19836,-18812,-17788,-16764,
    -15996,-15484,-14972,-14460,-13948,-13436,-12924,-12412,
    -11900,-11388,-10876,-10364, -9852, -9340, -8828, -8316,
     -7932, -7676, -7420, -7164, -6908, -6652, -6396, -6140,
     -5884, -5628, -5372, -5116, -4860, -4604, -4348, -4092,
     -3900, -3772, -3644, -3516, -3388, -3260, -3132, -3004,
     -2876, -2748, -2620, -2492, -2364, -2236, -2108, -1980,
     -1884, -1820, -1756, -1692, -1628, -1564, -1500, -1436,
     -1372, -1308, -1244, -1180, -1116, -1052,  -988,  -924,
      -876,  -844,  -812,  -780,  -748,  -716,  -684,  -652,
      -620,  -588,  -556,  -524,  -492,  -460,  -428,  -396,
      -372,  -356,  -340,  -324,  -308,  -292,  -276,  -260,
      -244,  -228,  -212,  -196,  -180,  -164,  -148,  -132,
      -120,  -112,  -104,   -96,   -88,   -80,   -72,   -64,
       -56,   -48,   -40,   -32,   -24,   -16,    -8,     0,
     32124, 31100, 30076, 29052, 28028, 27004, 25980, 24956,
     23932, 22908, 21884, 20860, 19836, 18812, 17788, 16764,
     15996, 15484, 14972, 14460, 13948, 13436, 12924, 12412,
     11900, 11388, 10876, 10364,  9852,  9340,  8828,  8316,
      7932,  7676,  7420,  7164,  6908,  6652,  6396,  6140,
      5884,  5628,  5372,  5116,  4860,  4604,  4348,  4092,
      3900,  3772,  3644,  3516,  3388,  3260,  3132,  3004,
      2876,  2748,  2620,  2492,  2364,  2236,  2108,  1980,
      1884,  1820,  1756,  1692,  1628,  1564,  1500,  1436,
      1372,  1308,  1244,  1180,  1116,  1052,   988,   924,
       876,   844,   812,   780,   748,   716,   684,   652,
       620,   588,   556,   524,   492,   460,   428,   396,
       372,   356,   340,   324,   308,   292,   276,   260,
       244,   228,   212,   196,   180,   164,   148,   132,
       120,   112,   104,    96,    88,    80,    72,    64,
        56,    48,    40,    32,    24,    16,     8,     0
};

// G.711 A-law encoding constants
#define ALAW_QUANT_MASK  0x0F
#define ALAW_SEG_SHIFT   4
#define ALAW_SEG_MASK    0x70
#define ALAW_BIAS        0x84

// G.711 A-law encoding lookup table (simplified)
static const uint8_t alaw_encode_table[128] = {
    1, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7
};

esp_err_t audio_integration_init(audio_codec_type_t codec)
{
    ESP_LOGI(TAG, "Initializing audio integration");

    if (g_audio_config.initialized) {
        ESP_LOGW(TAG, "Audio integration already initialized");
        return ESP_OK;
    }

    memset(&g_audio_config, 0, sizeof(audio_stream_config_t));

    g_audio_config.codec = codec;
    g_audio_config.sample_rate = AUDIO_SAMPLE_RATE_8K;
    g_audio_config.audio_sequence = 0;
    g_audio_config.initialized = true;

    ESP_LOGI(TAG, "Audio integration initialized - Codec: %s, Sample Rate: %d Hz",
             codec == AUDIO_CODEC_G711_PCMU ? "G.711 μ-law" : "G.711 A-law",
             g_audio_config.sample_rate);

    return ESP_OK;
}

esp_err_t audio_integration_start(void)
{
    if (!g_audio_config.initialized) {
        ESP_LOGE(TAG, "Audio integration not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    g_audio_config.streaming = true;
    ESP_LOGI(TAG, "Audio streaming started");

    return ESP_OK;
}

esp_err_t audio_integration_stop(void)
{
    g_audio_config.streaming = false;
    ESP_LOGI(TAG, "Audio streaming stopped");

    return ESP_OK;
}

esp_err_t audio_encode_g711(const int16_t* pcm_data, size_t pcm_samples,
                           uint8_t* encoded_data, audio_codec_type_t codec)
{
    if (!pcm_data || !encoded_data || pcm_samples != AUDIO_FRAME_SIZE_8K) {
        return ESP_ERR_INVALID_ARG;
    }

    if (codec == AUDIO_CODEC_G711_PCMU) {
        // μ-law encoding
        for (size_t i = 0; i < pcm_samples; i++) {
            int16_t sample = pcm_data[i];
            uint8_t sign = (sample < 0) ? 0x80 : 0x00;
            if (sample < 0) sample = -sample;

            // Scale and bias
            sample = sample + ALAW_BIAS;
            if (sample > 32767) sample = 32767; // Clamp to int16_t max

            // Find segment and quantization value
            int seg = (sample >= 0x100) ?
                     ((sample >= 0x1000) ?
                      ((sample >= 0x4000) ? 7 : 6) :
                      ((sample >= 0x400) ? 5 : 4)) :
                     ((sample >= 0x40) ?
                      ((sample >= 0x80) ? 3 : 2) :
                      ((sample >= 0x20) ? 1 : 0));

            uint8_t quant = (sample >> (seg + 3)) & 0x0F;
            encoded_data[i] = sign | (seg << 4) | quant;
        }
    } else {
        // A-law encoding (simplified)
        for (size_t i = 0; i < pcm_samples; i++) {
            int16_t sample = pcm_data[i];
            uint8_t sign = (sample < 0) ? 0x00 : 0x80;
            if (sample < 0) sample = -sample;

            if (sample >= 32635) sample = 32635;

            // Simplified A-law encoding
            int seg = 0;
            if (sample >= 256) {
                seg = alaw_encode_table[(sample >> 8) & 0x7F];
            }

            uint8_t quant = (sample >> (seg + 3)) & 0x0F;
            encoded_data[i] = sign | (seg << 4) | quant;
        }
    }

    return ESP_OK;
}

esp_err_t audio_decode_g711(const uint8_t* encoded_data, size_t encoded_size,
                           int16_t* pcm_data, audio_codec_type_t codec)
{
    if (!encoded_data || !pcm_data || encoded_size != AUDIO_CODEC_FRAME_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }

    if (codec == AUDIO_CODEC_G711_PCMU) {
        // μ-law decoding using lookup table
        for (size_t i = 0; i < encoded_size; i++) {
            pcm_data[i] = ulaw_decode_table[encoded_data[i]];
        }
    } else {
        // A-law decoding (simplified)
        for (size_t i = 0; i < encoded_size; i++) {
            uint8_t byte = encoded_data[i];
            uint8_t sign = (byte & 0x80) ? 1 : 0;
            uint8_t seg = (byte & 0x70) >> 4;
            uint8_t quant = byte & 0x0F;

            int16_t sample = (quant << 4) + 8;
            if (seg) {
                sample = (sample + 256) << (seg - 1);
            }

            pcm_data[i] = sign ? sample : -sample;
        }
    }

    return ESP_OK;
}

esp_err_t audio_integration_send_frame(const int16_t* pcm_data)
{
    if (!g_audio_config.initialized || !g_audio_config.streaming) {
        return ESP_ERR_INVALID_STATE;
    }

    if (!pcm_data) {
        return ESP_ERR_INVALID_ARG;
    }

    // Create audio frame payload
    audio_frame_payload_t audio_payload;
    audio_payload.codec = g_audio_config.codec;
    audio_payload.sequence = g_audio_config.audio_sequence++;
    audio_payload.frame_size = AUDIO_CODEC_FRAME_SIZE;

    // Encode PCM to G.711
    esp_err_t ret = audio_encode_g711(pcm_data, AUDIO_FRAME_SIZE_8K,
                                     audio_payload.data, g_audio_config.codec);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to encode audio frame");
        return ret;
    }

    // Send via ESP-NOW with retry logic for memory errors
    static uint32_t consecutive_no_mem_errors = 0;
    static uint32_t total_no_mem_errors = 0;

    ret = hornett_espnow_send_audio_data((const uint8_t*)&audio_payload, sizeof(audio_payload));

    if (ret == ESP_OK) {
        g_audio_config.frames_sent++;
        consecutive_no_mem_errors = 0; // Reset error counter on success
    } else if (ret == ESP_ERR_ESPNOW_NO_MEM) {
        consecutive_no_mem_errors++;
        total_no_mem_errors++;

        // Log memory errors periodically to avoid spam
        if (consecutive_no_mem_errors == 1 || consecutive_no_mem_errors % 100 == 0) {
            ESP_LOGW(TAG, "🚫 ESP-NOW NO_MEM: consecutive:%lu total:%lu seq:%d",
                     consecutive_no_mem_errors, total_no_mem_errors, audio_payload.sequence);
        }

        // Implement exponential backoff for severe memory pressure
        if (consecutive_no_mem_errors > 50) {
            // Severe memory pressure - reduce transmission rate temporarily
            vTaskDelay(pdMS_TO_TICKS(5)); // 5ms delay
        } else if (consecutive_no_mem_errors > 10) {
            // Moderate memory pressure - small delay
            vTaskDelay(pdMS_TO_TICKS(1)); // 1ms delay
        }
        // For <10 errors, no delay - just drop the frame
    }

    return ret;
}

esp_err_t audio_integration_handle_frame(const audio_frame_payload_t* audio_payload, size_t payload_size)
{
    if (!g_audio_config.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (!audio_payload || payload_size != sizeof(audio_frame_payload_t)) {
        ESP_LOGE(TAG, "Invalid audio frame payload");
        return ESP_ERR_INVALID_ARG;
    }

    g_audio_config.frames_received++;

    // Decode G.711 to PCM
    int16_t pcm_buffer[AUDIO_FRAME_SIZE_8K];
    esp_err_t ret = audio_decode_g711(audio_payload->data, audio_payload->frame_size,
                                     pcm_buffer, (audio_codec_type_t)audio_payload->codec);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to decode audio frame");
        return ret;
    }

    ESP_LOGI(TAG, "🎵 AUDIO_RECV seq:%d codec:%s size:%d samples:%d",
             audio_payload->sequence,
             audio_payload->codec == AUDIO_CODEC_G711_PCMU ? "μ-law" : "A-law",
             audio_payload->frame_size,
             AUDIO_FRAME_SIZE_8K);

    // Get device ID for JSON logging
    uint8_t mac_addr[6];
    esp_wifi_get_mac(ESP_IF_WIFI_STA, mac_addr);
    uint32_t device_id = (mac_addr[4] << 8) | mac_addr[5];

    // Output structured JSON for frame reception
    metrics_json_output_audio_received(
        device_id,
        audio_payload->sequence,
        audio_payload->codec == AUDIO_CODEC_G711_PCMU ? "μ-law" : "A-law",
        audio_payload->frame_size
    );

    // Output periodic JSON_METRICS for receiving devices (every 50 frames)
    static uint32_t recv_frame_counter = 0;
    recv_frame_counter++;
    if (recv_frame_counter % 50 == 0) {
        // Get current audio stats
        audio_stream_config_t stats = g_audio_config;

        // Use device ID calculated above
        // (device_id already calculated from MAC address)

        uint32_t heap_free = esp_get_free_heap_size();

        ESP_LOGI(TAG, "📊 Recv Stats: Sent: %lu, Received: %lu, Role: %s (every 50 recv frames)",
                 stats.frames_sent, stats.frames_received,
                 hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT");

        metrics_json_output_performance(
            device_id,
            stats.frames_sent,
            stats.frames_received,
            0, // latency_us - receiving devices don't track sending latency
            heap_free,
            0,  // errors
            hornett_device_role == HORNETT_DEVICE_HOST ? "HOST" : "CLIENT"
        );
    }

    // TODO: Send to DAC/I2S for playback

    return ESP_OK;
}

esp_err_t audio_integration_get_stats(audio_stream_config_t* config)
{
    if (!config) {
        return ESP_ERR_INVALID_ARG;
    }

    *config = g_audio_config;
    return ESP_OK;
}

esp_err_t audio_generate_test_tone(int16_t* pcm_buffer, float frequency, float amplitude)
{
    if (!pcm_buffer) {
        return ESP_ERR_INVALID_ARG;
    }

    static uint32_t sample_counter = 0;
    const float sample_rate = AUDIO_SAMPLE_RATE_8K;

    for (int i = 0; i < AUDIO_FRAME_SIZE_8K; i++) {
        float phase = 2.0f * M_PI * frequency * sample_counter / sample_rate;
        float sample = amplitude * sinf(phase) * 16383.0f; // Scale to 16-bit range
        pcm_buffer[i] = (int16_t)sample;
        sample_counter++;
    }

    return ESP_OK;
}