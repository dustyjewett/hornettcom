/**
 * @file load_test_integration.h
 * @brief Integration layer between load test framework and ESP32 devices
 */

#ifndef LOAD_TEST_INTEGRATION_H
#define LOAD_TEST_INTEGRATION_H

#include "load_test_config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Start load test on device
 */
esp_err_t load_test_device_start(load_test_phase_t initial_phase);

/**
 * Update current load test phase
 */
esp_err_t load_test_device_set_phase(load_test_phase_t new_phase);

/**
 * Collect current device metrics for load test
 */
esp_err_t load_test_device_get_metrics(performance_metrics_t *metrics);

/**
 * Stop device load test
 */
esp_err_t load_test_device_stop(void);

/**
 * Check if device is running load test
 */
bool load_test_device_is_active(void);

/**
 * Get current load test phase
 */
load_test_phase_t load_test_device_get_current_phase(void);

#ifdef __cplusplus
}
#endif

#endif // LOAD_TEST_INTEGRATION_H