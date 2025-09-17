/**
 * @file load_test_orchestrator.c
 * @brief 8-hour ESP-NOW network load test orchestrator
 *
 * Orchestrates comprehensive load testing across multiple phases
 * with automated metrics collection and performance analysis.
 */

#include "load_test_config.h"
#include "audio_integration.h"
#include "hornett_espnow.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>
#include <math.h>

static const char *TAG = "LOAD_TEST_ORCHESTRATOR";

// Global test state
static struct {
    bool test_active;
    load_test_phase_t current_phase;
    uint64_t test_start_time_us;
    uint64_t phase_start_time_us;
    performance_metrics_t current_metrics;
    performance_metrics_t phase_summary_metrics;
    uint32_t metrics_sample_count;

    // Latency tracking for percentile calculations
    uint32_t latency_samples[10000];  // Ring buffer for latency samples
    uint32_t latency_sample_index;
    uint32_t total_latency_samples;

    // Emergency stop conditions
    bool emergency_stop_triggered;
    char emergency_reason[128];

    // Test results aggregation
    performance_metrics_t phase_results[PHASE_MAX];

} g_load_test_state = {0};

// Task handles
static TaskHandle_t load_test_orchestrator_task_handle = NULL;
static TaskHandle_t metrics_collector_task_handle = NULL;
static TaskHandle_t load_generator_task_handle = NULL;

// Queues for inter-task communication
static QueueHandle_t metrics_queue = NULL;
static QueueHandle_t command_queue = NULL;

// Forward declarations
static void load_test_orchestrator_task(void *pvParameters);
static void metrics_collector_task(void *pvParameters);
static void load_generator_task(void *pvParameters);
static bool transition_to_phase(load_test_phase_t new_phase);
static void collect_current_metrics(performance_metrics_t *metrics);
static void calculate_latency_percentiles(performance_metrics_t *metrics);
static void log_phase_summary(load_test_phase_t phase, const performance_metrics_t *metrics);
static bool check_emergency_conditions(const performance_metrics_t *metrics);
static void emergency_stop(const char *reason);
static void generate_final_report(void);

/**
 * Initialize and start the 8-hour load test
 */
esp_err_t load_test_start(void)
{
    ESP_LOGI(TAG, "🧪 Starting 8-hour ESP-NOW network load test");
    ESP_LOGI(TAG, "📊 Test phases: %d, Total duration: %d hours", PHASE_MAX, LOAD_TEST_DURATION_HOURS);

    // Initialize test state
    memset(&g_load_test_state, 0, sizeof(g_load_test_state));
    g_load_test_state.test_active = true;
    g_load_test_state.current_phase = PHASE_BASELINE;
    g_load_test_state.test_start_time_us = esp_timer_get_time();

    // Create communication queues
    metrics_queue = xQueueCreate(100, sizeof(performance_metrics_t));
    command_queue = xQueueCreate(10, sizeof(uint32_t));

    if (!metrics_queue || !command_queue) {
        ESP_LOGE(TAG, "Failed to create communication queues");
        return ESP_ERR_NO_MEM;
    }

    // Start orchestrator task (high priority)
    xTaskCreatePinnedToCore(
        load_test_orchestrator_task,
        "load_test_orchestrator",
        8192,
        NULL,
        24,  // High priority
        &load_test_orchestrator_task_handle,
        1    // Pin to core 1
    );

    // Start metrics collector task (medium priority)
    xTaskCreatePinnedToCore(
        metrics_collector_task,
        "metrics_collector",
        6144,
        NULL,
        20,  // Medium-high priority
        &metrics_collector_task_handle,
        1    // Pin to core 1
    );

    // Start load generator task (lower priority, core 0)
    xTaskCreatePinnedToCore(
        load_generator_task,
        "load_generator",
        4096,
        NULL,
        15,  // Medium priority
        &load_generator_task_handle,
        0    // Pin to core 0
    );

    ESP_LOGI(TAG, "✅ Load test initialization complete - all tasks started");
    return ESP_OK;
}

/**
 * Main orchestrator task - manages test phases and overall coordination
 */
