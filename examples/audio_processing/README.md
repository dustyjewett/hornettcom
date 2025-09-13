# Audio Processing Example

**Phase 4: Audio Implementation**

This example demonstrates the complete audio processing framework for Hornettcom, including multi-codec support, full-duplex audio processing, and integration with mesh networking.

## Features

### Audio Processing
- **Multi-Codec Support**: G.711 (PCMU/PCMA), G.722, and Opus codecs
- **Full-Duplex Operation**: Simultaneous recording and playback
- **Real-Time Processing**: Low-latency audio pipeline
- **Quality Levels**: Low (8kHz), Standard (16kHz), High (48kHz)

### Hardware Support
- **TLV320DAC3100**: Professional I2S DAC with TRRS support
- **ESP32-S3 Feather**: Primary development platform
- **Direct I2S**: Fallback for boards without TLV320
- **Automatic Detection**: Hardware capabilities auto-detected

### Network Integration
- **Mesh Networking**: Audio streaming over ESP-WIFI-MESH
- **RTP/RTCP Ready**: Standard protocols for audio transmission
- **Device Discovery**: Automatic peer detection and pairing

## Hardware Requirements

### Recommended Setup (Professional Audio)
- ESP32-S3 Reverse TFT Feather
- TLV320DAC3100 I2S DAC breakout board
- TRRS headphone/microphone jack
- Standard headphones with microphone

### Basic Setup (Development)
- Any ESP32/ESP32-S3 development board
- I2S microphone (e.g., INMP441)
- I2S DAC/amplifier (e.g., MAX98357A)
- Standard speakers/headphones

## Pin Configuration

### TLV320DAC3100 (I2C + I2S)
```
I2C_SDA   -> GPIO 3
I2C_SCL   -> GPIO 4
I2S_BCLK  -> GPIO 36
I2S_WS    -> GPIO 35
I2S_DOUT  -> GPIO 37
I2S_DIN   -> GPIO 38
```

### Direct I2S (Fallback)
```
I2S_BCLK  -> GPIO 36
I2S_WS    -> GPIO 35
I2S_DOUT  -> GPIO 37 (to DAC/amplifier)
I2S_DIN   -> GPIO 38 (from microphone)
```

## Building and Flashing

```bash
# Navigate to project directory
cd examples/audio_processing

# Set ESP-IDF environment
source ~/esp/esp-idf/export.sh

# Set target (ESP32-S3 recommended)
idf.py set-target esp32s3

# Configure project (optional)
idf.py menuconfig

# Build and flash
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

## Configuration Options

### Audio Quality Settings
- `AUDIO_QUALITY_LOW`: 8 kHz, G.711, minimal bandwidth
- `AUDIO_QUALITY_STANDARD`: 16 kHz, G.722, balanced quality
- `AUDIO_QUALITY_HIGH`: 48 kHz, Opus, maximum quality

### Codec Selection
- `CODEC_G711_PCMU`: μ-law, maximum compatibility
- `CODEC_G711_PCMA`: A-law, international standard
- `CODEC_G722`: Wideband audio, better quality
- `CODEC_OPUS`: Variable bitrate, best quality/bandwidth ratio

## Usage

### Basic Operation
1. Power on device and wait for WiFi connection
2. Audio system initializes automatically
3. Mesh network forms with nearby devices
4. Full-duplex audio communication begins

### Status Monitoring
```
I (12345) HORNETT_AUDIO: Status: WiFi=Connected Audio=Ready Intercom=Active
I (12346) HORNETT_AUDIO: Audio Levels - Left: -12.00 dB, Right: -12.00 dB, Mic: -15.00 dB
I (12347) HORNETT_AUDIO: Processed 100 audio frames - Codec: G.711-PCMU, Size: 160 bytes
```

### Network Integration
The audio processing framework is designed to integrate with the mesh networking system from the `networking_test` example. Audio frames are encoded and ready for transmission over the mesh network using RTP protocols.

## Architecture

### Audio Processing Pipeline
```
Microphone -> I2S Input -> Codec Encoder -> Network Transmission
                                         ^
                                         |
Network Reception -> Codec Decoder -> I2S Output -> Headphones/Speaker
```

### Component Structure
- **audio_processor.c**: Main audio processing framework
- **codec_manager.c**: Multi-codec encoding/decoding
- **tlv320_driver.c**: Professional DAC hardware support
- **main.c**: Application integration and task management

## Troubleshooting

### Audio Issues
- Check I2S pin connections
- Verify sample rate compatibility
- Test with different audio quality settings
- Monitor audio level indicators

### Network Issues
- Ensure WiFi connectivity
- Check mesh network formation
- Verify peer device compatibility
- Monitor network status logs

### Hardware Issues
- Test TLV320 I2C communication
- Verify power supply stability
- Check TRRS jack connections
- Test with known-good headphones

## Next Steps

This example provides the foundation for Phase 5 (Network Features) and Phase 6 (Hardware Integration). The audio processing framework is ready for integration with:

- Multi-device mesh networking
- RTP/RTCP streaming protocols
- Advanced DSP features (AEC, AGC, NS)
- Battery-powered operation

## Related Examples

- `networking_test`: Mesh networking validation
- `basic_intercom`: Simple intercom implementation
- `advanced_intercom`: Full-featured intercom with display

For complete project documentation, see [PROJECT_PLAN.md](../../PROJECT_PLAN.md).