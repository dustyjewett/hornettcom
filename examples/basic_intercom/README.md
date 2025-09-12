# Basic Intercom Example

This example demonstrates basic two-device intercom functionality using ESP-WIFI-MESH for device discovery and communication.

## Features

- Automatic mesh network formation
- Device discovery and pairing
- SIP signaling for session management  
- Basic RTP audio communication simulation
- Multi-codec support with automatic negotiation

## Hardware Required

- 2x ESP32 development boards
- Standard development setup (no audio hardware required for this basic example)

## How to Build and Run

1. Set up ESP-IDF environment (v5.3 or later)
2. Navigate to this example directory
3. Configure the project: `idf.py menuconfig`
4. Build the project: `idf.py build`
5. Flash to two ESP32 devices: `idf.py -p PORT flash`
6. Monitor output: `idf.py -p PORT monitor`

## Expected Behavior

1. Both devices start and form mesh network
2. Devices discover each other automatically
3. One device initiates SIP call to discovered peer
4. Codec negotiation occurs (simulated)
5. RTP audio packets are exchanged (dummy data)
6. Call terminates after 10 seconds
7. Process repeats every 30 seconds

## Configuration

The mesh network uses:
- Channel: 6
- Mesh ID: 77:77:77:77:77:77
- Self-organizing mode enabled
- Maximum 6 layers, 6 AP connections

## Next Steps

This basic example can be extended with:
- Real I2S audio input/output
- Hardware button controls
- LED status indicators
- Multiple device support
- Audio quality monitoring

## Troubleshooting

- Ensure both devices are powered and within range
- Check serial output for mesh connection status
- Verify ESP-IDF version compatibility (v5.3+)
- Reset devices if mesh formation fails