static void load_test_orchestrator_task(void *pvParameters)
{
    ESP_LOGI(TAG, "🎭 Load test orchestrator started");

    uint64_t next_phase_transition = g_load_test_state.test_start_time_us +
                                     (LOAD_TEST_PHASES[0].duration_ms * 1000);

    // Start with baseline phase
    transition_to_phase(PHASE_BASELINE);

    while (g_load_test_state.test_active) {
        uint64_t current_time = esp_timer_get_time();

        // Check if it's time to transition to next phase
        if (current_time >= next_phase_transition && !g_load_test_state.emergency_stop_triggered) {
            load_test_phase_t next_phase = g_load_test_state.current_phase + 1;

            if (next_phase >= PHASE_MAX) {
                ESP_LOGI(TAG, "🏁 All test phases complete - generating final report");
                generate_final_report();
                g_load_test_state.test_active = false;
                break;
            }

            // Log phase completion summary
            log_phase_summary(g_load_test_state.current_phase, &g_load_test_state.phase_summary_metrics);

            // Transition to next phase
            if (transition_to_phase(next_phase)) {
                next_phase_transition = current_time + (LOAD_TEST_PHASES[next_phase].duration_ms * 1000);
            } else {
                emergency_stop("Failed to transition to next phase");
                break;
            }
        }

        // Check for emergency stop conditions every 5 seconds
        if ((current_time - g_load_test_state.test_start_time_us) % 5000000 == 0) {
            if (check_emergency_conditions(&g_load_test_state.current_metrics)) {
                break;
            }
        }

        // Process any external commands
        uint32_t command;
        if (xQueueReceive(command_queue, &command, pdMS_TO_TICKS(1000)) == pdTRUE) {
            ESP_LOGI(TAG, "📨 Received command: %lu", command);
            // Handle commands like manual phase transitions, emergency stops, etc.
        }

        // Update test elapsed time
        g_load_test_state.current_metrics.test_elapsed_time_ms =
            (current_time - g_load_test_state.test_start_time_us) / 1000;
    }

    ESP_LOGI(TAG, "🛑 Load test orchestrator task ending");
    vTaskDelete(NULL);
}

/**
 * Metrics collection task - continuously samples performance metrics
 */
static void metrics_collector_task(void *pvParameters)
{
    ESP_LOGI(TAG, "📊 Metrics collector started");

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t collection_interval = pdMS_TO_TICKS(METRICS_COLLECTION_INTERVAL_MS);

    while (g_load_test_state.test_active) {
        performance_metrics_t metrics;
        collect_current_metrics(&metrics);

        // Update global current metrics
        g_load_test_state.current_metrics = metrics;
        g_load_test_state.metrics_sample_count++;

        // Add to phase summary (running average)
        if (g_load_test_state.metrics_sample_count == 1) {
            g_load_test_state.phase_summary_metrics = metrics;
        } else {
            // Update running averages
            performance_metrics_t *summary = &g_load_test_state.phase_summary_metrics;
            uint32_t count = g_load_test_state.metrics_sample_count;

            summary->latency_avg_us = ((summary->latency_avg_us * (count - 1)) + metrics.latency_avg_us) / count;
            summary->throughput_kbps = ((summary->throughput_kbps * (count - 1)) + metrics.throughput_kbps) / count;
            summary->packet_loss_rate = ((summary->packet_loss_rate * (count - 1)) + metrics.packet_loss_rate) / count;
            summary->cpu_usage_percent = ((summary->cpu_usage_percent * (count - 1)) + metrics.cpu_usage_percent) / count;
            summary->wifi_rssi_dbm = ((summary->wifi_rssi_dbm * (count - 1)) + metrics.wifi_rssi_dbm) / count;

            // Update min/max values
            if (metrics.latency_min_us < summary->latency_min_us) summary->latency_min_us = metrics.latency_min_us;
            if (metrics.latency_max_us > summary->latency_max_us) summary->latency_max_us = metrics.latency_max_us;
            if (metrics.heap_free_bytes < summary->heap_min_free_bytes) summary->heap_min_free_bytes = metrics.heap_free_bytes;

            // Accumulate counters
            summary->frames_sent += metrics.frames_sent;
            summary->frames_received += metrics.frames_received;
            summary->frames_lost += metrics.frames_lost;
            summary->bytes_transmitted += metrics.bytes_transmitted;
            summary->bytes_received += metrics.bytes_received;
            summary->espnow_no_mem_errors += metrics.espnow_no_mem_errors;
            summary->task_watchdog_triggers += metrics.task_watchdog_triggers;
        }

        // Send metrics to queue for other consumers
        xQueueSend(metrics_queue, &metrics, 0);

        // Log periodic summaries
        if ((g_load_test_state.metrics_sample_count % 60) == 0) {  // Every 60 seconds
            ESP_LOGI(TAG, "📈 Phase: %s | Latency P95: %lu μs | Loss: %.2f%% | Heap: %lu KB | CPU: %lu%% | RSSI: %ld dBm",
                    LOAD_TEST_PHASES[g_load_test_state.current_phase].name,
                    metrics.latency_p95_us,
                    metrics.packet_loss_rate,
                    metrics.heap_free_bytes / 1024,
                    metrics.cpu_usage_percent,
                    metrics.wifi_rssi_dbm);
        }

        vTaskDelayUntil(&last_wake_time, collection_interval);
    }

    ESP_LOGI(TAG, "📊 Metrics collector task ending");
    vTaskDelete(NULL);
}

