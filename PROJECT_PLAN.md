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

### Phase 3: Prototype Development
- [ ] Prototype device-to-device discovery and pairing
- [ ] Basic device-to-device communication testing

### Phase 4: Audio Implementation
- [ ] Codec selection and integration
- [ ] Full-duplex audio processing implementation
- [ ] Audio quality optimization

### Phase 5: Network Features
- [ ] Multi-device mesh networking
- [ ] Device pairing and discovery systems
- [ ] Network topology management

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
**Phase 2 Complete:** Core Architecture phase finished. Comprehensive system architecture designed including full-duplex audio processing pipeline, complete project structure with organized codebase, and professional audio codec/transmission protocol specifications.

**Achievements:**
- Full-duplex audio architecture with ESP32-SpeexDSP integration
- Professional project structure with source, docs, hardware, examples, and tests
- Multi-codec support (G.711, G.722, Opus) with automatic selection
- RTP/RTCP protocol stack optimized for mesh networking
- SIP signaling for device discovery and session management

**Next:** Ready to begin Phase 3 - Prototype Development.
