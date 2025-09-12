# Project Hornettcom

## Goal

Hornettcom is intended to be an open source project that creates an intercom network.
- BYOD - Bring your own devices. Hardware accepts a standard TRRS plug, allowing any standard headphones to work with it.
- Mobile - Battery powered devices allow system to be used on walks, hikes, or anywhere.
- Full Duplex - All devices are able to transmit and receive at the same time. Because devices use headsets, feedback is not a concern.
- Local - Devices are short range, ensuring that we don't break FCC rules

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
- [ ] Design full-duplex audio processing architecture
- [ ] Create initial project structure and documentation
- [ ] Develop audio codec and transmission protocols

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
**Phase 1 Complete:** Research & Compliance phase finished. All technical research completed including TRRS audio interface components, FCC Part 15 compliance requirements, ESP32-based mesh networking protocol design, and comprehensive battery power management planning.

**Next:** Ready to begin Phase 2 - Core Architecture development.
