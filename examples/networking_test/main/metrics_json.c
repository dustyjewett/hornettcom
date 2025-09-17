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
    uint32_t errors
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(TAG, "Failed to create JSON object for performance metrics");
        return;
    }

    // Add structured metrics data
    cJSON_AddStringToObject(json, "type", "metrics");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "device_id", device_id);
    cJSON_AddNumberToObject(json, "frames_sent", frames_sent);
    cJSON_AddNumberToObject(json, "frames_received", frames_received);
    cJSON_AddNumberToObject(json, "latency_us", latency_us);
    cJSON_AddNumberToObject(json, "heap_free_bytes", heap_free_bytes);
    cJSON_AddNumberToObject(json, "errors", errors);

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        // Output as structured log with JSON prefix for easy parsing
        ESP_LOGI(TAG, "JSON_METRICS:%s", json_string);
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
        ESP_LOGE(TAG, "Failed to create JSON object for audio frame");
        return;
    }

    cJSON_AddStringToObject(json, "type", "audio_frame");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddNumberToObject(json, "from_device_id", device_id);
    cJSON_AddNumberToObject(json, "sequence", sequence);
    cJSON_AddNumberToObject(json, "latency_us", latency_us);

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        ESP_LOGI(TAG, "JSON_AUDIO:%s", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}

void metrics_json_output_status(
    const char* message,
    const char* level
) {
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        ESP_LOGE(TAG, "Failed to create JSON object for status");
        return;
    }

    cJSON_AddStringToObject(json, "type", "status");
    cJSON_AddNumberToObject(json, "timestamp", (double)esp_timer_get_time());
    cJSON_AddStringToObject(json, "message", message ? message : "");
    cJSON_AddStringToObject(json, "level", level ? level : "info");

    char *json_string = cJSON_PrintUnformatted(json);
    if (json_string != NULL) {
        ESP_LOGI(TAG, "JSON_STATUS:%s", json_string);
        free(json_string);
    }

    cJSON_Delete(json);
}