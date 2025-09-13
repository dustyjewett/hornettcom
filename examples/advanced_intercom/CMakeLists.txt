# CMakeLists.txt for Advanced Hornettcom Example
cmake_minimum_required(VERSION 3.16)

# Set project name
set(PROJECT_NAME "hornett_advanced_intercom")

# Include ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Define the project
project(${PROJECT_NAME})

# Add Hornettcom source directories to include path
target_include_directories(${PROJECT_NAME}.elf PRIVATE 
    "../../src"
    "../../src/main"
    "../../src/hardware"
    "../../src/network"
    "../../src/audio"
    "../../src/power"
)

# Add source files to build
target_sources(${PROJECT_NAME}.elf PRIVATE
    "../../src/network/mesh_discovery.c"
    # TLV320DAC3100 and TFT display implementation files will be added here
)

# Link required ESP-IDF components
target_link_libraries(${PROJECT_NAME}.elf
    esp_wifi
    esp_mesh
    esp_event
    nvs_flash
    freertos
    log
    driver
    esp_timer
    # Graphics libraries for TFT display
    # esp_lcd (for ST7789 support)
    # adafruit_gfx (when available as component)
)

# Add component dependencies for display
# idf_component_register(REQUIRES esp_lcd spi_flash)

# Set optimization level for audio performance
target_compile_options(${PROJECT_NAME}.elf PRIVATE -O2)