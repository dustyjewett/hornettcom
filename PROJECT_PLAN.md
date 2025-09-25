# Project Hornettcom

## Goal

Hornettcom is intended to be an open source project that creates an intercom network.
- BYOD - Bring your own devices. Hardware accepts a standard TRRS plug, allowing any standard headphones to work with it.
- Mobile - Battery powered devices allow system to be used on walks, hikes, or anywhere.
- Full Duplex - All devices are able to transmit and receive at the same time. Because devices use headsets, feedback is not a concern.
- Local - Devices are short range, ensuring that we don't break FCC rules
- Built on Standards - Uses existing standards as much as possible, uses existing libraries as much as possible.

## Key Technical Challenges

### Hardware Layer
- TRRS audio interface design for universal headphone compatibility  
- Battery-powered wireless transceiver with good range/power balance
- Compact form factor for portability

### Software/Firmware
- Real-time full-duplex audio processing with minimal latency
- Mesh networking for multi-device communication
- Power-efficient wireless protocols
- Device discovery and automatic pairing

### Regulatory
- FCC Part 15 compliance for unlicensed operation
- Proper power output limits for short-range devices

## Development Phases

### Phase 1: Research & Compliance
- [x] Research hardware requirements and components for TRRS audio interface
- [x] Research FCC compliance for short-range devices
- [x] Design wireless communication protocol for short-range networking
- [x] Plan battery power management system

#### TRRS Audio Interface Research Results
**Component Requirements:**
- CTIA standard TRRS connector (dominant standard, Apple-compatible)
- Microphone preamp ICs: TI's ultra-low-noise preamps with configurable gain
- Audio amplifier ICs: Class-D amplifiers (90%+ efficiency) like TPA3118 (2x15W) or TPA2011D1 (3.2W mono)
- Electret microphone bias: 1.5V with RC filter (R=1kΩ, C=47μF)
- Op-amp solutions: TI Burr-Brown technology for superior audio quality

**Circuit Design Considerations:**
- Shielded cables and short audio paths for noise reduction
- Common ground connections for signal integrity
- 4.5-24V DC operating range for battery compatibility
- Plug-in power systems for electret microphones

#### FCC Compliance Research Results
**Part 15 Subpart C - Intentional Radiators:**
- ISM Band Power Limits: 915 MHz & 2.4 GHz bands allow 500 mV/m at 3 meters
- Intercom operations permitted under Part 15.247 (not primary mode of operation)
- No license required for compliant devices
- Must accept interference and not cause harmful interference

**Frequency Band Options:**
- 902-928 MHz: Half-duplex intercom systems allowed under §15.247
- 2400-2483.5 MHz: Spread spectrum systems with frequency hopping
- Frequency hopping requires 25 kHz minimum channel separation

**Authorization Requirements:**
- FCC certification required before marketing/importing
- Supplier's Declaration of Conformity or full FCC certification
- Equipment must be tested for compliance before sale

#### Wireless Protocol Design Results
**Recommended Approach: ESP32-Based Mesh Network**
- ESP32 with ESP-WIFI-MESH for 2.4 GHz operation (FCC Part 15 compliant)
- Real-time audio streaming capability: >10 Mbps mesh bandwidth
- ESP-RTC framework for ultra-low-latency voice transmission
- Built-in AEC (acoustic echo cancellation), BNS (noise suppression), AGC (auto gain control)

**Protocol Stack:**
- Physical: IEEE 802.11 b/g/n (2.4 GHz, up to 54 Mbps)
- Network: ESP-WIFI-MESH with custom flow control for audio
- Application: Custom intercom protocol with 1456-byte packet sizes

**Alternative Protocols Considered:**
- Thread: IPv6-based, self-healing mesh with AES encryption
- Zigbee: IEEE 802.15.4 based, excellent for low-data rate applications
- ESP-NOW: Direct MAC-based communication for minimal latency

**Key Design Decisions:**
- ESP32 chosen for integrated WiFi, Bluetooth, processing power, and audio DSP capabilities
- 2.4 GHz band selected for optimal range/power balance and FCC compliance
- Mesh topology ensures redundancy and coverage extension

