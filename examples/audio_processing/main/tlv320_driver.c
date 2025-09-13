/**
 * @file tlv320_driver.c
 * @brief TLV320DAC3100 I2S DAC driver implementation
 *
 * Hardware-specific driver for professional audio DAC
 * Note: This is a framework implementation - requires actual hardware
 */

#include "tlv320_driver.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "TLV320_DRIVER";

// Global driver state
static struct {
    bool initialized;
    tlv320_config_t config;
    uint8_t volume;
    bool muted;
    bool agc_enabled;
} tlv320_state = {0};

// TLV320DAC3100 register addresses (subset)
#define TLV320_REG_RESET        0x01
#define TLV320_REG_POWER_CTRL   0x04
#define TLV320_REG_DAC_CTRL     0x3C
#define TLV320_REG_LEFT_VOLUME  0x41
#define TLV320_REG_RIGHT_VOLUME 0x42
#define TLV320_REG_HEADPHONE    0x43
#define TLV320_REG_AGC_CTRL     0x56

// I2C helper functions
static esp_err_t tlv320_write_reg(uint8_t reg, uint8_t value);
static esp_err_t tlv320_read_reg(uint8_t reg, uint8_t* value);

esp_err_t tlv320_init(const tlv320_config_t* config)
{
    if (!config) {
        ESP_LOGE(TAG, "Invalid configuration");
        return ESP_ERR_INVALID_ARG;
    }

    if (tlv320_state.initialized) {
        ESP_LOGW(TAG, "TLV320 already initialized");
        return ESP_OK;
    }

    // Store configuration
    memcpy(&tlv320_state.config, config, sizeof(tlv320_config_t));
    tlv320_state.volume = config->volume;
    tlv320_state.agc_enabled = config->agc_enable;

    // Initialize I2C
    i2c_config_t i2c_config = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = config->sda_pin,
        .scl_io_num = config->scl_pin,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000, // 100kHz
    };

    esp_err_t ret = i2c_param_config(config->i2c_port, &i2c_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C parameter configuration failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = i2c_driver_install(config->i2c_port, i2c_config.mode, 0, 0, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C driver installation failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Test I2C communication with TLV320
    uint8_t test_value;
    ret = tlv320_read_reg(TLV320_REG_RESET, &test_value);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "TLV320 I2C communication failed - hardware not present");
        i2c_driver_delete(config->i2c_port);
        return ESP_ERR_NOT_FOUND;
    }

    // Reset TLV320
    ret = tlv320_write_reg(TLV320_REG_RESET, 0x01);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "TLV320 reset failed");
        goto cleanup;
    }

    vTaskDelay(pdMS_TO_TICKS(10)); // Reset delay

    // Configure I2S interface
    i2s_config_t i2s_config = {
        .mode = I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_RX,
        .sample_rate = config->sample_rate,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .tx_desc_auto_clear = true,
        .dma_buf_count = 8,
        .dma_buf_len = 1024,
    };

    ret = i2s_driver_install(config->i2s_port, &i2s_config, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S driver installation failed");
        goto cleanup;
    }

    i2s_pin_config_t pin_config = {
        .bck_io_num = config->bclk_pin,
        .ws_io_num = config->ws_pin,
        .data_out_num = config->data_out_pin,
        .data_in_num = config->data_in_pin
    };

    ret = i2s_set_pin(config->i2s_port, &pin_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S pin configuration failed");
        goto cleanup_i2s;
    }

    // Configure TLV320 for basic operation
    tlv320_write_reg(TLV320_REG_POWER_CTRL, 0x00);   // Power up
    tlv320_write_reg(TLV320_REG_DAC_CTRL, 0x14);     // DAC enable
    tlv320_set_volume(config->volume);
    tlv320_set_agc(config->agc_enable);

    tlv320_state.initialized = true;
    ESP_LOGI(TAG, "TLV320DAC3100 initialized successfully");

    return ESP_OK;

cleanup_i2s:
    i2s_driver_uninstall(config->i2s_port);
cleanup:
    i2c_driver_delete(config->i2c_port);
    return ret;
}

esp_err_t tlv320_start(void)
{
    if (!tlv320_state.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = i2s_start(tlv320_state.config.i2s_port);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "TLV320 audio started");
    }

    return ret;
}

esp_err_t tlv320_stop(void)
{
    if (!tlv320_state.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = i2s_stop(tlv320_state.config.i2s_port);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "TLV320 audio stopped");
    }

    return ret;
}

