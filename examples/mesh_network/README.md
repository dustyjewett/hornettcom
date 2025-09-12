# Mesh Network Communication Test

This example tests basic communication between multiple Hornettcom devices using ESP-WIFI-MESH networking.

## Features

- Multi-device mesh network formation
- PING/PONG message testing with latency measurement
- Simulated audio data transmission
- Communication statistics and monitoring
- Automatic device discovery and cleanup

## Hardware Required

- 3+ ESP32 development boards (more devices = better mesh testing)
- Standard development setup (no audio hardware required)

## Test Messages

The example implements several message types:

1. **PING/PONG**: Latency testing between devices
2. **AUDIO_DATA**: Simulated 160-byte audio packets (20ms at 8kHz)
3. **STATUS**: Device status information exchange

## How to Build and Run

1. Set up ESP-IDF environment (v5.3 or later)
2. Navigate to this example directory
3. Build: `idf.py build`
4. Flash to multiple ESP32 devices: `idf.py -p PORT flash`
5. Monitor each device: `idf.py -p PORT monitor`

## Expected Behavior

1. **Network Formation**: Devices automatically form self-organized mesh
2. **Device Discovery**: Each device discovers others and maintains device list  
3. **Communication Test**: Every 10 seconds, devices send PING and audio data
4. **Response Handling**: Devices automatically respond to PING with PONG
5. **Statistics**: Every 30 seconds, communication statistics are printed
6. **Cleanup**: Stale devices (not seen for 60s) are removed from lists

## Network Configuration

- **Mesh ID**: "HORNET" (0x484F524E4554)
- **Channel**: 6
- **Max Layers**: 6 levels deep
- **Self-organizing**: Automatic network formation and healing
- **Message Size**: Up to 1456 bytes (ESP-WIFI-MESH limit)

## Monitoring

Watch for these log messages:

```
I (12345) HORNETT_MESH_TEST: Device discovered callback: HORNETT_123456
I (12350) HORNETT_MESH_TEST: Sending PING to HORNETT_123456  
I (12355) HORNETT_MESH_TEST: Received PONG response (total: 1)
I (12360) HORNETT_MESH_TEST: Communication Statistics:
I (12365) HORNETT_MESH_TEST:   Messages sent: 42
I (12370) HORNETT_MESH_TEST:   Messages received: 38
I (12375) HORNETT_MESH_TEST:   PING responses: 15
```

## Performance Metrics

The test measures:
- **Device Discovery**: Time to discover new devices
- **Message Latency**: Round-trip time for PING/PONG 
- **Throughput**: Messages sent/received per minute
- **Reliability**: Message delivery success rate
- **Network Healing**: Recovery time after device disconnection

## Scaling Test

Test mesh scalability by:
1. Start with 2 devices, verify communication
2. Add devices one by one (up to 10+ devices)
3. Monitor network formation time and stability
4. Test communication reliability at scale
5. Simulate device failures and measure recovery

## Troubleshooting

- **No devices discovered**: Check WiFi channel and mesh ID match
- **High latency**: Check device placement and interference
- **Message loss**: Monitor for network congestion or range issues
- **Build errors**: Verify ESP-IDF version and component paths