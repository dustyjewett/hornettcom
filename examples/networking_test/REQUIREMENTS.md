# Hornettcom ESP-NOW Requirements

This file captures all specific requirements and requests from development sessions.

## Current Requirements

### Network Protocol Requirements
- **ESP-NOW Implementation**: Use ESP-NOW for low-latency communication (<20ms target vs 226ms ESP-MESH)
- **Broadcast Storm Prevention**: Implement collision avoidance with randomized timing intervals
- **Device Role Architecture**: Single HOST receives audio from multiple CLIENT devices
- **Message Types**: Support DISCOVERY, HEARTBEAT, PING/PONG, AUDIO_DATA, SYNC, CONTROL
- **Sequence Number Tracking**: All messages must include incrementing sequence numbers
- **Latency Measurement**: Track individual message latency with microsecond precision

### Hardware Requirements
- **ESP32-S3-Zero Compatibility**: Support WS2812 LEDs with GRB color format (not RGB)
- **LED Status Indication**:
  - Green: Connected and ready
  - Blue: ESP-NOW initializing
  - Yellow: Sending/receiving data
  - Purple: Discovery mode
  - Red: Error or disconnected
- **Button Input**: Boot button triggers discovery broadcasts

### Logging & Analysis Requirements
- **ESP32-Debugger Compatibility**: Logs must be compatible with existing analysis tools *(Updated: LogAnalyzer.ts enhanced for ESP-NOW format)*
- **Rich Structured Logging**: Include device names, MAC addresses, sequence numbers, latency per message
- **Message Flow Tracking**: Log format similar to MESH version for analysis continuity
- **Performance Metrics**: Regular statistics reporting (sent/received counts, average latency)
- **ESP-NOW Log Format Support**: LogAnalyzer handles both ESP-NOW (📊 Stats, µs latency) and legacy ESP-MESH formats

### Development Workflow Requirements
- **Build Verification**: Always build after making changes to verify compilation
- **Shell Environment Setup**: Request for persistent ESP-IDF environment setup (setup-esp.sh created)
- **LED Interference Elimination**: Remove LED blinking during message processing to avoid RMT channel conflicts

### Performance Requirements
- **Target Latency**: <20ms for real-time speech (achieved <5ms in testing)
- **Timestamp Precision**: Use 32-bit microsecond timestamps to avoid rollover issues
- **Collision Avoidance**: Randomized intervals (60-90s PING, 2-3min Discovery) with random response delays

## Removed/Deprecated Requirements

### ~~Network Protocol~~
- ~~**ESP-MESH Implementation**: Use ESP-WIFI-MESH for device communication~~ *(Removed: migrated to ESP-NOW for better latency performance)*
- ~~**Mesh Topology**: Automatic mesh network formation and healing~~ *(Removed: simplified to broadcast architecture)*
- ~~**Complex Routing**: Multi-hop message routing through mesh network~~ *(Removed: direct ESP-NOW broadcast is sufficient)*

### ~~LED Features~~
- ~~**LED Blinking During Messages**: Visual feedback for each message type~~ *(Removed: caused RMT channel interference affecting latency)*

### ~~Timestamp Format~~
- ~~**16-bit Millisecond Timestamps**: Use lower 16 bits of millisecond timestamp~~ *(Removed: caused rollover issues, replaced with 32-bit microseconds)*

## Phase Progress

### Completed Phases
- [x] **Phase 1**: Research & Compliance (FCC, hardware, protocols)
- [x] **Phase 2**: Core Architecture (audio processing, project structure)
- [x] **Phase 3**: Prototype Development (device discovery, communication testing)
- [x] **Phase 4**: Audio Implementation (codec selection, processing)
- [x] **ESP-NOW Migration**: Complete migration from ESP-MESH to ESP-NOW

### Current Phase
- **Phase 5**: Network Features - Multi-device mesh networking integration with audio streaming

### Upcoming Phases
- **Phase 6**: Hardware Integration (TRRS interface, battery management)
- **Phase 7**: Testing & Optimization (range testing, FCC compliance verification)

## Technical Decisions Log

### Network Architecture
- **Decision**: Migrated from ESP-MESH to ESP-NOW
- **Reasoning**: ESP-MESH had 226ms average latency, ESP-NOW achieves <5ms
- **Impact**: Simplified architecture, better performance, removed mesh complexity

### Timestamp Handling
- **Decision**: Changed from 16-bit millisecond to 32-bit microsecond timestamps
- **Reasoning**: 16-bit rollover caused latency calculation errors
- **Impact**: Proper latency measurement, handles longer uptimes

### LED Control Strategy
- **Decision**: Disabled LED blinking during message processing
- **Reasoning**: RMT channel conflicts caused timing interference
- **Impact**: Improved latency consistency, removed visual feedback

### Collision Avoidance
- **Decision**: Implemented randomized timing intervals for broadcasts
- **Reasoning**: Synchronized broadcasts caused network congestion
- **Impact**: Reduced broadcast storms, more consistent latency

## Future Considerations
- Audio streaming integration over ESP-NOW network
- Full-duplex intercom functionality testing
- Hardware integration with TRRS audio interface
- Battery management and power optimization