# Hornettcom

An open source intercom network system enabling full-duplex voice communication over short-range wireless mesh networks.

## Features

- **BYOD Compatible**: Standard TRRS plug supports any headphones
- **Mobile**: Battery powered for portable use anywhere  
- **Full Duplex**: Simultaneous transmit/receive without feedback issues
- **Local Network**: Short range operation compliant with FCC regulations
- **Built on Standards**: Leverages existing libraries and protocols

## Prerequisites
- 3D Printer
- Soldering Skills
- Breadboard for prototyping

## System Architecture

### Hardware
- **ESP32-S3 Reverse TFT Feather** - 240MHz dual-core with 135x240 TFT display
- **TLV320DAC3100 I2S DAC** - Professional audio with built-in TRRS jack and microphone input
- **Electret microphone** - Built-in voice input with hardware preamp
- **Li-Po battery integration** - Built-in charging and power management
- **Visual status display** - Real-time mesh network and audio level indicators

### Software Stack
- **ESP-IDF v5.5.1** with full-duplex I2S support
- **ESP-ADF v2.0+** for audio processing pipeline
- **ESP-RTC v1.2.0** for real-time communication
- **ESP32-SpeexDSP** for acoustic echo cancellation and noise suppression
- **Adafruit GFX + ST7789** for TFT display graphics and UI
- **LVGL** for advanced GUI elements and touch interface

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