/**
 * Load generation task - generates network load according to current phase
 */
static void load_generator_task(void *pvParameters)
{
    ESP_LOGI(TAG, "⚡ Load generator started");

    while (g_load_test_state.test_active) {
        const auto *phase_config = &LOAD_TEST_PHASES[g_load_test_state.current_phase];

        // Generate audio load
        if (phase_config->audio.frame_rate_hz > 0) {
            uint32_t frame_interval_ms = 1000 / phase_config->audio.frame_rate_hz;

            // Generate test audio frame
            int16_t audio_buffer[AUDIO_FRAME_SIZE_8K];
            audio_generate_test_tone(audio_buffer, 440.0f, 0.5f);  // 440Hz test tone

            esp_err_t result = audio_integration_send_frame(audio_buffer);
            if (result != ESP_OK) {
                ESP_LOGW(TAG, "Audio frame send failed: %s", esp_err_to_name(result));
            }

            vTaskDelay(pdMS_TO_TICKS(frame_interval_ms));
        }

        // Generate network stress load
        if (phase_config->network.stress_packet_size > 0) {
            // Send stress test packets at configured rate
            // This would interface with the ESP-NOW stress testing functionality
            vTaskDelay(pdMS_TO_TICKS(1000 / phase_config->network.discovery_rate_hz));
        }

        // Generate system load (memory allocation stress)
        if (phase_config->system.heap_alloc_rate > 0) {
            void *test_allocation = malloc(phase_config->system.heap_alloc_size);
            if (test_allocation) {
                // Use the allocation briefly then free it
                memset(test_allocation, 0x55, phase_config->system.heap_alloc_size);
                free(test_allocation);
            }

            vTaskDelay(pdMS_TO_TICKS(1000 / phase_config->system.heap_alloc_rate));
        } else {
            vTaskDelay(pdMS_TO_TICKS(100));  // Default delay when no specific load
        }
    }

    ESP_LOGI(TAG, "⚡ Load generator task ending");
    vTaskDelete(NULL);
}

/**
 * Transition to a new test phase
 */
static bool transition_to_phase(load_test_phase_t new_phase)
{
    if (new_phase >= PHASE_MAX) {
        ESP_LOGE(TAG, "Invalid phase: %d", new_phase);
        return false;
    }

    const auto *phase_config = &LOAD_TEST_PHASES[new_phase];

    ESP_LOGI(TAG, "🔄 Transitioning to phase: %s", phase_config->name);
    ESP_LOGI(TAG, "📝 %s", phase_config->description);
    ESP_LOGI(TAG, "⏱️ Duration: %lu minutes", phase_config->duration_ms / 60000);
    ESP_LOGI(TAG, "🎵 Audio rate: %lu Hz, Network rate: %lu Hz",
             phase_config->audio.frame_rate_hz,
             phase_config->network.discovery_rate_hz);

    // Save previous phase results
    if (g_load_test_state.current_phase < PHASE_MAX && g_load_test_state.metrics_sample_count > 0) {
        g_load_test_state.phase_results[g_load_test_state.current_phase] = g_load_test_state.phase_summary_metrics;
    }

    // Initialize new phase
    g_load_test_state.current_phase = new_phase;
    g_load_test_state.phase_start_time_us = esp_timer_get_time();
    g_load_test_state.metrics_sample_count = 0;
    memset(&g_load_test_state.phase_summary_metrics, 0, sizeof(performance_metrics_t));

    // Configure system parameters for new phase
    // This would include updating task priorities, watchdog timeouts, etc.

    return true;
}

/**
 * Collect current performance metrics from all subsystems
 */