esp_err_t tlv320_set_volume(uint8_t volume)
{
    if (!tlv320_state.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    if (volume > TLV320_MAX_VOLUME) {
        volume = TLV320_MAX_VOLUME;
    }

    // Convert volume to TLV320 register values
    uint8_t reg_value = 63 - volume; // TLV320 uses inverted volume

    esp_err_t ret = tlv320_write_reg(TLV320_REG_LEFT_VOLUME, reg_value);
    if (ret == ESP_OK) {
        ret = tlv320_write_reg(TLV320_REG_RIGHT_VOLUME, reg_value);
    }

    if (ret == ESP_OK) {
        tlv320_state.volume = volume;
        ESP_LOGI(TAG, "Volume set to %d", volume);
    }

    return ret;
}

uint8_t tlv320_get_volume(void)
{
    return tlv320_state.volume;
}

esp_err_t tlv320_set_agc(bool enable)
{
    if (!tlv320_state.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t reg_value = enable ? 0x80 : 0x00;
    esp_err_t ret = tlv320_write_reg(TLV320_REG_AGC_CTRL, reg_value);

    if (ret == ESP_OK) {
        tlv320_state.agc_enabled = enable;
        ESP_LOGI(TAG, "AGC %s", enable ? "enabled" : "disabled");
    }

    return ret;
}

tlv320_headphone_state_t tlv320_get_headphone_state(void)
{
    if (!tlv320_state.initialized) {
        return TLV320_HEADPHONE_DISCONNECTED;
    }

    uint8_t status;
    esp_err_t ret = tlv320_read_reg(TLV320_REG_HEADPHONE, &status);
    if (ret != ESP_OK) {
        return TLV320_HEADPHONE_DISCONNECTED;
    }

    // Parse headphone detection status
    if (status & 0x40) {
        return (status & 0x20) ? TLV320_HEADPHONE_WITH_MIC : TLV320_HEADPHONE_CONNECTED;
    }

    return TLV320_HEADPHONE_DISCONNECTED;
}

esp_err_t tlv320_get_audio_levels(tlv320_audio_levels_t* levels)
{
    if (!levels || !tlv320_state.initialized) {
        return ESP_ERR_INVALID_ARG;
    }

    // This would require actual ADC reading from TLV320
    // For now, return simulated values
    levels->left_level = -1200;    // -12.00 dB
    levels->right_level = -1200;   // -12.00 dB
    levels->mic_level = -1500;     // -15.00 dB
    levels->clipping = false;

    return ESP_OK;
}

esp_err_t tlv320_set_mute(bool mute)
{
    if (!tlv320_state.initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t reg_value = mute ? 0x0C : 0x04; // Mute bits
    esp_err_t ret = tlv320_write_reg(TLV320_REG_DAC_CTRL, reg_value);

    if (ret == ESP_OK) {
        tlv320_state.muted = mute;
        ESP_LOGI(TAG, "Audio %s", mute ? "muted" : "unmuted");
    }

    return ret;
}

bool tlv320_get_mute(void)
{
    return tlv320_state.muted;
}

esp_err_t tlv320_deinit(void)
{
    if (!tlv320_state.initialized) {
        return ESP_OK;
    }

    // Stop audio processing
    tlv320_stop();

    // Uninstall drivers
    i2s_driver_uninstall(tlv320_state.config.i2s_port);
    i2c_driver_delete(tlv320_state.config.i2c_port);

    tlv320_state.initialized = false;
    ESP_LOGI(TAG, "TLV320 deinitialized");

    return ESP_OK;
}

void tlv320_get_default_config(tlv320_config_t* config)
{
    if (!config) return;

    memset(config, 0, sizeof(tlv320_config_t));

    // Default I2C configuration
    config->i2c_port = I2C_NUM_0;
    config->sda_pin = GPIO_NUM_3;
    config->scl_pin = GPIO_NUM_4;

    // Default I2S configuration (ESP32-S3 Feather)
    config->i2s_port = I2S_NUM_0;
    config->bclk_pin = GPIO_NUM_36;
    config->ws_pin = GPIO_NUM_35;
    config->data_out_pin = GPIO_NUM_37;
    config->data_in_pin = GPIO_NUM_38;

    // Default audio settings
    config->sample_rate = 8000;
    config->volume = TLV320_DEFAULT_VOLUME;
    config->agc_enable = true;
}

// Helper function to write TLV320 register
static esp_err_t tlv320_write_reg(uint8_t reg, uint8_t value)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (TLV320_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, value, true);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(tlv320_state.config.i2c_port, cmd,
                                        pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);

    return ret;
}

// Helper function to read TLV320 register
static esp_err_t tlv320_read_reg(uint8_t reg, uint8_t* value)
{
    if (!value) return ESP_ERR_INVALID_ARG;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (TLV320_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (TLV320_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, value, I2C_MASTER_NACK);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(tlv320_state.config.i2c_port, cmd,
                                        pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);

    return ret;
}