#### Battery Power Management System Plan
**Battery Technology: Lithium-Ion/LiPo**
- 18650 Li-Ion or 3.7V LiPo batteries via JST connector
- TP4056 charging module with CC/CV charging method
- Protection IC: FS312F-G (2.9V±0.08V cutoff) for battery safety

**Power Management Circuit:**
- Automatic USB/battery switching with hot-swap capability
- Battery monitor: MAX17048 or LC709203F (I2C voltage/charge reporting)
- Step-up converter: 2.8V-4.2V battery range to 3.3V/5V system power

**ESP32 Power Optimization:**
- Deep sleep: 0.01mA (3.3V) to 0.05mA (4.8V) - 8500+ hour battery life
- Light sleep: ~0.8mA with RAM retention for quick wake
- Active WiFi: 200-250mA budget for WROOM32 module
- Power management: CONFIG_PM_ENABLE for automatic I2S clock adjustment

**Audio Codec Power Strategy:**
- ES8311 mono codec: Low-power solution for voice communication
- ES8388 stereo codec: Higher quality option with increased power consumption
- MAX98357 I2S amplifier: 2.7V-5.5V operation, 3.2W@4Ω output
- Optimize sampling rates: 16-48kHz PCM for voice applications

**Battery Life Estimates:**
- 850mAh battery: 12.5 hours active WiFi, 1000+ hours light sleep
- Strategic deep sleep between transmissions maximizes battery life

### Phase 2: Core Architecture
- [x] Design full-duplex audio processing architecture
- [x] Create initial project structure and documentation
- [x] Develop audio codec and transmission protocols

#### Full-Duplex Audio Processing Architecture
**Core Framework: ESP-IDF + ESP-ADF + ESP-RTC Stack**
- ESP-IDF I2S driver with full-duplex mode (shared clock signals)
- ESP-ADF for audio processing pipeline and protocol support
- ESP-RTC v1.2.0 for ultra-low latency real-time communication

**Audio Processing Pipeline:**
1. **Input Stage**: INMP441 I2S microphone → ESP32 I2S0 RX
2. **DSP Processing**: ESP32-SpeexDSP library for AEC/NS/AGC
   - Acoustic Echo Cancellation (AEC): Remove speaker feedback
   - Noise Suppression (NS): Background noise reduction
   - Automatic Gain Control (AGC): Consistent volume levels
3. **Output Stage**: ESP32 I2S1 TX → MAX98357A I2S amplifier → TRRS

**Library Stack:**
- **Core**: ESP-IDF v5.3+ with I2S full-duplex support
- **Audio Framework**: ESP-ADF v2.0+ for multimedia protocols
- **DSP Processing**: ESP32-SpeexDSP for real-time audio enhancement
- **Communication**: ESP-RTC with SIP stack and media protocols
- **Alternative**: Arduino ESP_I2S library for simpler implementations

**Architecture Benefits:**
- Uses established libraries (avoiding reinvention per project requirements)
- Professional-grade AEC/NS/AGC through SpeexDSP
- Hardware-accelerated I2S with dual peripheral support
- Mesh network compatibility through ESP-RTC SIP stack

#### Updated Hardware Architecture (ESP32-S3 Reverse TFT Feather + TLV320DAC3100)
**Professional Audio Integration:**
- TLV320DAC3100 I2S DAC with built-in TRRS jack and microphone input
- Hardware volume control and automatic gain control (AGC)
- Professional headphone amplification and line output
- Real-time audio level monitoring for VU meter display
- Automatic headphone detection and output switching

**Visual Status Display:**
- 135x240 ST7789 TFT display for real-time status monitoring
- Mesh network visualization with device discovery indicators
- Audio level VU meters and volume controls
- Battery status and charging indicators
- Call status and duration display
- Multi-screen interface (Main/Mesh/Audio/Settings/Error)

**Enhanced Software Stack:**
- Adafruit GFX + ST7789 libraries for graphics rendering
- LVGL integration for advanced UI elements
- Hardware abstraction layer for TLV320DAC3100 control
- Real-time display updates with 250ms refresh rate
- Power-saving display modes for battery optimization

#### Audio Codec and Transmission Protocol Implementation
**Multi-Codec Support for Interoperability:**
- G.711 (PCMU/PCMA): Maximum compatibility, 64 kbps, 8 kHz sampling
- G.722: Wideband HD audio, 64 kbps, 16 kHz sampling  
- Opus: Variable bitrate 6-510 kbps, 48 kHz clock rate with dynamic adaptation
- Automatic codec selection based on network conditions and peer capabilities

