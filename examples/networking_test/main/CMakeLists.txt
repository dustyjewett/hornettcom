# Main component for networking test
idf_component_register(
    SRCS "main.c" "../../../src/network/mesh_discovery.c"
    INCLUDE_DIRS "." "../../../src" "../../../src/network"
    REQUIRES esp_wifi nvs_flash driver esp_timer esp_event led_strip efuse
)