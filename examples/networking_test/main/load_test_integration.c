/**
 * @file load_test_integration.c
 * @brief Integration layer between load test framework and ESP32 devices
 */

#include "load_test_integration.h"
#include "audio_integration.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <string.h>

static const char *TAG = "LOAD_TEST_INTEGRATION";

// Global load test state
static bool load_test_active = false;
static load_test_phase_t current_phase = PHASE_BASELINE;
static uint64_t phase_start_time = 0;
static performance_metrics_t current_metrics = {0};

/**
 * Start load test on device
 */
esp_err_t load_test_device_start(load_test_phase_t initial_phase)
{
    ESP_LOGI(TAG, "🧪 Starting device load test - Phase: %d", (int)initial_phase);

    load_test_active = true;
    current_phase = initial_phase;
    phase_start_time = esp_timer_get_time();

    // Start audio streaming
    esp_err_t ret = audio_integration_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start audio integration: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "✅ Device load test started");

    return ESP_OK;
}

/**
 * Update current load test phase
 */
esp_err_t load_test_device_set_phase(load_test_phase_t new_phase)
{
    if (new_phase >= PHASE_MAX) {
        ESP_LOGE(TAG, "Invalid phase: %d", (int)new_phase);
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "🔄 Transitioning to phase: %d", (int)new_phase);
    current_phase = new_phase;
    phase_start_time = esp_timer_get_time();

    // Apply phase-specific configurations
    // This would adjust audio rates, network parameters, etc.

    return ESP_OK;
}

/**
 * Collect current device metrics for load test
 */
esp_err_t load_test_device_get_metrics(performance_metrics_t *metrics)
{
    if (!metrics || !load_test_active) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(metrics, 0, sizeof(performance_metrics_t));

    uint64_t current_time = esp_timer_get_time();
    metrics->current_phase = current_phase;
    metrics->phase_start_time_ms = (current_time - phase_start_time) / 1000;

    // Collect real system metrics
    metrics->heap_free_bytes = esp_get_free_heap_size();
    metrics->heap_min_free_bytes = esp_get_minimum_free_heap_size();

    // Get audio streaming statistics
    audio_stream_config_t audio_stats;
    if (audio_integration_get_stats(&audio_stats) == ESP_OK) {
        metrics->frames_sent = audio_stats.frames_sent;
        metrics->frames_received = audio_stats.frames_received;

        // Calculate derived metrics
        if (metrics->frames_sent > 0) {
            metrics->frames_lost = metrics->frames_sent > metrics->frames_received ?
                                  metrics->frames_sent - metrics->frames_received : 0;
            metrics->packet_loss_rate = (float)metrics->frames_lost * 100.0f / metrics->frames_sent;
        }
    }

    // TODO: Add real latency measurements from ESP-NOW timestamps
    // TODO: Add real WiFi RSSI measurements
    // TODO: Add real CPU usage measurements

    current_metrics = *metrics;
    return ESP_OK;
}

/**
 * Stop device load test
 */
esp_err_t load_test_device_stop(void)
{
    ESP_LOGI(TAG, "🛑 Stopping device load test");
    load_test_active = false;

    // Stop audio streaming
    audio_integration_stop();

    ESP_LOGI(TAG, "✅ Device load test stopped");
    return ESP_OK;
}

/**
 * Check if device is running load test
 */
bool load_test_device_is_active(void)
{
    return load_test_active;
}

/**
 * Get current load test phase
 */
load_test_phase_t load_test_device_get_current_phase(void)
{
    return current_phase;
}