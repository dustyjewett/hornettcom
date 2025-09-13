/**
 * @file tlv320dac3100.h
 * @brief Hardware abstraction layer for TLV320DAC3100 I2S DAC
 * 
 * Professional audio DAC with built-in TRRS jack, microphone input,
 * and advanced audio processing capabilities for Hornettcom.
 */

#ifndef HORNETTCOM_TLV320DAC3100_H
#define HORNETTCOM_TLV320DAC3100_H

#include "esp_err.h"
#include "driver/i2s_std.h"
#include "driver/i2c.h"

#define TLV320_I2C_ADDR 0x18
#define TLV320_MAX_VOLUME 63
#define TLV320_MIN_VOLUME 0

typedef enum {
    TLV320_INPUT_MIC_BUILTIN = 0,    // Built-in electret microphone
    TLV320_INPUT_MIC_TRRS = 1,       // TRRS headset microphone  
    TLV320_INPUT_LINE_IN = 2         // Line input (if available)
} tlv320_input_source_t;

typedef enum {
    TLV320_OUTPUT_HEADPHONES = 0,    // TRRS headphone output
    TLV320_OUTPUT_LINE_OUT = 1,      // Line output for speakers
    TLV320_OUTPUT_BOTH = 2           // Both outputs active
} tlv320_output_target_t;

typedef struct {
    uint8_t headphone_volume;        // 0-63 volume level
    uint8_t line_out_volume;         // 0-63 volume level  
    uint8_t mic_gain;               // 0-47 microphone gain
    bool agc_enabled;               // Automatic Gain Control
    bool noise_gate_enabled;        // Noise gate for microphone
    tlv320_input_source_t input_source;
    tlv320_output_target_t output_target;
} tlv320_config_t;

typedef struct {
    bool headphones_connected;       // TRRS jack detection
    uint8_t current_volume;         // Current output volume
    int16_t mic_level;              // Current microphone level (-32768 to 32767)
    int16_t output_level;           // Current output level
    uint32_t sample_rate;           // Current sample rate (Hz)
} tlv320_status_t;

/**
 * Initialize TLV320DAC3100 with I2S and I2C interfaces
 * 
 * @param i2s_config I2S configuration for audio data
 * @param i2c_config I2C configuration for control interface
 * @return ESP_OK on success
 */
esp_err_t tlv320_init(const i2s_std_config_t* i2s_config, 
                      const i2c_config_t* i2c_config);

/**
 * Configure TLV320DAC3100 audio parameters
 * 
 * @param config Audio configuration structure
 * @return ESP_OK on success
 */
esp_err_t tlv320_configure(const tlv320_config_t* config);

/**
 * Set output volume for headphones or line out
 * 
 * @param volume Volume level (0-63)
 * @param target Output target (headphones/line/both)
 * @return ESP_OK on success
 */
esp_err_t tlv320_set_volume(uint8_t volume, tlv320_output_target_t target);

/**
 * Set microphone input gain
 * 
 * @param gain Gain level (0-47, where 0 = 0dB, 47 = +47dB)
 * @return ESP_OK on success
 */
esp_err_t tlv320_set_mic_gain(uint8_t gain);

/**
 * Select audio input source
 * 
 * @param source Input source selection
 * @return ESP_OK on success
 */
esp_err_t tlv320_select_input(tlv320_input_source_t source);

/**
 * Select audio output target
 * 
 * @param target Output target selection
 * @return ESP_OK on success
 */
esp_err_t tlv320_select_output(tlv320_output_target_t target);

/**
 * Get current TLV320DAC3100 status
 * 
 * @param status Output status structure
 * @return ESP_OK on success
 */
esp_err_t tlv320_get_status(tlv320_status_t* status);

/**
 * Check if headphones are connected to TRRS jack
 * 
 * @return true if headphones detected, false otherwise
 */
bool tlv320_headphones_connected(void);

/**
 * Enable/disable automatic gain control for microphone
 * 
 * @param enable true to enable AGC, false to disable
 * @return ESP_OK on success
 */
esp_err_t tlv320_set_agc(bool enable);

/**
 * Enable/disable noise gate for microphone input
 * 
 * @param enable true to enable noise gate, false to disable
 * @param threshold_db Threshold in dB (-96 to 0)
 * @return ESP_OK on success
 */
esp_err_t tlv320_set_noise_gate(bool enable, int8_t threshold_db);

/**
 * Get real-time audio levels for VU meter display
 * 
 * @param mic_level Output microphone level (-32768 to 32767)
 * @param output_level Output audio level (-32768 to 32767) 
 * @return ESP_OK on success
 */
esp_err_t tlv320_get_audio_levels(int16_t* mic_level, int16_t* output_level);

/**
 * Mute/unmute audio outputs
 * 
 * @param mute true to mute, false to unmute
 * @param target Output target to mute
 * @return ESP_OK on success
 */
esp_err_t tlv320_set_mute(bool mute, tlv320_output_target_t target);

/**
 * Put TLV320DAC3100 into power-down mode for battery savings
 * 
 * @param power_down true to power down, false to power up
 * @return ESP_OK on success  
 */
esp_err_t tlv320_power_control(bool power_down);

#endif // HORNETTCOM_TLV320DAC3100_H