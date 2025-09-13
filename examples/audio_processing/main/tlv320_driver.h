/**
 * @file tlv320_driver.h
 * @brief TLV320DAC3100 I2S DAC driver
 *
 * Professional audio DAC with TRRS support as specified in PROJECT_PLAN.md
 * - Hardware volume control and AGC
 * - Professional headphone amplification
 * - Real-time audio level monitoring
 * - Automatic headphone detection
 */

#pragma once

#include "esp_err.h"
#include "driver/i2s.h"
#include "driver/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

// TLV320DAC3100 I2C address
#define TLV320_I2C_ADDR         0x18

// Audio configuration
#define TLV320_MAX_VOLUME       63
#define TLV320_MIN_VOLUME       0
#define TLV320_DEFAULT_VOLUME   32

// Hardware detection states
typedef enum {
    TLV320_HEADPHONE_DISCONNECTED = 0,
    TLV320_HEADPHONE_CONNECTED = 1,
    TLV320_HEADPHONE_WITH_MIC = 2
} tlv320_headphone_state_t;

// Audio level monitoring
typedef struct {
    int16_t left_level;     // dB * 100 (e.g., -1234 = -12.34 dB)
    int16_t right_level;    // dB * 100
    int16_t mic_level;      // Microphone input level
    bool clipping;          // Clipping detection flag
} tlv320_audio_levels_t;

// TLV320 configuration structure
typedef struct {
    i2c_port_t i2c_port;
    gpio_num_t sda_pin;
    gpio_num_t scl_pin;
    i2s_port_t i2s_port;
    gpio_num_t bclk_pin;
    gpio_num_t ws_pin;
    gpio_num_t data_out_pin;
    gpio_num_t data_in_pin;
    uint32_t sample_rate;
    uint8_t volume;
    bool agc_enable;
} tlv320_config_t;

/**
 * @brief Initialize TLV320DAC3100
 *
 * @param config TLV320 configuration
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_init(const tlv320_config_t* config);

/**
 * @brief Start audio input/output
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_start(void);

/**
 * @brief Stop audio input/output
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_stop(void);

/**
 * @brief Set headphone volume
 *
 * @param volume Volume level (0-63)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_set_volume(uint8_t volume);

/**
 * @brief Get current volume
 *
 * @return uint8_t Current volume level
 */
uint8_t tlv320_get_volume(void);

/**
 * @brief Enable/disable automatic gain control
 *
 * @param enable AGC enable state
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_set_agc(bool enable);

/**
 * @brief Get headphone detection state
 *
 * @return tlv320_headphone_state_t Current headphone state
 */
tlv320_headphone_state_t tlv320_get_headphone_state(void);

/**
 * @brief Get real-time audio levels
 *
 * @param levels Output audio levels structure
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_get_audio_levels(tlv320_audio_levels_t* levels);

/**
 * @brief Mute/unmute output
 *
 * @param mute Mute state (true=muted, false=unmuted)
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_set_mute(bool mute);

/**
 * @brief Get mute state
 *
 * @return bool Current mute state
 */
bool tlv320_get_mute(void);

/**
 * @brief Deinitialize TLV320DAC3100
 *
 * @return esp_err_t ESP_OK on success
 */
esp_err_t tlv320_deinit(void);

/**
 * @brief Get default configuration
 *
 * @param config Output configuration structure
 */
void tlv320_get_default_config(tlv320_config_t* config);

#ifdef __cplusplus
}
#endif