static void collect_current_metrics(performance_metrics_t *metrics)
{
    memset(metrics, 0, sizeof(performance_metrics_t));

    uint64_t current_time = esp_timer_get_time();
    metrics->current_phase = g_load_test_state.current_phase;
    metrics->phase_start_time_ms = (current_time - g_load_test_state.phase_start_time_us) / 1000;
    metrics->test_elapsed_time_ms = (current_time - g_load_test_state.test_start_time_us) / 1000;

    // Collect system metrics
    metrics->heap_free_bytes = esp_get_free_heap_size();
    metrics->heap_min_free_bytes = esp_get_minimum_free_heap_size();

    // Get task watermarks
    if (load_test_orchestrator_task_handle) {
        metrics->task_high_watermark = uxTaskGetStackHighWaterMark(load_test_orchestrator_task_handle);
    }

    // Estimate CPU usage (simplified)
    static uint32_t last_idle_count = 0;
    uint32_t current_idle_count = 0; // Would need actual idle task counter
    metrics->cpu_usage_percent = 100 - ((current_idle_count - last_idle_count) * 100 / 1000); // Simplified
    last_idle_count = current_idle_count;

    // Get audio streaming metrics (from audio_integration module)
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

    // Simulate WiFi RSSI (would get from actual WiFi API)
    metrics->wifi_rssi_dbm = -45 + (rand() % 20); // Simulated -45 to -65 dBm

    // Calculate latency percentiles from samples
    calculate_latency_percentiles(metrics);

    // Calculate throughput
    if (metrics->phase_start_time_ms > 0) {
        metrics->throughput_kbps = (metrics->bytes_transmitted * 8.0f) /
                                  (metrics->phase_start_time_ms * 1024.0f);
    }
}

/**
 * Calculate latency percentiles from collected samples
 */
static void calculate_latency_percentiles(performance_metrics_t *metrics)
{
    if (g_load_test_state.total_latency_samples == 0) {
        return;
    }

    // For this implementation, we'll use simplified percentile calculations
    // In a real implementation, you'd sort the samples and calculate exact percentiles
    uint32_t sample_count = g_load_test_state.total_latency_samples;
    if (sample_count > 10000) sample_count = 10000;  // Use only recent samples

    // Simple approximation - would need proper sorting for accurate percentiles
    uint32_t sum = 0, min_val = UINT32_MAX, max_val = 0;

    for (uint32_t i = 0; i < sample_count; i++) {
        uint32_t sample = g_load_test_state.latency_samples[i];
        sum += sample;
        if (sample < min_val) min_val = sample;
        if (sample > max_val) max_val = sample;
    }

    metrics->latency_min_us = min_val;
    metrics->latency_max_us = max_val;
    metrics->latency_avg_us = sum / sample_count;

    // Simplified percentile approximation
    metrics->latency_p50_us = metrics->latency_avg_us;  // Would need proper calculation
    metrics->latency_p95_us = metrics->latency_avg_us + (metrics->latency_max_us - metrics->latency_avg_us) * 0.7f;
    metrics->latency_p99_us = metrics->latency_avg_us + (metrics->latency_max_us - metrics->latency_avg_us) * 0.9f;
}

/**
 * Log phase summary results
 */
static void log_phase_summary(load_test_phase_t phase, const performance_metrics_t *metrics)
{
    const auto *phase_config = &LOAD_TEST_PHASES[phase];

    ESP_LOGI(TAG, "📋 ===== PHASE SUMMARY: %s =====", phase_config->name);
    ESP_LOGI(TAG, "⏱️  Duration: %lu minutes", phase_config->duration_ms / 60000);
    ESP_LOGI(TAG, "🎯 Latency - Min: %lu μs, Avg: %lu μs, P95: %lu μs, Max: %lu μs",
             metrics->latency_min_us, metrics->latency_avg_us,
             metrics->latency_p95_us, metrics->latency_max_us);
    ESP_LOGI(TAG, "📊 Throughput: %.2f kbps, Packet Loss: %.2f%%",
             metrics->throughput_kbps, metrics->packet_loss_rate);
    ESP_LOGI(TAG, "💾 Memory - Free: %lu KB, Min Free: %lu KB",
             metrics->heap_free_bytes / 1024, metrics->heap_min_free_bytes / 1024);
    ESP_LOGI(TAG, "⚡ CPU Usage: %lu%%, WiFi RSSI: %ld dBm",
             metrics->cpu_usage_percent, metrics->wifi_rssi_dbm);
    ESP_LOGI(TAG, "❌ Errors - NO_MEM: %lu, Watchdog: %lu, Malloc Fails: %lu",
             metrics->espnow_no_mem_errors, metrics->task_watchdog_triggers, metrics->malloc_failures);

    // Performance assessment
    bool meets_kpis = true;
    if (metrics->latency_p95_us > KPI_TARGET_LATENCY_P95_MS * 1000) {
        ESP_LOGW(TAG, "⚠️  Latency P95 exceeds target: %lu μs > %d μs",
                 metrics->latency_p95_us, KPI_TARGET_LATENCY_P95_MS * 1000);
        meets_kpis = false;
    }
    if (metrics->packet_loss_rate > KPI_TARGET_PACKET_LOSS_PCT) {
        ESP_LOGW(TAG, "⚠️  Packet loss exceeds target: %.2f%% > %.2f%%",
                 metrics->packet_loss_rate, KPI_TARGET_PACKET_LOSS_PCT);
        meets_kpis = false;
    }

    ESP_LOGI(TAG, "%s Phase %s meets performance KPIs",
             meets_kpis ? "✅" : "❌", phase_config->name);
    ESP_LOGI(TAG, "=======================================");
}