**RTP/RTCP Protocol Stack:**
- Standard RTP headers with mesh-optimized 1456-byte packet sizes
- RTCP quality monitoring with 5-second reporting intervals
- Jitter buffer and packet loss compensation algorithms
- Round-trip time measurement for latency optimization

**SIP Signaling for Device Discovery:**
- Lightweight SIP implementation for mesh device discovery
- SDP-based codec negotiation and capability exchange
- Device registration and session management
- Support for up to 32 concurrent devices in mesh network

**Protocol Integration:**
- ESP-RTC SIP stack adapted for mesh networking
- RFC-compliant RTP payload formats for interoperability
- RTCP feedback for quality monitoring and adaptive bitrate control

#### Prototype Development Results
**Device Discovery and Pairing Implementation:**
- ESP-WIFI-MESH based device discovery with automatic network formation
- Mesh discovery module with callback-based device notifications
- Device list management with MAC address tracking and RSSI monitoring
- Automatic device ID generation and stale device cleanup
- Thread-safe device list operations with mutex protection

**Communication Testing Framework:**
- Multi-device mesh network communication test example
- PING/PONG latency measurement between devices
- Simulated audio data transmission (160-byte packets)
- Message sequence tracking and delivery confirmation
- Communication statistics monitoring and reporting

**Testing Infrastructure:**
- Unity-based unit tests for mesh discovery functionality  
- Comprehensive test coverage for device management operations
- Parameter validation and error handling verification
- Example applications for basic intercom and mesh network testing
- Build system integration with CMake for ESP-IDF compatibility

**Key Achievements:**
- Functional mesh network formation using established ESP-IDF libraries
- Reliable device-to-device communication with latency measurement
- Scalable architecture supporting up to 32 devices per mesh
- Robust error handling and automatic network healing capabilities

### Phase 3: Prototype Development
- [x] Prototype device-to-device discovery and pairing
- [x] Basic device-to-device communication testing

### Phase 4: Audio Implementation
- [x] Codec selection and integration
- [x] Full-duplex audio processing implementation
- [x] Audio quality optimization

### Phase 5: Network Features (CURRENT PHASE)
**Target:** Scale from 3-device prototype to 6-device production network with ESP32-S3 Reverse TFT Feather hardware

#### 5.1: Network Scaling & Stability
- [x] **Expand to 5-device network** - Add 2 ESP32-S3 Reverse TFT Feather devices to current 3-device network
- [ ] **Test 6-device maximum configuration** - Validate performance at target network size
- [x] **Enhanced device discovery** - Improve reliability when multiple devices join simultaneously
- [ ] **Network stability under load** - Test sustained audio streaming with all devices active
- [x] **Connection recovery** - Robust handling when devices join/leave network dynamically

#### 5.2: Advanced Network Management

**5.2.1: Intelligent Role Assignment System**
- [ ] **Capabilities-based role selection** - Replace MAC-based with device capability assessment
- [ ] **Dynamic role reassignment** - Handle HOST device departure/failure gracefully
- [ ] **Load balancing logic** - Distribute HOST role based on network traffic and device performance
- [ ] **Role priority system** - Allow manual role preferences and device-specific assignments
- [ ] **Role stability monitoring** - Prevent unnecessary role changes that disrupt network

**5.2.2: Network Topology & Health Monitoring**
- [ ] **Real-time topology visualization** - Live network graph in esp32-debugger web interface
- [ ] **Peer health dashboard** - Circuit breaker status, latency, packet loss per connection
- [ ] **Network performance metrics** - Throughput, collision rate, bandwidth utilization
- [ ] **Connection quality scoring** - RSSI, retry rates, stability metrics per peer link
- [ ] **Predictive failure detection** - Early warning for devices about to leave network

**5.2.3: Quality of Service & Traffic Management**
- [ ] **Priority queue system** - AUDIO_FRAME > DISCOVERY > HEARTBEAT > METRICS message ordering
- [ ] **Adaptive transmission timing** - Smart delays based on network congestion detection
- [ ] **Bandwidth throttling** - Rate limiting for non-critical messages during high audio load
- [ ] **Message aggregation** - Combine multiple control messages into single ESP-NOW packets
- [ ] **Emergency traffic handling** - Critical message bypass during network saturation

