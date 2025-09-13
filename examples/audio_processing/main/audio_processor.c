/**
 * @file audio_processor.c
 * @brief Audio processing implementation for Hornettcom
 *
 * Phase 4: Full-duplex audio processing with multiple codec support
 */

#include "audio_processor.h"
#include "codec_manager.h"
#include "tlv320_driver.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include <string.h>

static const char *TAG = "AUDIO_PROCESSOR";

// Codec name strings
static const char* codec_names[CODEC_COUNT] = {
    "G.711-PCMU",
    "G.711-PCMA",
    "G.722",
    "Opus"
};

// Global audio processor state
static audio_processor_t* g_processor = NULL;
static codec_handle_t g_codec_handle;
static QueueHandle_t audio_tx_queue = NULL;
static QueueHandle_t audio_rx_queue = NULL;
static uint32_t g_sequence_number = 0;

esp_err_t audio_processor_init(audio_processor_t* processor,
                              audio_codec_t codec,
                              audio_quality_t quality)
{
    if (!processor) {
        ESP_LOGE(TAG, "Invalid processor parameter");
        return ESP_ERR_INVALID_ARG;
    }

    if (processor->initialized) {
        ESP_LOGW(TAG, "Audio processor already initialized");
        return ESP_OK;
    }

    // Initialize processor state
    memset(processor, 0, sizeof(audio_processor_t));
    processor->codec = codec;
    processor->quality = quality;
    processor->i2s_port = I2S_NUM_0;

    // Set sample rate based on quality
    switch (quality) {
        case AUDIO_QUALITY_LOW:
            processor->sample_rate = AUDIO_SAMPLE_RATE_8K;
            break;
        case AUDIO_QUALITY_STANDARD:
            processor->sample_rate = AUDIO_SAMPLE_RATE_16K;
            break;
        case AUDIO_QUALITY_HIGH:
            processor->sample_rate = AUDIO_SAMPLE_RATE_48K;
            break;
        default:
            processor->sample_rate = AUDIO_SAMPLE_RATE_8K;
    }

    processor->buffer_size = AUDIO_BUFFER_SIZE;

    // Initialize codec manager
    esp_err_t ret = codec_manager_init(&g_codec_handle, codec, quality);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize codec manager: %s", esp_err_to_name(ret));
        return ret;
    }

    // Create audio queues
    audio_tx_queue = xQueueCreate(10, sizeof(audio_frame_t));
    audio_rx_queue = xQueueCreate(10, sizeof(audio_frame_t));

    if (!audio_tx_queue || !audio_rx_queue) {
        ESP_LOGE(TAG, "Failed to create audio queues");
        return ESP_ERR_NO_MEM;
    }

    // Initialize TLV320 DAC (if available)
    tlv320_config_t tlv320_config;
    tlv320_get_default_config(&tlv320_config);
    tlv320_config.sample_rate = processor->sample_rate;

    ret = tlv320_init(&tlv320_config);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "TLV320DAC3100 initialized successfully");
        processor->codec_handle = &g_codec_handle;
    } else {
        ESP_LOGW(TAG, "TLV320DAC3100 not available, using I2S directly");

        // Configure I2S for direct operation
        i2s_config_t i2s_config = {
            .mode = I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX,
            .sample_rate = processor->sample_rate,
            .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
            .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
            .communication_format = I2S_COMM_FORMAT_STAND_I2S,
            .tx_desc_auto_clear = true,
            .dma_buf_count = 8,
            .dma_buf_len = 1024,
        };

        ret = i2s_driver_install(processor->i2s_port, &i2s_config, 0, NULL);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S driver installation failed: %s", esp_err_to_name(ret));
            goto cleanup;
        }

        // Configure I2S pins (ESP32-S3 Feather defaults)
        i2s_pin_config_t pin_config = {
            .bck_io_num = GPIO_NUM_36,
            .ws_io_num = GPIO_NUM_35,
            .data_out_num = GPIO_NUM_37,
            .data_in_num = GPIO_NUM_38
        };

        ret = i2s_set_pin(processor->i2s_port, &pin_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S pin configuration failed: %s", esp_err_to_name(ret));
            goto cleanup;
        }
    }

    processor->initialized = true;
    g_processor = processor;

    ESP_LOGI(TAG, "Audio processor initialized - Codec: %s, Quality: %d, Sample Rate: %d Hz",
             codec_names[codec], quality, processor->sample_rate);

    return ESP_OK;

cleanup:
    if (audio_tx_queue) {
        vQueueDelete(audio_tx_queue);
        audio_tx_queue = NULL;
    }
    if (audio_rx_queue) {
        vQueueDelete(audio_rx_queue);
        audio_rx_queue = NULL;
    }
    codec_manager_deinit(&g_codec_handle);
    return ret;
}

