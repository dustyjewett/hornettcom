# Hornettcom

An open source intercom network system enabling full-duplex voice communication over short-range wireless mesh networks.

## Features

- **BYOD Compatible**: Standard TRRS plug supports any headphones
- **Mobile**: Battery powered for portable use anywhere  
- **Full Duplex**: Simultaneous transmit/receive without feedback issues
- **Local Network**: Short range operation compliant with FCC regulations
- **Built on Standards**: Leverages existing libraries and protocols

## System Architecture

### Hardware
- ESP32-S3 microcontroller with WiFi mesh networking
- TRRS audio interface with INMP441 microphone and MAX98357A amplifier
- Li-Ion/LiPo battery with TP4056 charging circuit
- Compact portable form factor

### Software Stack
- ESP-IDF v5.3+ with full-duplex I2S support
- ESP-ADF v2.0+ for audio processing pipeline
- ESP-RTC v1.2.0 for real-time communication
- ESP32-SpeexDSP for acoustic echo cancellation and noise suppression

### Communication Protocol
- 2.4 GHz mesh networking (FCC Part 15 compliant)
- ESP-WIFI-MESH with >10 Mbps bandwidth capability
- SIP-based signaling with RTP media transmission
- Self-healing mesh topology for reliability

## Development Status

Currently in Phase 2: Core Architecture development.

See [PROJECT_PLAN.md](PROJECT_PLAN.md) for detailed development roadmap and technical specifications.

## Getting Started

This project is under active development. Initial prototype implementation will be available in Phase 3.

## License

Open source - License to be determined.