**5.2.4: Advanced Collision Avoidance**
- [ ] **Time slot coordination** - TDMA-style scheduling for predictable ESP-NOW access
- [ ] **Backoff algorithm optimization** - Exponential backoff tuned for ESP-NOW characteristics
- [ ] **Channel monitoring** - Real-time RF activity assessment and adaptive channel selection
- [ ] **Transmission power management** - Dynamic power adjustment based on peer distance/RSSI
- [ ] **Mesh coordination protocols** - Distributed scheduling to prevent simultaneous transmissions

**Phase 5.2 Implementation Strategy:**

**Priority 1: Foundation (Week 1)**
1. **Intelligent Role Assignment** (5.2.1) - Critical reliability fix for current MAC-based issues
   - Implement device capability scoring based on: CPU load, memory usage, peer count, uptime
   - Create role reassignment protocol for HOST failure scenarios
   - Add role preference configuration via JSON metrics

2. **Basic Network Monitoring** (5.2.2) - Essential visibility for debugging
   - Extend JSON structured logging with peer health metrics
   - Add connection quality scoring (RSSI, packet loss, latency)
   - Create esp32-debugger dashboard for live network status

**Priority 2: Performance (Week 2)**
3. **Quality of Service** (5.2.3) - Audio quality optimization
   - Implement priority message queuing system
   - Add adaptive transmission timing based on network load
   - Create bandwidth throttling for non-audio messages

4. **Advanced Monitoring** (5.2.2) - Production network visibility
   - Real-time topology visualization in esp32-debugger
   - Predictive failure detection using trend analysis
   - Network performance metrics collection and analysis

**Priority 3: Optimization (Week 3)**
5. **Collision Avoidance** (5.2.4) - Maximum throughput optimization
   - Implement time slot coordination for predictable access
   - Add channel monitoring and dynamic power management
   - Create mesh coordination protocols for transmission scheduling

**Technical Architecture:**

**New Components:**
- `network_manager.c` - Central network intelligence and coordination
- `role_assignment.c` - Advanced role selection and management logic
- `qos_manager.c` - Quality of service and traffic prioritization
- `mesh_scheduler.c` - Collision avoidance and transmission coordination
- `network_monitor.c` - Health monitoring and predictive analysis

**ESP32-Debugger Enhancements:**
- Live network topology graph with D3.js visualization
- Real-time peer health dashboard with connection quality heatmap
- Network performance analytics with historical trend analysis
- Role assignment monitoring with device capability scoring
- Collision detection and bandwidth utilization charts

**Data Analysis Foundation:**
- Extend JSON structured logging with QoS metrics, role changes, collision events
- Add network topology snapshots for graph analysis
- Implement streaming metrics via WebSocket for real-time dashboard updates
- Create network event correlation for predictive failure detection

#### 5.3: Production Network Features
- [ ] **Device authentication** - Prevent connections from random ESP32 devices
- [ ] **Network encryption** - Secure communication between authenticated devices
- [ ] **Device naming/identification** - User-friendly device identification system
- [ ] **Network configuration management** - Easy setup and device pairing process
- [ ] **Performance monitoring** - Integrated metrics collection and analysis tools

#### 5.4: Hardware Integration Preparation
- [ ] **ESP32-S3 TFT Feather support** - Adapt networking stack for new hardware
- [ ] **Display integration** - Network status and device information on TFT screens
- [ ] **Multi-hardware compatibility** - Support both current ESP32 and new S3 devices
- [ ] **Power management awareness** - Network features optimized for battery operation

### Phase 6: Hardware Integration
- [ ] TRRS interface implementation
- [ ] Battery management system integration
- [ ] Physical device design and assembly

### Phase 7: Testing & Optimization
- [ ] Range testing and optimization
- [ ] Power consumption analysis and optimization
- [ ] Audio quality testing and tuning
- [ ] FCC compliance verification

## Current Status
**Hardware Integration Complete:** Project documentation and software architecture updated for ESP32-S3 Reverse TFT Feather + TLV320DAC3100 professional hardware combination.