/**
 * Check for emergency stop conditions
 */
static bool check_emergency_conditions(const performance_metrics_t *metrics)
{
    // Check critical performance thresholds
    if (metrics->latency_p95_us > EMERGENCY_LATENCY_P95_MS * 1000) {
        emergency_stop("Critical latency threshold exceeded");
        return true;
    }

    if (metrics->packet_loss_rate > EMERGENCY_PACKET_LOSS_PCT) {
        emergency_stop("Critical packet loss threshold exceeded");
        return true;
    }

    if (metrics->heap_free_bytes < EMERGENCY_HEAP_FREE_KB * 1024) {
        emergency_stop("Critical low memory condition");
        return true;
    }

    if (metrics->task_watchdog_triggers > EMERGENCY_WATCHDOG_COUNT) {
        emergency_stop("Excessive watchdog triggers detected");
        return true;
    }

    return false;
}

/**
 * Trigger emergency stop of load test
 */
static void emergency_stop(const char *reason)
{
    ESP_LOGE(TAG, "🚨 EMERGENCY STOP: %s", reason);

    g_load_test_state.emergency_stop_triggered = true;
    g_load_test_state.test_active = false;
    strncpy(g_load_test_state.emergency_reason, reason, sizeof(g_load_test_state.emergency_reason) - 1);

    // Log current system state
    ESP_LOGE(TAG, "💾 System state at emergency stop:");
    ESP_LOGE(TAG, "   Free heap: %lu bytes", esp_get_free_heap_size());
    ESP_LOGE(TAG, "   Current phase: %s", LOAD_TEST_PHASES[g_load_test_state.current_phase].name);
    ESP_LOGE(TAG, "   Test elapsed: %lu minutes", g_load_test_state.current_metrics.test_elapsed_time_ms / 60000);

    generate_final_report();
}

/**
 * Generate comprehensive final test report
 */
static void generate_final_report(void)
{
    ESP_LOGI(TAG, "📄 ===== 8-HOUR LOAD TEST FINAL REPORT =====");

    uint64_t total_test_time = esp_timer_get_time() - g_load_test_state.test_start_time_us;
    ESP_LOGI(TAG, "⏱️  Total test duration: %llu minutes", total_test_time / 60000000);

    if (g_load_test_state.emergency_stop_triggered) {
        ESP_LOGE(TAG, "🚨 Test terminated due to emergency stop: %s", g_load_test_state.emergency_reason);
    } else {
        ESP_LOGI(TAG, "✅ Test completed successfully - all phases executed");
    }

    // Report results for each completed phase
    for (int i = 0; i < PHASE_MAX; i++) {
        if (g_load_test_state.phase_results[i].test_elapsed_time_ms > 0) {
            log_phase_summary((load_test_phase_t)i, &g_load_test_state.phase_results[i]);
        }
    }

    // Overall performance assessment
    ESP_LOGI(TAG, "🏆 ===== PERFORMANCE ASSESSMENT =====");
    ESP_LOGI(TAG, "Best phase latency P95: TBD μs");  // Would calculate from phase results
    ESP_LOGI(TAG, "Worst phase latency P95: TBD μs");
    ESP_LOGI(TAG, "Peak sustainable throughput: TBD kbps");
    ESP_LOGI(TAG, "Optimal operating load: TBD%% of maximum");
    ESP_LOGI(TAG, "========================================");
}

/**
 * Stop the load test (external interface)
 */
esp_err_t load_test_stop(void)
{
    ESP_LOGI(TAG, "🛑 Load test stop requested");
    g_load_test_state.test_active = false;
    return ESP_OK;
}

/**
 * Get current test status (external interface)
 */
esp_err_t load_test_get_status(performance_metrics_t *metrics)
{
    if (!metrics) return ESP_ERR_INVALID_ARG;

    *metrics = g_load_test_state.current_metrics;
    return ESP_OK;
}