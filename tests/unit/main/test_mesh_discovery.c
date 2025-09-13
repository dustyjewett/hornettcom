/**
 * @file test_mesh_discovery.c
 * @brief Unit tests for mesh discovery functionality
 * 
 * Tests device discovery, pairing, and mesh communication using Unity testing framework
 */

#include "unity.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "string.h"
#include "../../../src/network/mesh_discovery.h"

static int callback_count = 0;
static hornett_mesh_device_t last_discovered_device;

static void test_discovery_callback(const hornett_mesh_device_t* device)
{
    callback_count++;
    memcpy(&last_discovered_device, device, sizeof(hornett_mesh_device_t));
}

void setUp(void)
{
    callback_count = 0;
    memset(&last_discovered_device, 0, sizeof(hornett_mesh_device_t));
}

void tearDown(void)
{
    // Cleanup after each test
}

void test_mesh_discovery_init(void)
{
    esp_err_t result = hornett_mesh_discovery_init(test_discovery_callback);
    TEST_ASSERT_EQUAL(ESP_OK, result);
    
    // Test with NULL callback (should still work)
    result = hornett_mesh_discovery_init(NULL);
    TEST_ASSERT_EQUAL(ESP_OK, result);
}

void test_add_discovered_device(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    uint8_t test_mac[] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    int8_t test_rssi = -45;
    uint8_t test_layer = 2;
    
    esp_err_t result = hornett_mesh_add_discovered_device(test_mac, test_rssi, test_layer);
    TEST_ASSERT_EQUAL(ESP_OK, result);
    
    // Verify callback was called
    TEST_ASSERT_EQUAL(1, callback_count);
    TEST_ASSERT_EQUAL_MEMORY(test_mac, last_discovered_device.mac_address, 6);
    TEST_ASSERT_EQUAL(test_rssi, last_discovered_device.rssi);
    TEST_ASSERT_EQUAL(test_layer, last_discovered_device.layer);
    
    // Verify device ID generation
    TEST_ASSERT_EQUAL_STRING("HORNETT_789ABC", last_discovered_device.device_id);
}

void test_add_duplicate_device(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    uint8_t test_mac[] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    
    // Add device first time
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(test_mac, -45, 2));
    TEST_ASSERT_EQUAL(1, callback_count);
    
    // Add same device again with different RSSI
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(test_mac, -50, 3));
    
    // Callback should still be called only once (no new device)
    TEST_ASSERT_EQUAL(1, callback_count);
    
    // But device info should be updated
    TEST_ASSERT_EQUAL(-50, last_discovered_device.rssi);
    TEST_ASSERT_EQUAL(3, last_discovered_device.layer);
}

void test_get_discovered_devices(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    // Add multiple test devices
    uint8_t mac1[] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    uint8_t mac2[] = {0x22, 0x22, 0x22, 0x22, 0x22, 0x22};
    uint8_t mac3[] = {0x33, 0x33, 0x33, 0x33, 0x33, 0x33};
    
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac1, -40, 1));
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac2, -50, 2));
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac3, -60, 3));
    
    // Get device list
    hornett_mesh_device_t devices[10];
    size_t count = 10;
    
    esp_err_t result = hornett_mesh_get_discovered_devices(devices, &count);
    TEST_ASSERT_EQUAL(ESP_OK, result);
    TEST_ASSERT_EQUAL(3, count);
    
    // Verify devices are returned
    bool found_device1 = false, found_device2 = false, found_device3 = false;
    
    for (size_t i = 0; i < count; i++) {
        if (memcmp(devices[i].mac_address, mac1, 6) == 0) {
            found_device1 = true;
            TEST_ASSERT_EQUAL(-40, devices[i].rssi);
        } else if (memcmp(devices[i].mac_address, mac2, 6) == 0) {
            found_device2 = true;
            TEST_ASSERT_EQUAL(-50, devices[i].rssi);
        } else if (memcmp(devices[i].mac_address, mac3, 6) == 0) {
            found_device3 = true;
            TEST_ASSERT_EQUAL(-60, devices[i].rssi);
        }
    }
    
    TEST_ASSERT_TRUE(found_device1);
    TEST_ASSERT_TRUE(found_device2);
    TEST_ASSERT_TRUE(found_device3);
}

void test_find_device_by_id(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    uint8_t test_mac[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(test_mac, -35, 1));
    
    hornett_mesh_device_t found_device;
    esp_err_t result = hornett_mesh_find_device_by_id("HORNETT_DDEEFF", &found_device);
    
    TEST_ASSERT_EQUAL(ESP_OK, result);
    TEST_ASSERT_EQUAL_MEMORY(test_mac, found_device.mac_address, 6);
    TEST_ASSERT_EQUAL(-35, found_device.rssi);
    TEST_ASSERT_EQUAL_STRING("HORNETT_DDEEFF", found_device.device_id);
    
    // Test with non-existent device
    result = hornett_mesh_find_device_by_id("HORNETT_NONEXIST", &found_device);
    TEST_ASSERT_EQUAL(ESP_ERR_NOT_FOUND, result);
}

void test_device_count(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    TEST_ASSERT_EQUAL(0, hornett_mesh_get_device_count());
    
    uint8_t mac1[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06};
    uint8_t mac2[] = {0x06, 0x05, 0x04, 0x03, 0x02, 0x01};
    
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac1, -40, 1));
    TEST_ASSERT_EQUAL(1, hornett_mesh_get_device_count());
    
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac2, -45, 2));
    TEST_ASSERT_EQUAL(2, hornett_mesh_get_device_count());
    
    // Adding duplicate should not increase count
    ESP_ERROR_CHECK(hornett_mesh_add_discovered_device(mac1, -50, 1));
    TEST_ASSERT_EQUAL(2, hornett_mesh_get_device_count());
}

void test_invalid_parameters(void)
{
    ESP_ERROR_CHECK(hornett_mesh_discovery_init(test_discovery_callback));
    
    // Test NULL MAC address
    esp_err_t result = hornett_mesh_add_discovered_device(NULL, -40, 1);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, result);
    
    // Test NULL parameters for get_devices
    result = hornett_mesh_get_discovered_devices(NULL, NULL);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, result);
    
    // Test NULL parameters for find_device
    hornett_mesh_device_t device;
    result = hornett_mesh_find_device_by_id(NULL, &device);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, result);
    
    result = hornett_mesh_find_device_by_id("test", NULL);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, result);
}

void app_main(void)
{
    UNITY_BEGIN();
    
    RUN_TEST(test_mesh_discovery_init);
    RUN_TEST(test_add_discovered_device);
    RUN_TEST(test_add_duplicate_device);
    RUN_TEST(test_get_discovered_devices);
    RUN_TEST(test_find_device_by_id);
    RUN_TEST(test_device_count);
    RUN_TEST(test_invalid_parameters);
    
    UNITY_END();
}