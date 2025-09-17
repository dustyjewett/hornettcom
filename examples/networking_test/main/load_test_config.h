/**
 * @file load_test_config.h
 * @brief 8-hour ESP-NOW network load test configuration
 *
 * Comprehensive performance testing framework to determine optimal
 * network performance under various load conditions over extended periods.
 */

#ifndef LOAD_TEST_CONFIG_H
#define LOAD_TEST_CONFIG_H

#include <stdint.h>
#include <stdbool.h>

// Test duration and timing
#define LOAD_TEST_DURATION_HOURS    8
#define LOAD_TEST_DURATION_MS       (LOAD_TEST_DURATION_HOURS * 60 * 60 * 1000)
#define TEST_PHASE_DURATION_MS      (30 * 60 * 1000)  // 30 minutes per phase

// Test phases for progressive load testing
typedef enum {
    PHASE_BASELINE = 0,         // Minimal load - establish baseline
    PHASE_LIGHT_LOAD,          // 25% target load
    PHASE_MEDIUM_LOAD,         // 50% target load
    PHASE_HEAVY_LOAD,          // 75% target load
    PHASE_MAX_LOAD,            // 100% target load
    PHASE_OVERLOAD,            // 125% target load (stress test)
    PHASE_BURST,               // Variable burst patterns
    PHASE_SUSTAINED,           // Sustained maximum throughput
    PHASE_RECOVERY,            // Return to baseline
    PHASE_ENDURANCE,           // Final endurance test
    PHASE_MAX
} load_test_phase_t;

// Audio streaming test parameters
typedef struct {
    uint32_t frame_rate_hz;         // Frames per second
    uint32_t frame_size_bytes;      // Audio frame payload size
    uint32_t burst_size;            // Frames per burst (0 = continuous)
    uint32_t burst_interval_ms;     // Interval between bursts
    bool     enable_retries;        // Enable ESP-NOW retry logic
    uint32_t max_retry_count;       // Maximum retries per frame
} audio_load_config_t;

// Network stress test parameters
typedef struct {
    uint32_t discovery_rate_hz;     // Discovery packets per second
    uint32_t ping_rate_hz;          // Ping packets per second
    uint32_t stress_packet_size;    // Size of stress test packets
    uint32_t concurrent_streams;    // Number of simultaneous audio streams
    bool     enable_fragmentation;  // Test large packet fragmentation
} network_load_config_t;

// Memory and system stress parameters
typedef struct {
    uint32_t heap_alloc_rate;       // Allocations per second
    uint32_t heap_alloc_size;       // Size per allocation
    uint32_t task_create_rate;      // Task creations per minute
    bool     enable_gc_stress;      // Force garbage collection pressure
    uint32_t watchdog_timeout_ms;   // Task watchdog timeout
} system_load_config_t;

// Performance metrics collection
typedef struct {
    // Latency metrics
    uint32_t latency_min_us;
    uint32_t latency_max_us;
    uint32_t latency_avg_us;
    uint32_t latency_p50_us;        // 50th percentile
    uint32_t latency_p95_us;        // 95th percentile
    uint32_t latency_p99_us;        // 99th percentile

    // Throughput metrics
    uint32_t frames_sent;
    uint32_t frames_received;
    uint32_t frames_lost;
    uint32_t bytes_transmitted;
    uint32_t bytes_received;
    float    throughput_kbps;
    float    packet_loss_rate;

    // System metrics
    uint32_t heap_free_bytes;
    uint32_t heap_min_free_bytes;
    uint32_t task_high_watermark;
    uint32_t cpu_usage_percent;
    uint32_t wifi_rssi_dbm;

    // Error counts
    uint32_t espnow_no_mem_errors;
    uint32_t espnow_timeout_errors;
    uint32_t task_watchdog_triggers;
    uint32_t malloc_failures;
    uint32_t queue_full_errors;

    // Test phase info
    load_test_phase_t current_phase;
    uint32_t phase_start_time_ms;
    uint32_t test_elapsed_time_ms;
} performance_metrics_t;

