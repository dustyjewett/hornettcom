# Main component for networking test
# Using ESP-NOW implementation for low-latency real-time speech

idf_component_register(
    SRCS "main_espnow.c" "espnow_hornett.c" "audio_integration.c" "load_test_integration.c" "metrics_json.c"
    INCLUDE_DIRS "."
    REQUIRES esp_wifi nvs_flash driver esp_timer esp_event led_strip efuse json
)

# Define device type via compiler flags
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    CONFIG_DEVICE_ESP32_S3_ZERO=1
    CONFIG_DEVICE_ESP32_S3_TFT_FEATHER=1
    CONFIG_EXPECTED_NETWORK_SIZE=5
    # Host mode will be determined dynamically based on device MAC address
)