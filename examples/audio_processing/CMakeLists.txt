# Audio Processing Example for Hornettcom
# Phase 4: Audio Implementation

cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(hornett_audio_processing)

# Enable C++11 for advanced audio processing features
set(CMAKE_CXX_STANDARD 11)