// Load test configuration for each phase
static const struct {
    load_test_phase_t phase;
    const char* name;
    audio_load_config_t audio;
    network_load_config_t network;
    system_load_config_t system;
    uint32_t duration_ms;
    const char* description;
} LOAD_TEST_PHASES[] = {
    {
        .phase = PHASE_BASELINE,
        .name = "Baseline",
        .audio = {.frame_rate_hz = 10, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 1, .ping_rate_hz = 1, .stress_packet_size = 0, .concurrent_streams = 1, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 0, .heap_alloc_size = 0, .task_create_rate = 0, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Establish baseline performance with minimal load"
    },
    {
        .phase = PHASE_LIGHT_LOAD,
        .name = "Light Load",
        .audio = {.frame_rate_hz = 25, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 2, .ping_rate_hz = 2, .stress_packet_size = 100, .concurrent_streams = 1, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 10, .heap_alloc_size = 512, .task_create_rate = 0, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Light load testing - 25% of target performance"
    },
    {
        .phase = PHASE_MEDIUM_LOAD,
        .name = "Medium Load",
        .audio = {.frame_rate_hz = 50, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 5, .ping_rate_hz = 5, .stress_packet_size = 250, .concurrent_streams = 2, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 25, .heap_alloc_size = 1024, .task_create_rate = 1, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Medium load testing - 50% of target performance"
    },
    {
        .phase = PHASE_HEAVY_LOAD,
        .name = "Heavy Load",
        .audio = {.frame_rate_hz = 75, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 2},
        .network = {.discovery_rate_hz = 10, .ping_rate_hz = 10, .stress_packet_size = 500, .concurrent_streams = 3, .enable_fragmentation = true},
        .system = {.heap_alloc_rate = 50, .heap_alloc_size = 2048, .task_create_rate = 2, .enable_gc_stress = true, .watchdog_timeout_ms = 3000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Heavy load testing - 75% of target performance"
    },
    {
        .phase = PHASE_MAX_LOAD,
        .name = "Maximum Load",
        .audio = {.frame_rate_hz = 100, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 2},
        .network = {.discovery_rate_hz = 20, .ping_rate_hz = 20, .stress_packet_size = 1000, .concurrent_streams = 4, .enable_fragmentation = true},
        .system = {.heap_alloc_rate = 100, .heap_alloc_size = 4096, .task_create_rate = 5, .enable_gc_stress = true, .watchdog_timeout_ms = 3000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Maximum sustained load testing - 100% target performance"
    },
    {
        .phase = PHASE_OVERLOAD,
        .name = "Overload Stress",
        .audio = {.frame_rate_hz = 125, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = false, .max_retry_count = 0},
        .network = {.discovery_rate_hz = 50, .ping_rate_hz = 50, .stress_packet_size = 1400, .concurrent_streams = 6, .enable_fragmentation = true},
        .system = {.heap_alloc_rate = 200, .heap_alloc_size = 8192, .task_create_rate = 10, .enable_gc_stress = true, .watchdog_timeout_ms = 2000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Overload stress testing - 125% beyond target capacity"
    },
    {
        .phase = PHASE_BURST,
        .name = "Burst Patterns",
        .audio = {.frame_rate_hz = 50, .frame_size_bytes = 160, .burst_size = 10, .burst_interval_ms = 500, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 5, .ping_rate_hz = 5, .stress_packet_size = 500, .concurrent_streams = 2, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 25, .heap_alloc_size = 1024, .task_create_rate = 1, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Variable burst pattern testing for bursty traffic"
    },
    {
        .phase = PHASE_SUSTAINED,
        .name = "Sustained Peak",
        .audio = {.frame_rate_hz = 100, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 1},
        .network = {.discovery_rate_hz = 10, .ping_rate_hz = 10, .stress_packet_size = 800, .concurrent_streams = 3, .enable_fragmentation = true},
        .system = {.heap_alloc_rate = 75, .heap_alloc_size = 2048, .task_create_rate = 2, .enable_gc_stress = true, .watchdog_timeout_ms = 3000},
        .duration_ms = TEST_PHASE_DURATION_MS * 2,  // Extended 1-hour sustained test
        .description = "Extended sustained peak performance testing"
    },
    {
        .phase = PHASE_RECOVERY,
        .name = "Recovery",
        .audio = {.frame_rate_hz = 25, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 2, .ping_rate_hz = 2, .stress_packet_size = 100, .concurrent_streams = 1, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 10, .heap_alloc_size = 512, .task_create_rate = 0, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS,
        .description = "Recovery phase - return to low load and measure recovery"
    },
    {
        .phase = PHASE_ENDURANCE,
        .name = "Final Endurance",
        .audio = {.frame_rate_hz = 50, .frame_size_bytes = 160, .burst_size = 0, .burst_interval_ms = 0, .enable_retries = true, .max_retry_count = 3},
        .network = {.discovery_rate_hz = 5, .ping_rate_hz = 5, .stress_packet_size = 250, .concurrent_streams = 2, .enable_fragmentation = false},
        .system = {.heap_alloc_rate = 25, .heap_alloc_size = 1024, .task_create_rate = 1, .enable_gc_stress = false, .watchdog_timeout_ms = 5000},
        .duration_ms = TEST_PHASE_DURATION_MS * 2,  // Extended final endurance test
        .description = "Final endurance test - verify stable long-term performance"
    }
};

// Test control and monitoring functions
typedef struct {
    bool (*start_phase)(load_test_phase_t phase);
    bool (*collect_metrics)(performance_metrics_t* metrics);
    bool (*log_metrics)(const performance_metrics_t* metrics, const char* phase_name);
    bool (*check_stability)(const performance_metrics_t* metrics);
    bool (*adjust_load)(load_test_phase_t phase, float load_factor);
    void (*emergency_stop)(const char* reason);
} load_test_interface_t;

// Key performance indicators to track
#define KPI_TARGET_LATENCY_P95_MS    20      // 95th percentile < 20ms
#define KPI_TARGET_PACKET_LOSS_PCT   1.0     // < 1% packet loss
#define KPI_TARGET_THROUGHPUT_KBPS   64      // Target throughput
#define KPI_MIN_HEAP_FREE_KB         50      // Minimum free heap
#define KPI_MAX_CPU_USAGE_PCT        80      // Maximum CPU usage
#define KPI_MAX_TASK_WATCHDOG        5       // Maximum watchdog triggers per hour

// Performance boundaries for emergency stop
#define EMERGENCY_LATENCY_P95_MS     1000    // > 1 second latency
#define EMERGENCY_PACKET_LOSS_PCT    10.0    // > 10% packet loss
#define EMERGENCY_HEAP_FREE_KB       5       // < 5KB free heap
#define EMERGENCY_WATCHDOG_COUNT     20      // > 20 watchdog triggers in 5 minutes

// Data collection intervals
#define METRICS_COLLECTION_INTERVAL_MS   1000    // Collect every second
#define METRICS_SUMMARY_INTERVAL_MS      60000   // Summarize every minute
#define METRICS_CHECKPOINT_INTERVAL_MS   300000  // Checkpoint every 5 minutes

#endif // LOAD_TEST_CONFIG_H