# CMakeLists.txt for Basic Intercom Example
cmake_minimum_required(VERSION 3.16)

# Set project name
set(PROJECT_NAME "hornett_basic_intercom")

# Include ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Define the project
project(${PROJECT_NAME})

# Add Hornettcom source directories to include path
target_include_directories(${PROJECT_NAME}.elf PRIVATE 
    "../../src"
    "../../src/audio"  
    "../../src/network"
    "../../src/power"
    "../../src/hardware"
)

# Link required ESP-IDF components
target_link_libraries(${PROJECT_NAME}.elf
    esp_wifi
    esp_mesh
    esp_event
    nvs_flash
    freertos
    log
)