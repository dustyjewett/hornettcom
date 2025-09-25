/**
 * @file metrics_json.c
 * @brief JSON structured logging for performance metrics
 */

#include "metrics_json.h"
#include "esp_log.h"
#include "esp_timer.h"
#include <cJSON.h>
#include <string.h>

static const char *TAG = "METRICS_JSON";

void metrics_json_output_performance(
    uint32_t device_id,
    uint32_t frames_sent,
    uint32_t frames_received,
    uint32_t latency_us,
    uint32_t heap_free_bytes,
    uint32_t errors,
    const char* role
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        return;
    }

    // Add structured metrics data
    cJSON_AddStringToObject(json, "type", "metrics");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device", device_id);
    cJSON_AddNumberToObject(json, "frames_sent", frames_sent);
    cJSON_AddNumberToObject(json, "frames_received", frames_received);
    cJSON_AddNumberToObject(json, "latency_us", latency_us);
    cJSON_AddNumberToObject(json, "heap_free_bytes", heap_free_bytes);
    cJSON_AddNumberToObject(json, "errors", errors);
    cJSON_AddStringToObject(json, "role", role ? role : "unknown");

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        // Output pure JSON starting with {
        printf("%s\n", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}

void metrics_json_output_audio_frame(
    uint32_t device_id,
    uint32_t sequence,
    uint32_t latency_us
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        return;
    }

    cJSON_AddStringToObject(json, "type", "audio_frame");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device", device_id);
    cJSON_AddNumberToObject(json, "sequence", sequence);
    cJSON_AddNumberToObject(json, "latency_us", latency_us);

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        printf("%s\n", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}

void metrics_json_output_status(
    uint32_t device_id,
    const char* message,
    const char* level
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        return;
    }

    cJSON_AddStringToObject(json, "type", "status");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device", device_id);
    cJSON_AddStringToObject(json, "message", message ? message : "");
    cJSON_AddStringToObject(json, "level", level ? level : "info");

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        printf("%s\n", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}

void metrics_json_output_audio_received(
    uint32_t device_id,
    uint32_t sequence,
    const char* codec,
    uint32_t frame_size
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        return;
    }

    cJSON_AddStringToObject(json, "type", "audio_received");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device", device_id);
    cJSON_AddNumberToObject(json, "seq", sequence);
    cJSON_AddStringToObject(json, "codec", codec ? codec : "unknown");
    cJSON_AddNumberToObject(json, "size", frame_size);

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        printf("%s\n", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}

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
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        return;
    }

    // Main event metadata
    cJSON_AddStringToObject(json, "type", "system_summary");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device", device_id);
    cJSON_AddStringToObject(json, "role", role ? role : "unknown");
    cJSON_AddNumberToObject(json, "uptime_ms", uptime_ms);

    // Audio metrics aggregation
    cJSON *audio_metrics = cJSON_CreateObject();
    cJSON_AddNumberToObject(audio_metrics, "frames_sent", frames_sent);
    cJSON_AddNumberToObject(audio_metrics, "frames_received", frames_received);
    cJSON_AddItemToObject(json, "audio_metrics", audio_metrics);

    // System health
    cJSON *system_health = cJSON_CreateObject();
    cJSON_AddNumberToObject(system_health, "heap_free_bytes", heap_free_bytes);
    cJSON_AddNumberToObject(system_health, "errors", errors);
    cJSON_AddItemToObject(json, "system_health", system_health);

    // Network status
    cJSON *network_status = cJSON_CreateObject();
    cJSON_AddNumberToObject(network_status, "peers_connected", peers_connected);
    cJSON_AddBoolToObject(network_status, "circuit_breaker_active", circuit_breaker_active);
    cJSON_AddItemToObject(json, "network_status", network_status);

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        printf("%s\n", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}