# CMakeLists.txt for Mesh Network Test Example
cmake_minimum_required(VERSION 3.16)

# Set project name  
set(PROJECT_NAME "hornett_mesh_test")

# Include ESP-IDF build system
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Define the project
project(${PROJECT_NAME})

# Add Hornettcom source directories to include path
target_include_directories(${PROJECT_NAME}.elf PRIVATE 
    "../../src"
    "../../src/network"
)

# Add source files to build
target_sources(${PROJECT_NAME}.elf PRIVATE
    "../../src/network/mesh_discovery.c"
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