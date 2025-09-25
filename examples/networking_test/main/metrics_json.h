/**
 * @file metrics_json.h
 * @brief JSON structured logging for performance metrics
 */

#pragma once

#include "esp_log.h"
#include "esp_timer.h"
#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Output JSON-formatted performance metrics
 */
void metrics_json_output_performance(
    uint32_t device_id,
    uint32_t frames_sent,
    uint32_t frames_received,
    uint32_t latency_us,
    uint32_t heap_free_bytes,
    uint32_t errors,
    const char* role
);

/**
 * @brief Output JSON-formatted audio frame event
 */
void metrics_json_output_audio_frame(
    uint32_t device_id,
    uint32_t sequence,
    uint32_t latency_us
);

/**
 * @brief Output JSON-formatted status message with structured data
 */
void metrics_json_output_status(
    uint32_t device_id,
    const char* message,
    const char* level
);

/**
 * @brief Output JSON-formatted audio frame received event
 */
void metrics_json_output_audio_received(
    uint32_t device_id,
    uint32_t sequence,
    const char* codec,
    uint32_t frame_size
);

/**
 * @brief Output comprehensive system summary event (Single Event Logging)
 */
void metrics_json_output_system_summary(
    uint32_t device_id,
    const char* role,
    uint32_t frames_sent,
    uint32_t frames_received,
    uint32_t heap_free_bytes,
    uint32_t errors,
    uint32_t peers_connected,
    bool circuit_breaker_active,
    uint32_t uptime_ms
);

#ifdef __cplusplus
}
#endif