esp_err_t audio_processor_start_recording(audio_processor_t* processor)
{
    if (!processor || !processor->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (processor->recording) {
        ESP_LOGW(TAG, "Recording already started");
        return ESP_OK;
    }

    esp_err_t ret;
    if (processor->codec_handle) {
        ret = tlv320_start();
    } else {
        ret = i2s_start(processor->i2s_port);
    }

    if (ret == ESP_OK) {
        processor->recording = true;
        ESP_LOGI(TAG, "Audio recording started");
    }

    return ret;
}

esp_err_t audio_processor_start_playback(audio_processor_t* processor)
{
    if (!processor || !processor->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (processor->playing) {
        ESP_LOGW(TAG, "Playback already started");
        return ESP_OK;
    }

    // Playback starts with recording for full-duplex operation
    esp_err_t ret = audio_processor_start_recording(processor);
    if (ret == ESP_OK) {
        processor->playing = true;
        ESP_LOGI(TAG, "Audio playback started");
    }

    return ret;
}

esp_err_t audio_processor_read_frame(audio_processor_t* processor,
                                    audio_frame_t* frame,
                                    uint32_t timeout_ms)
{
    if (!processor || !frame || !processor->initialized) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!processor->recording) {
        return ESP_ERR_INVALID_STATE;
    }

    // Read raw PCM data from I2S
    int16_t pcm_buffer[AUDIO_FRAME_SIZE];
    size_t bytes_read = 0;

    esp_err_t ret;
    if (processor->codec_handle) {
        // TLV320 path - would need actual hardware implementation
        ret = ESP_ERR_NOT_SUPPORTED;
    } else {
        ret = i2s_read(processor->i2s_port, pcm_buffer, sizeof(pcm_buffer),
                      &bytes_read, pdMS_TO_TICKS(timeout_ms));
    }

    if (ret != ESP_OK || bytes_read == 0) {
        return ret;
    }

    // Encode PCM data using selected codec
    size_t encoded_size = sizeof(frame->data);
    ret = codec_manager_encode(&g_codec_handle, pcm_buffer, bytes_read,
                              frame->data, &encoded_size);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Audio encoding failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Fill frame metadata
    frame->sequence_number = g_sequence_number++;
    frame->timestamp = esp_timer_get_time();
    frame->codec = processor->codec;
    frame->frame_size = encoded_size;

    return ESP_OK;
}

esp_err_t audio_processor_write_frame(audio_processor_t* processor,
                                     const audio_frame_t* frame,
                                     uint32_t timeout_ms)
{
    if (!processor || !frame || !processor->initialized) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!processor->playing) {
        return ESP_ERR_INVALID_STATE;
    }

    // Decode audio frame to PCM
    int16_t pcm_buffer[AUDIO_FRAME_SIZE];
    size_t pcm_size = sizeof(pcm_buffer);

    esp_err_t ret = codec_manager_decode(&g_codec_handle, frame->data,
                                        frame->frame_size, pcm_buffer, &pcm_size);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Audio decoding failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Write PCM data to I2S
    size_t bytes_written = 0;
    if (processor->codec_handle) {
        // TLV320 path - would need actual hardware implementation
        ret = ESP_ERR_NOT_SUPPORTED;
    } else {
        ret = i2s_write(processor->i2s_port, pcm_buffer, pcm_size,
                       &bytes_written, pdMS_TO_TICKS(timeout_ms));
    }

    return ret;
}

esp_err_t audio_processor_stop(audio_processor_t* processor)
{
    if (!processor || !processor->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = ESP_OK;

    if (processor->codec_handle) {
        ret = tlv320_stop();
    } else {
        ret = i2s_stop(processor->i2s_port);
    }

    processor->recording = false;
    processor->playing = false;

    ESP_LOGI(TAG, "Audio processor stopped");
    return ret;
}

esp_err_t audio_processor_deinit(audio_processor_t* processor)
{
    if (!processor) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!processor->initialized) {
        return ESP_OK;
    }

    // Stop audio processing
    audio_processor_stop(processor);

    // Cleanup queues
    if (audio_tx_queue) {
        vQueueDelete(audio_tx_queue);
        audio_tx_queue = NULL;
    }
    if (audio_rx_queue) {
        vQueueDelete(audio_rx_queue);
        audio_rx_queue = NULL;
    }

    // Deinitialize codec
    codec_manager_deinit(&g_codec_handle);

    // Deinitialize hardware
    if (processor->codec_handle) {
        tlv320_deinit();
    } else {
        i2s_driver_uninstall(processor->i2s_port);
    }

    processor->initialized = false;
    g_processor = NULL;

    ESP_LOGI(TAG, "Audio processor deinitialized");
    return ESP_OK;
}

const char* audio_processor_get_supported_codecs(void)
{
    return "G.711-PCMU,G.711-PCMA,G.722,Opus";
}

const char* audio_processor_get_codec_name(audio_codec_t codec)
{
    if (codec >= CODEC_COUNT) {
        return "Unknown";
    }
    return codec_names[codec];
}