**Recent Updates:**
- **Hardware Selection:** ESP32-S3 Reverse TFT Feather with 135x240 display + TLV320DAC3100 I2S DAC
- **Professional Audio Integration:** TRRS headphone jack, hardware AGC, real-time level monitoring
- **Visual Status Interface:** Multi-screen display with mesh visualization, VU meters, and call status
- **Enhanced Software Architecture:** Hardware abstraction layers and advanced intercom example
- **Updated Examples:** Advanced intercom example demonstrating full hardware capabilities
- **Documentation Updates:** Complete hardware specifications and pin mapping guides

**Phase 3 Achievements:**
- Device discovery and pairing using ESP-WIFI-MESH with automatic network formation
- Multi-device communication testing with PING/PONG latency measurement
- Simulated audio data transmission and delivery confirmation
- Thread-safe device management with up to 32 devices per mesh
- Unity-based unit testing and example applications with build system integration
- Robust error handling and automatic network healing capabilities

**Phase 4 Progress (Audio Implementation):**
- [x] Basic G.711 μ-law/A-law codec implementation
- [x] Audio frame structure for ESP-NOW transmission
- [x] Test tone generation for network testing
- [x] Audio statistics tracking and reporting
- [ ] Multi-codec framework (G.722, Opus support) - only G.711 implemented
- [ ] TLV320DAC3100 professional DAC integration - headers only, no driver
- [ ] I2S audio driver with hardware detection - not implemented
- [ ] Full-duplex audio processing with real hardware - only test tones
- [ ] Hardware abstraction layer - incomplete

**Phase 5.1 Progress (Network Scaling & Stability):**
- [x] ESP32-S3 TFT Feather configuration and hardware support
- [x] Enhanced device discovery with 15-second timeout and early completion optimization
- [x] Cross-chip compatibility validation (ESP32 ↔ ESP32-S3 ESP-NOW communication)
- [x] esp32-debugger enhancements for 5-device network analysis and device type recognition
- [x] Firmware optimizations for mixed ESP32/ESP32-S3 network topology
- [x] Hardware testing with 2 additional ESP32-S3 Reverse TFT Feather devices - 5-device network validated
- [x] 5-device network configuration validation with mixed hardware
- [x] JSON structured logging system for comprehensive network analysis
- [x] Enhanced flashing scripts for mixed ESP32-S3 hardware deployment

**Phase 5.1 Achievements:**
- Successfully scaled network from 3 to 5 devices with mixed ESP32-S3 hardware
- Validated early discovery completion optimization reducing connection time
- Demonstrated cross-chip ESP-NOW compatibility (ESP32-S3 Zero + TFT Feather)
- Implemented comprehensive JSON structured logging with 24,697 entries over 88 seconds
- Created specialized flashing scripts for mixed hardware deployment
- Achieved stable 5-device network with proper role assignment (1 HOST, 4 CLIENTs)
- Validated audio frame distribution across all network participants

**Current Status:** Phase 5.1 Network Scaling & Stability COMPLETE. Mixed ESP32-S3 hardware successfully validated with 5-device network showing stable operation, proper discovery optimization, and comprehensive logging.

**Ready for:** Phase 5.2 Advanced Network Management OR Phase 6 Hardware Implementation.

## Future Enhancement: Dedicated Log Aggregator Device

**Concept:** Non-audio ESP32 device that joins the network purely to collect and forward logs from all audio devices.

**Data Analysis Results:**
- Log traffic: ~15KB/sec for 3-device network (63% of audio data volume)
- Easily manageable by ESP32 without audio processing overhead
- Eliminates need for multiple serial connections during field testing

**Architecture Sketch:**
- ESP-NOW network participant (receive-only for logs)
- WiFi uplink to forward logs to esp32-debugger web interface
- SD card buffering for offline operation
- Real-time log analysis and alert filtering
- Much simpler firmware (no audio stack needed)

**Benefits:**
- Centralized debugging with single connection point
- Real-time network health monitoring
- Simplified field testing and deployment
- Lower power consumption than audio devices
- Can buffer logs during network outages

**Implementation Priority:** Low - implement after core intercom functionality is complete and proven stable.

**Device Filtering/Authentication:** Also implement device authentication during this phase to prevent connections from random ESP32 devices in the environment.
